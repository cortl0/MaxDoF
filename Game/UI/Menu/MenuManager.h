// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <functional>

#include "Common/Types/QuestConfig.h"
#include "Game/System/Localization/LocalizationManager.h"
#include "Game/System/Settings/SettingsManager.h"
#include "Game/UI/Menu/IMenuRenderer.h"

namespace MaxDoF::Game::UI::Menu
{
    enum class SceneSelection
    {
        QuestScene       = 0,
        RaceScene        = 1,
        TestScene        = 2,
        CalibrationScene = 3
    };

    class MenuManager
    {
    public:
        enum class Screen
        {
            Main,
            QuestSetup,
            Settings,
            AudioSettings
        };

        struct Callbacks
        {
            std::function<void( SceneSelection, const Common::Types::QuestConfig& )> onStartScene;
            std::function<void()> onExitApplication;
            std::function<void( float reflectionBoost, bool fullReflectionHrtf )> onAudioSettingsChanged;
            std::function<void( float sensitivity )> onMouseSensitivityChanged;
        };

    private:
        IMenuRenderer &mRenderer;
        System::Localization::LocalizationManager &mLocalization;
        System::Settings::SettingsManager &mSettings;
        Callbacks mCallbacks;
        Screen mCurrentScreen{ Screen::Main };

        Common::Types::QuestConfig mQuestConfig{};
        float mReflectionBoost{ 2.0f };
        bool mFullReflectionHrtf{ false };
        float mMouseSensitivity{ 1.0f };

        void renderMainScreen();
        void renderQuestSetupScreen();
        void renderSettingsScreen();
        void renderAudioSettingsScreen();

    public:
        MenuManager(
            IMenuRenderer &renderer,
            System::Localization::LocalizationManager &localization,
            System::Settings::SettingsManager &settings,
            Callbacks callbacks
        );

        void resetToMain() noexcept { mCurrentScreen = Screen::Main; }
        bool handleEscape();
        void render( float deltaTime );
    };
}
