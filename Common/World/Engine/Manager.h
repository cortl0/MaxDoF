// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <optional>
#include <string>
#include <unordered_map>

#include "Common/World/Engine/Entities.h"

#ifdef MAXDOF_CLIENT_BUILD
#include "Game/World/Engine/Graphics.h"
#include "Game/World/Engine/Audio/AudioSystem.h"
#include "Game/World/Engine/Audio/Sounds.h"
#endif
#include "Common/World/Engine/BuoyRegistry.h"
#include "Common/World/Engine/Physics.h"
#include "Common/Types/Interactable.h"
#include "Common/Types/LevelGraph.h"

namespace Ogre { class SceneNode; }

namespace MaxDoF::Common::World::Engine
{
    class Manager
    {
        World::Engine::Entites mEntities;
        Physics mPhysics;

#ifdef MAXDOF_CLIENT_BUILD
        Game::World::Engine::Graphics mGraphics;
        Game::World::Engine::Audio::AudioSystem mAudioSystem;
#endif
        JPH::BodyID mShipBodyId{JPH::BodyID::cInvalidBodyID};
        std::unordered_map<JPH::uint32, Types::Interactable> mInteractables;
        BuoyRegistry mBuoyRegistry;

    public:
        Manager();
        ~Manager();

#ifdef MAXDOF_CLIENT_BUILD
        Types::Entity& createReceiver
        (
            const Types::PhysPose& pose,
            float halfExtent = 0.65f,
            float mass = 1000.0f
        );

        Game::World::Engine::Graphics& getGraphics() noexcept { return mGraphics; }
        void CreateSound(const JPH::RVec3& position, Game::World::Engine::Audio::Sounds);

        Types::Entity& createBuoy
        (
            const Types::PhysPose& pose,
            Types::BuoyColor color,
            float radius = 0.25f,
            float mass = 5.0f,
            bool attachedToWall = false,
            uint32_t buoyNumber = 0
        );

        void initAudio();
#endif
        BuoyRegistry& getBuoyRegistry() noexcept { return mBuoyRegistry; }
        const BuoyRegistry& getBuoyRegistry() const noexcept { return mBuoyRegistry; }
        Types::Interactable* getInteractable(JPH::uint32 bodyIndex) noexcept;
        const Types::Interactable* getInteractable(JPH::uint32 bodyIndex) const noexcept;
        JPH::PhysicsSystem* getPhysicsSystem() noexcept { return mPhysics.getPhysicsSystem(); }
        void initialize(unsigned int maxBodies);

        Types::Entity& createEntity(
#ifdef MAXDOF_CLIENT_BUILD
            Ogre::SceneNode* ogreNode,
#endif
            JPH::BodyID bodyId);

        void destroyEntity(JPH::uint32 bodyIndex);
        JPH::BodyID getShipBodyId() const noexcept { return mShipBodyId; }
        bool PhysicsHavePlace();
        void resetWorld();

        std::optional<JPH::uint32> rayCastInteractable
        (
            const JPH::RVec3& origin,
            const JPH::Vec3& dir,
            double maxDist
        ) const;

        void update(float timeSinceLast, const JPH::BodyID& shipBodyId);

#ifdef MAXDOF_CLIENT_BUILD
        Types::Entity&
        createArtifact
        (
            const Types::PhysPose& pose,
            float radius,
            float mass,
            uint32_t value,
            bool attachedToWall
        );
#endif

        JPH::BodyInterface* getBodyInterface() noexcept
        {
            return mPhysics.getBodyInterface();
        }

        Types::Entity& createCube(
            Types::Entity::Type userData,
            const Types::PhysPose&, const JPH::Vec3& halfSize,
            float mass, bool dynamic = true, bool onCCD = false
        );

        Types::Entity& createMedkit
        (
            const Types::PhysPose& pose,
            float radius = 0.35f,
            float healPercent = 0.5f
        );

        Types::Entity& createMesh(const Types::MeshData& meshData);
        Types::Entity& createSphere
        (
            Types::Entity::Type userData,
            const Types::PhysPose&,
            float radius, float mass, bool onCCD = false,
            bool dynamic = true
        );

#ifdef MAXDOF_CLIENT_BUILD
        void setFullReflectionHrtf(bool enabled) { mAudioSystem.SetFullReflectionHrtf(enabled); }

        void setPhysicsFrequencyHz(int hz) noexcept
        {
            if (hz > 0)
                mFixedPhysicsStep = 1.0f / static_cast<float>(hz);
        }
        
        void setReflectionBoost(float boost) { mAudioSystem.SetReflectionBoost(boost); }
        void setTranslator(std::function<const std::string&(const std::string&)> fn)
        { mTranslateFn = std::move(fn); }

        void setCalibrationSoundPosition(const JPH::RVec3& worldPos)
        {
            mAudioSystem.SetCalibrationSoundPosition({ worldPos.GetX(), worldPos.GetY(), worldPos.GetZ() });
        }

        void setCalibrationSoundParam(const std::string& paramName, float value)
        {
            mAudioSystem.SetCalibrationSoundParam(paramName, value);
        }

        void setCalibrationIgnoreDistanceAndEcho(bool ignoreDistanceAndEcho)
        {
            mAudioSystem.SetCalibrationIgnoreDistanceAndEcho(ignoreDistanceAndEcho);
        }

        void setHrtfProfile(const Game::World::Engine::Audio::Hrtf::Profile& profile)
        {
            mAudioSystem.SetHrtfProfile(profile);
        }

        void startCalibrationSound
        (
            Game::World::Engine::Audio::Sounds sound,
            const JPH::RVec3& worldPos,
            bool ignoreDistanceAndEcho
        )
        {
            mAudioSystem.StartCalibrationSound(
                sound,
                { worldPos.GetX(), worldPos.GetY(), worldPos.GetZ() },
                ignoreDistanceAndEcho
            );
        }

        void stopCalibrationSound()
        {
            mAudioSystem.StopCalibrationSound();
        }

        void StopSound(const JPH::RVec3& position, Game::World::Engine::Audio::Sounds);
#endif
        const std::string& tr(const std::string& key) const
        {
#ifdef MAXDOF_CLIENT_BUILD
            return mTranslateFn ? mTranslateFn(key) : key;
#else
            return key;
#endif
        }

        private:
#ifdef MAXDOF_CLIENT_BUILD
      std::function<const std::string&(const std::string&)> mTranslateFn;
#endif
        double mPhysicsAccumulator{ 0.0 };
        float mFixedPhysicsStep = 1.0f / 60.0f;

        std::unordered_map<JPH::uint32, Types::PhysPose> mPrevPoses;
        Types::PhysPose mPrevShipPose{};
        bool mHasPrevShipPose{ false };
    };
}
