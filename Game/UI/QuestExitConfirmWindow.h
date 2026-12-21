// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Game/System/Localization/LocalizationManager.h"
#include "Game/UI/Menu/ImGuiMenuRenderer.h"

namespace MaxDoF::Game::UI
{
    class QuestExitConfirmWindow
    {
    public:
        enum class Action
        {
            None,
            ConfirmExit,
            Cancel
        };

        static Action Render
        (
            Menu::ImGuiMenuRenderer& renderer,
            const System::Localization::LocalizationManager& loc,
            float deltaTime
        );
    };
}
