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
        std::vector<std::size_t> FindDeadEndRoomIds(const Maps::TopologyGraph& topology)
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

                if (cappedPortsCount >= 3)
                    result.push_back(room.id);
            }

            if (!result.empty())
                return result;

            for (const auto& room : topology.rooms)
            {
                if (room.id == 0)
                    continue;

                for (const auto& port : room.ports)
                {
                    if (port.state == Maps::TopologyGraph::PortState::Capped)
                    {
                        result.push_back(room.id);
                        break;
                    }
                }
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
            std::size_t portIndex
        )
        {
            if (!worldManager.PhysicsHavePlace())
                return;

            constexpr float cBeaconRadius = 0.35f;
            constexpr float cBeaconMass   = 5.0f;
            const JPH::RVec3 beaconPos = CalculatePointOnCapWithOffset(
                world, room, portIndex, cBeaconRadius
            );

            worldManager.createBuoy(
                Types::PhysPose{beaconPos, JPH::Quat::sIdentity()},
                Types::BuoyColor::Yellow,
                cBeaconRadius,
                cBeaconMass,
                true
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
    }
#endif

    SceneRace::SceneRace(World::Engine::Manager& worldManager) :
        Scene(worldManager)
    {
    }

    SceneRace::~SceneRace()
    {
    }

    void SceneRace::spawnBeaconAndArtifactInRandomDeadEnd
    (const Maps::GeneratedWorld& world)
    {
#ifdef MAXDOF_CLIENT_BUILD
        const std::vector<std::size_t> candidateRoomIds = FindDeadEndRoomIds(world.topologyGraph);
        if (candidateRoomIds.empty())
            return;

        std::random_device rd;
        std::mt19937 rng(rd());
        std::uniform_int_distribution<std::size_t> roomDist(0, candidateRoomIds.size() - 1);

        const auto& targetRoom = world.topologyGraph.rooms[candidateRoomIds[roomDist(rng)]];
        std::vector<std::size_t> cappedPortIndices = CollectCappedPortIndices(targetRoom);
        if (cappedPortIndices.empty())
            return;

        std::shuffle(cappedPortIndices.begin(), cappedPortIndices.end(), rng);

        SpawnBeaconOnCap(mWorldManager, world, targetRoom, cappedPortIndices[0]);

        if (cappedPortIndices.size() >= 2)
            SpawnArtifactOnCap(mWorldManager, world, targetRoom, cappedPortIndices[1]);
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

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mShip = std::make_unique<Ships::Ship>(mWorldManager);

        Types::MeshData meshData;
        Maps::GeneratedWorld world = Maps::Generators::AsteroidWorldGenerator::GenerateWorld(JPH::RVec3::sZero());
        Maps::Meshes::MeshBuilder::CreateMeshData(meshData, world.lowLevelGraph);

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mWorldManager.createMesh(meshData);
        mWorldManager.getPhysicsSystem()->OptimizeBroadPhase();

        spawnBeaconAndArtifactInRandomDeadEnd(world);
    }
}
