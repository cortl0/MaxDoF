// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/GameLogic/BattleLogic.h"
#include "Common/Types/LevelGraph.h"

namespace MaxDoF::Common::World::GameLogic
{
    BattleLogic::BattleLogic(World::Engine::Manager& worldManager) : mWorldManager(worldManager)
    {
    }

    BattleLogic::~BattleLogic()
    {
    }

    bool BulletWith(const Types::Entity::Type type)
    {
        return !(
            type == Types::Entity::Type::cAsteroid ||
            type == Types::Entity::Type::cShip
        );
    }

#ifdef MAXDOF_CLIENT_BUILD
    void BattleLogic::CreateSound(uint64_t userData, const JPH::RVec3& contactPoint, const JPH::BodyID& bodyId)
    {
        if(static_cast<Types::Entity::Type>(userData) == Types::Entity::Type::cBullet)
        {
            // Берем точку контакта и слегка (на 0.25 м) сдвигаем обратно по траектории пули,
            // чтобы источник гарантированно был перед стеной, а не внутри полигона!
            JPH::Vec3 vel = mWorldManager.getBodyInterface()->GetLinearVelocity(bodyId);
            JPH::RVec3 safePos = contactPoint;
            if (vel.LengthSq() > 1e-4f)
                safePos -= JPH::RVec3(vel.Normalized() * 0.25f);

            mWorldManager.CreateSound(safePos, Game::World::Engine::Audio::Sounds::cExplosion);
            return;
        }

        if(static_cast<Types::Entity::Type>(userData) == Types::Entity::Type::cShip)
        {
            auto position = (contactPoint + mWorldManager.getBodyInterface()->GetPosition(bodyId)) / 2.0f;
            mWorldManager.CreateSound(position, Game::World::Engine::Audio::Sounds::cBarrel);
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

    void BattleLogic::Update()
    {
        std::vector<JPH::uint32> explodedBullets;

        for(auto& contact : mMyContactListener.FlushContacts())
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
                CreateSound(contact.userData1, contact.contactPoint, contact.body1);
                if (type1 == Types::Entity::Type::cBullet)
                    explodedBullets.push_back(index1);
            }

            if (!bullet2AlreadyExploded)
            {
                CreateSound(contact.userData2, contact.contactPoint, contact.body2);
                if (type2 == Types::Entity::Type::cBullet)
                    explodedBullets.push_back(index2);
            }
#endif
            if(needDestroy.first)
                mWorldManager.destroyEntity(index1);

            if(needDestroy.second)
                mWorldManager.destroyEntity(index2);
        }
    }
}
