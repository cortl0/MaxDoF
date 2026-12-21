// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Scenes/SceneQuest.h"

#include <algorithm>
#include <random>
#include <vector>

#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>

#include "Common/World/Maps/Generators/AsteroidWorldGenerator.h"
#include "Common/World/Maps/Meshes/MeshBuilder.h"

namespace MaxDoF::Common::World::Scenes
{
#ifdef MAXDOF_CLIENT_BUILD
    namespace
    {
        std::vector<std::size_t> FindRoomsWithAtLeastTwoCaps(const Maps::TopologyGraph& topology)
        {
            std::vector<std::size_t> result;

            for (const auto& room : topology.rooms)
            {
                if (room.id == 0)
                    continue;

                int cappedPortsCount = 0;
                for (const auto& port : room.ports)
                {
                    if (port.state == Maps::TopologyGraph::PortState::Capped)
                        ++cappedPortsCount;
                }

                if (cappedPortsCount >= 2)
                    result.push_back(room.id);
            }

            return result;
        }

        std::vector<std::size_t> CollectCappedPortIndices(const Maps::TopologyGraph::RoomNode& room)
        {
            std::vector<std::size_t> cappedIndices;
            for (std::size_t portIdx = 0; portIdx < room.ports.size(); ++portIdx)
            {
                if (room.ports[portIdx].state == Maps::TopologyGraph::PortState::Capped)
                    cappedIndices.push_back(portIdx);
            }
            return cappedIndices;
        }

        JPH::RVec3 CalculatePointOnCapWithOffset
        (
            const Maps::GeneratedWorld& world,
            const Maps::TopologyGraph::RoomNode& room,
            std::size_t portIndex,
            float inwardOffset
        )
        {
            const auto portId = room.ports[portIndex].hlPortId;
            const auto triVerts = world.highLevelGraph.GetPortVertices(portId);
            const JPH::RVec3 faceCenter = (triVerts[0] + triVerts[1] + triVerts[2]) / 3.0;

            const JPH::RVec3 toRoomCenter = room.center - faceCenter;
            const double dist = toRoomCenter.Length();
            if (dist <= 1e-6)
                return faceCenter;

            return faceCenter + (toRoomCenter / dist) * static_cast<double>(inwardOffset);
        }

        void SpawnBeaconOnCap
        (
            World::Engine::Manager& worldManager,
            const Maps::GeneratedWorld& world,
            const Maps::TopologyGraph::RoomNode& room,
            std::size_t portIndex,
            Types::BuoyColor color,
            const std::string& beaconName
        )
        {
            if (!worldManager.PhysicsHavePlace())
                return;

            constexpr float cBeaconRadius = 0.35f;
            constexpr float cBeaconMass   = 5.0f;
            const JPH::RVec3 beaconPos = CalculatePointOnCapWithOffset(
                world, room, portIndex, cBeaconRadius
            );

            const uint32_t buoyNum = worldManager.getBuoyRegistry().RegisterBuoy(
                beaconName, color, Types::BuoyState::Deployed, cBeaconRadius, cBeaconMass
            );

            worldManager.createBuoy(
                Types::PhysPose{beaconPos, JPH::Quat::sIdentity()},
                color,
                cBeaconRadius,
                cBeaconMass,
                true,
                buoyNum
            );
        }

        void SpawnArtifactOnCap
        (
            World::Engine::Manager& worldManager,
            const Maps::GeneratedWorld& world,
            const Maps::TopologyGraph::RoomNode& room,
            std::size_t portIndex
        )
        {
            if (!worldManager.PhysicsHavePlace())
                return;

            constexpr float cArtifactRadius = 0.45f;
            constexpr float cArtifactMass   = 150.0f;
            constexpr uint32_t cArtifactVal = 100;

            const JPH::RVec3 artifactPos = CalculatePointOnCapWithOffset(
                world, room, portIndex, cArtifactRadius
            );

            worldManager.createArtifact(
                Types::PhysPose{artifactPos, JPH::Quat::sIdentity()},
                cArtifactRadius,
                cArtifactMass,
                cArtifactVal,
                true
            );
        }

        void SpawnReceiverOnCap
        (
            World::Engine::Manager& worldManager,
            const Maps::GeneratedWorld& world,
            const Maps::TopologyGraph::RoomNode& room,
            std::size_t portIndex
        )
        {
            if (!worldManager.PhysicsHavePlace())
                return;

            constexpr float cReceiverHalfExtent = 1.0f;
            constexpr float cReceiverMass       = 1000.0f;

            const JPH::RVec3 receiverPos = CalculatePointOnCapWithOffset(
                world, room, portIndex, cReceiverHalfExtent
            );

            worldManager.createReceiver(
                Types::PhysPose{receiverPos, JPH::Quat::sIdentity()},
                cReceiverHalfExtent,
                cReceiverMass
            );
        }
    }
#endif

    namespace
    {
        struct CorridorPoseSample
        {
            Types::PhysPose pose{};
            float corridorRadius = 7.5f;
        };

        std::vector<CorridorPoseSample> CollectCandidateCorridorPoses(const Maps::TopologyGraph& topology)
        {
            std::vector<CorridorPoseSample> samples;
            constexpr double cMinDistFromSpawnSq = 120.0 * 120.0;

            for (const auto& corridor : topology.corridors)
            {
                for (const auto& pose : corridor.pathPoses)
                {
                    if (pose.position.LengthSq() >= cMinDistFromSpawnSq)
                        samples.push_back(CorridorPoseSample{ .pose = pose, .corridorRadius = corridor.radius });
                }
            }
            return samples;
        }

        void SpawnTurretsAlongCorridors
        (
            World::Engine::Manager& worldManager,
            GameLogic::TurretSystem& turretSystem,
            const Maps::TopologyGraph& topology
        )
        {
            const auto* physSys = worldManager.getPhysicsSystem();
            if (!physSys)
                return;

            std::vector<CorridorPoseSample> candidates = CollectCandidateCorridorPoses(topology);
            if (candidates.empty())
                return;

            std::random_device rd;
            std::mt19937 rng(rd());
            std::shuffle(candidates.begin(), candidates.end(), rng);

            const std::size_t targetCount = std::max<std::size_t>(1, candidates.size() / 10);
            constexpr float cTurretRadius = 0.5f;
            constexpr float cTurretMass   = 500.0f;
            std::uniform_real_distribution<float> rollDist(0.0f, 2.0f * JPH::JPH_PI);

            const JPH::BroadPhaseLayerFilter bpFilter;
            const JPH::ObjectLayerFilter objFilter;
            const JPH::BodyFilter bodyFilter;

            std::size_t spawned = 0;
            for (const auto& sample : candidates)
            {
                if (spawned >= targetCount || !worldManager.PhysicsHavePlace())
                    break;

                const JPH::Vec3 tunnelAxis = (sample.pose.orientation * (-JPH::Vec3::sAxisZ())).Normalized();
                const JPH::Vec3 baseRadial = (sample.pose.orientation * JPH::Vec3::sAxisY()).Normalized();
                const JPH::Quat rollRot    = JPH::Quat::sRotation(tunnelAxis, rollDist(rng));
                const JPH::Vec3 radialDir  = (rollRot * baseRadial).Normalized();

                const double maxRayLen = static_cast<double>(sample.corridorRadius) * 2.5;
                const JPH::RRayCast ray(sample.pose.position, radialDir * static_cast<float>(maxRayLen));
                JPH::RayCastResult hit;

                if (!physSys->GetNarrowPhaseQuery().CastRay(ray, hit, bpFilter, objFilter, bodyFilter))
                    continue;

                const JPH::RVec3 hitPos = sample.pose.position + JPH::RVec3(radialDir) * (hit.mFraction * maxRayLen);
                JPH::Vec3 wallNormal = -radialDir;
                {
                    JPH::BodyLockRead lock(physSys->GetBodyLockInterfaceNoLock(), hit.mBodyID);
                    if (lock.Succeeded())
                    {
                        wallNormal = lock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, hitPos);
                        if (wallNormal.Dot(radialDir) > 0.0f)
                            wallNormal = -wallNormal;
                    }
                }

                const JPH::RVec3 turretPos = hitPos + JPH::RVec3(wallNormal) * static_cast<double>(cTurretRadius);
                auto& turretEntity = worldManager.createSphere(
                    Types::Entity::Type::cTurret,
                    Types::PhysPose{ turretPos, JPH::Quat::sIdentity() },
                    cTurretRadius,
                    cTurretMass,
                    false,
                    false
                );

                turretSystem.RegisterTurret(turretEntity.physId);
                ++spawned;
            }
        }
    }

    SceneQuest::SceneQuest(World::Engine::Manager& worldManager, const Common::Types::QuestConfig& questConfig ) :
        Scene(worldManager),
        mConfig(questConfig)
    {
    }

    SceneQuest::~SceneQuest()
    {
    }

    void SpawnMedkitsInCorridors
    (
        World::Engine::Manager& worldManager,
        const Maps::TopologyGraph& topology
    )
    {
        struct PoseSample
        {
            Types::PhysPose pose{};
            float corridorRadius = 15.0f;
        };

        std::vector<PoseSample> allPoses;
        constexpr double cMinDistFromSpawnSq = 30.0 * 30.0;

        for (const auto& corridor : topology.corridors)
        {
            for (const auto& pose : corridor.pathPoses)
            {
                if (pose.position.LengthSq() >= cMinDistFromSpawnSq)
                    allPoses.push_back(PoseSample{ .pose = pose, .corridorRadius = corridor.radius });
            }
        }

        if (allPoses.empty())
            return;

        std::random_device rd;
        std::mt19937 rng(rd());
        std::shuffle(allPoses.begin(), allPoses.end(), rng);

        // 2% от общего количества поз коридоров (минимум 1 при наличии поз)
        const std::size_t targetCount = std::max<std::size_t>(1, (allPoses.size() * 2) / 100);
        constexpr float cMedkitRadius = 0.35f;
        constexpr float cHealPercent  = 0.50f;

        std::uniform_real_distribution<float> angleDist(0.0f, 2.0f * JPH::JPH_PI);
        std::uniform_real_distribution<float> radialFactorDist(0.0f, 0.35f);

        for (std::size_t i = 0; i < targetCount && worldManager.PhysicsHavePlace(); ++i)
        {
            const auto& sample = allPoses[i];
            const JPH::Vec3 right = sample.pose.orientation * JPH::Vec3::sAxisX();
            const JPH::Vec3 up    = sample.pose.orientation * JPH::Vec3::sAxisY();

            // Случайное смещение внутри вписанного радиуса сечения трубы, чтобы не пересекать стены
            const float angle  = angleDist(rng);
            const float offset = (sample.corridorRadius * 0.5f) * radialFactorDist(rng);
            const JPH::Vec3 localOffset = (right * std::cos(angle) + up * std::sin(angle)) * offset;

            const JPH::RVec3 medkitPos = sample.pose.position + JPH::RVec3(localOffset);
            worldManager.createMedkit(
                Types::PhysPose{ medkitPos, JPH::Quat::sIdentity() },
                cMedkitRadius,
                cHealPercent
            );
        }
    }

    void SceneQuest::spawnMissionObjectives(const Maps::GeneratedWorld& world)
    {
#ifdef MAXDOF_CLIENT_BUILD
        std::vector<std::size_t> candidateRoomIds = FindRoomsWithAtLeastTwoCaps(world.topologyGraph);
        if (candidateRoomIds.size() < 2)
            return;

        std::random_device rd;
        std::mt19937 rng(rd());
        std::shuffle(candidateRoomIds.begin(), candidateRoomIds.end(), rng);

        // 1. Первая комната: жёлтый маяк и артефакт
        {
            const auto& artifactRoom = world.topologyGraph.rooms[candidateRoomIds[0]];
            std::vector<std::size_t> cappedPorts = CollectCappedPortIndices(artifactRoom);
            std::shuffle(cappedPorts.begin(), cappedPorts.end(), rng);

            if (!cappedPorts.empty())
                SpawnBeaconOnCap
                (
                    mWorldManager,
                    world,
                    artifactRoom,
                    cappedPorts[0],
                    Types::BuoyColor::Yellow,
                    mWorldManager.tr("buoy.artifact_beacon")
                );
            if (cappedPorts.size() >= 2)
                SpawnArtifactOnCap(mWorldManager, world, artifactRoom, cappedPorts[1]);
        }

        // 2. Вторая комната: бирюзовый маяк и куб-приёмник на свободной заглушке
        {
            const auto& dropOffRoom = world.topologyGraph.rooms[candidateRoomIds[1]];
            std::vector<std::size_t> cappedPorts = CollectCappedPortIndices(dropOffRoom);
            std::shuffle(cappedPorts.begin(), cappedPorts.end(), rng);

            if (!cappedPorts.empty())
                SpawnBeaconOnCap
                (
                    mWorldManager,
                    world,
                    dropOffRoom,
                    cappedPorts[0],
                    Types::BuoyColor::Cyan,
                    mWorldManager.tr("buoy.receiver_beacon")
                );
            if (cappedPorts.size() >= 2)
                SpawnReceiverOnCap(mWorldManager, world, dropOffRoom, cappedPorts[1]);
        }
#else
        (void)world;
#endif
    }

#ifdef MAXDOF_CLIENT_BUILD
    void SceneQuest::createStaticLights()
    {
        auto* sceneManager = mWorldManager.getGraphics().getGraphicsSystem()->getSceneManager();
        float ambientPower = 0.5f;

        sceneManager->setAmbientLight(
            Ogre::ColourValue(0.3f, 0.35f, 0.4f) * ambientPower,
            Ogre::ColourValue(0.2f, 0.18f, 0.15f) * ambientPower,
            Ogre::Vector3(0.0f, 1.0f, 0.0f),
            1.0f
        );
    }
#endif

    void SceneQuest::CreateScene()
    {
        mWorldManager.getPhysicsSystem()->SetContactListener(&mBattleLogic.GetMyContactListener());
        Maps::TopologyGenConfig genConfig;
        genConfig.maxRooms = mConfig.maxRooms;
        Types::MeshData meshData;
        Maps::GeneratedWorld world = Maps::Generators::AsteroidWorldGenerator::GenerateWorld(JPH::RVec3::sZero(), genConfig);
        Maps::Meshes::MeshBuilder::CreateMeshData(meshData, world.lowLevelGraph);

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mWorldManager.createMesh(meshData);
        mWorldManager.getPhysicsSystem()->OptimizeBroadPhase();

        spawnMissionObjectives(world);

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mShip = std::make_unique<Ships::Ship>(mWorldManager, mConfig.numBullets, mConfig.numBuoys);
        mBattleLogic.SetShip(mShip.get());
        SpawnTurretsAlongCorridors(mWorldManager, mBattleLogic.GetTurretSystem(), world.topologyGraph);
        SpawnMedkitsInCorridors(mWorldManager, world.topologyGraph);
    }
}
