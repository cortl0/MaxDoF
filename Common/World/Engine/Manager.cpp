// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Engine/Manager.h"

#ifdef MAXDOF_CLIENT_BUILD
#include "Game/Core/Graphics/PlatformPaths.h"
#include "Game/Core/Utils/Converters.h"
#include "Game/Core/Utils/MeshProcedures.h"
#endif

//#define MaxDoF_PROFILER_MANAGER
#ifdef MaxDoF_PROFILER_MANAGER
#include "Common/Utils/Profiler.h"
#endif

namespace MaxDoF::Common::World::Engine
{
#ifdef MaxDoF_PROFILER_MANAGER
    MaxDoF::Common::Utils::Profiler profiler;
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
#ifdef MaxDoF_PROFILER_MANAGER
        auto tTotal = profiler.Measure("Manager::update");
#endif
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

#ifdef MaxDoF_PROFILER_MANAGER
        {
            auto tAudio = profiler.Measure("Audio");
#endif
            mAudioSystem.Update(
                timeSinceLast,
                {shipPosition.GetX(), shipPosition.GetY(), shipPosition.GetZ()},
                {shipOrientation.GetX(), shipOrientation.GetY(), shipOrientation.GetZ(), shipOrientation.GetW()}
            );
#ifdef MaxDoF_PROFILER_MANAGER
        }
#endif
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
#ifdef MAXDOF_CLIENT_BUILD
        addMeshToAudio(meshData);
#endif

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
            mGraphics.createSphere( Game::Core::Utils::PhysPoseToGraphPose( pose ), radius ),
#endif
            mPhysics.createSphere(userData, pose, radius, mass, onCCD));
    }

#ifdef MAXDOF_CLIENT_BUILD
    void Manager::addMeshToAudio(const Types::MeshData& meshData)
    {
        mAudioSystem.AddWorldMesh(meshData);
    }

    void Manager::CreateSound(const JPH::RVec3& position, Game::World::Engine::Audio::Sounds soundId)
    {
        if (soundId == Game::World::Engine::Audio::Sounds::cEngine)
        {
            bool active = (position.LengthSq() > 1e-6);
            mAudioSystem.SetEngineState({position.GetX(), position.GetY(), position.GetZ()}, 1.0f, active);
            return;
        }

        mAudioSystem.PlayEvent(soundId, {position.GetX(), position.GetY(), position.GetZ()});
    }

    void Manager::initAudio()
    {
        mAudioSystem.Initialize
        (
            std::filesystem::path(Game::Core::Graphics::PlatformPaths::getDataPath()) / "SofaFiles/HRIR_L2702.sofa"
        );
    }
#endif

    bool Manager::PhysicsHavePlace()
    {
        bool result = mPhysics.getPhysicsSystem()->GetMaxBodies() > mPhysics.getPhysicsSystem()->GetNumBodies();

#if(false)
        printf("bool Manager::PhysicsHavePlace() %d\n", static_cast<int>
            (mPhysics.getPhysicsSystem()->GetMaxBodies() - mPhysics.getPhysicsSystem()->GetNumBodies()));

        if(!result)
            printf("bool Manager::PhysicsHavePlace() warning: Physics Have Not Place!\n");
#endif

        return result;
    }

    void Manager::resetWorld()
    {
#ifdef MAXDOF_CLIENT_BUILD
        mAudioSystem.ClearWorld();
#endif

        // Копируем ID тел и удаляем все сущности (физику + ноды Ogre)
        std::vector<JPH::uint32> indices;
        indices.reserve( mEntities.GetEntities().size() );
        for( const auto &entity : mEntities.GetEntities() )
            indices.push_back( entity.physId.GetIndex() );

        for( JPH::uint32 idx : indices )
            destroyEntity( idx );

#ifdef MAXDOF_CLIENT_BUILD
        Game::Core::Utils::removeMesh( mGraphics.cAsteroidMeshName );
#endif
        mShipBodyId = JPH::BodyID();
    }
}
