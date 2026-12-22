// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/Types/QuestConfig.h"
#include "Common/World/Maps/TopologyGraph.h"
#include "Common/World/Scenes/Scene.h"

namespace MaxDoF::Common::World::Scenes
{
    static constexpr double mapHalfSize{150.0f};

    class SceneQuest : public Scene
    {
        Types::QuestConfig mConfig{};
        void spawnMissionObjectives(const Maps::GeneratedWorld& world);

    public:
        explicit SceneQuest
        (
            World::Engine::Manager&,
            const Types::QuestConfig& config = {}
        );
        ~SceneQuest() override;
        void createStaticLights();
        void CreateScene() override;
        const char* GetObjectivesLocalizationKey() const noexcept override { return "help.scene.quest"; }
    };
}
