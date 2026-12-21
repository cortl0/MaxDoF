// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstdint>

#include "Common/World/Engine/BuoyRegistry.h"
#include "Game/System/Localization/LocalizationManager.h"
#include "Game/UI/Menu/ImGuiMenuRenderer.h"

namespace MaxDoF::Game::UI
{
    class BuoySelectorWindow
    {
    public:
        struct RenderResult
        {
            bool closeRequested = false;
            std::optional<uint32_t> armedForLaunchNumber{};
        };

        void ResetSelection() noexcept { mSelectedNumber = 1; }

        RenderResult Render
        (
            Menu::ImGuiMenuRenderer& renderer,
            Common::World::Engine::BuoyRegistry& registry,
            const System::Localization::LocalizationManager& loc,
            float deltaTime
        );

    private:
        uint32_t mSelectedNumber{ 1 };
    };
}
