// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <memory>

#include <SDL.h>
#include <OgrePrerequisites.h>
#include <OgreString.h>

#include "Common/World/Scenes/Scene.h"
#include "Common/World/Engine/Manager.h"
#include "Game/Core/MaxDoFGraphicsSystem.h"
#include "Game/Localization/LocalizationManager.h"
#include "Game/Input/ControllerTranslator.h"
#include "Game/Input/KeyboardController.h"
#include "Game/Input/MouseController.h"
#include "Game/Settings/SettingsManager.h"
#include "Game/UI/TextOverleyManager.h"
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

        void connectControllerToShip();
        void startScene( UI::Menu::SceneSelection selection );
        void unloadScene();

        void keyPressed( const SDL_KeyboardEvent &arg );
        bool keyReleased( const SDL_KeyboardEvent &arg );
        void mouseMoved( const SDL_Event &arg );

    protected:
        Core::MaxDoFGraphicsSystem *mGraphicsSystem{ nullptr };
        UI::TextOverleyManager mTextOverleyManager;
        const unsigned int mMaxBodiesLimit{ 1024 };
        Common::World::Engine::Manager mWorldManager;
        std::unique_ptr<World::Ships::ShipController> mShipController;
        Input::ControllerTranslator mInputTranslator;
        Input::MouseController mMouseController;
        Input::KeyboardController mKeyboardController;
        std::unique_ptr<Common::World::Scenes::Scene> mScene;

        Settings::SettingsManager mSettingsManager;
        Localization::LocalizationManager mLocalizationManager;
        UI::Menu::ImGuiMenuRenderer mMenuRenderer;
        std::unique_ptr<UI::Menu::MenuManager> mMenuManager;

    public:
        explicit MdfGame( const Ogre::String &helpDescription );
        ~MdfGame();

        void _notifyGraphicsSystem( Core::MaxDoFGraphicsSystem *graphicsSystem );
        void initializeMenu();
        bool isQuitRequested() const noexcept { return mQuitRequested; }
        void update( float timeSinceLast );
        bool handleEvent( const SDL_Event &evt );
    };
}
