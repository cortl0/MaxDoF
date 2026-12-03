// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/Menu/MenuManager.h"

namespace MaxDoF::Game::UI::Menu
{
    MenuManager::MenuManager(
        IMenuRenderer &renderer,
        System::Localization::LocalizationManager &localization,
        System::Settings::SettingsManager &settings,
        Callbacks callbacks )
        : mRenderer( renderer )
        , mLocalization( localization )
        , mSettings( settings )
        , mCallbacks( std::move( callbacks ) )
    {
    }

    bool MenuManager::handleEscape()
    {
        if( mCurrentScreen == Screen::Settings )
        {
            mCurrentScreen = Screen::Main;
            return false;
        }
        return true; // В главном меню ESC означает выход из приложения
    }

    void MenuManager::render( float deltaTime )
    {
        mRenderer.beginFrame( deltaTime );

        if( mCurrentScreen == Screen::Main )
            renderMainScreen();
        else
            renderSettingsScreen();

        mRenderer.endFrame();
    }

    void MenuManager::renderMainScreen()
    {
        if( mRenderer.beginCenteredPanel( "MaxDoF_MainMenu", 360.0f, 320.0f ) )
        {
            mRenderer.titleText( "MaxDoF" );
            mRenderer.spacing( 16.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_test" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::TestScene );
            }

            mRenderer.spacing( 6.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_race" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::RaceScene );
            }

            mRenderer.spacing( 14.0f );

            if( mRenderer.button( mLocalization.get( "menu.settings" ) ) )
            {
                mCurrentScreen = Screen::Settings;
            }

            mRenderer.spacing( 6.0f );

            if( mRenderer.button( mLocalization.get( "menu.exit" ) ) )
            {
                if( mCallbacks.onExitApplication )
                    mCallbacks.onExitApplication();
            }
        }
        mRenderer.endCenteredPanel();
    }

    void MenuManager::renderSettingsScreen()
    {
        if( mRenderer.beginCenteredPanel( "MaxDoF_SettingsMenu", 380.0f, 240.0f ) )
        {
            mRenderer.titleText( mLocalization.get( "settings.title" ) );
            mRenderer.spacing( 16.0f );
            const auto &langs = mLocalization.getAvailableLanguages();
            std::vector<std::string> displayNames;
            displayNames.reserve( langs.size() );

            int currentIndex = 0;
            for( int i = 0; i < static_cast<int>( langs.size() ); ++i )
            {
                displayNames.push_back( langs[i].displayName );
                if( langs[i].code == mLocalization.getCurrentLanguageCode() )
                    currentIndex = i;
            }

            if( mRenderer.combo( mLocalization.get( "settings.language" ), displayNames, currentIndex ) )
            {
                const std::string &newCode = langs[currentIndex].code;
                mLocalization.setLanguage( newCode );
                mSettings.setCurrentLanguage( newCode );
            }

            mRenderer.spacing( 24.0f );

            if( mRenderer.button( mLocalization.get( "settings.back" ) ) )
            {
                mCurrentScreen = Screen::Main;
            }
        }
        mRenderer.endCenteredPanel();
    }
}
