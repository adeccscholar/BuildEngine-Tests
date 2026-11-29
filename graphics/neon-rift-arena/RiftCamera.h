// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once

#include <DirectXMath.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

/**
\brief Three-component world-space vector used by the camera and physics.
\details Keeps C++ camera and HLSL camera in the same right-handed scene.
*/
struct RiftVector final {
   float flX {};
   float flY {};
   float flZ {};
};

/**
\brief World-space ray for direct Jolt sphere selection.
\details The ray is normalized using the managed DirectXMath SIMD library.
*/
struct RiftRay final {
   RiftVector aOrigin;
   RiftVector aDirection;
};

/**
\brief Orbit camera shared by native CPU picking and the D3D12 shader.
\details World +Z points toward the viewer at the default view. Screen +Y
   points up. The HLSL code uses identical trigonometric camera bases and
   a focal length of 1.7; the two views must change in lockstep.
*/
struct RiftCamera final {
   float flYaw {};
   float flPitch {};
   float flDistance {4.9F};
   float flTargetX {};
   float flTargetY {};
   float flTargetZ {};

   struct Basis final {
      RiftVector aOrigin;
      RiftVector aRight;
      RiftVector aUp;
      RiftVector aForward;
   };

   /**
   \brief Computes camera position and orthonormal basis.
   \details Yaw rotates around world Y; pitch tilts around the local right.
   \returns Four world-space vectors for projection and picking.
   \throw Does not throw.
   */
   [[nodiscard]] Basis CameraBasis() const noexcept {
      float const flSy=std::sin(flYaw);
      float const flCy=std::cos(flYaw);
      float const flSp=std::sin(flPitch);
      float const flCp=std::cos(flPitch);
      RiftVector const aOffset {
         flCp*flSy,flSp,flCp*flCy
      };
      return {
         {flTargetX+flDistance*aOffset.flX,
            flTargetY+flDistance*aOffset.flY,
            flTargetZ+flDistance*aOffset.flZ},
         {flCy,0.0F,-flSy},
         {-flSp*flSy,flCp,-flSp*flCy},
         {-aOffset.flX,-aOffset.flY,-aOffset.flZ}
      };
   }

   /**
   \brief Computes a world ray through the given screen position.
   \details Matches shader (uv - .5) * (aspect, 1) and focal length 1.7.
   \param flNdcX Horizontal normalized cursor position in [-1,1].
   \param flNdcY Vertical normalized cursor position, positive upward.
   \param flAspectRatio Viewport width / height.
   \returns Normalized ray pointing from the camera into the scene.
   \throw Does not throw.
   */
   [[nodiscard]] RiftRay Ray(float const flNdcX,float const flNdcY,
      float const flAspectRatio) const noexcept {
      Basis const aBasis=CameraBasis();
      float const flX=aBasis.aRight.flX*flNdcX*0.5F*flAspectRatio+
         aBasis.aUp.flX*flNdcY*0.5F+aBasis.aForward.flX*1.7F;
      float const flY=aBasis.aRight.flY*flNdcX*0.5F*flAspectRatio+
         aBasis.aUp.flY*flNdcY*0.5F+aBasis.aForward.flY*1.7F;
      float const flZ=aBasis.aRight.flZ*flNdcX*0.5F*flAspectRatio+
         aBasis.aUp.flZ*flNdcY*0.5F+aBasis.aForward.flZ*1.7F;
      DirectX::XMVECTOR const aDirection=DirectX::XMVector3Normalize(
         DirectX::XMVectorSet(flX,flY,flZ,0.0F));
      return {
         aBasis.aOrigin,
         {DirectX::XMVectorGetX(aDirection),
            DirectX::XMVectorGetY(aDirection),
            DirectX::XMVectorGetZ(aDirection)}
      };
   }

   /**
   \brief Projects a world position into mouse-compatible screen coordinates.
   \details Used to verify CPU picking through the same camera as HLSL.
   \param aWorld World-space sphere center.
   \param flAspectRatio Viewport width / height.
   \returns Normalized screen coordinates, or nullopt behind the camera.
   \throw Does not throw.
   */
   [[nodiscard]] std::optional<std::pair<float,float>> Project(
      RiftVector const& aWorld,float const flAspectRatio) const noexcept {
      if(flAspectRatio<=0.0F)
         return std::nullopt;
      Basis const aBasis=CameraBasis();
      float const flX=aWorld.flX-aBasis.aOrigin.flX;
      float const flY=aWorld.flY-aBasis.aOrigin.flY;
      float const flZ=aWorld.flZ-aBasis.aOrigin.flZ;
      float const flForward=flX*aBasis.aForward.flX+
         flY*aBasis.aForward.flY+flZ*aBasis.aForward.flZ;
      if(flForward<=0.01F)
         return std::nullopt;
      float const flScreenX=flX*aBasis.aRight.flX+
         flY*aBasis.aRight.flY+flZ*aBasis.aRight.flZ;
      float const flScreenY=flX*aBasis.aUp.flX+
         flY*aBasis.aUp.flY+flZ*aBasis.aUp.flZ;
      return std::pair {
         3.4F*flScreenX/(flForward*flAspectRatio),
         3.4F*flScreenY/flForward
      };
   }

   /**
   \brief Orbits the view while retaining the current focus point.
   \param flDeltaX Horizontal mouse displacement in pixels.
   \param flDeltaY Vertical mouse displacement in pixels.
   \returns Nothing.
   \throw Does not throw.
   */
   void Orbit(float const flDeltaX,float const flDeltaY) noexcept {
      flYaw+=flDeltaX*0.006F;
      flPitch=std::clamp(flPitch+flDeltaY*0.006F,-1.30F,1.30F);
   }

   /**
   \brief Moves the camera target in the screen plane.
   \param flDeltaX Horizontal mouse displacement in pixels.
   \param flDeltaY Vertical mouse displacement in pixels.
   \param flViewportHeight Viewport height for resolution-independent pan.
   \returns Nothing.
   \throw Does not throw.
   */
   void Pan(float const flDeltaX,float const flDeltaY,
      float const flViewportHeight) noexcept {
      Basis const aBasis=CameraBasis();
      float const flScale=flDistance/
         std::max(1.0F,flViewportHeight)*0.85F;
      float const flRight=-flDeltaX*flScale;
      float const flUp=flDeltaY*flScale;
      flTargetX+=flRight*aBasis.aRight.flX+flUp*aBasis.aUp.flX;
      flTargetY+=flRight*aBasis.aRight.flY+flUp*aBasis.aUp.flY;
      flTargetZ+=flRight*aBasis.aRight.flZ+flUp*aBasis.aUp.flZ;
   }

   /**
   \brief Changes the perspective camera distance.
   \param flSteps Signed wheel ticks (positive = zoom in).
   \returns Nothing.
   \throw Does not throw.
   */
   void Zoom(float const flSteps) noexcept {
      flDistance=std::clamp(flDistance*std::pow(0.84F,flSteps),
         2.6F,14.0F);
   }

   /**
   \brief Restores the original camera and center of the simulation.
   \details Does not reset the physical Jolt bodies.
   \returns Nothing.
   \throw Does not throw.
   */
   void Reset() noexcept {
      *this=RiftCamera {};
   }
};
