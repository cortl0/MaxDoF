// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/ConfirmDialogWindow.h"

#include <imgui.h>

namespace MaxDoF::Game::UI
{
    ConfirmDialogWindow::Result ConfirmDialogWindow::Render
    (
        Menu::ImGuiMenuRenderer& renderer,
        const System::Localization::LocalizationManager& loc,
        const std::string& promptText,
        float deltaTime
    )
    {
        Result result = Result::None;

        renderer.setActive(true);
        renderer.beginFrame(deltaTime);

        ImGui::SetNextWindowBgAlpha(0.88f);
        if (renderer.beginCenteredPanel("MaxDoF_ConfirmDialog", 380.0f, 0.0f))
        {
            renderer.titleText(promptText);
            renderer.spacing(16.0f);

            const float availWidth = ImGui::GetContentRegionAvail().x;
            const float spacing = ImGui::GetStyle().ItemSpacing.x;
            const float btnWidth = (availWidth - spacing) * 0.5f;

            if (ImGui::Button(loc.get("common.yes").c_str(), ImVec2(btnWidth, 0.0f)))
                result = Result::Yes;

            ImGui::SameLine();

            if (ImGui::Button(loc.get("common.no").c_str(), ImVec2(btnWidth, 0.0f)))
                result = Result::No;
        }
        renderer.endCenteredPanel();
        renderer.endFrame();

        return result;
    }
}
