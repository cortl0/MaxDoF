// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Engine/Manager.h"

#ifdef MAXDOF_CLIENT_BUILD
#include <array>
#include <cmath>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include "Game/Core/Graphics/PlatformPaths.h"
#include "Game/Core/Utils/Converters.h"
#include "Game/Core/Utils/MeshProcedures.h"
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
                return type != Types::Entity::Type::cBullet && type != Types::Entity::Type::cShip;
            }

        private:
            JPH::BodyID mShipId;
        };

        // 12 равномерных направлений по вершинам икосаэдра
        const std::array<JPH::Vec3, 12>& GetIcosahedronDirs()
        {
            static const std::array<JPH::Vec3, 12> dirs = []() {
                const float phi = (1.0f + std::sqrt(5.0f)) * 0.5f;
                std::array<JPH::Vec3, 12> v = {{
                    JPH::Vec3(-1.0f,  phi,  0.0f).Normalized(),
                    JPH::Vec3( 1.0f,  phi,  0.0f).Normalized(),
                    JPH::Vec3(-1.0f, -phi,  0.0f).Normalized(),
                    JPH::Vec3( 1.0f, -phi,  0.0f).Normalized(),
                    JPH::Vec3( 0.0f, -1.0f,  phi).Normalized(),
                    JPH::Vec3( 0.0f,  1.0f,  phi).Normalized(),
                    JPH::Vec3( 0.0f, -1.0f, -phi).Normalized(),
                    JPH::Vec3( 0.0f,  1.0f, -phi).Normalized(),
                    JPH::Vec3( phi,  0.0f, -1.0f).Normalized(),
                    JPH::Vec3( phi,  0.0f,  1.0f).Normalized(),
                    JPH::Vec3(-phi,  0.0f, -1.0f).Normalized(),
                    JPH::Vec3(-phi,  0.0f,  1.0f).Normalized()
                }};
                return v;
            }();
            return dirs;
        }
    }
#endif

    Manager::Manager()
#ifdef MAXDOF_CLIENT_BUILD
        : mGraphics("")
#endif
    {
    }

    Manager::~Manager()
    {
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
    void Manager::update(float timeSinceLast, const JPH::BodyID& shipBodyId)
    {
        mShipBodyId = shipBodyId;
        if (!mPhysics.getPhysicsSystem())
            return;

        float physicsTimeStep = std::min(timeSinceLast, 0.1f);
        mPhysics.update(physicsTimeStep);

#ifdef MAXDOF_CLIENT_BUILD
        auto shipPosition = mPhysics.getBodyInterface()->GetPosition(shipBodyId);
        auto shipOrientation = mPhysics.getBodyInterface()->GetRotation(shipBodyId);
        for (const auto& entity : mEntities.GetEntities())
        {
            if (!entity.graphNode)
                continue;

            JPH::RVec3 position;
            JPH::Quat rotation;
            mPhysics.getBodyInterface()->GetPositionAndRotation(entity.physId, position, rotation);
            JPH::Vec3 localPos = JPH::Vec3(position - shipPosition);
            entity.graphNode->setPosition(localPos.GetX(), localPos.GetY(), localPos.GetZ());
            entity.graphNode->setOrientation(Ogre::Quaternion(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()));
        }
        mGraphics.setPositionOfGlobalStaticNode(Game::Core::Utils::JphRVec3ToOgreVector3(-shipPosition));

        mEngineTraceTimer += timeSinceLast;
        mAudioSystem.Update(
            timeSinceLast,
            {shipPosition.GetX(), shipPosition.GetY(), shipPosition.GetZ()},
            {shipOrientation.GetX(), shipOrientation.GetY(), shipOrientation.GetZ(), shipOrientation.GetW()}
        );
#endif
    }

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

    void Manager::destroyEntity(JPH::uint32 bodyIndex)
    {
        auto entity = mEntities.RemoveEntity(bodyIndex);

        if (!entity.has_value())
            return;

        mPhysics.destroyBody(entity.value().physId);

#ifdef MAXDOF_CLIENT_BUILD
        mGraphics.destroyNodeRecursively(entity.value().graphNode);
#endif
    }

    Types::Entity& Manager::createCube(
        Types::Entity::Type userData,
        const Types::PhysPose& pose, const JPH::Vec3& halfSize,
        float mass, bool dynamic, bool onCCD
    )
    {
        return createEntity(
#ifdef MAXDOF_CLIENT_BUILD
            mGraphics.createCube(Game::Core::Utils::PhysPoseToGraphPose(pose), Game::Core::Utils::JphVec3ToOgreVector3(halfSize)),
#endif
            mPhysics.createBox(userData, pose, halfSize, mass, dynamic, onCCD));
    }

    Types::Entity& Manager::createMesh(const Types::MeshData& meshData)
    {
        return createEntity(
#ifdef MAXDOF_CLIENT_BUILD
            mGraphics.createMesh(meshData),
#endif
            mPhysics.createMesh(meshData));
    }

    Types::Entity& Manager::createSphere(
        Types::Entity::Type userData,
        const Types::PhysPose& pose, float radius, float mass, bool onCCD
    )
    {
        return createEntity(
#ifdef MAXDOF_CLIENT_BUILD
            mGraphics.createSphere(Game::Core::Utils::PhysPoseToGraphPose(pose), radius),
#endif
            mPhysics.createSphere(userData, pose, radius, mass, onCCD));
    }
#ifdef MAXDOF_CLIENT_BUILD
    void Manager::TraceAcousticPaths(
        const JPH::RVec3& sourcePos,
        bool& outDirectVisible,
        std::vector<Game::World::Engine::Audio::AcousticBounce>& outBounces) const
    {
        using AC = Game::World::Engine::Audio::AcousticConfig;

        outBounces.clear();
        outDirectVisible = true;

        const auto* physSys = mPhysics.getPhysicsSystem();
        if (!physSys || mShipBodyId.IsInvalid())
            return;

        const JPH::RVec3 listenerPos = physSys->GetBodyInterface().GetPosition(mShipBodyId);
        const auto& narrowPhase = physSys->GetNarrowPhaseQuery();
        const AcousticBodyFilter filter(mShipBodyId);
        const JPH::BroadPhaseLayerFilter bpFilter;
        const JPH::ObjectLayerFilter objFilter;

        // 1. Проверка прямой видимости между источником и слушателем (стены полностью непрозрачны)
        const JPH::RVec3 toListener = listenerPos - sourcePos;
        const double directDist = toListener.Length();
        if (directDist > 0.25)
        {
            JPH::RRayCast directRay(sourcePos, JPH::Vec3(toListener));
            JPH::RayCastResult directHit;
            if (narrowPhase.CastRay(directRay, directHit, bpFilter, objFilter, filter))
            {
                if (directHit.mFraction * directDist < directDist - AC::cOcclusionMargin)
                    outDirectVisible = false;
            }
        }

        // 2. Выпускаем 12 лучей из источника с 2 зеркальными отскоками по нормалям треугольников
        constexpr double cMaxRayDist = AC::cMaxRayDist;
        constexpr int cMaxBounceOrder = AC::cMaxBounceOrder;

        for (const JPH::Vec3& initDir : GetIcosahedronDirs())
        {
            JPH::RVec3 rayOrigin = sourcePos;
            JPH::Vec3 rayDir = initDir;
            double accumulatedPath = 0.0;

            for (int order = 0; order < cMaxBounceOrder; ++order)
            {
                JPH::RRayCast ray(rayOrigin, rayDir * static_cast<float>(cMaxRayDist));
                JPH::RayCastResult hit;
                if (!narrowPhase.CastRay(ray, hit, bpFilter, objFilter, filter))
                    break;

                const double segmentLen = hit.mFraction * cMaxRayDist;
                accumulatedPath += segmentLen;

                const JPH::RVec3 hitPos = rayOrigin + JPH::RVec3(rayDir * static_cast<float>(segmentLen));

                JPH::Vec3 normal = -rayDir;
                {
                    JPH::BodyLockRead bodyLock(physSys->GetBodyLockInterfaceNoLock(), hit.mBodyID);
                    if (bodyLock.Succeeded())
                    {
                        normal = bodyLock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, hitPos);
                        if (normal.Dot(rayDir) > 0.0f)
                            normal = -normal;
                    }
                }

                const JPH::RVec3 safeHitPos = hitPos + JPH::RVec3(normal * AC::cWallOffset);
                const JPH::RVec3 hitToListener = listenerPos - safeHitPos;
                const double distToListener = hitToListener.Length();
                bool bounceVisible = true;
                if (distToListener > 0.25)
                {
                    JPH::RRayCast visRay(safeHitPos, JPH::Vec3(hitToListener));
                    JPH::RayCastResult visHit;
                    if (narrowPhase.CastRay(visRay, visHit, bpFilter, objFilter, filter))
                    {
                        if (visHit.mFraction * distToListener < distToListener - AC::cWallOffset)
                            bounceVisible = false;
                    }
                }

                if (bounceVisible && (accumulatedPath + distToListener) < AC::cMaxTotalPath)
                {
                    outBounces.push_back(Game::World::Engine::Audio::AcousticBounce{
                        .hitWorldPos = {safeHitPos.GetX(), safeHitPos.GetY(), safeHitPos.GetZ()},
                        .pathBeforeHit = accumulatedPath
                    });
                }

                // Зеркальное отражение луча для следующего отскока: R = D - 2*(D·N)*N
                rayDir = (rayDir - normal * (2.0f * rayDir.Dot(normal))).Normalized();
                rayOrigin = safeHitPos;
            }
        }
    }

    void Manager::CreateSound(const JPH::RVec3& position, Game::World::Engine::Audio::Sounds soundId)
    {
        using AC = Game::World::Engine::Audio::AcousticConfig;

        if (soundId == Game::World::Engine::Audio::Sounds::cEngine)
        {
            const bool active = (position.LengthSq() > 1e-6);

            if (active && mEngineTraceTimer >= AC::cEngineTracePeriod && !mShipBodyId.IsInvalid())
            {
                mEngineTraceTimer = 0.0f;
                const JPH::RVec3 shipPos = mPhysics.getBodyInterface()->GetPosition(mShipBodyId);
                const JPH::Quat shipRot = mPhysics.getBodyInterface()->GetRotation(mShipBodyId);
                const JPH::Vec3 worldOffset = shipRot * JPH::Vec3(position);
                bool dummyVisible = true;
                TraceAcousticPaths(shipPos + JPH::RVec3(worldOffset), dummyVisible, mCachedEngineBounces);
            }
            else if (!active)
            {
                mCachedEngineBounces.clear();
            }

            mAudioSystem.SetEngineState(
                {position.GetX(), position.GetY(), position.GetZ()},
                1.0f,
                active,
                mCachedEngineBounces
            );
            return;
        }

        bool directVisible = true;
        std::vector<Game::World::Engine::Audio::AcousticBounce> bounces;
        TraceAcousticPaths(position, directVisible, bounces);

        mAudioSystem.PlayEvent(
            soundId,
            {position.GetX(), position.GetY(), position.GetZ()},
            directVisible,
            bounces
        );
    }

    void Manager::initAudio()
    {
        mAudioSystem.Initialize();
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
        mCachedEngineBounces.clear();
#endif

        std::vector<JPH::uint32> indices;
        indices.reserve(mEntities.GetEntities().size());
        for (const auto& entity : mEntities.GetEntities())
            indices.push_back(entity.physId.GetIndex());

        for (JPH::uint32 idx : indices)
            destroyEntity(idx);

#ifdef MAXDOF_CLIENT_BUILD
        Game::Core::Utils::removeMesh(mGraphics.cAsteroidMeshName);
#endif
        mShipBodyId = JPH::BodyID();
    }
}
