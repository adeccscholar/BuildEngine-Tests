#include "../common/GraphicsDllImports.h"
#include "../common/NativeShowcase.h"
#include <AL/al.h>
#include <AL/alc.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <thread>
#include <vector>
#include <print>
#include <string>
#include <string_view>
namespace {
constexpr int iRate=48000;
constexpr std::size_t uSamples=48000;
constexpr double flPi=3.14159265358979323846;
/**
\brief Owns a real OpenAL device, context, source and PCM buffer.
\details Audio starts only on explicit request. RAII releases the context, source, buffer and device.
\throw std::runtime_error When native audio resources cannot be initialized.
*/
class AudioScene final {
   std::string strStatus;
   std::string strDevice;
   float flInitialFrequency {220.0F};

   bool Fail(std::string_view const svStage, int const iError) {
      strStatus = std::format("{} failed (0x{:04X})", svStage, static_cast<unsigned>(iError));
      Stop();
      return false;
   }
   bool Check(std::string_view const svStage) {
      ALenum const iError = alGetError();
      return iError == AL_NO_ERROR || Fail(svStage, iError);
   }
   ALCdevice* pDevice {};
   ALCcontext* pContext {};
   ALuint uSource {};
   ALuint uBuffer {};
   bool bPlaying {};
public:
   AudioScene()=default;
   AudioScene(AudioScene const&)=delete;
   AudioScene& operator=(AudioScene const&)=delete;
   ~AudioScene(){Stop();}
   void Stop() noexcept {
      if(pContext) {
         if(alcMakeContextCurrent(pContext) == ALC_TRUE) {
            if(uSource) {alSourceStop(uSource);alDeleteSources(1,&uSource);}
            if(uBuffer) alDeleteBuffers(1,&uBuffer);
            alcMakeContextCurrent(nullptr);
         }
         alcDestroyContext(pContext);
      }
      if(pDevice)alcCloseDevice(pDevice);
      pContext=nullptr;pDevice=nullptr;uSource=0;uBuffer=0;bPlaying=false;
   }
   bool Start(float const flFrequency, char const* const szDevice = nullptr) {
      Stop();
      strStatus.clear();
      strDevice.clear();
      pDevice=alcOpenDevice(szDevice);
      if(!pDevice)return Fail("alcOpenDevice", alcGetError(nullptr));
      if(auto const* szName = alcGetString(pDevice, ALC_DEVICE_SPECIFIER); szName)
         strDevice = szName;
      pContext=alcCreateContext(pDevice,nullptr);
      if(!pContext)return Fail("alcCreateContext", alcGetError(pDevice));
      if(alcMakeContextCurrent(pContext)!=ALC_TRUE)
         return Fail("alcMakeContextCurrent", alcGetError(pDevice));
      alGetError();
      flInitialFrequency = flFrequency;
      std::array<std::int16_t,uSamples> arrAudio {};
      for(std::size_t uI=0;uI<arrAudio.size();++uI) {
         double const flT=double(uI)/iRate;
         double const flEnvelope=.32*(1-std::exp(-flT*12.0));
         arrAudio[uI]=static_cast<std::int16_t>(std::sin(2*flPi*flFrequency*flT)*flEnvelope*32767);
      }
      alGenBuffers(1,&uBuffer);
      if(!Check("alGenBuffers"))return false;
      alBufferData(uBuffer,AL_FORMAT_MONO16,arrAudio.data(),
         static_cast<ALsizei>(arrAudio.size()*sizeof(std::int16_t)),iRate);
      if(!Check("alBufferData"))return false;
      alGenSources(1,&uSource);
      if(!Check("alGenSources"))return false;
      alSourcei(uSource,AL_BUFFER,static_cast<ALint>(uBuffer));
      alSourcei(uSource,AL_LOOPING,AL_TRUE);
      alSourcef(uSource,AL_GAIN,.45F);
      if(!Check("alSource configuration"))return false;
      alSourcePlay(uSource);
      if(!Check("alSourcePlay"))return false;
      bPlaying=true;
      strStatus = "Playback started";
      return true;
   }
   void Position(float const flX,float const flZ) {
      if(bPlaying)alSource3f(uSource,AL_POSITION,flX,0.0F,flZ);
   }
   bool Playing() const noexcept{return bPlaying;}
   std::string const& Status() const noexcept {return strStatus;}
   std::string const& Device() const noexcept {return strDevice;}
   bool CheckPlayback() {
      if(!bPlaying)return false;
      ALint iState {};
      alGetSourcei(uSource, AL_SOURCE_STATE, &iState);
      if(!Check("alGetSourcei"))return false;
      return iState == AL_PLAYING || Fail("AL_SOURCE_STATE is not AL_PLAYING", iState);
   }
   void Frequency(float const flFrequency) {
      if(bPlaying)alSourcef(uSource, AL_PITCH, flFrequency / flInitialFrequency);
   }
};
bool Verify() {
   ALCenum const iMajor=alcGetEnumValue(nullptr,"ALC_MAJOR_VERSION");
   bool const bPassed=iMajor==ALC_MAJOR_VERSION;
   std::println("SHOWCASE|CHECK|openal-enum|{}|Device-free native OpenAL API",bPassed?"PASS":"FAIL");
   std::println("SHOWCASE|RESULT|{}|Acoustic Orbitarium",bPassed?"PASS":"FAIL");
   return bPassed;
}
std::vector<std::string> EnumerateDevices() {
   std::vector<std::string> vecDevices;
   ALCenum const iSelector = alcIsExtensionPresent(nullptr, "ALC_ENUMERATE_ALL_EXT")
      ? ALC_ALL_DEVICES_SPECIFIER : ALC_DEVICE_SPECIFIER;
   if(iSelector == ALC_DEVICE_SPECIFIER
      && !alcIsExtensionPresent(nullptr, "ALC_ENUMERATION_EXT"))
      return vecDevices;
   for(auto const* szDevice = alcGetString(nullptr, iSelector); szDevice && *szDevice;) {
      vecDevices.emplace_back(szDevice);
      szDevice += vecDevices.back().size() + 1;
   }
   return vecDevices;
}
bool VerifyAudio() {
   AudioScene theSound;
   auto const* szDriver = std::getenv("ALSOFT_DRIVERS");
   std::ofstream aLog("acoustic-orbitarium-diagnostic.log", std::ios::app);
   auto Log = [&](std::string const& strLine) {
      if(aLog) {aLog << strLine << '\n'; aLog.flush();}
      std::println("{}",strLine);
   };
   Log(std::format("SHOWCASE|AUDIO|driver-request|{}", szDriver ? szDriver : "default"));
   for(auto const& strDevice : EnumerateDevices())
      Log(std::format("SHOWCASE|AUDIO|device|{}", strDevice));
   bool bPassed = theSound.Start(220.0F);
   if(bPassed) {
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
      bPassed = theSound.CheckPlayback();
   }
   Log(std::format("SHOWCASE|CHECK|audio-playback|{}|{}|{}", bPassed?"PASS":"FAIL",
      theSound.Device(),theSound.Status()));
   Log(std::format("SHOWCASE|RESULT|{}|Acoustic Orbitarium audio",bPassed?"PASS":"FAIL"));
   return bPassed;
}
void Interactive() {
   NativeShowcase aApp {"BuildEngine | ACOUSTIC ORBITARIUM - Sound in Space",1500,900};
   AudioScene theSound;
   float flFrequency=220.0F,flAzimuth=0.0F,flRadius=2.0F;
   bool bAudioFailure=false;
   auto vecDevices = EnumerateDevices();
   int iDevice = 0;
   auto const* szDriver = std::getenv("ALSOFT_DRIVERS");
   while(aApp.Running()) {
      aApp.BeginFrame();
      ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
      ImGui::Begin("ORBITARIUM",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize);
      NativeShowcase::Header("ACOUSTIC ORBITARIUM / SOUND IN SPACE","Native OpenAL Soft 1.25.2 / moving 3D sound source");
      ImGui::SliderFloat("Frequency Hz",&flFrequency,80.0F,1100.0F);
      ImGui::SliderFloat("Azimuth radians",&flAzimuth,-3.14159F,3.14159F);
      ImGui::SliderFloat("Orbit radius",&flRadius,.4F,5.0F);
      ImGui::Text("Backend request: %s", szDriver ? szDriver : "default");
      ImGui::BeginDisabled(theSound.Playing());
      if(ImGui::BeginCombo("Playback device", iDevice == 0 ? "Default" : vecDevices[static_cast<std::size_t>(iDevice-1)].c_str())) {
         if(ImGui::Selectable("Default",iDevice==0))iDevice=0;
         for(std::size_t uIndex=0;uIndex<vecDevices.size();++uIndex) {
            if(ImGui::Selectable(vecDevices[uIndex].c_str(),iDevice==static_cast<int>(uIndex+1)))
               iDevice=static_cast<int>(uIndex+1);
         }
         ImGui::EndCombo();
      }
      if(ImGui::Button("Refresh devices")) {vecDevices=EnumerateDevices();iDevice=0;}
      ImGui::EndDisabled();
      if(ImGui::Button(theSound.Playing()?"STOP AND CLOSE AUDIO DEVICE":"OPEN DEVICE / PLAY SPATIAL SOUND")) {
         if(theSound.Playing()) {theSound.Stop();bAudioFailure=false;}
         else bAudioFailure=!theSound.Start(flFrequency,iDevice==0?nullptr:vecDevices[static_cast<std::size_t>(iDevice-1)].c_str());
      }
      if(bAudioFailure)ImGui::TextWrapped("%s",theSound.Status().c_str());
      if(theSound.Playing()) {
         ImGui::TextWrapped("Playing on: %s",theSound.Device().c_str());
         theSound.Frequency(flFrequency);
      }
      float const flX=flRadius*std::cos(flAzimuth),flZ=flRadius*std::sin(flAzimuth);
      theSound.Position(flX,flZ);
      ImGui::Text("Source: X %.2f  Y 0.00  Z %.2f  |  Listener origin",flX,flZ);
      ImVec2 const aOrigin=ImGui::GetCursorScreenPos(),aSize=ImGui::GetContentRegionAvail();
      ImVec2 const aMid{aOrigin.x+aSize.x*.5F,aOrigin.y+aSize.y*.53F};
      float const flOrbit=std::min(aSize.x,aSize.y)*.37F;
      ImDrawList* const pDraw=ImGui::GetWindowDrawList();
      for(int i=1;i<=5;++i)
         pDraw->AddCircle(aMid,flOrbit*i/5,IM_COL32(30,150,190,100),180,1.5F);
      for(int i=0;i<24;++i) {
         float const flAngle=2.0F*float(flPi)*i/24;
         ImVec2 const aEnd{aMid.x+std::cos(flAngle)*flOrbit,aMid.y+std::sin(flAngle)*flOrbit};
         pDraw->AddLine(aMid,aEnd,IM_COL32(35,105,140,80),1.0F);
      }
      ImVec2 const aEmitter{aMid.x+std::cos(flAzimuth)*flOrbit*flRadius/5,
                            aMid.y+std::sin(flAzimuth)*flOrbit*flRadius/5};
      pDraw->AddCircleFilled(aMid,18,IM_COL32(80,235,245,255));
      pDraw->AddCircleFilled(aEmitter,19,IM_COL32(255,151,95,255));
      pDraw->AddLine(aMid,aEmitter,IM_COL32(255,193,102,220),3.0F);
      for(int i=1;i<=4;++i)pDraw->AddCircle(aEmitter,23.0F+i*19.0F,IM_COL32(255,124,190,100-i*16),80,2.0F);
      ImGui::End();aApp.EndFrame();
   }
}
}
int main(int const iArgc,char const* const* const pszArgv) {
   try {
      if(iArgc>1&&std::string_view {pszArgv[1]}=="--verify")return Verify()?0:1;
      if(iArgc>1&&std::string_view {pszArgv[1]}=="--verify-audio")return VerifyAudio()?0:1;
      Interactive();return 0;
   }
   catch(std::exception const& theError) {
      std::println(stderr,"SHOWCASE|ERROR|{}",theError.what());return 2;
   }
}
