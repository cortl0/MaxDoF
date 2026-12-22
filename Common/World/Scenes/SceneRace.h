// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/World/Scenes/Scene.h"

namespace MaxDoF::Common::World::Scenes
{
    class SceneRace : public Scene
    {
    public:
        explicit SceneRace(World::Engine::Manager&);
        ~SceneRace() override;
        void CreateScene() override;
        const char* GetObjectivesLocalizationKey() const noexcept override { return "help.scene.race"; }
    };
}
