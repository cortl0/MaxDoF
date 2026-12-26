// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Scenes/CalibrationScene.h"

namespace MaxDoF::Common::World::Scenes
{
    CalibrationScene::CalibrationScene(World::Engine::Manager& worldManager)
        : Scene(worldManager)
    {
    }

    CalibrationScene::~CalibrationScene() = default;

    void CalibrationScene::CreateScene()
    {
        mWorldManager.getPhysicsSystem()->SetContactListener(&mBattleLogic.GetMyContactListener());

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mShip = std::make_unique<Ships::Ship>(mWorldManager, 0, 0);
        mBattleLogic.SetShip(mShip.get());
    }
}
