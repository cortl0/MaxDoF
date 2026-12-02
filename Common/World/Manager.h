// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/World/Entities.h"

#ifdef MAXDOF_CLIENT_BUILD
#include "Game/World/Graphics.h"
#include "Game/Audio/AcousticWorld.h"
#include "Game/Audio/AudioEngine.h"
#include "Game/Types/Sounds.h"
#endif

#include "Common/World/Physics.h"
#include "Common/Types/LevelGraph.h"

namespace Ogre { class SceneNode; }

namespace MaxDoF::Common::World
{
    class Manager
    {
#ifdef MAXDOF_CLIENT_BUILD
        struct OneShotAudio
        {
            Game::Audio::SourceId id = Game::Audio::cInvalidSourceId;
            JPH::RVec3 worldPosition = JPH::RVec3::sZero();
            float remainingTime = 0.0f;
        };
        std::vector<OneShotAudio> mOneShotAudios;
#endif

        World::Entites mEntities;
        Physics mPhysics;

#ifdef MAXDOF_CLIENT_BUILD
        Game::World::Graphics mGraphics;
        
        Game::Audio::AudioEngine mAudioEngine;
        std::vector<int> staticAudioMeshIds;
        Game::Audio::SourceId ambientSource{Game::Audio::cInvalidSourceId};
        Game::Audio::SourceId shipTorqueAudioSource0{Game::Audio::cInvalidSourceId};
        Game::Audio::SourceId shipTorqueAudioSource1{Game::Audio::cInvalidSourceId};
        Game::Audio::SourceId mEngineSourceId{Game::Audio::cInvalidSourceId};
        bool mEngineSourceActive{};
#endif
        JPH::BodyID mShipBodyId{JPH::BodyID::cInvalidBodyID};
    public:
        Manager();
        ~Manager();

#ifdef MAXDOF_CLIENT_BUILD
        Game::World::Graphics& getGraphics() noexcept { return mGraphics; }
        void addMeshToAudio(const Types::MeshData &meshData);
        void CreateSound(const JPH::RVec3& position, Game::Types::Sounds);
        void initAudio();
#endif
        JPH::PhysicsSystem* getPhysicsSystem() noexcept { return mPhysics.getPhysicsSystem(); }
        void initialize(unsigned int maxBodies);

        Types::Entity& createEntity(
#ifdef MAXDOF_CLIENT_BUILD
            Ogre::SceneNode* ogreNode,
#endif
            JPH::BodyID bodyId);

        void destroyEntity(JPH::uint32 bodyIndex);
        bool PhysicsHavePlace();
        void resetWorld();
#ifdef MAXDOF_CLIENT_BUILD
        void SetEngineThrust(float thrust, bool engage = true);
#endif
        void update(float timeSinceLast, const JPH::BodyID& shipBodyId);
        JPH::BodyInterface* getBodyInterface() noexcept { return mPhysics.getBodyInterface(); }
        Types::Entity& createCube(
            Types::Entity::Type userData,
            const Types::PhysPose&, const JPH::Vec3& halfSize,
            float mass, bool dynamic = true, bool onCCD = false
        );
        Types::Entity& createMesh(const Types::MeshData& meshData);
        Types::Entity& createSphere(
            Types::Entity::Type userData,
            const Types::PhysPose&, float radius, float mass, bool onCCD = false
        );
    };
}
