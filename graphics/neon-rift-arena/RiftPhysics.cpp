// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "RiftPhysics.h"

#include <DirectXMath.h>
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace {
constexpr JPH::ObjectLayer uStaticLayer=0;
constexpr JPH::ObjectLayer uDynamicLayer=1;
constexpr float flStepSeconds=1.0F/120.0F;
constexpr float flPi=3.14159265358979323846F;
constexpr float flCoreRadius=0.52F;
constexpr float flSatelliteRadius=0.18F;
constexpr float flGravitationalParameter=3.2F;
constexpr float flOrbitInner=1.35F;
constexpr float flOrbitSpacing=0.16F;
[[nodiscard]] float DesiredOrbit(std::size_t const uIndex) noexcept {
   return flOrbitInner+flOrbitSpacing*static_cast<float>(uIndex%3);
}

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
      // Physical core/satellite and satellite/satellite contacts.
      return (uA==uDynamicLayer || uB==uDynamicLayer) &&
         (uA==uStaticLayer || uA==uDynamicLayer) &&
         (uB==uStaticLayer || uB==uDynamicLayer);
   }
};
class LayerVsBroadphase final : public JPH::ObjectVsBroadPhaseLayerFilter {
public:
   [[nodiscard]] bool ShouldCollide(JPH::ObjectLayer const uLayer,
      JPH::BroadPhaseLayer const thePhase) const override {
      if(uLayer==uDynamicLayer)
         return thePhase.GetValue()==0 || thePhase.GetValue()==1;
      return uLayer==uStaticLayer && thePhase.GetValue()==1;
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

class RiftContactListener final:public JPH::ContactListener {
   std::atomic<unsigned> uAdded {};
   std::atomic<int> iLastBody {-1};
public:
   void OnContactAdded(JPH::Body const& theFirst,
      JPH::Body const& theSecond,
      JPH::ContactManifold const&,JPH::ContactSettings&) override {
      // The callback may execute on worker threads: do not access any
      // locking BodyInterface here or mutate the physics world.
      uAdded.fetch_add(1,std::memory_order_relaxed);
      std::uint64_t const uUser=theFirst.GetUserData()!=0?
         theFirst.GetUserData():theSecond.GetUserData();
      if(uUser>0 && uUser<=RiftPhysics::uBodyCount)
         iLastBody.store(static_cast<int>(uUser-1),
            std::memory_order_relaxed);
   }
   [[nodiscard]] RiftPhysics::ContactInfo Take() noexcept {
      unsigned const uCount=uAdded.exchange(0,std::memory_order_relaxed);
      int const iBody=iLastBody.load(std::memory_order_relaxed);
      return {uCount,iBody};
   }
};

struct RiftPhysics::Impl {
   JoltRegistration theRegistration;
   Broadphase theBroadphase;
   LayerPairs theLayerPairs;
   LayerVsBroadphase theVsBroadphase;
   JPH::PhysicsSystem theSystem;
   RiftContactListener theContacts;
   JPH::TempAllocatorMalloc theAllocator;
   JPH::JobSystemSingleThreaded theJobs {JPH::cMaxPhysicsJobs};
   std::array<JPH::BodyID,RiftPhysics::uBodyCount> arrIds {};
   JPH::BodyID theCoreId {};
   float flAccumulator {};
   Impl() {
      try {
         theSystem.Init(128,0,128,128,
            theBroadphase,theVsBroadphase,theLayerPairs);
         theSystem.SetGravity(JPH::Vec3::sZero());
         theSystem.SetContactListener(&theContacts);
         JPH::BodyInterface& theBodies=theSystem.GetBodyInterface();
         // A real immovable, highly elastic Jolt sphere. The luminous
         // energy torus remains visual, but the center is collidable.
         JPH::BodyCreationSettings theCore {
            new JPH::SphereShape(flCoreRadius),
            JPH::RVec3::sZero(),JPH::Quat::sIdentity(),
            JPH::EMotionType::Static,uStaticLayer
         };
         theCore.mRestitution=0.92F;
         theCore.mFriction=0.025F;
         theCoreId=theBodies.CreateAndAddBody(
            theCore,JPH::EActivation::DontActivate);
         if(theCoreId.IsInvalid())
            throw std::runtime_error {"Jolt central body creation failed"};
         for(std::size_t u=0;u<RiftPhysics::uBodyCount;++u) {
            float const flAngle=2.0F*flPi*
               static_cast<float>(u)/static_cast<float>(RiftPhysics::uBodyCount);
            float const flRadius=DesiredOrbit(u);
            // Same gravitational parameter as the orbit controller.
            // Correct tangential speed creates angular momentum from the
            // beginning; no body starts with a radial velocity bias.
            float const flCircularSpeed=
               std::sqrt(flGravitationalParameter/flRadius);
            JPH::Vec3 const thePosition {
               flRadius*std::cos(flAngle),
               flRadius*std::sin(flAngle),
               (static_cast<float>(u%4)-1.5F)*0.05F
            };
            JPH::BodyCreationSettings theSettings {
               new JPH::SphereShape(flSatelliteRadius),
               JPH::RVec3 {thePosition.GetX(),thePosition.GetY(),
                  thePosition.GetZ()},
               JPH::Quat::sIdentity(),JPH::EMotionType::Dynamic,uDynamicLayer
            };
            theSettings.mRestitution=0.94F;
            theSettings.mUserData=static_cast<JPH::uint64>(u+1);
            theSettings.mFriction=0.02F;
            theSettings.mLinearDamping=0.0F;
            theSettings.mAngularDamping=0.12F;
            theSettings.mAllowSleeping=false;
            theSettings.mMotionQuality=JPH::EMotionQuality::LinearCast;
            // Use a known mass so a 2.4 kg*m/s impact has an actual,
            // prominent velocity effect independent of the default
            // shape density of the Jolt source package.
            theSettings.mOverrideMassProperties=
               JPH::EOverrideMassProperties::CalculateInertia;
            theSettings.mMassPropertiesOverride.mMass=1.0F;
            JPH::BodyID const theId=theBodies.CreateAndAddBody(
               theSettings,JPH::EActivation::Activate);
            if(theId.IsInvalid())
               throw std::runtime_error {"Jolt sphere creation failed"};
            arrIds[u]=theId;
            theBodies.SetLinearVelocity(theId,JPH::Vec3 {
               -flCircularSpeed*std::sin(flAngle),
               flCircularSpeed*std::cos(flAngle),0.0F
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
         if(!theCoreId.IsInvalid()) {
            theSystem.GetBodyInterface().RemoveBody(theCoreId);
            theSystem.GetBodyInterface().DestroyBody(theCoreId);
         }
         throw;
      }
   }

   ~Impl() {
      theSystem.SetContactListener(nullptr);
      JPH::BodyInterface& theBodies=theSystem.GetBodyInterface();
      for(JPH::BodyID const theId:arrIds) {
         if(!theId.IsInvalid()) {
            theBodies.RemoveBody(theId);
            theBodies.DestroyBody(theId);
         }
      }
      if(!theCoreId.IsInvalid()) {
         theBodies.RemoveBody(theCoreId);
         theBodies.DestroyBody(theCoreId);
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
      for(std::size_t u=0;u<uBodyCount;++u) {
         JPH::BodyID const theId=pImpl->arrIds[u];
         JPH::RVec3 const aPosition=theBodies.GetCenterOfMassPosition(theId);
         JPH::Vec3 const aVelocity=theBodies.GetLinearVelocity(theId);
         float const flX=static_cast<float>(aPosition.GetX());
         float const flY=static_cast<float>(aPosition.GetY());
         float const flZ=static_cast<float>(aPosition.GetZ());
         float const flRadius=std::max(0.05F,std::hypot(flX,flY));
         float const flNX=flX/flRadius;
         float const flNY=flY/flRadius;
         float const flTX=-flNY;
         float const flTY=flNX;
         float const flRadialVelocity=
            aVelocity.GetX()*flNX+aVelocity.GetY()*flNY;
         float const flTangentialVelocity=
            aVelocity.GetX()*flTX+aVelocity.GetY()*flTY;
         float const flTargetRadius=DesiredOrbit(u);
         float const flCircularSpeed=std::sqrt(
            flGravitationalParameter/flRadius);

         // Inverse-square central attraction supplies the centripetal
         // force. Radial damping and a moderate ring-restoring term
         // remove only post-impact orbital eccentricity, rather than
         // killing the tangential momentum and clumping at the center.
         float flRadialAcceleration=
            -flGravitationalParameter/(flRadius*flRadius)-
            4.0F*(flRadius-flTargetRadius)-
            0.95F*flRadialVelocity;
         // A soft inner wall and the real Jolt core contact prevent
         // satellites from settling onto the center.
         if(flRadius<1.0F)
            flRadialAcceleration+=20.0F*(1.0F-flRadius);
         // Extra outward excursion containment after a hard shot.
         if(flRadius>2.35F)
            flRadialAcceleration-=4.5F*(flRadius-2.35F);

         // Positive angular momentum is restored gradually after a
         // collision; this does not teleport or override positions.
         float const flTangentialAcceleration=
            0.75F*(flCircularSpeed-flTangentialVelocity);
         float const flVerticalAcceleration=
            -4.0F*flZ-1.15F*aVelocity.GetZ();
         JPH::Vec3 const aAcceleration {
            flNX*flRadialAcceleration+
               flTX*flTangentialAcceleration,
            flNY*flRadialAcceleration+
               flTY*flTangentialAcceleration,
            flVerticalAcceleration
         };
         // Add velocity increment rather than replacing the velocity:
         // Jolt's own contact impulses remain in the next solver step.
         theBodies.AddLinearVelocity(theId,aAcceleration*flStepSeconds);
         JPH::Vec3 const aNewVelocity=theBodies.GetLinearVelocity(theId);
         float const flSpeed=aNewVelocity.Length();
         if(flSpeed>5.4F)
            theBodies.SetLinearVelocity(theId,
               aNewVelocity*(5.4F/flSpeed));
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
         static_cast<float>(aPosition.GetZ()),flSatelliteRadius
      };
   }
   return arrBodies;
}

RiftPhysics::ShockResult RiftPhysics::Shock(
   float const flPointerX,float const flPointerY,
   float const flAspectRatio,float const flStrength,
   RiftCamera const& theCamera) {
   std::array<Body,uBodyCount> const arrBodies=Bodies();
   RiftRay const aRay=theCamera.Ray(
      flPointerX,flPointerY,flAspectRatio);
   float const flRx=aRay.aDirection.flX;
   float const flRy=aRay.aDirection.flY;
   float const flRz=aRay.aDirection.flZ;
   float flClosest=std::numeric_limits<float>::infinity();
   int iSelected=-1;
   // Real ray/sphere intersection, identical world-space camera to HLSL.
   for(std::size_t u=0;u<uBodyCount;++u) {
      Body const& aBody=arrBodies[u];
      float const flVX=aBody.flX-aRay.aOrigin.flX;
      float const flVY=aBody.flY-aRay.aOrigin.flY;
      float const flVZ=aBody.flZ-aRay.aOrigin.flZ;
      float const flAlong=flVX*flRx+flVY*flRy+flVZ*flRz;
      if(flAlong<=0)
         continue;
      float const flD2=flVX*flVX+flVY*flVY+flVZ*flVZ-
         flAlong*flAlong;
      float const flHitRadius=aBody.flRadius*1.15F;
      if(flD2>flHitRadius*flHitRadius)
         continue;
      float const flContact=flAlong-
         std::sqrt(std::max(0.0F,flHitRadius*flHitRadius-flD2));
      if(flContact>0 && flContact<flClosest) {
         flClosest=flContact;
         iSelected=static_cast<int>(u);
      }
   }
   // Misses still cause a weak area shock centered on the camera
   // ray's closest approach to the world origin.
   float const flProjection=-(aRay.aOrigin.flX*flRx+
      aRay.aOrigin.flY*flRy+aRay.aOrigin.flZ*flRz);
   float const flT=std::max(0.1F,flProjection);
   float const flOriginX=iSelected>=0?
      arrBodies[static_cast<std::size_t>(iSelected)].flX:
      aRay.aOrigin.flX+flT*flRx;
   float const flOriginY=iSelected>=0?
      arrBodies[static_cast<std::size_t>(iSelected)].flY:
      aRay.aOrigin.flY+flT*flRy;
   float const flOriginZ=iSelected>=0?
      arrBodies[static_cast<std::size_t>(iSelected)].flZ:
      aRay.aOrigin.flZ+flT*flRz;

   ShockResult aResult {iSelected,0,0.0F,0.0F};
   JPH::BodyInterface& theBodies=pImpl->theSystem.GetBodyInterface();
   for(std::size_t u=0;u<uBodyCount;++u) {
      Body const& aBody=arrBodies[u];
      float flX=aBody.flX-flOriginX;
      float flY=aBody.flY-flOriginY;
      float flZ=aBody.flZ-flOriginZ;
      float flDistance=std::sqrt(flX*flX+flY*flY+flZ*flZ);
      if(flDistance>2.15F)
         continue;
      if(flDistance<0.05F) {
         // Directly hit sphere is propelled into the scene. This is
         // intentionally directional rather than a random radial push.
         flX=flRx;
         flY=flRy;
         flZ=flRz;
         flDistance=1.0F;
      }
      float const flFalloff=std::pow(std::max(0.0F,
         1.0F-flDistance/2.15F),2.0F);
      float const flWaveMagnitude=0.09F*flStrength*flFalloff;
      JPH::Vec3 const aWave {
         flX/flDistance*flWaveMagnitude,
         flY/flDistance*flWaveMagnitude,
         flZ/flDistance*flWaveMagnitude
      };
      theBodies.AddImpulse(pImpl->arrIds[u],aWave);
      aResult.flWaveImpulse+=flWaveMagnitude;
      ++aResult.uAffected;
   }
   if(iSelected>=0) {
      // Dominant direct hit, intentionally much stronger than the
      // weaker 2.15-unit radial shockwave. The impulse is applied
      // through the native Jolt BodyInterface to a real dynamic body.
      float const flMagnitude=2.4F*flStrength;
      theBodies.AddImpulse(pImpl->arrIds[
         static_cast<std::size_t>(iSelected)],JPH::Vec3 {
            flRx*flMagnitude,flRy*flMagnitude,flRz*flMagnitude
         });
      aResult.flDirectImpulse=flMagnitude;
   }
   return aResult;
}

RiftPhysics::ContactInfo RiftPhysics::TakeContacts() noexcept {
   return pImpl->theContacts.Take();
}
