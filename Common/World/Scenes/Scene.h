// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/World/GameLogic/BattleLogic.h"
#include "Common/World/Ships/Ship.h"
#include "Common/World/Engine/Manager.h"

namespace MaxDoF::Common::World::Scenes
{
    class Scene
    {
    protected:
        World::Engine::Manager& mWorldManager;
        std::unique_ptr<Ships::Ship> mShip;
        GameLogic::BattleLogic mBattleLogic;

        void createBoxes(JPH::RVec3 offset);

    public:
        Scene(World::Engine::Manager&);
        virtual ~Scene();

        virtual void CreateScene() = 0;
        virtual const char* GetObjectivesLocalizationKey() const noexcept { return "help.scene.test"; }
        Ships::Ship& GetShip() { return *mShip; }
        virtual void Update(float timeSinceLast);
    };
}
