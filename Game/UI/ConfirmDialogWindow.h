// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <string>

#include "Game/System/Localization/LocalizationManager.h"
#include "Game/UI/Menu/ImGuiMenuRenderer.h"

namespace MaxDoF::Game::UI
{
    class ConfirmDialogWindow
    {
    public:
        enum class Result
        {
            None,
            Yes,
            No
        };

        static Result Render
        (
            Menu::ImGuiMenuRenderer& renderer,
            const System::Localization::LocalizationManager& loc,
            const std::string& promptText,
            float deltaTime
        );
    };
}
