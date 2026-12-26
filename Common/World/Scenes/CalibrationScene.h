// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/World/Scenes/Scene.h"

namespace MaxDoF::Common::World::Scenes
{
    class CalibrationScene final : public Scene
    {
    public:
        explicit CalibrationScene(World::Engine::Manager& worldManager);
        ~CalibrationScene() override;

        void CreateScene() override;
        const char* GetObjectivesLocalizationKey() const noexcept override
        {
            return "help.scene.calibration";
        }
    };
}
