// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "RiftAudio.h"

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace {
constexpr unsigned uSampleRate=48000;
constexpr float flPi=3.14159265358979323846F;
constexpr unsigned uMaxVoices=24;
constexpr unsigned uQueueCapacity=64;

struct SoundEvent final {
   RiftAudio::Effect theEffect {};
   RiftAudio::Profile theProfile {};
   float flIntensity {};
   float flPan {};
};

struct SoundVoice final {
   SoundEvent theEvent {};
   unsigned uFrame {};
   unsigned uLength {};
   std::uint32_t uNoise {1};
   bool bActive {};
};

[[nodiscard]] float Clamp(float const flValue,
   float const flLow,float const flHigh) noexcept {
   return std::clamp(flValue,flLow,flHigh);
}

/**
\brief Generates original event-specific stereo PCM without allocation.
\details Different timbres use the same deterministic synthesis algorithm
   in the native offline test and the realtime miniaudio device callback.
\param theVoice Callback-owned sound state.
\param flLeft The resulting left sample.
\param flRight The resulting right sample.
\returns Nothing.
\throw Does not throw.
*/
void NextSample(SoundVoice& theVoice,float& flLeft,
   float& flRight) noexcept {
   if(!theVoice.bActive)
      return;
   if(theVoice.uFrame>=theVoice.uLength) {
      theVoice.bActive=false;
      return;
   }
   SoundEvent const& aEvent=theVoice.theEvent;
   float const flTime=static_cast<float>(theVoice.uFrame)/
      static_cast<float>(uSampleRate);
   float const flDuration=static_cast<float>(theVoice.uLength)/
      static_cast<float>(uSampleRate);
   float const flNormalized=flTime/flDuration;
   float const flEnvelope=std::pow(
      std::max(0.0F,1.0F-flNormalized),2.2F)*
      std::min(1.0F,flTime*125.0F);
   float flFrequency {};
   float flSignal {};
   switch(aEvent.theEffect) {
      case RiftAudio::Effect::Impact:
         flFrequency=370.0F*std::exp(-6.0F*flTime)+95.0F;
         break;
      case RiftAudio::Effect::Shockwave:
         flFrequency=115.0F*std::exp(-3.0F*flTime)+38.0F;
         break;
      case RiftAudio::Effect::Contact:
         flFrequency=800.0F*std::exp(-15.0F*flTime)+180.0F;
         break;
   }
   switch(aEvent.theProfile) {
      case RiftAudio::Profile::Neon:
         flSignal=0.78F*std::sin(2.0F*flPi*flFrequency*flTime)+
            0.22F*std::sin(2.0F*flPi*flFrequency*2.03F*flTime);
         break;
      case RiftAudio::Profile::Arcade:
         flFrequency*=1.45F;
         flSignal=std::tanh(2.0F*std::sin(
            2.0F*flPi*flFrequency*flTime));
         break;
      case RiftAudio::Profile::Cinematic:
         flFrequency*=0.58F;
         flSignal=0.70F*std::sin(2.0F*flPi*flFrequency*flTime)+
            0.30F*std::sin(2.0F*flPi*
               (flFrequency*0.5F+6.0F)*flTime);
         break;
      case RiftAudio::Profile::Off:
         flSignal=0.0F;
         break;
   }

   // Deterministic, low-level transient noise, not nondeterministic RNG.
   theVoice.uNoise^=theVoice.uNoise<<13;
   theVoice.uNoise^=theVoice.uNoise>>17;
   theVoice.uNoise^=theVoice.uNoise<<5;
   float const flNoise=(static_cast<float>(
      theVoice.uNoise&0xFFFFU)/32767.5F-1.0F);
   float const flTransient=std::exp(-flTime*70.0F)*
      (aEvent.theEffect==RiftAudio::Effect::Contact?0.26F:0.11F);
   float const flOutput=(flSignal+flNoise*flTransient)*
      flEnvelope*Clamp(aEvent.flIntensity,0.1F,2.0F)*0.24F;
   float const flPan=Clamp(aEvent.flPan,-1.0F,1.0F);
   float const flAngle=(flPan+1.0F)*flPi*0.25F;
   flLeft+=flOutput*std::cos(flAngle);
   flRight+=flOutput*std::sin(flAngle);
   ++theVoice.uFrame;
}

[[nodiscard]] unsigned Duration(RiftAudio::Effect const theEffect,
   RiftAudio::Profile const theProfile) noexcept {
   float flSeconds=0.22F;
   switch(theEffect) {
      case RiftAudio::Effect::Impact: flSeconds=0.32F; break;
      case RiftAudio::Effect::Shockwave: flSeconds=0.68F; break;
      case RiftAudio::Effect::Contact: flSeconds=0.15F; break;
   }
   if(theProfile==RiftAudio::Profile::Cinematic)
      flSeconds*=1.45F;
   return std::max(1U,static_cast<unsigned>(
      flSeconds*static_cast<float>(uSampleRate)));
}
}

struct RiftAudio::Impl final {
   ma_device theDevice {};
   bool bInitialized {};
   bool bStarted {};
   std::atomic<Profile> theProfile {Profile::Off};
   std::atomic<int> iVolume {55};
   std::array<SoundEvent,uQueueCapacity> arrEvents {};
   std::atomic<unsigned> uWrite {};
   std::atomic<unsigned> uRead {};
   std::array<SoundVoice,uMaxVoices> arrVoices {};

   /**
   \brief Consumes at most one bounded lock-free event queue on audio thread.
   \details Only the GUI thread writes the queue; callback exclusively owns
      active voices. Acquire/release ordering publishes completed events.
   \param aEvent Receives one event if available.
   \returns True when an event was consumed.
   \throw Does not throw.
   */
   [[nodiscard]] bool Pop(SoundEvent& aEvent) noexcept {
      unsigned const uReadIndex=uRead.load(std::memory_order_relaxed);
      if(uReadIndex==uWrite.load(std::memory_order_acquire))
         return false;
      aEvent=arrEvents[uReadIndex%uQueueCapacity];
      uRead.store(uReadIndex+1,std::memory_order_release);
      return true;
   }

   /**
   \brief Renders stereo PCM and handles newly queued game events.
   \details Callback path does not allocate, lock, log or touch Win32 UI.
   \param pOutput Interleaved two-channel float output.
   \param uFrames Requested sample frame count.
   \returns Nothing.
   \throw Does not throw.
   */
   void Render(float* const pOutput,unsigned const uFrames) noexcept {
      SoundEvent aEvent {};
      while(Pop(aEvent)) {
         for(SoundVoice& aVoice:arrVoices) {
            if(aVoice.bActive)
               continue;
            aVoice.theEvent=aEvent;
            aVoice.uFrame=0;
            aVoice.uLength=Duration(aEvent.theEffect,aEvent.theProfile);
            aVoice.uNoise=0xA341316CU+
               static_cast<std::uint32_t>(aEvent.theEffect)*104729U+
               static_cast<std::uint32_t>(aEvent.theProfile)*65537U;
            aVoice.bActive=true;
            break;
         }
      }
      float const flGain=static_cast<float>(
         iVolume.load(std::memory_order_relaxed))*0.01F;
      for(unsigned u=0;u<uFrames;++u) {
         float flLeft=0.0F;
         float flRight=0.0F;
         for(SoundVoice& aVoice:arrVoices)
            NextSample(aVoice,flLeft,flRight);
         pOutput[2*u]=std::tanh(flLeft*flGain);
         pOutput[2*u+1]=std::tanh(flRight*flGain);
      }
   }

   static void DataCallback(ma_device* const pDevice,
      void* const pOutput,void const* const pInput,
      ma_uint32 const uFrameCount) {
      (void)pInput;
      auto* const pSelf=static_cast<Impl*>(pDevice->pUserData);
      pSelf->Render(static_cast<float*>(pOutput),
         static_cast<unsigned>(uFrameCount));
   }

   void Stop() noexcept {
      if(bStarted) {
         (void)ma_device_stop(&theDevice);
         bStarted=false;
      }
      if(bInitialized) {
         ma_device_uninit(&theDevice);
         bInitialized=false;
      }
      theProfile.store(Profile::Off,std::memory_order_release);
      // No callback is running after device teardown.
      uRead.store(0,std::memory_order_relaxed);
      uWrite.store(0,std::memory_order_relaxed);
      arrVoices={};
   }
};

RiftAudio::RiftAudio():pImpl {std::make_unique<Impl>()} {
}

RiftAudio::~RiftAudio() {
   pImpl->Stop();
}

bool RiftAudio::SelectProfile(Profile const theProfile) noexcept {
   if(theProfile==Profile::Off) {
      pImpl->Stop();
      return true;
   }
   if(pImpl->bStarted) {
      pImpl->theProfile.store(theProfile,std::memory_order_release);
      return true;
   }
   ma_device_config aConfig=ma_device_config_init(
      ma_device_type_playback);
   aConfig.playback.format=ma_format_f32;
   aConfig.playback.channels=2;
   aConfig.sampleRate=uSampleRate;
   aConfig.dataCallback=&Impl::DataCallback;
   aConfig.pUserData=pImpl.get();
   if(ma_device_init(nullptr,&aConfig,&pImpl->theDevice)!=MA_SUCCESS)
      return false;
   pImpl->bInitialized=true;
   if(ma_device_start(&pImpl->theDevice)!=MA_SUCCESS) {
      pImpl->Stop();
      return false;
   }
   pImpl->bStarted=true;
   pImpl->theProfile.store(theProfile,std::memory_order_release);
   return true;
}

void RiftAudio::SetVolume(int const iPercent) noexcept {
   pImpl->iVolume.store(std::clamp(iPercent,0,100),
      std::memory_order_relaxed);
}

RiftAudio::Profile RiftAudio::CurrentProfile() const noexcept {
   return pImpl->theProfile.load(std::memory_order_acquire);
}

int RiftAudio::Volume() const noexcept {
   return pImpl->iVolume.load(std::memory_order_relaxed);
}

bool RiftAudio::Play(Effect const theEffect,float const flStrength,
   float const flPan) noexcept {
   Profile const theProfile=CurrentProfile();
   if(theProfile==Profile::Off)
      return false;
   unsigned const uWriteIndex=pImpl->uWrite.load(
      std::memory_order_relaxed);
   if(uWriteIndex-pImpl->uRead.load(std::memory_order_acquire)>=
      uQueueCapacity)
      return false;
   pImpl->arrEvents[uWriteIndex%uQueueCapacity]={
      theEffect,theProfile,Clamp(flStrength,0.1F,2.0F),
      Clamp(flPan,-1.0F,1.0F)
   };
   pImpl->uWrite.store(uWriteIndex+1,std::memory_order_release);
   return true;
}

bool RiftAudio::VerifySynthesis() noexcept {
   try {
      std::array<float,4096> arrOutput {};
      std::array<float,9> arrFingerprints {};
      for(unsigned uProfile=1;uProfile<=3;++uProfile) {
         for(unsigned uEffect=0;uEffect<3;++uEffect) {
            Impl aEngine;
            aEngine.iVolume.store(100,std::memory_order_relaxed);
            aEngine.arrEvents[0]={
               static_cast<Effect>(uEffect),
               static_cast<Profile>(uProfile),1.0F,0.35F
            };
            aEngine.uWrite.store(1,std::memory_order_release);
            aEngine.Render(arrOutput.data(),
               static_cast<unsigned>(arrOutput.size()/2));
            float flEnergy {};
            float flFingerprint {};
            float flPanDifference {};
            for(std::size_t u=0;u<arrOutput.size();u+=2) {
               float const flLeft=arrOutput[u];
               float const flRight=arrOutput[u+1];
               if(!std::isfinite(flLeft)||!std::isfinite(flRight)||
                  std::abs(flLeft)>1.0F||std::abs(flRight)>1.0F)
                  return false;
               flEnergy+=flLeft*flLeft+flRight*flRight;
               flFingerprint+=(flLeft+flRight)*
                  (static_cast<float>((u/2)%19)+1.0F);
               flPanDifference+=flRight*flRight-flLeft*flLeft;
            }
            // Every profile/effect must generate finite nonzero PCM
            // and spatial panning must actually separate the channels.
            if(flEnergy<0.0001F||flPanDifference<=0.00001F)
               return false;
            arrFingerprints[(uProfile-1)*3+uEffect]=flFingerprint;
         }
      }
      // The three sound palettes are distinguishable for every event.
      for(unsigned uEffect=0;uEffect<3;++uEffect) {
         float const flNeon=arrFingerprints[uEffect];
         float const flArcade=arrFingerprints[3+uEffect];
         float const flCinematic=arrFingerprints[6+uEffect];
         if(std::abs(flNeon-flArcade)<0.0001F||
            std::abs(flArcade-flCinematic)<0.0001F||
            std::abs(flNeon-flCinematic)<0.0001F)
            return false;
      }
      return true;
   }
   catch(...) {
      return false;
   }
}
