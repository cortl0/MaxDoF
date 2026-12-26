// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Engine/Manager.h"

#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyFilter.h>

#ifdef MAXDOF_CLIENT_BUILD
#include <array>
#include <cmath>
#include <Jolt/Physics/Body/BodyLock.h>
#include "Game/Core/Graphics/PlatformPaths.h"
#include "Game/Core/Utils/Converters.h"
#include "Game/Core/Utils/MeshProcedures.h"
#include "Game/World/Engine/DisappearEffect.h"
#endif

namespace MaxDoF::Common::World::Engine
{
#ifdef MAXDOF_CLIENT_BUILD
    namespace
    {
        // Игнорируем сам корабль игрока и пули при проверке отражений и перекрытий стенами
        class AcousticBodyFilter final : public JPH::BodyFilter
        {
        public:
            explicit AcousticBodyFilter(JPH::BodyID shipId) noexcept : mShipId(shipId) {}

            bool ShouldCollide(const JPH::BodyID& inBodyID) const override
            {
                return inBodyID != mShipId;
            }

            bool ShouldCollideLocked(const JPH::Body& inBody) const override
            {
                if (inBody.GetID() == mShipId)
                    return false;
                const auto type = static_cast<Types::Entity::Type>(inBody.GetUserData());
                return
                    type != Types::Entity::Type::cArtifact &&
                    type != Types::Entity::Type::cBullet &&
                    type != Types::Entity::Type::cMedkit &&
                    type != Types::Entity::Type::cNavBuoy &&
                    type != Types::Entity::Type::cShip &&
                    type != Types::Entity::Type::cTurret;
            }

        private:
            JPH::BodyID mShipId;
        };
    }
#endif

    Manager::Manager()
    {
    }

    Manager::~Manager()
    {
#ifdef MAXDOF_CLIENT_BUILD
        Game::World::Engine::DisappearEffect::clear();
#endif
    }

    void Manager::initialize(unsigned int maxBodies)
    {
        mPhysics.initialize(maxBodies);
        mPhysics.setBodyInterface(&mPhysics.getPhysicsSystem()->GetBodyInterface());
        mPhysics.getPhysicsSystem()->SetGravity(JPH::Vec3::sZero());
        mEntities.Reserve(maxBodies);

#ifdef MAXDOF_CLIENT_BUILD
        mGraphics.initialize();
        initAudio();
#endif
    }

#ifdef MAXDOF_CLIENT_BUILD
    void Manager::StopSound(const JPH::RVec3& position, Game::World::Engine::Audio::Sounds soundId)
    {
        mAudioSystem.StopEvent(soundId, {position.GetX(), position.GetY(), position.GetZ()});
    }
#endif

    void Manager::update(float timeSinceLast, const JPH::BodyID& shipBodyId)
    {
        mShipBodyId = shipBodyId;
        if (!mPhysics.getPhysicsSystem())
            return;

        const float clampedDt = std::min(timeSinceLast, 0.1f);
        mPhysicsAccumulator += static_cast<double>(clampedDt);

        auto* bodyInterface = mPhysics.getBodyInterface();

        while (mPhysicsAccumulator >= static_cast<double>(mFixedPhysicsStep))
        {
            if (!shipBodyId.IsInvalid() && bodyInterface->IsAdded(shipBodyId))
            {
                bodyInterface->GetPositionAndRotation(
                    shipBodyId, mPrevShipPose.position, mPrevShipPose.orientation
                );
                mHasPrevShipPose = true;
            }

            for (const auto& entity : mEntities.GetEntities())
            {
                if (
#ifdef MAXDOF_CLIENT_BUILD
                    !entity.graphNode ||
#endif
                    entity.physId.IsInvalid() || !bodyInterface->IsAdded(entity.physId))
                    continue;

                Types::PhysPose prevPose;
                bodyInterface->GetPositionAndRotation(entity.physId, prevPose.position, prevPose.orientation);
                mPrevPoses[entity.physId.GetIndex()] = prevPose;
            }

            mPhysics.update(mFixedPhysicsStep);
            mPhysicsAccumulator -= static_cast<double>(mFixedPhysicsStep);
        }

#ifdef MAXDOF_CLIENT_BUILD
        const float alpha = static_cast<float>(mPhysicsAccumulator / static_cast<double>(mFixedPhysicsStep));

        JPH::RVec3 currShipPos;
        JPH::Quat currShipRot;
        bodyInterface->GetPositionAndRotation(shipBodyId, currShipPos, currShipRot);

        JPH::RVec3 renderShipPos = currShipPos;
        JPH::Quat renderShipRot = currShipRot;
        if (mHasPrevShipPose)
        {
            renderShipPos = mPrevShipPose.position + (currShipPos - mPrevShipPose.position) * static_cast<double>(alpha);
            renderShipRot = mPrevShipPose.orientation.SLERP(currShipRot, alpha).Normalized();
        }

        for (const auto& entity : mEntities.GetEntities())
        {
            if (!entity.graphNode)
                continue;

            JPH::RVec3 position;
            JPH::Quat rotation;
            bodyInterface->GetPositionAndRotation(entity.physId, position, rotation);

            if (entity.physId == shipBodyId)
            {
                position = renderShipPos;
                rotation = renderShipRot;
            }
            else if (auto it = mPrevPoses.find(entity.physId.GetIndex()); it != mPrevPoses.end())
            {
                position = it->second.position + (position - it->second.position) * static_cast<double>(alpha);
                rotation = it->second.orientation.SLERP(rotation, alpha).Normalized();
            }

            JPH::Vec3 localPos = JPH::Vec3(position - renderShipPos);
            entity.graphNode->setPosition(localPos.GetX(), localPos.GetY(), localPos.GetZ());
            entity.graphNode->setOrientation(Ogre::Quaternion(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()));
        }
        mGraphics.setPositionOfGlobalStaticNode(Game::Core::Utils::JphRVec3ToOgreVector3(-renderShipPos));

        constexpr float cBuoyPingInterval = 5.0f;
        const auto activeBearingNum = mBuoyRegistry.GetActiveBearingBuoyNumber();
        const bool playBearing = mBuoyRegistry.IsPlayBearingEnabled();

        for (auto& [bodyIndex, item] : mInteractables)
        {
            auto* buoy = std::get_if<Types::BuoyData>(&item.payload);
            if (!buoy || item.physId.IsInvalid())
                continue;

            buoy->pingTimer += timeSinceLast;
            if (buoy->pingTimer >= cBuoyPingInterval)
            {
                buoy->pingTimer -= cBuoyPingInterval;
                const JPH::RVec3 buoyPos = mPhysics.getBodyInterface()->GetPosition(item.physId);
                CreateSound(buoyPos, Game::World::Engine::Audio::Sounds::cBuoyPing);
                if (playBearing && activeBearingNum.has_value() && buoy->buoyNumber == activeBearingNum.value())
                    CreateSound(buoyPos, Game::World::Engine::Audio::Sounds::cBuoyRadio);
            }
        }

        mAudioSystem.Update(
            timeSinceLast,
            {currShipPos.GetX(), currShipPos.GetY(), currShipPos.GetZ()},
            {currShipRot.GetX(), currShipRot.GetY(), currShipRot.GetZ(), currShipRot.GetW()}
        );
#endif
    }

#ifdef MAXDOF_CLIENT_BUILD
    Types::Entity&
    Manager::createArtifact
    (
        const Types::PhysPose& pose,
        float radius,
        float mass,
        uint32_t value,
        bool attachedToWall)
    {
        JPH::SphereShapeSettings shapeSettings(radius);
        shapeSettings.mUserData = static_cast<JPH::uint64>(Types::Entity::Type::cArtifact);
        const JPH::BodyID bodyId = mPhysics.setBodySettings(
            Types::Entity::Type::cArtifact,
            shapeSettings.Create(),
            pose,
            mass,
            !attachedToWall,
            !attachedToWall
        );

        auto& entity = createEntity(
            mGraphics.createArtifactSphere(Game::Core::Utils::PhysPoseToGraphPose(pose), radius),
            bodyId
        );

        mInteractables[bodyId.GetIndex()] = Types::Interactable{
            .physId = bodyId,
            .payload = Types::ArtifactData{
                .radius = radius,
                .mass = mass,
                .value = value,
                .attachedToWall = attachedToWall
            }
        };
        return entity;
    }
#endif

    Types::Entity& Manager::createEntity(
#ifdef MAXDOF_CLIENT_BUILD
        Ogre::SceneNode* ogreNode,
#endif
        JPH::BodyID bodyId)
    {
        mEntities.AddEntity(bodyId
#ifdef MAXDOF_CLIENT_BUILD
            , ogreNode
#endif
        );

        return mEntities.GetEntities().back();
    }

#ifdef MAXDOF_CLIENT_BUILD
    Types::Entity& Manager::createReceiver
    (
        const Types::PhysPose& pose,
        float halfExtent,
        float mass
    )
    {
        auto& entity = createCube(
            Types::Entity::Type::cReceiver,
            pose,
            JPH::Vec3::sReplicate(halfExtent),
            mass,
            false,
            false
        );

        mInteractables[entity.physId.GetIndex()] = Types::Interactable{
            .physId = entity.physId,
            .payload = Types::ReceiverData{
                .halfExtent = halfExtent
            }
        };
        return entity;
    }
#endif

    void Manager::destroyEntity(JPH::uint32 bodyIndex)
    {
        auto entity = mEntities.RemoveEntity(bodyIndex);

        if (!entity.has_value())
            return;

        if (const auto* item = getInteractable(bodyIndex))
        {
            if (const auto* buoy = std::get_if<Types::BuoyData>(&item->payload))
                mBuoyRegistry.MarkReturnedToHold(buoy->buoyNumber);
        }

        mPhysics.destroyBody(entity.value().physId);

#ifdef MAXDOF_CLIENT_BUILD
        mGraphics.destroyNodeRecursively(entity.value().graphNode);
#endif
        mInteractables.erase(bodyIndex);
        mPrevPoses.erase(bodyIndex);
    }

    Types::Entity& Manager::createCube(
        Types::Entity::Type userData,
        const Types::PhysPose& pose, const JPH::Vec3& halfSize,
        float mass, bool dynamic, bool onCCD
    )
    {
        return createEntity(
#ifdef MAXDOF_CLIENT_BUILD
            mGraphics.createCube(
                Game::Core::Utils::PhysPoseToGraphPose(pose),
                Game::Core::Utils::JphVec3ToOgreVector3(halfSize),
                nullptr,
                userData
            ),
#endif
            mPhysics.createBox(userData, pose, halfSize, mass, dynamic, onCCD));
    }

    Types::Entity& Manager::createMedkit
    (
        const Types::PhysPose& pose,
        float radius,
        float healPercent
    )
    {
        constexpr float cMedkitMass = 5.0f;

        JPH::SphereShapeSettings shapeSettings(radius);
        shapeSettings.mUserData = static_cast<JPH::uint64>(Types::Entity::Type::cMedkit);
        const JPH::BodyID bodyId = mPhysics.setBodySettings(
            Types::Entity::Type::cMedkit,
            shapeSettings.Create(),
            pose,
            cMedkitMass,
            true,  // dynamic = true (свободно парит в невесомости, реагирует на удары)
            false  // onCCD = false (невысокая скорость движения)
        );

        auto& entity = createEntity(
#ifdef MAXDOF_CLIENT_BUILD
            mGraphics.createMedkitSphere(Game::Core::Utils::PhysPoseToGraphPose(pose), radius),
#endif
            bodyId
        );

        mInteractables[bodyId.GetIndex()] = Types::Interactable{
            .physId = bodyId,
            .payload = Types::MedkitData{
                .radius = radius,
                .healPercent = healPercent
            }
        };
        return entity;
    }

    Types::Entity& Manager::createMesh(const Types::MeshData& meshData)
    {
        return createEntity(
#ifdef MAXDOF_CLIENT_BUILD
            mGraphics.createMesh(meshData),
#endif
            mPhysics.createMesh(meshData));
    }

    Types::Entity& Manager::createSphere
    (
        Types::Entity::Type userData,
        const Types::PhysPose& pose, float radius, float mass,
        bool onCCD, bool dynamic
    )
    {
        return createEntity
        (
#ifdef MAXDOF_CLIENT_BUILD
            mGraphics.createSphere(
                Game::Core::Utils::PhysPoseToGraphPose(pose),
                radius,
                nullptr,
                userData
            ),
#endif
            mPhysics.createSphere(userData, pose, radius, mass, onCCD, dynamic)
        );
    }


#ifdef MAXDOF_CLIENT_BUILD
    void Manager::CreateSound(const JPH::RVec3& position, Game::World::Engine::Audio::Sounds soundId)
    {
        if (soundId == Game::World::Engine::Audio::Sounds::cShipEngine)
        {
            const bool active = (position.LengthSq() > 1e-6);
            mAudioSystem.SetEngineState({position.GetX(), position.GetY(), position.GetZ()}, 1.0f, active);
            return;
        }

        mAudioSystem.PlayEvent(soundId, {position.GetX(), position.GetY(), position.GetZ()});
    }

    Types::Entity& Manager::createBuoy
    (
        const Types::PhysPose& pose,
        Types::BuoyColor color,
        float radius,
        float mass,
        bool attachedToWall,
        uint32_t buoyNumber
    )
    {
        const uint32_t assignedNumber = (buoyNumber != 0)
            ? buoyNumber
            : mBuoyRegistry.RegisterBuoy("Beacon", color, Types::BuoyState::Deployed, radius, mass);

        if (buoyNumber != 0)
            mBuoyRegistry.MarkDeployed(assignedNumber);

        JPH::SphereShapeSettings shapeSettings(radius);
        shapeSettings.mUserData = static_cast<JPH::uint64>(Types::Entity::Type::cNavBuoy);
        const JPH::BodyID bodyId = mPhysics.setBodySettings(
            Types::Entity::Type::cNavBuoy,
            shapeSettings.Create(),
            pose,
            mass,
            !attachedToWall,
            !attachedToWall
        );

        auto& entity = createEntity(
            mGraphics.createBuoySphere(Game::Core::Utils::PhysPoseToGraphPose(pose), radius, color),
            bodyId
        );

        mInteractables[bodyId.GetIndex()] = Types::Interactable{
            .physId = bodyId,
            .payload = Types::BuoyData{
                .buoyNumber = assignedNumber,
                .color = color,
                .radius = radius,
                .mass = mass,
                .attachedToWall = attachedToWall
            }
        };

        return entity;
    }

    void Manager::initAudio()
    {
        using namespace Game::World::Engine::Audio;

        mAudioSystem.Initialize([this](const AudioVec3& origin, const AudioVec3& dir, double maxDist) -> RayHitResult {
            const auto* physSys = mPhysics.getPhysicsSystem();
            if (!physSys)
                return {};

            const JPH::RVec3 jOrigin(origin.x, origin.y, origin.z);
            const JPH::Vec3 jDir(static_cast<float>(dir.x), static_cast<float>(dir.y), static_cast<float>(dir.z));
            const JPH::RRayCast ray(jOrigin, jDir * static_cast<float>(maxDist));

            JPH::RayCastResult hit;
            const AcousticBodyFilter filter(mShipBodyId);
            const JPH::BroadPhaseLayerFilter bpFilter;
            const JPH::ObjectLayerFilter objFilter;

            if (!physSys->GetNarrowPhaseQuery().CastRay(ray, hit, bpFilter, objFilter, filter))
                return {};

            const double len = hit.mFraction * maxDist;
            const JPH::RVec3 hitPos = jOrigin + JPH::RVec3(jDir * static_cast<float>(len));

            JPH::Vec3 normal = -jDir;
            JPH::BodyLockRead bodyLock(physSys->GetBodyLockInterfaceNoLock(), hit.mBodyID);
            if (bodyLock.Succeeded())
            {
                normal = bodyLock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, hitPos);
                if (normal.Dot(jDir) > 0.0f)
                    normal = -normal;
            }

            return RayHitResult{
                .hit = true,
                .fraction = hit.mFraction,
                .hitPos = {hitPos.GetX(), hitPos.GetY(), hitPos.GetZ()},
                .hitNormal = {normal.GetX(), normal.GetY(), normal.GetZ()}
            };
        });

        const std::string dataDir = Game::Core::Graphics::PlatformPaths::getDataPath();
        Hrtf::Profile hrtfProfile;
        hrtfProfile.LoadFromFile(dataDir + "HrtfProfile.cfg");
        hrtfProfile.LoadFromFile(dataDir + "UserHrtfProfile.cfg");
        mAudioSystem.SetHrtfProfile(hrtfProfile);
    }
#endif

    bool Manager::PhysicsHavePlace()
    {
        return mPhysics.getPhysicsSystem()->GetMaxBodies() > mPhysics.getPhysicsSystem()->GetNumBodies();
    }

    void Manager::resetWorld()
    {
#ifdef MAXDOF_CLIENT_BUILD
        mAudioSystem.ClearWorld();
        mAudioSystem.StopCalibrationSound();
#endif

        std::vector<JPH::uint32> indices;
        indices.reserve(mEntities.GetEntities().size());
        for (const auto& entity : mEntities.GetEntities())
            indices.push_back(entity.physId.GetIndex());

        for (JPH::uint32 idx : indices)
            destroyEntity(idx);

#ifdef MAXDOF_CLIENT_BUILD
        Game::World::Engine::DisappearEffect::clear();
        Game::Core::Utils::removeMesh(mGraphics.cAsteroidMeshName);
#endif
        mShipBodyId = JPH::BodyID();
        mBuoyRegistry.Clear();
        mInteractables.clear();

        mPrevPoses.clear();
        mHasPrevShipPose = false;
        mPhysicsAccumulator = 0.0;
    }

    Types::Interactable* Manager::getInteractable(JPH::uint32 bodyIndex) noexcept
    {
        auto it = mInteractables.find(bodyIndex);
        return (it != mInteractables.end()) ? &it->second : nullptr;
    }

    const Types::Interactable* Manager::getInteractable(JPH::uint32 bodyIndex) const noexcept
    {
        auto it = mInteractables.find(bodyIndex);
        return (it != mInteractables.end()) ? &it->second : nullptr;
    }

    std::optional<JPH::uint32> Manager::rayCastInteractable
    (
        const JPH::RVec3& origin,
        const JPH::Vec3& dir,
        double maxDist
    ) const
    {
        const auto* physSys = mPhysics.getPhysicsSystem();
        if (!physSys)
            return std::nullopt;

        const JPH::RRayCast ray(origin, dir * static_cast<float>(maxDist));
        JPH::RayCastResult hit;

        class IgnoreShipFilter final : public JPH::BodyFilter
        {
        public:
            explicit IgnoreShipFilter(JPH::BodyID shipId) noexcept : mShipId(shipId) {}
            bool ShouldCollide(const JPH::BodyID& inBodyID) const override { return inBodyID != mShipId; }
        private:
            JPH::BodyID mShipId;
        };

        const IgnoreShipFilter filter(mShipBodyId);
        const JPH::BroadPhaseLayerFilter bpFilter;
        const JPH::ObjectLayerFilter objFilter;

        if (!physSys->GetNarrowPhaseQuery().CastRay(ray, hit, bpFilter, objFilter, filter))
            return std::nullopt;

        const JPH::uint32 bodyIndex = hit.mBodyID.GetIndex();
        if (mInteractables.find(bodyIndex) != mInteractables.end())
            return bodyIndex;

        return std::nullopt;
    }
}
