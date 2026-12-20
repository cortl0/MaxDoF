// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Scenes/SceneRace.h"

#ifdef MAXDOF_CLIENT_BUILD
#include <algorithm>
#include <random>
#include <vector>
#endif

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

            constexpr float cReceiverHalfExtent = 0.65f;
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

    SceneRace::SceneRace(World::Engine::Manager& worldManager) :
        Scene(worldManager)
    {
    }

    SceneRace::~SceneRace()
    {
    }

    void SceneRace::spawnMissionObjectives(const Maps::GeneratedWorld& world)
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
                    "Artifact Beacon"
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
                    "Receiver Beacon"
                );
            if (cappedPorts.size() >= 2)
                SpawnReceiverOnCap(mWorldManager, world, dropOffRoom, cappedPorts[1]);
        }
#else
        (void)world;
#endif
    }

#ifdef MAXDOF_CLIENT_BUILD
    void SceneRace::createStaticLights()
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

    void SceneRace::CreateScene()
    {
        mWorldManager.getPhysicsSystem()->SetContactListener(&mBattleLogic.GetMyContactListener());

        Types::MeshData meshData;
        Maps::GeneratedWorld world = Maps::Generators::AsteroidWorldGenerator::GenerateWorld(JPH::RVec3::sZero());
        Maps::Meshes::MeshBuilder::CreateMeshData(meshData, world.lowLevelGraph);

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mWorldManager.createMesh(meshData);
        mWorldManager.getPhysicsSystem()->OptimizeBroadPhase();

        spawnMissionObjectives(world);

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mShip = std::make_unique<Ships::Ship>(mWorldManager);
    }
}
