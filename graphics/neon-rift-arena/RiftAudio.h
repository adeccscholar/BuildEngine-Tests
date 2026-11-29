// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once

#include <memory>

/**
\brief Event-driven procedural sound effects for the native D3D12 arena.
\details The installed BuildEngine miniaudio library drives actual playback.
   Synthetic PCM effects are generated without downloaded audio assets.
   All gameplay-to-audio commands use a bounded lock-free SPSC queue.
   Device initialization is explicitly requested through the GUI;
   verification never opens an audio device.
*/
class RiftAudio final {
public:
   enum class Profile:int {
      Off=0,
      Neon=1,
      Arcade=2,
      Cinematic=3
   };
   enum class Effect:int {
      Impact=0,
      Shockwave=1,
      Contact=2
   };

private:
   struct Impl;
   std::unique_ptr<Impl> pImpl;

public:
   /**
   \brief Constructs a silent audio controller without opening a device.
   \details The object owns a callback engine only while enabled.
   \throw std::bad_alloc If allocation fails.
   */
   RiftAudio();

   /**
   \brief Stops playback before releasing all callback resources.
   \details The miniaudio callback never accesses destroyed data.
   */
   ~RiftAudio();

   RiftAudio(RiftAudio const&)=delete;
   RiftAudio& operator=(RiftAudio const&)=delete;
   RiftAudio(RiftAudio&&)=delete;
   RiftAudio& operator=(RiftAudio&&)=delete;

   /**
   \brief Chooses an audio palette and optionally starts playback.
   \details Off closes the audio device. Other profiles open the default
      Windows audio device through miniaudio on explicit user selection.
   \param theProfile Off, Neon, Arcade or Cinematic.
   \returns True when the selection is active, or false if device startup failed.
   \throw Does not throw.
   */
   [[nodiscard]] bool SelectProfile(Profile theProfile) noexcept;

   /**
   \brief Updates the master sound level without restarting the device.
   \param iPercent Level from 0 to 100.
   \returns Nothing.
   \throw Does not throw.
   */
   void SetVolume(int iPercent) noexcept;

   /**
   \brief Returns the selected playback palette.
   \returns The active palette, or Off when no device is running.
   \throw Does not throw.
   */
   [[nodiscard]] Profile CurrentProfile() const noexcept;

   /**
   \brief Returns the master volume.
   \returns Integer percentage in the range 0 to 100.
   \throw Does not throw.
   */
   [[nodiscard]] int Volume() const noexcept;

   /**
   \brief Queues one real gameplay event for spatialized synthesis.
   \details Uses no allocation, locking or device operation; playback
      events may be dropped when the bounded queue is saturated.
   \param theEffect Direct hit, shockwave or actual Jolt contact.
   \param flStrength Normalized event intensity, clamped to 0.1 to 2.
   \param flPan Listener-relative left/right position, -1 to +1.
   \returns True if the event was queued.
   \throw Does not throw.
   */
   [[nodiscard]] bool Play(Effect theEffect,float flStrength,
      float flPan) noexcept;

   /**
   \brief Validates synthesized PCM without starting an audio device.
   \details Checks three distinct sound presets for finite, audible,
      bounded and non-identical stereo signals.
   \returns True only when all offline numerical checks pass.
   \throw Does not throw.
   */
   [[nodiscard]] static bool VerifySynthesis() noexcept;
};
