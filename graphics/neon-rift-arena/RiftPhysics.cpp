// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "RiftPhysics.h"

#include <DirectXMath.h>
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
constexpr JPH::ObjectLayer uDynamicLayer=1;
constexpr float flStepSeconds=1.0F/120.0F;
constexpr float flPi=3.14159265358979323846F;

class Broadphase final : public JPH::BroadPhaseLayerInterface {
public:
   [[nodiscard]] JPH::uint GetNumBroadPhaseLayers() const override {
      return 2;
   }
   [[nodiscard]] JPH::BroadPhaseLayer GetBroadPhaseLayer(
      JPH::ObjectLayer const uLayer) const override {
      return JPH::BroadPhaseLayer {
         static_cast<JPH::BroadPhaseLayer::Type>(uLayer)
      };
   }
#ifdef JPH_PROFILE_ENABLED
   [[nodiscard]] char const* GetBroadPhaseLayerName(
      JPH::BroadPhaseLayer const theLayer) const override {
      return theLayer.GetValue()==0?"Static":"Dynamic";
   }
#endif
};
class LayerPairs final : public JPH::ObjectLayerPairFilter {
public:
   [[nodiscard]] bool ShouldCollide(JPH::ObjectLayer const uA,
      JPH::ObjectLayer const uB) const override {
      return uA==uDynamicLayer && uB==uDynamicLayer;
   }
};
class LayerVsBroadphase final : public JPH::ObjectVsBroadPhaseLayerFilter {
public:
   [[nodiscard]] bool ShouldCollide(JPH::ObjectLayer const uLayer,
      JPH::BroadPhaseLayer const thePhase) const override {
      return uLayer==uDynamicLayer && thePhase.GetValue()==1;
   }
};
}

// Registration must outlive PhysicsSystem destruction, as in the
// existing NeonPhysics Jolt differential test's ordered RAII guard.
struct JoltRegistration final {
   JoltRegistration() {
      if(!JPH::VerifyJoltVersionID())
         throw std::runtime_error {"Jolt DLL ABI feature/version mismatch"};
      JPH::RegisterDefaultAllocator();
      if(JPH::Factory::sInstance)
         throw std::runtime_error {"Jolt factory already registered"};
      JPH::Factory::sInstance=new JPH::Factory();
      JPH::RegisterTypes();
   }
   JoltRegistration(JoltRegistration const&)=delete;
   JoltRegistration& operator=(JoltRegistration const&)=delete;
   ~JoltRegistration() {
      JPH::UnregisterTypes();
      delete JPH::Factory::sInstance;
      JPH::Factory::sInstance=nullptr;
   }
};

struct RiftPhysics::Impl {
   JoltRegistration theRegistration;
   Broadphase theBroadphase;
   LayerPairs theLayerPairs;
   LayerVsBroadphase theVsBroadphase;
   JPH::PhysicsSystem theSystem;
   JPH::TempAllocatorMalloc theAllocator;
   JPH::JobSystemSingleThreaded theJobs {JPH::cMaxPhysicsJobs};
   std::array<JPH::BodyID,RiftPhysics::uBodyCount> arrIds {};
   float flAccumulator {};
   Impl() {
      try {
         theSystem.Init(128,0,128,128,
            theBroadphase,theVsBroadphase,theLayerPairs);
         theSystem.SetGravity(JPH::Vec3::sZero());
         JPH::BodyInterface& theBodies=theSystem.GetBodyInterface();
         for(std::size_t u=0;u<RiftPhysics::uBodyCount;++u) {
            float const flAngle=2.0F*flPi*
               static_cast<float>(u)/static_cast<float>(RiftPhysics::uBodyCount);
            float const flRadius=1.12F+(u%3)*0.12F;
            JPH::Vec3 const thePosition {
               flRadius*std::cos(flAngle),
               flRadius*std::sin(flAngle),
               0.10F+static_cast<float>(u%4)*0.11F
            };
            JPH::BodyCreationSettings theSettings {
               new JPH::SphereShape(0.18F),
               JPH::RVec3 {thePosition.GetX(),thePosition.GetY(),
                  thePosition.GetZ()},
               JPH::Quat::sIdentity(),JPH::EMotionType::Dynamic,uDynamicLayer
            };
            theSettings.mRestitution=0.9F;
            theSettings.mFriction=0.06F;
            JPH::BodyID const theId=theBodies.CreateAndAddBody(
               theSettings,JPH::EActivation::Activate);
            if(theId.IsInvalid())
               throw std::runtime_error {"Jolt sphere creation failed"};
            arrIds[u]=theId;
            theBodies.SetLinearVelocity(theId,JPH::Vec3 {
               -0.37F*std::sin(flAngle),0.37F*std::cos(flAngle),
               (static_cast<int>(u%3)-1)*0.05F
            });
         }
      }
      catch(...) {
         for(JPH::BodyID const theId:arrIds) {
            if(!theId.IsInvalid()) {
               theSystem.GetBodyInterface().RemoveBody(theId);
               theSystem.GetBodyInterface().DestroyBody(theId);
            }
         }
         throw;
      }
   }

   ~Impl() {
      JPH::BodyInterface& theBodies=theSystem.GetBodyInterface();
      for(JPH::BodyID const theId:arrIds) {
         if(!theId.IsInvalid()) {
            theBodies.RemoveBody(theId);
            theBodies.DestroyBody(theId);
         }
      }
   }
};

RiftPhysics::RiftPhysics():pImpl {std::make_unique<Impl>()} {
}

RiftPhysics::~RiftPhysics()=default;

unsigned RiftPhysics::Step(float const flFrameSeconds) {
   pImpl->flAccumulator+=std::clamp(flFrameSeconds,0.0F,0.10F);
   unsigned uSteps {};
   JPH::BodyInterface& theBodies=pImpl->theSystem.GetBodyInterface();
   while(pImpl->flAccumulator>=flStepSeconds && uSteps<12) {
      // Gentle central force maintains a compact, collidable orbital arena.
      for(JPH::BodyID const theId:pImpl->arrIds) {
         JPH::RVec3 const aPosition=theBodies.GetCenterOfMassPosition(theId);
         JPH::Vec3 const aVelocity=theBodies.GetLinearVelocity(theId);
         JPH::Vec3 const aDisplacement {
            static_cast<float>(aPosition.GetX()),
            static_cast<float>(aPosition.GetY()),
            static_cast<float>(aPosition.GetZ())
         };
         JPH::Vec3 const aImpulse=-0.085F*aDisplacement*flStepSeconds;
         theBodies.AddImpulse(theId,aImpulse);
         // Velocity damping is applied via native Jolt impulse to preserve
         // every collision and shockwave contribution to momentum.
         theBodies.AddImpulse(theId,-0.024F*aVelocity*flStepSeconds);
      }
      JPH::EPhysicsUpdateError const theError=
         pImpl->theSystem.Update(flStepSeconds,1,
            &pImpl->theAllocator,&pImpl->theJobs);
      if(theError!=JPH::EPhysicsUpdateError::None)
         throw std::runtime_error {"Jolt PhysicsSystem::Update failed"};
      pImpl->flAccumulator-=flStepSeconds;
      ++uSteps;
   }
   return uSteps;
}

std::array<RiftPhysics::Body,RiftPhysics::uBodyCount>
RiftPhysics::Bodies() const {
   std::array<Body,uBodyCount> arrBodies {};
   JPH::BodyInterface& theBodies=pImpl->theSystem.GetBodyInterface();
   for(std::size_t u=0;u<uBodyCount;++u) {
      JPH::RVec3 const aPosition=
         theBodies.GetCenterOfMassPosition(pImpl->arrIds[u]);
      arrBodies[u]={
         static_cast<float>(aPosition.GetX()),
         static_cast<float>(aPosition.GetY()),
         static_cast<float>(aPosition.GetZ()),0.18F
      };
   }
   return arrBodies;
}

RiftPhysics::ShockResult RiftPhysics::Shock(
   float const flPointerX,float const flPointerY,
   float const flAspectRatio,float const flStrength) {
   std::array<Body,uBodyCount> const arrBodies=Bodies();
   // Same perspective as the D3D12 shader: origin (0,0,4.9), ray
   // normalize((uv.x*aspect,uv.y,-1.7)).
   float const flDX=flPointerX*0.5F*flAspectRatio;
   float const flDY=flPointerY*0.5F;
   // Use the pinned DirectXMath SIMD normalization for the same camera
   // ray that HLSL uses; Jolt owns rigid-body motion/contact dynamics.
   DirectX::XMVECTOR const aRay=DirectX::XMVector3Normalize(
      DirectX::XMVectorSet(flDX,flDY,-1.7F,0.0F));
   float const flRx=DirectX::XMVectorGetX(aRay);
   float const flRy=DirectX::XMVectorGetY(aRay);
   float const flRz=DirectX::XMVectorGetZ(aRay);
   float flClosest=std::numeric_limits<float>::infinity();
   int iSelected=-1;
   for(std::size_t u=0;u<uBodyCount;++u) {
      Body const& aBody=arrBodies[u];
      float const flVX=aBody.flX;
      float const flVY=aBody.flY;
      float const flVZ=aBody.flZ-4.9F;
      float const flAlong=flVX*flRx+flVY*flRy+flVZ*flRz;
      if(flAlong<0)
         continue;
      float const flSquare=flVX*flVX+flVY*flVY+flVZ*flVZ-
         flAlong*flAlong;
      if(flSquare<=aBody.flRadius*aBody.flRadius*2.25F &&
         flAlong<flClosest) {
         flClosest=flAlong;
         iSelected=static_cast<int>(u);
      }
   }

   float const flPlaneT=(0.0F-4.9F)/flRz;
   float const flOriginX=iSelected>=0?
      arrBodies[static_cast<std::size_t>(iSelected)].flX:
      flRx*flPlaneT;
   float const flOriginY=iSelected>=0?
      arrBodies[static_cast<std::size_t>(iSelected)].flY:
      flRy*flPlaneT;
   float const flOriginZ=iSelected>=0?
      arrBodies[static_cast<std::size_t>(iSelected)].flZ:0.0F;

   ShockResult aResult {iSelected,0};
   JPH::BodyInterface& theBodies=pImpl->theSystem.GetBodyInterface();
   for(std::size_t u=0;u<uBodyCount;++u) {
      Body const& aBody=arrBodies[u];
      float flX=aBody.flX-flOriginX;
      float flY=aBody.flY-flOriginY;
      float flZ=aBody.flZ-flOriginZ;
      float flDistance=std::sqrt(flX*flX+flY*flY+flZ*flZ);
      if(flDistance>2.5F)
         continue;
      if(flDistance<0.05F) {
         float const flAngle=2.0F*flPi*
            static_cast<float>(u)/static_cast<float>(uBodyCount);
         flX=std::cos(flAngle);
         flY=std::sin(flAngle);
         flZ=0.35F;
         flDistance=std::sqrt(flX*flX+flY*flY+flZ*flZ);
      }
      float const flFalloff=1.0F-
         std::clamp(flDistance/2.5F,0.0F,1.0F);
      JPH::Vec3 const theImpulse {
         flX/flDistance*flStrength*flFalloff,
         flY/flDistance*flStrength*flFalloff,
         flZ/flDistance*flStrength*flFalloff
      };
      theBodies.AddImpulse(pImpl->arrIds[u],theImpulse);
      ++aResult.uAffected;
   }
   return aResult;
}
