// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <imgui.h>

#include "Common/World/Scenes/CalibrationScene.h"
#include "Game/System/Localization/LocalizationManager.h"
#include "Game/UI/Menu/ImGuiMenuRenderer.h"

namespace MaxDoF::Game::UI
{
    class CalibrationWindow
    {
    public:
        void resetState() noexcept;

        void render
        (
            Menu::ImGuiMenuRenderer& renderer,
            Common::World::Scenes::CalibrationScene& scene,
            const System::Localization::LocalizationManager& loc,
            bool uiInteractiveMode,
            float deltaTimeSeconds
        );

    private:
        void renderTooltipWithDelay(const char* tooltipText, float deltaTimeSeconds);
        void renderHeaderControls
        (
            Common::World::Scenes::CalibrationScene& scene,
            const System::Localization::LocalizationManager& loc,
            float deltaTimeSeconds
        );
        void renderStepPrepareAndBalance
        (
            Common::World::Scenes::CalibrationScene& scene,
            const System::Localization::LocalizationManager& loc,
            float deltaTimeSeconds
        );
        void renderStepHorizontalAndHead
        (
            Common::World::Scenes::CalibrationScene& scene,
            const System::Localization::LocalizationManager& loc,
            float deltaTimeSeconds
        );
        void renderStepElevationAndFrontBack
        (
            Common::World::Scenes::CalibrationScene& scene,
            const System::Localization::LocalizationManager& loc,
            float deltaTimeSeconds
        );
        void renderStepTrials
        (
            Common::World::Scenes::CalibrationScene& scene,
            const System::Localization::LocalizationManager& loc,
            bool withEchoRoom,
            float deltaTimeSeconds
        );

        int mCurrentStep{ 0 };
        float mSignalTilt{ 0.0f };
        float mSignalSoftness{ 0.15f };
        float mSignalPulseRate{ 2.5f };
        float mSignalPulseDepth{ 0.35f };
        bool mShowCustomSignalEq{ false };
        float mCustomEqFreqHz{ 3500.0f };
        float mCustomEqGainDb{ 0.0f };
        float mCustomEqQ{ 2.0f };
        bool mSaveNotificationVisible{ false };
        float mSaveNotificationTimer{ 0.0f };

        ImGuiID mHoveredItemId{ 0 };
        float mHoveredDurationSeconds{ 0.0f };
    };
}
