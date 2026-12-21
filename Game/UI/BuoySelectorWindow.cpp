// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/BuoySelectorWindow.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include <imgui.h>

#include "Game/UI/UiScale.h"

namespace MaxDoF::Game::UI
{
    namespace
    {
        ImVec4 BuoyColorToImVec4(Common::Types::BuoyColor color) noexcept
        {
            using Common::Types::BuoyColor;
            switch (color)
            {
                case BuoyColor::Red:    return ImVec4(1.00f, 0.20f, 0.20f, 1.0f);
                case BuoyColor::Blue:   return ImVec4(0.20f, 0.55f, 1.00f, 1.0f);
                case BuoyColor::Green:  return ImVec4(0.20f, 1.00f, 0.30f, 1.0f);
                case BuoyColor::Yellow: return ImVec4(1.00f, 0.90f, 0.15f, 1.0f);
                case BuoyColor::Cyan:   return ImVec4(0.15f, 1.00f, 0.95f, 1.0f);
            }
            return ImVec4(0.20f, 0.55f, 1.00f, 1.0f);
        }

        const char* BuoyStateToKey(Common::Types::BuoyState state) noexcept
        {
            using Common::Types::BuoyState;
            switch (state)
            {
                case BuoyState::InHold:   return "buoy.state.in_hold";
                case BuoyState::Armed:    return "buoy.state.armed";
                case BuoyState::Deployed: return "buoy.state.deployed";
            }
            return "buoy.state.in_hold";
        }
    }

    BuoySelectorWindow::RenderResult BuoySelectorWindow::Render
    (
        Menu::ImGuiMenuRenderer& renderer,
        Common::World::Engine::BuoyRegistry& registry,
        const System::Localization::LocalizationManager& loc,
        float deltaTime
    )
    {
        RenderResult result{};
        const uint32_t totalBuoys = static_cast<uint32_t>(registry.GetTotalCount());
        if (totalBuoys == 0)
            return result;

        mSelectedNumber = std::clamp(mSelectedNumber, 1u, totalBuoys);

        renderer.setActive(true);
        renderer.beginFrame(deltaTime);

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float screenHeight = viewport ? viewport->Size.y : UiScale::cReferenceHeight;
        const float uiScale = UiScale::GetScale(screenHeight);

        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(680.0f * uiScale, 195.0f * uiScale), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.95f);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * uiScale, 14.0f * uiScale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * uiScale, 10.0f * uiScale));

        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoTitleBar;

        if (ImGui::Begin("MaxDoF_BuoyControlPanel", nullptr, flags))
        {
            bool playBearing = registry.IsPlayBearingEnabled();
            if (ImGui::Checkbox(loc.get("buoy.play_bearing").c_str(), &playBearing))
                registry.SetPlayBearingEnabled(playBearing);

            ImGui::SameLine();
            const auto activeBearing = registry.GetActiveBearingBuoyNumber();
            if (activeBearing.has_value())
            {
                const auto* activeRec = registry.FindByNumber(activeBearing.value());
                const std::string fmt = "  |  " + loc.get("buoy.active_bearing");
                ImGui::TextDisabled(
                    fmt.c_str(),
                    activeBearing.value(),
                    activeRec ? activeRec->name.c_str() : ""
                );
            }
            else
            {
                const std::string noneText = "  |  " + loc.get("buoy.active_none");
                ImGui::TextDisabled("%s", noneText.c_str());
            }

            ImGui::Separator();

            if (auto* record = registry.FindByNumber(mSelectedNumber))
            {
                const bool canEditAndArm = (record->state == Common::Types::BuoyState::InHold ||
                                            record->state == Common::Types::BuoyState::Armed);
                const bool isDeployed    = (record->state == Common::Types::BuoyState::Deployed);

                if (ImGui::Button("<", ImVec2(32.0f * uiScale, 0.0f)))
                    mSelectedNumber = (mSelectedNumber > 1) ? (mSelectedNumber - 1) : totalBuoys;

                ImGui::SameLine();
                const float boxWidth = 72.0f * uiScale;
                char numStr[16];
                std::snprintf(numStr, sizeof(numStr), "%u", mSelectedNumber);
                const float textWidth = ImGui::CalcTextSize(numStr).x;
                const float padRight = 8.0f * uiScale;
                const float padLeft = std::max(4.0f * uiScale, boxWidth - textWidth - padRight);

                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(padLeft, ImGui::GetStyle().FramePadding.y));
                ImGui::SetNextItemWidth(boxWidth);
                int numInput = static_cast<int>(mSelectedNumber);
                if (ImGui::InputInt("##BuoyNumberInput", &numInput, 0, 0, ImGuiInputTextFlags_CharsDecimal))
                {
                    if (numInput >= 1 && numInput <= static_cast<int>(totalBuoys))
                        mSelectedNumber = static_cast<uint32_t>(numInput);
                }
                ImGui::PopStyleVar();

                ImGui::SameLine();
                if (ImGui::Button(">", ImVec2(32.0f * uiScale, 0.0f)))
                    mSelectedNumber = (mSelectedNumber < totalBuoys) ? (mSelectedNumber + 1) : 1;

                ImGui::SameLine();
                ImGui::BeginDisabled(!canEditAndArm);
                char nameBuf[64]{};
                std::strncpy(nameBuf, record->name.c_str(), sizeof(nameBuf) - 1);
                ImGui::SetNextItemWidth(220.0f * uiScale);
                if (ImGui::InputText("##BuoyNameInput", nameBuf, sizeof(nameBuf)))
                    record->name = nameBuf;

                ImGui::SameLine();
                const float swatchSize = ImGui::GetFrameHeight();
                if (ImGui::ColorButton(
                        "##BuoyColorBtn",
                        BuoyColorToImVec4(record->color),
                        ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                        ImVec2(swatchSize, swatchSize)))
                {
                    registry.CycleColor(record->number);
                }

                ImGui::SameLine();
                if (ImGui::Button(loc.get("buoy.select_launch").c_str()))
                {
                    if (registry.ArmBuoy(record->number))
                    {
                        result.armedForLaunchNumber = record->number;
                        result.closeRequested = true;
                    }
                }
                ImGui::EndDisabled();

                ImGui::BeginDisabled(!isDeployed);
                if (ImGui::Button(loc.get("buoy.select_bearing").c_str()))
                {
                    registry.SelectForBearing(record->number);
                }
                ImGui::EndDisabled();

                ImGui::SameLine();
                ImGui::TextDisabled("[%s]", loc.get(BuoyStateToKey(record->state)).c_str());
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(2);

        renderer.endFrame();
        return result;
    }
}
