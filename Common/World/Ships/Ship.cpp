// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Ships/Ship.h"

#include <algorithm>

#ifdef MAXDOF_CLIENT_BUILD
#include <OgreItem.h>
#include <OgreWindow.h>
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
        mLight = mSceneMgr->createLight();
        mLight->setType(Ogre::Light::LT_SPOTLIGHT);
        mLight->setPowerScale(25.0f);
        constexpr float lightRadius = 500.0f;
        mLight->setAttenuation(lightRadius, 1.0f, 0.0f, 0.01f);
        mLight->setSpotlightRange(Ogre::Degree(0), Ogre::Degree(70));
        mLightNode->attachObject(mLight);
#endif
    }

    Ship::~Ship()
    {
#ifdef MAXDOF_CLIENT_BUILD
        auto* sceneManager = mWorldManager.getGraphics().getGraphicsSystem()->getSceneManager();
        if (mLightNode && mLight)
        {
            mLightNode->detachObject(mLight);
        }
        if (mLight && sceneManager)
        {
            sceneManager->destroyLight(mLight);
            mLight = nullptr;
        }
        if (mLightNode)
        {
            mWorldManager.getGraphics().destroyNodeRecursively(mLightNode);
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
        (void) timeSinceLastFrame;
        mDashboard.update(telemetry);

        JPH::Vec3 localForward{mControllerData.moveDir.x, mControllerData.moveDir.y, mControllerData.moveDir.z};
        if (localForward.LengthSq() > 1e-6f)
        {
            localForward = localForward.Normalized();
            mWorldManager.CreateSound(-JPH::RVec3(localForward) * 0.5f, Game::World::Engine::Audio::Sounds::cShipEngine);
        }
        else
        {
            mWorldManager.CreateSound(JPH::RVec3::sZero(), Game::World::Engine::Audio::Sounds::cShipEngine);
        }

        HandleEquipmentInput(mControllerData);
        UpdateTargetHighlight();
    }
#endif
    void Ship::CreateBullet(float timeSinceLast, bool needCreate)
    {
        if (mFireCooldown > 0.0f)
            mFireCooldown -= timeSinceLast;

        if (!needCreate || mFireCooldown > 0.0f)
            return;

        if (!mWorldManager.PhysicsHavePlace())
            return;

        JPH::BodyInterface* bodyInterface = mWorldManager.getBodyInterface();
        const JPH::RVec3 shipPos = bodyInterface->GetPosition(mEntity.physId);
        const JPH::Quat shipRot = bodyInterface->GetRotation(mEntity.physId);
        const JPH::Vec3 shipVelocity = bodyInterface->GetLinearVelocity(mEntity.physId);
        const JPH::Vec3 globalForwardDirection = shipRot * (-JPH::Vec3::sAxisZ());

        float projectileMass = 1.0f;
        JPH::Vec3 projectileImpulse = JPH::Vec3::sZero();
        JPH::RVec3 spawnPos = shipPos;

        if (mBuoyMode)
        {
#ifdef MAXDOF_CLIENT_BUILD
            if (mNumBuoys <= 0)
                return;

            constexpr float cBuoyMass = 5.0f;
            constexpr float cBuoyRadius = 0.25f;
            constexpr float cBuoySpeed = 40.0f;

            --mNumBuoys;
            mFireCooldown = 0.25f;
            projectileMass = cBuoyMass;
            spawnPos = shipPos + JPH::RVec3(globalForwardDirection) * (0.5f + cBuoyRadius + 0.15f);

            auto& buoyEntity = mWorldManager.createBuoy(
                Types::PhysPose{spawnPos, shipRot},
                mSelectedBuoyColor,
                cBuoyRadius,
                cBuoyMass,
                false
            );

            projectileImpulse = shipVelocity + (globalForwardDirection * cBuoyMass * cBuoySpeed);
            bodyInterface->AddImpulse(buoyEntity.physId, projectileImpulse);
#else
            return;
#endif
        }
        else
        {
            if (mNumBullets <= 0)
                return;

            constexpr float cBulletMass = 1.0f;
            constexpr float cBulletRadius = 0.1f;

            --mNumBullets;
            mFireCooldown = 0.1f;
            projectileMass = cBulletMass;
            spawnPos = shipPos + JPH::RVec3(globalForwardDirection) * (0.5f + cBulletRadius + 0.1f);

            auto& bullet = mWorldManager.createSphere(
                Types::Entity::Type::cBullet,
                Types::PhysPose{spawnPos, shipRot},
                cBulletRadius,
                cBulletMass,
                true
            );

            projectileImpulse = shipVelocity + (globalForwardDirection * cBulletMass * 100.0f);
            bodyInterface->AddImpulse(bullet.physId, projectileImpulse);
        }

        {
            JPH::BodyLockWrite lock(mWorldManager.getPhysicsSystem()->GetBodyLockInterfaceNoLock(), mEntity.physId);
            if (lock.Succeeded())
            {
                JPH::Body& body = lock.GetBody();
                if (body.IsDynamic())
                {
                    JPH::MotionProperties* motionProperties = body.GetMotionProperties();
                    float mass = 1.0f / motionProperties->GetInverseMass();
                    mass = std::max(100.0f, mass - projectileMass);
                    motionProperties->ScaleToMass(mass);
                }
            }
        }

        bodyInterface->AddImpulse(mEntity.physId, -projectileImpulse);
#ifdef MAXDOF_CLIENT_BUILD
        mWorldManager.CreateSound(spawnPos, Game::World::Engine::Audio::Sounds::cLaunch);
#endif
    }

    Types::Entity& Ship::createShipEntity()
    {
        constexpr float cBaseShipMass = 1000.0f;
        constexpr float cBuoyMass = 5.0f;
        return mWorldManager.createSphere(
            Types::Entity::Type::cShip,
            {
                .position = JPH::RVec3{0.0, 0.0, 0.0},
                .orientation = JPH::Quat{0.0f, 0.0f, 0.0f, 1.0f}.Normalized()
            },
            0.5f,
            cBaseShipMass + static_cast<float>(mNumBuoys) * cBuoyMass,
            true
        );
    }

#ifdef MAXDOF_CLIENT_BUILD
    void Ship::HandleEquipmentInput(const Game::World::Ships::ControllerData& data)
    {
        if (data.selectPrimaryWeaponTriggered)
        {
            mBuoyMode = false;
        }

        if (data.selectOrCycleBuoyTriggered)
        {
            if (!mBuoyMode)
            {
                mBuoyMode = true;
            }
            else
            {
                switch (mSelectedBuoyColor)
                {
                    case Types::BuoyColor::Blue:  mSelectedBuoyColor = Types::BuoyColor::Green; break;
                    case Types::BuoyColor::Green: mSelectedBuoyColor = Types::BuoyColor::Red;   break;
                    default:                      mSelectedBuoyColor = Types::BuoyColor::Blue;  break;
                }
            }
        }

        if (data.interactTriggered && mTargetedInteractable.has_value())
        {
            const JPH::uint32 targetIdx = mTargetedInteractable.value();
            if (auto* item = mWorldManager.getInteractable(targetIdx))
            {
                if (std::holds_alternative<Types::ReceiverData>(item->payload))
                {
                    if (mHasArtifact)
                        LaunchArtifact();
                    return;
                }

                float pickedMass = 0.0f;
                bool picked = false;

                if (const auto* buoy = std::get_if<Types::BuoyData>(&item->payload))
                {
                    pickedMass = buoy->mass;
                    ++mNumBuoys;
                    picked = true;
                }
                else if (const auto* artifact = std::get_if<Types::ArtifactData>(&item->payload))
                {
                    if (!mHasArtifact)
                    {
                        pickedMass = artifact->mass;
                        mHasArtifact = true;
                        mCarriedArtifactRadius = artifact->radius;
                        mCarriedArtifactMass = artifact->mass;
                        mCarriedArtifactValue = artifact->value;
                        picked = true;
                    }
                }

                if (picked)
                {
                    mWorldManager.destroyEntity(targetIdx);
                    mTargetedInteractable.reset();

                    JPH::BodyLockWrite lock(mWorldManager.getPhysicsSystem()->GetBodyLockInterfaceNoLock(), mEntity.physId);
                    if (lock.Succeeded())
                    {
                        JPH::Body& body = lock.GetBody();
                        if (body.IsDynamic())
                        {
                            JPH::MotionProperties* motionProperties = body.GetMotionProperties();
                            const float mass = (1.0f / motionProperties->GetInverseMass()) + pickedMass;
                            motionProperties->ScaleToMass(mass);
                        }
                    }
                }
            }
        }
    }
#endif

#ifdef MAXDOF_CLIENT_BUILD
    void Ship::LaunchArtifact()
    {
        if (!mHasArtifact || !mWorldManager.PhysicsHavePlace())
            return;
        JPH::BodyInterface* bodyInterface = mWorldManager.getBodyInterface();
        const JPH::RVec3 shipPos = bodyInterface->GetPosition(mEntity.physId);
        const JPH::Quat shipRot = bodyInterface->GetRotation(mEntity.physId);
        const JPH::Vec3 shipVelocity = bodyInterface->GetLinearVelocity(mEntity.physId);
        const JPH::Vec3 globalForwardDirection = shipRot * (-JPH::Vec3::sAxisZ());
        constexpr float cArtifactThrowSpeed = 25.0f;
        const JPH::RVec3 spawnPos = shipPos + JPH::RVec3(globalForwardDirection) * (0.5f + mCarriedArtifactRadius + 0.15f);
        auto& artifactEntity = mWorldManager.createArtifact
        (
            Types::PhysPose{spawnPos, shipRot},
            mCarriedArtifactRadius,
            mCarriedArtifactMass,
            mCarriedArtifactValue,
            false
        );
        const JPH::Vec3 throwImpulse = shipVelocity + (globalForwardDirection * mCarriedArtifactMass * cArtifactThrowSpeed);
        bodyInterface->AddImpulse(artifactEntity.physId, throwImpulse);
        bodyInterface->AddImpulse(mEntity.physId, -throwImpulse);
        JPH::BodyLockWrite lock(mWorldManager.getPhysicsSystem()->GetBodyLockInterfaceNoLock(), mEntity.physId);
        if (lock.Succeeded())
        {
            JPH::Body& body = lock.GetBody();
            if (body.IsDynamic())
            {
                JPH::MotionProperties* motionProperties = body.GetMotionProperties();
                float mass = 1.0f / motionProperties->GetInverseMass();
                mass = std::max(100.0f, mass - mCarriedArtifactMass);
                motionProperties->ScaleToMass(mass);
            }
        }
        mHasArtifact = false;
        mWorldManager.CreateSound(spawnPos, Game::World::Engine::Audio::Sounds::cLaunch);
    }
#endif

    void Ship::UpdateTargetHighlight()
    {
#ifdef MAXDOF_CLIENT_BUILD
        constexpr double cInteractRange = 6.0;
        auto* bodyInterface = mWorldManager.getBodyInterface();
        const JPH::RVec3 shipPos = bodyInterface->GetPosition(mEntity.physId);
        const JPH::Quat shipRot = bodyInterface->GetRotation(mEntity.physId);
        const JPH::Vec3 forward = shipRot * (-JPH::Vec3::sAxisZ());

        mTargetedInteractable = mWorldManager.rayCastInteractable(shipPos, forward, cInteractRange);

        auto& textOverlay = mWorldManager.getGraphics().getTextOverlayManager();
        Ogre::String hint;
        bool showBrackets = false;
        float screenCenterX = 0.0f;
        float screenCenterY = 0.0f;
        float halfBoxPx = 16.0f;

        if (mTargetedInteractable.has_value())
        {
            if (const auto* item = mWorldManager.getInteractable(mTargetedInteractable.value()))
            {
                float targetRadius = 0.0f;
                bool hasTargetVisual = false;

                if (const auto* buoy = std::get_if<Types::BuoyData>(&item->payload))
                {
                    const char* colorName = "Blue";
                    switch (buoy->color)
                    {
                        case Types::BuoyColor::Red:    colorName = "Red";    break;
                        case Types::BuoyColor::Blue:   colorName = "Blue";   break;
                        case Types::BuoyColor::Green:  colorName = "Green";  break;
                        case Types::BuoyColor::Yellow: colorName = "Yellow"; break;
                        case Types::BuoyColor::Cyan:   colorName = "Cyan";   break;
                    }
                    hint = Ogre::String("[F] Pick up buoy (") + colorName + ")";
                    targetRadius = buoy->radius;
                    hasTargetVisual = true;
                }
                else if (const auto* artifact = std::get_if<Types::ArtifactData>(&item->payload))
                {
                    hint = "[F] Pick up artifact";
                    targetRadius = artifact->radius;
                    hasTargetVisual = true;
                }
                else if (const auto* receiver = std::get_if<Types::ReceiverData>(&item->payload))
                {
                    if (mHasArtifact)
                        hint = "[F] Deliver artifact";
                    targetRadius = receiver->halfExtent * 1.414f;
                    hasTargetVisual = true;
                }

                if (hasTargetVisual)
                {
                    auto* gfxSys = mWorldManager.getGraphics().getGraphicsSystem();
                    auto* camera = gfxSys ? gfxSys->getCamera() : nullptr;
                    auto* window = gfxSys ? gfxSys->getRenderWindow() : nullptr;

                    if (camera && window && window->getHeight() > 0)
                    {
                        const JPH::RVec3 targetWorldPos = bodyInterface->GetPosition(item->physId);
                        const JPH::Vec3 camSpaceJph = shipRot.Inversed() * JPH::Vec3(targetWorldPos - shipPos);
                        const Ogre::Vector4 viewPos(camSpaceJph.GetX(), camSpaceJph.GetY(), camSpaceJph.GetZ(), 1.0f);
                        const Ogre::Matrix4 projMat = camera->getProjectionMatrix();

                        const float depth = -viewPos.z;
                        if (depth > 0.05f)
                        {
                            const Ogre::Vector4 clipPos = projMat * viewPos;
                            if (clipPos.w > 1e-5f)
                            {
                                const float ndcX = clipPos.x / clipPos.w;
                                const float ndcY = clipPos.y / clipPos.w;

                                const float winW = static_cast<float>(window->getWidth());
                                const float winH = static_cast<float>(window->getHeight());

                                screenCenterX = (ndcX * 0.5f + 0.5f) * winW;
                                screenCenterY = (-ndcY * 0.5f + 0.5f) * winH;

                                const float radiusPx = (targetRadius / depth) * projMat[1][1] * (winH * 0.5f);
                                halfBoxPx = std::max(14.0f, radiusPx + 6.0f);
                                showBrackets = true;
                            }
                        }
                    }
                }
            }
        }

        textOverlay.setInteractHint(hint);
        textOverlay.setTargetBrackets(showBrackets, screenCenterX, screenCenterY, halfBoxPx);
#endif
    }
}
