// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <memory>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include "Common/Types/LevelGraph.h"
#include "Common/Types/MeshData.h"
#include "Common/Types/Poses.h"
#include "Common/Types/Entity.h"

namespace JPH
{
    class TempAllocatorImpl;
    class JobSystemThreadPool;
    class BodyInterface;
}

namespace MaxDoF::Common::World::Engine
{
    class MyBroadPhaseLayerInterface;
    class MyObjectVsBroadPhaseLayerFilter;
    class MyObjectLayerPairFilter;

    class Physics
    {
        JPH::TempAllocatorImpl* mPhysicsAllocator{ nullptr };
        JPH::JobSystemThreadPool* mJobSystem{ nullptr };
        JPH::PhysicsSystem* mPhysicsSystem{ nullptr };
        JPH::BodyInterface* mBodyInterface{ nullptr };
        std::unique_ptr<MyBroadPhaseLayerInterface> mBroadPhaseLayerInterface;
        std::unique_ptr<MyObjectVsBroadPhaseLayerFilter> mObjectVsBroadPhaseLayerFilter;
        std::unique_ptr<MyObjectLayerPairFilter> mObjectLayerPairFilter;

    public:
        Physics();
        ~Physics();

        JPH::BodyID createBox(Types::Entity::Type userData, const Types::PhysPose& pose, const JPH::Vec3& halfSize, float mass, bool dynamic, bool onCCD);
        JPH::BodyID createMesh(const Types::MeshData&);

        JPH::BodyID createSphere
        (
            Types::Entity::Type userData,
            const Types::PhysPose& pose,
            float radius,
            float mass,
            bool onCCD,
            bool dynamic = true
        );

        void destroyBody(JPH::BodyID);
        JPH::BodyInterface* getBodyInterface() noexcept { return mBodyInterface; }
        JPH::PhysicsSystem* getPhysicsSystem() const noexcept { return mPhysicsSystem; }
        void initialize(unsigned int maxBodies);
        void setBodyInterface(JPH::BodyInterface* bodyInterface) { mBodyInterface = bodyInterface; }
        JPH::BodyID setBodySettings(Types::Entity::Type userData, const JPH::ShapeSettings::ShapeResult& ShapeResult, const Types::PhysPose& pose, float mass, bool dynamic, bool onCCD);
        void update(float timeSinceLast);
    };
}
