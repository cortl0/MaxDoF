// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Scenes/SceneTest.h"

#include "Common/World/Maps/Generators/RaceGenerator.h"
#include "Common/World/Maps/Generators/Samples/DeathmatchGraphGenerator.h"
#include "Common/World/Maps/Generators/Samples/DeathmatchAsteroidGraphGenerator.h"
#include "Common/World/Maps/Generators/Samples/DeathmatchAsteroidRotGraphGenerator.h"
#include "Common/World/Maps/Generators/Samples/DeathmatchSpaceGraphGenerator.h"
#include "Common/World/Maps/Generators/Samples/PipeGraphGenerator.h"
#include "Common/World/Maps/Generators/Samples/TetrahedronGraphGenerator.h"
#include "Common/World/Maps/Generators/Samples/TriangleGraphGenerator.h"
#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/Types/Entity.h"

#include "Common/Utils/SystemUtils.h"

namespace MaxDoF::Common::World::Scenes
{
    SceneTest::SceneTest(World::Engine::Manager& worldManager) :
        Scene(worldManager)
    {
    }

    SceneTest::~SceneTest()
    {
#ifdef MAXDOF_CLIENT_BUILD
        for (Ogre::SceneNode* node : mAudioTestSpheres)
            mWorldManager.getGraphics().destroyNodeRecursively(node);
        mAudioTestSpheres.clear();
        mAudioTestSpherePositions.clear();
#endif
    }

    void SceneTest::createMapBoundaries()
    {
        static constexpr float mapWallHalfThickness{0.5f};

        {
            if(!mWorldManager.PhysicsHavePlace())
                return;

            Types::PhysPose pose{
                .position = JPH::RVec3(-mapHalfSize, 0.0f, 0.0f),
                .orientation = JPH::Quat::sIdentity()
            };
            mWorldManager.createCube(
                Types::Entity::Type::cAsteroid, pose,
                JPH::Vec3(mapWallHalfThickness, mapHalfSize, mapHalfSize), 10000.0f, false
            );
        }

        {
            if(!mWorldManager.PhysicsHavePlace())
                return;

            Types::PhysPose pose{
                .position = JPH::RVec3(mapHalfSize, 0.0f, 0.0f), // Смещение вправо по X
                .orientation = JPH::Quat::sIdentity()
            };
            mWorldManager.createCube(
                Types::Entity::Type::cAsteroid, pose,
                JPH::Vec3(mapWallHalfThickness, mapHalfSize, mapHalfSize), 10000.0f, false
            );
        }

        {
            if(!mWorldManager.PhysicsHavePlace())
                return;

            Types::PhysPose pose{
                .position = JPH::RVec3(0.0f, -mapHalfSize, 0.0f), // Смещение вниз по Y
                .orientation = JPH::Quat::sIdentity()
            };
            mWorldManager.createCube(
                Types::Entity::Type::cAsteroid, pose,
                JPH::Vec3(mapHalfSize, mapWallHalfThickness, mapHalfSize), 10000.0f, false
            );
        }

        {
            if(!mWorldManager.PhysicsHavePlace())
                return;

            Types::PhysPose pose{
                .position = JPH::RVec3(0.0f, mapHalfSize, 0.0f), // Смещение вверх по Y
                .orientation = JPH::Quat::sIdentity()
            };
            mWorldManager.createCube(
                Types::Entity::Type::cAsteroid, pose,
                JPH::Vec3(mapHalfSize, mapWallHalfThickness, mapHalfSize), 10000.0f, false
            );
        }

        {
            if(!mWorldManager.PhysicsHavePlace())
                return;

            Types::PhysPose pose{
                .position = JPH::RVec3(0.0f, 0.0f, -mapHalfSize), // Смещение назад по Z
                .orientation = JPH::Quat::sIdentity()
            };
            mWorldManager.createCube(
                Types::Entity::Type::cAsteroid, pose,
                JPH::Vec3(mapHalfSize, mapHalfSize, mapWallHalfThickness), 10000.0f, false
            );
        }

        {
            if(!mWorldManager.PhysicsHavePlace())
                return;

            Types::PhysPose pose{
                .position = JPH::RVec3(0.0f, 0.0f, mapHalfSize), // Смещение вперед по Z
                .orientation = JPH::Quat::sIdentity()
            };
            mWorldManager.createCube(
                Types::Entity::Type::cAsteroid, pose,
                JPH::Vec3(mapHalfSize, mapHalfSize, mapWallHalfThickness), 10000.0f, false
            );
        }
    }

#ifdef MAXDOF_CLIENT_BUILD
    void SceneTest::createAudioHelixSpheres()
    {
        constexpr int cNumSpheres = 1;
        constexpr double cHelixRadius = 6.0;
        constexpr double cStepZ = 50.0;
        constexpr double cOffsetZ = 100.0;
        constexpr float cSphereVisualRadius = 1.0f;
        constexpr double cPi = 3.14159265358979323846;

        for (int i = 0; i < cNumSpheres; ++i)
        {
            const double angle = static_cast<double>(i) * (cPi / 4.0); // 0°, 45°, 90°... справа через верх по кругу
            const double x = cHelixRadius * std::cos(angle);
            const double y = cHelixRadius * std::sin(angle);
            const double z = cOffsetZ - cStepZ * static_cast<double>(i);

            const JPH::RVec3 worldPos(x, y, z);
            mAudioTestSpherePositions.push_back(worldPos);

            Types::GraphPose pose{
                .position = Ogre::Vector3(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)),
                .orientation = Ogre::Quaternion::IDENTITY
            };

            Ogre::SceneNode* sphereNode = mWorldManager.getGraphics().createSphere(pose, cSphereVisualRadius);
            mAudioTestSpheres.push_back(sphereNode);

            mWorldManager.CreateSound(worldPos, Game::World::Engine::Audio::Sounds::cMusic);
        }
    }

    void SceneTest::createStaticLights()
    {
        constexpr double mapLightHalfSize{mapHalfSize * 0.9f};

        // Lights in corner of map cube
        mWorldManager.getGraphics().createPointLight(Ogre::Vector3{ mapLightHalfSize,  mapLightHalfSize,  mapLightHalfSize}); // Передний правый верхний
        mWorldManager.getGraphics().createPointLight(Ogre::Vector3{-mapLightHalfSize,  mapLightHalfSize,  mapLightHalfSize}); // Передний левый верхний
        mWorldManager.getGraphics().createPointLight(Ogre::Vector3{ mapLightHalfSize,  mapLightHalfSize, -mapLightHalfSize}); // Задний правый верхний
        mWorldManager.getGraphics().createPointLight(Ogre::Vector3{-mapLightHalfSize,  mapLightHalfSize, -mapLightHalfSize}); // Задний левый верхний
        mWorldManager.getGraphics().createPointLight(Ogre::Vector3{ mapLightHalfSize, -mapLightHalfSize,  mapLightHalfSize}); // Передний правый нижний
        mWorldManager.getGraphics().createPointLight(Ogre::Vector3{-mapLightHalfSize, -mapLightHalfSize,  mapLightHalfSize}); // Передний левый нижний
        mWorldManager.getGraphics().createPointLight(Ogre::Vector3{ mapLightHalfSize, -mapLightHalfSize, -mapLightHalfSize}); // Задний правый нижний
        mWorldManager.getGraphics().createPointLight(Ogre::Vector3{-mapLightHalfSize, -mapLightHalfSize, -mapLightHalfSize}); // Задний левый нижний
    }
#endif

    void SceneTest::CreateScene()
    {
        mWorldManager.getPhysicsSystem()->SetContactListener( &mBattleLogic.GetMyContactListener() );

        if(!mWorldManager.PhysicsHavePlace())
            return;

        mShip = std::make_unique<Ships::Ship>(mWorldManager);
        mBattleLogic.SetShip(mShip.get());

        // createMapBoundaries();

        if(!mWorldManager.PhysicsHavePlace())
            return;

        mWorldManager.createSphere(Types::Entity::Type::cOtherObject, Types::PhysPose
            {
                .position = JPH::RVec3( 0.0f, 0.0f, -30.0f ),
                .orientation = JPH::Quat::sIdentity()
            }, 0.5f, 1000.0f);

        Maps::Meshes::Tetrahedron tetrahedron;
        tetrahedron.GenerateVertices(JPH::RVec3::sZero(), 1.0);
        auto places = tetrahedron.GetVertices();

        JPH::RVec3 tetrahedronOffset{places[0] * 100.0};
        JPH::RVec3 deathmatchOffset{places[1] * 140.0};
        JPH::RVec3 deathmatchSpaceOffset{places[2] * 100.0};
        JPH::RVec3 deathmatchAsteroidOffset{places[3] * 100.0};

        createBoxes({0.0, 0.0, -50.0});
        // createBoxes(tetrahedronOffset);
        createBoxes(deathmatchOffset);
        createBoxes(deathmatchSpaceOffset);
        createBoxes(deathmatchAsteroidOffset);

        Types::Graph graph;
        Maps::Generators::TriangleGraphGenerator::GenerateGraph(graph, {0.0, 0.0, -120.0});
        Maps::Generators::PipeGraphGenerator::GenerateGraph(graph);
        Maps::Generators::TetrahedronGraphGenerator::GenerateInvertedGraph(graph, -tetrahedronOffset);
        Maps::Generators::TetrahedronGraphGenerator::GenerateGraph(graph, tetrahedronOffset);
        Maps::Generators::DeathmatchGraphGenerator::GenerateGraph(graph, deathmatchOffset);
        Maps::Generators::DeathmatchSpaceGraphGenerator::GenerateGraph(graph, deathmatchSpaceOffset);
        Maps::Generators::DeathmatchAsteroidGraphGenerator::GenerateGraph(graph, deathmatchAsteroidOffset);
        Maps::Generators::DeathmatchAsteroidRotGraphGenerator::GenerateGraph(graph, JPH::RVec3::sZero());
        Maps::Generators::DeathmatchAsteroidRotGraphGenerator::GenerateGraph1(graph, {0.0, 0.0, -400.0});
        Maps::Generators::RaceGenerator::GenerateGraphPipe(graph, {50.0, 50.0, -50.0});

        Types::MeshData meshData;
        World::Maps::Meshes::MeshBuilder::CreateMeshData(meshData, graph);

        if (!meshData.vertices.empty() || !meshData.vertexKeys.empty())
        {
            if (meshData.vertices.empty() || meshData.vertexKeys.empty())
                MaxDoF_LOG_AND_ABORT("bad data")

            if (meshData.vertexKeys.size() % 3 != 0)
                MaxDoF_LOG_AND_ABORT("bad data")

            if (!mWorldManager.PhysicsHavePlace())
                return;

            mWorldManager.createMesh(meshData);
        }
#ifdef MAXDOF_CLIENT_BUILD
        createAudioHelixSpheres();
        // createStaticLights();
#endif

        mWorldManager.getPhysicsSystem()->OptimizeBroadPhase();
    }

    void SceneTest::Update(float timeSinceLast)
    {
        Scene::Update(timeSinceLast);
#ifdef MAXDOF_CLIENT_BUILD
        const JPH::RVec3 shipPos = mWorldManager.getBodyInterface()->GetPosition(mWorldManager.getShipBodyId());
        for (size_t i = 0; i < mAudioTestSpheres.size(); ++i)
        {
            const JPH::Vec3 rel = JPH::Vec3(mAudioTestSpherePositions[i] - shipPos);
            mAudioTestSpheres[i]->setPosition(rel.GetX(), rel.GetY(), rel.GetZ());
        }
#endif
    }
}
