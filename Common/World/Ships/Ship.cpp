// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Ships/Ship.h"

#ifdef MAXDOF_CLIENT_BUILD
#include <OgreItem.h>
#include "Game/World/Engine/Audio/Sounds.h"
#endif

namespace MaxDoF::Common::World::Ships
{
    Ship::Ship(World::Engine::Manager& worldManager)
        : mWorldManager(worldManager)
        , mEntity(createShipEntity())
#ifdef MAXDOF_CLIENT_BUILD
        , mDashboard
        (
            mWorldManager.getGraphics().getGraphicsSystem()->getSceneManager(),
            mEntity.graphNode,
            Ogre::Vector3(0.0f, -0.11f, -0.3f),
            mWorldManager.getGraphics()
        )
#endif
    {
#ifdef MAXDOF_CLIENT_BUILD
        auto* mSceneMgr = mWorldManager.getGraphics().getGraphicsSystem()->getSceneManager();
        mLightNode = mEntity.graphNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        mLightNode->setPosition(Ogre::Vector3(0.0f, 0.0f, -0.2f));
        light = mSceneMgr->createLight();
        light->setType(Ogre::Light::LT_SPOTLIGHT);
        light->setPowerScale(25.0f);
        constexpr float lightRadius = 500.0f;
        light->setAttenuation(lightRadius, 1.0f, 0.0f, 0.01f);
        light->setSpotlightRange(Ogre::Degree(0), Ogre::Degree(70));
        mLightNode->attachObject(light);
#endif
    }

    Ship::~Ship()
    {
#ifdef MAXDOF_CLIENT_BUILD
        auto* sceneManager = mWorldManager.getGraphics().getGraphicsSystem()->getSceneManager();
        if (mLightNode && light)
        {
            mLightNode->detachObject(light);
        }
        if (light)
        {
            sceneManager->destroyLight(light);
            light = nullptr;
        }
        if (mLightNode)
        {
            sceneManager->destroySceneNode(mLightNode);
            mLightNode = nullptr;
        }
#endif
    }

#ifdef MAXDOF_CLIENT_BUILD
    void Ship::connectCameraToShip(Ogre::Camera* camera)
    {
        camera->setFarClipDistance(10000.0f);
        if(camera->getParentSceneNode())
            camera->getParentSceneNode()->detachObject(camera);
        mEntity.graphNode->attachObject(camera);
        camera->setPosition(Ogre::Vector3::ZERO);
        //camera->setPosition(Ogre::Vector3(0.0f, 0.0f, 10.0f));
        camera->setOrientation(Ogre::Quaternion::IDENTITY);
    }
#endif

#ifdef MAXDOF_CLIENT_BUILD
    void Ship::update
    (
        float timeSinceLastFrame,
        const Types::Telemetry& telemetry,
        const Game::World::Ships::ControllerData& mControllerData
    )
    {
        mDashboard.update(telemetry);

        if (mWorldManager.PhysicsHavePlace())
        {
            JPH::Vec3 localForward{mControllerData.moveDir.x, mControllerData.moveDir.y, mControllerData.moveDir.z};
            if (localForward.LengthSq() > 1e-6f)
            {
                localForward = localForward.Normalized();
                JPH::Quat shipRot = mWorldManager.getBodyInterface()->GetRotation(mEntity.physId);
                JPH::Vec3 globalForwardDirection = shipRot * localForward;
                mWorldManager.CreateSound(-JPH::RVec3(globalForwardDirection) * 0.5f, Game::World::Engine::Audio::Sounds::cEngine);
            }
            else
            {
                mWorldManager.CreateSound(JPH::RVec3::sZero(), Game::World::Engine::Audio::Sounds::cEngine);
            }
        }
    }
#endif

    void Ship::CreateBullet(float timeSinceLast, bool needCreate)
    {
        const float bulletMass{1.0f};
        const float bulletRadius{0.1f};
        if (mFireCooldown > 0.0f)
            mFireCooldown -= timeSinceLast;

        if(numBullets <= 0)
            return;

        if(!needCreate)
            return;

        if (mFireCooldown <= 0.0f)
        {
            --numBullets;
            mFireCooldown = 0.1f;

            if(!mWorldManager.PhysicsHavePlace())
                return;

            JPH::BodyInterface* bodyInterface = mWorldManager.getBodyInterface();

            JPH::RVec3 shipPos = bodyInterface->GetPosition(mEntity.physId);
            JPH::Quat shipRot = bodyInterface->GetRotation(mEntity.physId);
            JPH::Vec3 shipVelocity = bodyInterface->GetLinearVelocity(mEntity.physId);

            JPH::Vec3 localForward = -JPH::Vec3::sAxisZ();
            JPH::Vec3 globalForwardDirection = shipRot * localForward;

            Types::PhysPose projectilePose{shipPos + JPH::RVec3(globalForwardDirection) * (0.5f + bulletRadius + 0.1f), shipRot};

            auto& bullet = mWorldManager.createSphere(
                Types::Entity::Type::cBullet,
                projectilePose, bulletRadius, bulletMass, true
            );

            JPH::Vec3 projectileImpulse = shipVelocity + (globalForwardDirection * bulletMass * 100.0f);
            bodyInterface->AddImpulse(bullet.physId, projectileImpulse);

            {
                JPH::BodyLockWrite lock(mWorldManager.getPhysicsSystem()->GetBodyLockInterfaceNoLock(), mEntity.physId);
                if (lock.Succeeded())
                {
                    JPH::Body &body = lock.GetBody();

                    if (body.IsDynamic())
                    {
                        JPH::MotionProperties* motionProperties = body.GetMotionProperties();
                        auto mass = motionProperties->GetInverseMass();
                        mass = 1.0f / mass;
                        mass -= bulletMass;
                        mass = 1.0f / mass;
                        motionProperties->ScaleToMass(1.0f / mass);
                    }
                }
            }

            bodyInterface->AddImpulse(mEntity.physId, -projectileImpulse);
#ifdef MAXDOF_CLIENT_BUILD
            mWorldManager.CreateSound(projectilePose.position, Game::World::Engine::Audio::Sounds::cLaunch);
#endif
        }
    }

    Types::Entity& Ship::createShipEntity()
    {
        return mWorldManager.createSphere(
            Types::Entity::Type::cShip,
            {
                .position = JPH::RVec3{0.0, 0.0, 0.0},
                .orientation = JPH::Quat{0.0f, 0.0f, 0.0f, 1.0f}.Normalized()
            }
            , 0.5f, 1000.0f, true
        );
    }
}
