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
        , mAudioEngine(std::filesystem::path(Game::Core::Graphics::PlatformPaths::getDataPath()) / "SofaFiles/HRIR_L2702.sofa")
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

#ifdef MAXDOF_CLIENT_BUILD
    void Manager::SetEngineThrust(float thrust, bool engage)
    {
        if (mEngineSourceId == Game::World::Engine::Audio::cInvalidSourceId)
            return;

        mAudioEngine.SetSourceParam(mEngineSourceId, "thrust", thrust);
        mAudioEngine.SetSourceParam(mEngineSourceId, "engage", engage ? 1.0f : 0.0f);
    }
#endif

    void Manager::update(float timeSinceLast, const JPH::BodyID& shipBodyId)
    {
#ifdef MaxDoF_PROFILER_MANAGER
    auto tTotal = profiler.Measure("Manager::update");
#endif
        //TODO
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

        if (!staticAudioMeshIds.empty())
        {
            std::lock_guard<std::mutex> simLock(mAudioEngine.GetSimulatorMutex());
            IPLMatrix4x4 t = mAudioEngine.GetAcousticWorld().MakeIPLTransform(
                static_cast<float>(-shipPosition.GetX()),
                static_cast<float>(-shipPosition.GetY()),
                static_cast<float>(-shipPosition.GetZ()),
                0.0f, 0.0f, 0.0f, 1.0f,
                1.0f, 1.0f, 1.0f
            );

            for (int id : staticAudioMeshIds)
                mAudioEngine.GetAcousticWorld().UpdateDynamicMeshTransform(id, t);
        }

        if (ambientSource != Game::World::Engine::Audio::cInvalidSourceId)
        {
            mAudioEngine.SetSourcePosition
            (
                ambientSource,
                {
                    static_cast<float>(-shipPosition.GetX()),
                    static_cast<float>(-shipPosition.GetY()),
                    static_cast<float>(-shipPosition.GetZ())
                }
            );
        }

        for (auto it = mOneShotAudios.begin(); it != mOneShotAudios.end(); )
        {
            it->remainingTime -= timeSinceLast;
            if (it->remainingTime <= 0.0f)
            {
                it = mOneShotAudios.erase(it);
            }
            else
            {
                JPH::Vec3 relPos = JPH::Vec3(it->worldPosition - shipPosition);
                mAudioEngine.SetSourcePosition(it->id, {
                    relPos.GetX(),
                    relPos.GetY(),
                    relPos.GetZ()
                });
                ++it;
            }
        }

#ifdef MaxDoF_PROFILER_MANAGER
{
    auto tAudio = profiler.Measure("Audio");
#endif

        auto forward = shipOrientation * -JPH::Vec3::sAxisZ();
        auto up = shipOrientation * JPH::Vec3::sAxisY();
        mAudioEngine.Update
        (
            timeSinceLast,
            {0.0f, 0.0f, 0.0f},
            {forward.GetX(), forward.GetY(), forward.GetZ()},
            {up.GetX(), up.GetY(), up.GetZ()}
        );
        if(mEngineSourceActive)
            mAudioEngine.SetSourceParam(mEngineSourceId, "engage", 1.0f);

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

        if(!entity.has_value())
            return;

        mPhysics.destroyBody(entity.value().physId);

#ifdef MAXDOF_CLIENT_BUILD
        mGraphics.destroyNodeRecursively(entity.value().graphNode);

        // TODO: Когда код будет готов и я буду уверен, что этот объект обладает звуком надо будет удалить звук
        if(0)
        if (ambientSource != Game::World::Engine::Audio::cInvalidSourceId)
        {
            mAudioEngine.DestroySource(ambientSource);
            ambientSource = Game::World::Engine::Audio::cInvalidSourceId;
        }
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
        Game::World::Engine::Audio::AcousticWorld::Vertices wallVerts;
        wallVerts.reserve(meshData.vertices.size());
        Game::World::Engine::Audio::AcousticWorld::Triangles wallTris;
        wallTris.reserve(meshData.vertexKeys.size() / 3);

        for (const auto& v : meshData.vertices)
            wallVerts.push_back(IPLVector3{.x = static_cast<float>(v.x), .y = static_cast<float>(v.y), .z = static_cast<float>(v.z)});

        for (std::size_t i = 0; i < meshData.vertexKeys.size(); i += 3)
        {
            IPLTriangle ite{};
            ite.indices[0] = static_cast<IPLint32>(meshData.vertexKeys[i]);
            ite.indices[1] = static_cast<IPLint32>(meshData.vertexKeys[i + 1]);
            ite.indices[2] = static_cast<IPLint32>(meshData.vertexKeys[i + 2]);
            wallTris.push_back(ite);
        }

        IPLMatrix4x4 t = mAudioEngine.GetAcousticWorld().MakeIPLTransform(
            0.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 1.0f,
            1.0f, 1.0f, 1.0f
        );

        std::lock_guard<std::mutex> simLock(mAudioEngine.GetSimulatorMutex());
        int meshId = mAudioEngine.GetAcousticWorld().AddDynamicMesh(wallVerts, wallTris, Game::World::Engine::Audio::AcousticMaterials::cIdealDiffuse, t);
        staticAudioMeshIds.push_back(meshId);
        mAudioEngine.mSimulatorDirty = true;
    }

    void Manager::CreateSound(const JPH::RVec3& position, Game::World::Engine::Audio::Sounds soundId)
    {
        auto shipPosition = mPhysics.getBodyInterface()->GetPosition(mShipBodyId);
        JPH::Vec3 diff = JPH::Vec3(position - shipPosition);
        float duration = 1.0f;
        Game::World::Engine::Audio::SourceId sourceId{Game::World::Engine::Audio::cInvalidSourceId};

        switch (soundId)
        {
        case Game::World::Engine::Audio::Sounds::cBarrel:
            duration = 1.0f;
            sourceId = mAudioEngine.PlayOneShot(soundId, {diff.GetX(), diff.GetY(), diff.GetZ()}, duration);
            mAudioEngine.SetSourceParam(sourceId, "gain", 1.0f);
            mAudioEngine.SetSourceParam(sourceId, "gate", 1.0f);
            break;
        case Game::World::Engine::Audio::Sounds::cEngine:
            if (mEngineSourceId != Game::World::Engine::Audio::cInvalidSourceId)
            {
                if(position.Length() != 0.0f)
                {
                    mAudioEngine.SetSourcePosition
                    (
                        mEngineSourceId,
                        {
                            static_cast<float>(position.GetX()),
                            static_cast<float>(position.GetY()),
                            static_cast<float>(position.GetZ())
                        }
                    );
                    mEngineSourceActive = true;
                }
                else
                {
                    mAudioEngine.SetSourcePosition(mEngineSourceId, {0.0f, 0.0f, 0.0f});
                    mAudioEngine.SetSourceParam(mEngineSourceId, "engage", 0.0f);
                    mEngineSourceActive = false;
                }
            }
            return;
            break;
        case Game::World::Engine::Audio::Sounds::cExplosion:
            duration = 2.5f;
            sourceId = mAudioEngine.PlayOneShot(soundId, {diff.GetX(), diff.GetY(), diff.GetZ()}, duration);
            mAudioEngine.SetSourceParam(sourceId, "gain", 1.0f);
            mAudioEngine.SetSourceParam(sourceId, "gate", 1.0f);
            break;
        case Game::World::Engine::Audio::Sounds::cLaunch:
            duration = 0.5f;
            sourceId = mAudioEngine.PlayOneShot(soundId, {diff.GetX(), diff.GetY(), diff.GetZ()}, duration);
            mAudioEngine.SetSourceParam(sourceId, "pitch", 3860.0f);
            mAudioEngine.SetSourceParam(sourceId, "gain", 0.25f);
            mAudioEngine.SetSourceParam(sourceId, "gate", 1.0f);
            break;
        
        default:
            return;
        }

        if (sourceId == Game::World::Engine::Audio::cInvalidSourceId)
            return;

        mOneShotAudios.push_back(OneShotAudio{
            .id = sourceId,
            .worldPosition = position,
            .remainingTime = duration
        });
    }

    void Manager::initAudio()
    {
        mAudioEngine.PrewarmPools();
        mAudioEngine.Update(0.0f, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f});
        mAudioEngine.Start();
        mEngineSourceId = mAudioEngine.SpawnSound(Game::World::Engine::Audio::Sounds::cEngine, {0.0f, 0.0f, 2.0f});
        mAudioEngine.SetSourceParam(mEngineSourceId, "gain", 0.1f);
        mAudioEngine.SetSourceParam(mEngineSourceId, "thrust", 1.0f);
        mAudioEngine.SetSourceParam(mEngineSourceId, "engage", 0.0f);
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
        for( const auto &oneShot : mOneShotAudios )
            mAudioEngine.SetSourceActive( oneShot.id, false );
        mOneShotAudios.clear();

        if( mEngineSourceId != Game::World::Engine::Audio::cInvalidSourceId )
        {
            mAudioEngine.SetSourceParam( mEngineSourceId, "engage", 0.0f );
            mEngineSourceActive = false;
        }

        {
            std::lock_guard<std::mutex> simLock( mAudioEngine.GetSimulatorMutex() );
            mAudioEngine.GetAcousticWorld().ReleaseAllMeshes();
            staticAudioMeshIds.clear();
            mAudioEngine.mSimulatorDirty = true;
        }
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
