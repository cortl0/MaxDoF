// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Scenes/SceneRace.h"

#include "Common/World/Maps/Generators/RaceGenerator.h"
#include "Common/World/Maps/Meshes/MeshBuilder.h"

namespace MaxDoF::Common::World::Scenes
{
    SceneRace::SceneRace(World::Engine::Manager& worldManager) :
        Scene(worldManager)
    {
    }

    SceneRace::~SceneRace()
    {
    }

    void SceneRace::CreateScene()
    {
        mWorldManager.getPhysicsSystem()->SetContactListener(&mBattleLogic.GetMyContactListener());

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mShip = std::make_unique<Ships::Ship>(mWorldManager);
        mBattleLogic.SetShip(mShip.get());

        Types::Graph graph;
        Maps::Generators::RaceGenerator::GenerateGraph(graph, JPH::RVec3::sZero());

        Types::MeshData meshData;
        Maps::Meshes::MeshBuilder::CreateMeshData(meshData, graph);

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mWorldManager.createMesh(meshData);
        mWorldManager.getPhysicsSystem()->OptimizeBroadPhase();
    }
}
