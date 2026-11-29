// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include "RiftCamera.h"

/**
\brief Native Jolt Physics 5.7 rigid-body scene for Neon Rift Arena.
\details Twelve genuine spherical rigid bodies collide through Jolt's
   3D contact solver. Their world-space transforms are consumed directly
   by the D3D12 pixel shader. The solver advances with a fixed timestep.
*/
class RiftPhysics final {
public:
   static constexpr std::size_t uBodyCount=12;
   struct Body {
      float flX {};
      float flY {};
      float flZ {};
      float flRadius {};
   };
   struct ContactInfo {
      unsigned uNewContacts {};
      int iBody {-1};
   };
   struct ShockResult {
      int iPicked {-1};
      unsigned uAffected {};
      float flDirectImpulse {};
      float flWaveImpulse {};
   };

private:
   struct Impl;
   std::unique_ptr<Impl> pImpl;

public:
   /**
   \brief Initializes an isolated Jolt world with dynamic spherical bodies.
   \details Checks the ABI and registers Jolt object types and allocations.
   \throw std::runtime_error If the managed Jolt DLL is incompatible.
   */
   RiftPhysics();

   /**
   \brief Releases bodies, registered Jolt types and factory.
   \details The world is destroyed before global Jolt type registration.
   */
   ~RiftPhysics();

   RiftPhysics(RiftPhysics const&)=delete;
   RiftPhysics& operator=(RiftPhysics const&)=delete;
   RiftPhysics(RiftPhysics&&)=delete;
   RiftPhysics& operator=(RiftPhysics&&)=delete;

   /**
   \brief Advances the physics solver by bounded fixed-timestep updates.
   \details A maximum frame delta avoids pathological catch-up after pauses.
   \param flFrameSeconds Real elapsed frame time in seconds.
   \returns The number of fixed solver updates performed.
   \throw std::runtime_error On a native Jolt update failure.
   */
   [[nodiscard]] unsigned Step(float flFrameSeconds);

   /**
   \brief Ray-picks a sphere and applies a physically real radial impulse.
   \details Ray origin and focal projection match the HLSL camera. All
   affected rigid bodies receive Jolt impulses, not shader-only movement.
   \param flPointerX Horizontal normalized device coordinate, -1 to +1.
   \param flPointerY Vertical normalized device coordinate, -1 to +1.
   \param flAspectRatio Viewport width divided by viewport height.
   \param flStrength Direct-impact energy multiplier.
   \param theCamera Shared view projection for physically accurate picking.
   \returns Picked rigid-body index, if any, and number of affected bodies.
   \throw std::runtime_error On inconsistent simulation state.
   */
   [[nodiscard]] ShockResult Shock(float flPointerX,float flPointerY,
      float flAspectRatio,float flStrength,RiftCamera const& theCamera);

   /**
   \brief Returns the current genuine rigid-body positions and radii.
   \details The array order is stable across fixed updates.
   \returns Twelve world-space spheres for the D3D12 shader.
   */
   [[nodiscard]] std::array<Body,uBodyCount> Bodies() const;

   /**
   \brief Consumes actual native Jolt contact-begin events.
   \details ContactListener receives the body collision callbacks from
      PhysicsSystem::Update; unlike sphere proximity heuristics, these
      represent real collision pairs.
   \returns Contact count since the last call and a participating body.
   \throw Does not throw.
   */
   [[nodiscard]] ContactInfo TakeContacts() noexcept;
};
