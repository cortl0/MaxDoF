// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/World/Engine/ContactListener.h"
#include "Common/World/Engine/Manager.h"
#include "Common/World/GameLogic/TurretSystem.h"
#include "Common/World/Ships/Ship.h"

namespace MaxDoF::Common::World::GameLogic
{
    class BattleLogic
    {
        World::Engine::Manager& mWorldManager;
        World::Engine::MyContactListener mMyContactListener;
        TurretSystem mTurretSystem;
        Ships::Ship* mShipPtr{ nullptr };

    public:
        BattleLogic(World::Engine::Manager&);
        ~BattleLogic();
#ifdef MAXDOF_CLIENT_BUILD
        void CreateSound(
            uint64_t userData,
            const JPH::RVec3& contactPoint,
            const JPH::Vec3& contactNormal,
            const JPH::BodyID& bodyId,
            const JPH::RVec3& shipPos
        );
#endif
        World::Engine::MyContactListener& GetMyContactListener(){ return mMyContactListener; }
        TurretSystem& GetTurretSystem() noexcept { return mTurretSystem; }
        void SetShip(Ships::Ship* ship) noexcept { mShipPtr = ship; }
        void Update(float timeSinceLast);
    };
}
