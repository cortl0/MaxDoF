// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/GameLogic/BattleLogic.h"
#include "Common/Types/LevelGraph.h"

#ifdef MAXDOF_CLIENT_BUILD
#include "Game/World/Engine/DisappearEffect.h"
#endif

namespace MaxDoF::Common::World::GameLogic
{
    BattleLogic::BattleLogic(World::Engine::Manager& worldManager) :
        mWorldManager(worldManager),
        mTurretSystem(worldManager)
    {
    }

    BattleLogic::~BattleLogic()
    {
        mTurretSystem.Clear();
    }

    bool BulletWith(const Types::Entity::Type type)
    {
        return
        !(
            type == Types::Entity::Type::cArtifact ||
            type == Types::Entity::Type::cAsteroid ||
            type == Types::Entity::Type::cMedkit ||
            type == Types::Entity::Type::cNavBuoy ||
            type == Types::Entity::Type::cReceiver ||
            type == Types::Entity::Type::cShip
        );
    }

#ifdef MAXDOF_CLIENT_BUILD
    void BattleLogic::CreateSound(
        uint64_t userData,
        const JPH::RVec3& contactPoint,
        const JPH::Vec3& contactNormal,
        const JPH::BodyID& bodyId,
        const JPH::RVec3& shipPos)
    {
        // Направляем перпендикуляр строго в ту полусферу от поверхности, где находится корабль
        JPH::Vec3 toShip = JPH::Vec3(shipPos - contactPoint);
        JPH::Vec3 outNormal = (contactNormal.Dot(toShip) >= 0.0f) ? contactNormal : -contactNormal;

        if (static_cast<Types::Entity::Type>(userData) == Types::Entity::Type::cBullet)
        {
            // Поднимаем точку взрыва от поверхности ровно на 0.25 метр вдоль перпендикуляра в сторону корабля
            constexpr float cExplosionSurfaceOffset = 0.25f;
            JPH::RVec3 safePos = contactPoint + JPH::RVec3(outNormal * cExplosionSurfaceOffset);

            mWorldManager.CreateSound(safePos, Game::World::Engine::Audio::Sounds::cExplosion);
            return;
        }

        if (static_cast<Types::Entity::Type>(userData) == Types::Entity::Type::cShip)
        {
            constexpr float cCollisionSurfaceOffset = 0.6f;
            JPH::RVec3 safePos = contactPoint + JPH::RVec3(outNormal * cCollisionSurfaceOffset);

            mWorldManager.CreateSound(safePos, Game::World::Engine::Audio::Sounds::cBarrel);
            return;
        }
    }
#endif

    std::pair<bool, bool> NeedDestroy(
        const Types::Entity::Type type1,
        const Types::Entity::Type type2
    )
    {
        if(type1 == Types::Entity::Type::cBullet)
        {
            return {true, BulletWith(type2)};
        }

        if(type2 == Types::Entity::Type::cBullet)
        {
            return {BulletWith(type1), true};
        }

        return {false, false};
    }

    void BattleLogic::Update(float timeSinceLast)
    {
        std::vector<JPH::uint32> explodedBullets;
#ifdef MAXDOF_CLIENT_BUILD
        JPH::RVec3 shipPos = mWorldManager.getBodyInterface()->GetPosition(mWorldManager.getShipBodyId());
#endif

        for (auto& contact : mMyContactListener.FlushContacts())
        {
            auto index1 = contact.body1.GetIndex();
            auto index2 = contact.body2.GetIndex();

            auto type1 = static_cast<Types::Entity::Type>(contact.userData1);
            auto type2 = static_cast<Types::Entity::Type>(contact.userData2);

            std::pair<bool, bool> needDestroy = NeedDestroy(type1, type2);

#ifdef MAXDOF_CLIENT_BUILD
            bool bullet1AlreadyExploded = (type1 == Types::Entity::Type::cBullet) &&
                (std::find(explodedBullets.begin(), explodedBullets.end(), index1) != explodedBullets.end());
            bool bullet2AlreadyExploded = (type2 == Types::Entity::Type::cBullet) &&
                (std::find(explodedBullets.begin(), explodedBullets.end(), index2) != explodedBullets.end());

            if (!bullet1AlreadyExploded)
            {
                CreateSound(contact.userData1, contact.contactPoint, contact.contactNormal, contact.body1, shipPos);
                if (type1 == Types::Entity::Type::cBullet)
                    explodedBullets.push_back(index1);
            }

            if (!bullet2AlreadyExploded)
            {
                CreateSound(contact.userData2, contact.contactPoint, contact.contactNormal, contact.body2, shipPos);
                if (type2 == Types::Entity::Type::cBullet)
                    explodedBullets.push_back(index2);
            }
#endif

            if (mShipPtr && (type1 == Types::Entity::Type::cShip || type2 == Types::Entity::Type::cShip))
            {
                const Types::Entity::Type otherType = (type1 == Types::Entity::Type::cShip) ? type2 : type1;
                if (otherType != Types::Entity::Type::cBullet &&
                    otherType != Types::Entity::Type::cNavBuoy &&
                    otherType != Types::Entity::Type::cArtifact)
                {
                    constexpr float cSafeImpactSpeed = 10.0f;
                    constexpr float cImpactDamageScale = 0.5f;
                    if (contact.impactSpeed > cSafeImpactSpeed)
                    {
                        const float impactDamage = (contact.impactSpeed - cSafeImpactSpeed) * cImpactDamageScale;
                        mShipPtr->applyDamage(impactDamage);
                    }
                }
            }

            auto tryAttachBuoy = [&](JPH::uint32 buoyIdx, Types::Entity::Type buoyType, Types::Entity::Type otherType)
            {
                if (buoyType != Types::Entity::Type::cNavBuoy || otherType != Types::Entity::Type::cAsteroid)
                    return;

                auto* interactable = mWorldManager.getInteractable(buoyIdx);
                if (!interactable)
                    return;

                auto* buoy = std::get_if<Types::BuoyData>(&interactable->payload);
                if (!buoy || buoy->attachedToWall)
                    return;

                buoy->attachedToWall = true;
                auto* bodyInterface = mWorldManager.getBodyInterface();
                bodyInterface->SetLinearAndAngularVelocity(interactable->physId, JPH::Vec3::sZero(), JPH::Vec3::sZero());
                bodyInterface->SetMotionType(interactable->physId, JPH::EMotionType::Static, JPH::EActivation::DontActivate);
            };

            tryAttachBuoy(index1, type1, type2);
            tryAttachBuoy(index2, type2, type1);

            auto checkArtifactDelivery = [&](JPH::uint32 artifactIdx, Types::Entity::Type tA, Types::Entity::Type tB)
            {
                if (tA == Types::Entity::Type::cArtifact && tB == Types::Entity::Type::cReceiver)
                {
                    mWorldManager.destroyEntity(artifactIdx);
            #ifdef MAXDOF_CLIENT_BUILD
                    mWorldManager.CreateSound(shipPos, Game::World::Engine::Audio::Sounds::cVictory);
                    mWorldManager.getGraphics().getTextOverlayManager().getEventChatLog().PushMessage(
                        mWorldManager.tr("chat.quest_complete"),
                        Ogre::ColourValue(0.35f, 1.0f, 0.45f, 1.0f),
                        30.0f
                    );
            #endif
                }
            };

            checkArtifactDelivery(index1, type1, type2);
            checkArtifactDelivery(index2, type2, type1);

#ifdef MAXDOF_CLIENT_BUILD
            if
            (
                (needDestroy.first && type1 == Types::Entity::Type::cBullet) ||
                (needDestroy.second && type2 == Types::Entity::Type::cBullet)
            )
            {
                const JPH::Vec3 toShip = JPH::Vec3(shipPos - contact.contactPoint);
                const JPH::Vec3 outNormal = (contact.contactNormal.Dot(toShip) >= 0.0f)
                    ? contact.contactNormal
                    : -contact.contactNormal;
                Game::World::Engine::DisappearEffect::spawn(mWorldManager, contact.contactPoint, outNormal);
            }
#endif

            if (needDestroy.first)
            {
                if (type1 == Types::Entity::Type::cTurret)
                    mTurretSystem.RemoveTurret(index1);
                mWorldManager.destroyEntity(index1);
            }

            if (needDestroy.second)
            {
                if (type2 == Types::Entity::Type::cTurret)
                    mTurretSystem.RemoveTurret(index2);
                mWorldManager.destroyEntity(index2);
            }
                if (mShipPtr &&
                    ((type1 == Types::Entity::Type::cBullet && type2 == Types::Entity::Type::cShip) ||
                    (type2 == Types::Entity::Type::cBullet && type1 == Types::Entity::Type::cShip)))
                {
                    mShipPtr->applyDamage(20.0f);
                }

        }

        if (!mShipPtr || mShipPtr->isAlive())
            mTurretSystem.Update(timeSinceLast);
    }
}
