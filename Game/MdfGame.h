// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <memory>

#include <SDL.h>
#include <OgrePrerequisites.h>
#include <OgreString.h>

#include "Common/Types/QuestConfig.h"
#include "Common/World/Scenes/Scene.h"
#include "Common/World/Engine/Manager.h"
#include "Game/Core/Graphics/MaxDoFGraphicsSystem.h"
#include "Game/System/Localization/LocalizationManager.h"
#include "Game/Core/Input/ControllerTranslator.h"
#include "Game/Core/Input/KeyboardController.h"
#include "Game/Core/Input/MouseController.h"
#include "Game/System/Settings/SettingsManager.h"
#include "Game/UI/BuoySelectorWindow.h"
#include "Game/UI/CalibrationWindow.h"
#include "Game/UI/ConfirmDialogWindow.h"
#include "Game/UI/TextOverlayManager.h"
#include "Game/UI/Menu/ImGuiMenuRenderer.h"
#include "Game/UI/Menu/MenuManager.h"
#include "Game/World/Ships/ShipController.h"

namespace MaxDoF::Game
{
    class MdfGame final
    {
        enum class GameState
        {
            Menu,
            InGame
        };

        GameState mState{ GameState::Menu };
        bool mQuitRequested{ false };
        bool mBuoySelectorOpen{ false };
        UI::BuoySelectorWindow mBuoySelectorWindow;
        bool mCalibrationUiOpen{ true };
        UI::CalibrationWindow mCalibrationWindow;
        UI::Menu::SceneSelection mCurrentSceneSelection{ UI::Menu::SceneSelection::QuestScene };
        bool mExitConfirmOpen{ false };
        float mMouseSensitivity{ 1.0f };
        bool mResetFrameTimer{ false };
        bool mIgnoreNextMouseMotion{ false };

        void connectControllerToShip();
        void startScene( UI::Menu::SceneSelection selection, const Common::Types::QuestConfig& questConfig = {} );
        void unloadScene();
        void keyPressed( const SDL_KeyboardEvent &arg );
        bool keyReleased( const SDL_KeyboardEvent &arg );
        void mouseMoved( const SDL_Event &arg );

    protected:
        Core::Graphics::MaxDoFGraphicsSystem *mGraphicsSystem{ nullptr };
        UI::TextOverlayManager mTextOverlayManager;
        const unsigned int mMaxBodiesLimit{ 1024 };
        Common::World::Engine::Manager mWorldManager;
        std::unique_ptr<World::Ships::ShipController> mShipController;
        Core::Input::ControllerTranslator mInputTranslator;
        Core::Input::MouseController mMouseController;
        Core::Input::KeyboardController mKeyboardController;
        std::unique_ptr<Common::World::Scenes::Scene> mScene;

        System::Settings::SettingsManager mSettingsManager;
        System::Localization::LocalizationManager mLocalizationManager;
        UI::Menu::ImGuiMenuRenderer mMenuRenderer;
        std::unique_ptr<UI::Menu::MenuManager> mMenuManager;

    public:
        explicit MdfGame();
        ~MdfGame();

        void _notifyGraphicsSystem( Core::Graphics::MaxDoFGraphicsSystem *graphicsSystem );
        bool consumeTimerReset() noexcept
        {
            const bool res = mResetFrameTimer;
            mResetFrameTimer = false;
            return res;
        }
        void initializeMenu();
        bool isQuitRequested() const noexcept { return mQuitRequested; }
        void setExitConfirmOpen( bool open );
        
        void setPhysicsFrequencyHz( int hz ) noexcept
        { mWorldManager.setPhysicsFrequencyHz( hz ); }
        
        void toggleBuoySelector();
        void update( float timeSinceLast );
        bool handleEvent( const SDL_Event &evt );
    };
}
