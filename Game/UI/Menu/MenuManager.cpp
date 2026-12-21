// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/Menu/MenuManager.h"

#include <algorithm>
#include <cstdio>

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
        try
        {
            mReflectionBoost = std::clamp( std::stof( mSettings.getString( "audio_reflection_boost", "5.0" ) ), 0.0f, 10.0f );
        }
        catch( ... )
        {
            mReflectionBoost = 2.0f;
        }

        const std::string fullHrtfStr = mSettings.getString( "audio_full_reflection_hrtf", "false" );
        mFullReflectionHrtf = ( fullHrtfStr == "true" || fullHrtfStr == "1" );
    }

    bool MenuManager::handleEscape()
    {
        if( mCurrentScreen == Screen::AudioSettings )
        {
            mCurrentScreen = Screen::Settings;
            return false;
        }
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
        else if( mCurrentScreen == Screen::Settings )
            renderSettingsScreen();
        else
            renderAudioSettingsScreen();

        mRenderer.endFrame();
    }

    void MenuManager::renderMainScreen()
    {
        if( mRenderer.beginCenteredPanel( "MaxDoF_MainMenu", 360.0f, 390.0f ) )
        {
            mRenderer.titleText( "MaxDoF" );
            mRenderer.spacing( 16.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_quest" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::QuestScene );
            }

            mRenderer.spacing( 6.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_race" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::RaceScene );
            }

            mRenderer.spacing( 6.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_test" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::TestScene );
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
        if( mRenderer.beginCenteredPanel( "MaxDoF_SettingsMenu", 380.0f, 290.0f ) )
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

            mRenderer.spacing( 12.0f );

            if( mRenderer.button( mLocalization.get( "settings.audio" ) ) )
            {
                mCurrentScreen = Screen::AudioSettings;
            }

            mRenderer.spacing( 24.0f );

            if( mRenderer.button( mLocalization.get( "settings.back" ) ) )
            {
                mCurrentScreen = Screen::Main;
            }
        }
        mRenderer.endCenteredPanel();
    }

    void MenuManager::renderAudioSettingsScreen()
    {
        if( mRenderer.beginCenteredPanel( "MaxDoF_AudioSettingsMenu", 420.0f, 290.0f ) )
        {
            mRenderer.titleText( mLocalization.get( "audio.title" ) );
            mRenderer.spacing( 16.0f );

            bool changed = false;

            if( mRenderer.sliderFloat( mLocalization.get( "audio.reflection_boost" ), mReflectionBoost, 0.0f, 10.0f ) )
            {
                char buf[32];
                std::snprintf( buf, sizeof( buf ), "%.2f", mReflectionBoost );
                mSettings.setUserString( "audio_reflection_boost", buf );
                changed = true;
            }

            mRenderer.spacing( 12.0f );

            if( mRenderer.checkbox( mLocalization.get( "audio.full_reflection_hrtf" ), mFullReflectionHrtf ) )
            {
                mSettings.setUserString( "audio_full_reflection_hrtf", mFullReflectionHrtf ? "true" : "false" );
                changed = true;
            }

            if( changed && mCallbacks.onAudioSettingsChanged )
            {
                mCallbacks.onAudioSettingsChanged( mReflectionBoost, mFullReflectionHrtf );
            }

            mRenderer.spacing( 24.0f );

            if( mRenderer.button( mLocalization.get( "settings.back" ) ) )
            {
                mCurrentScreen = Screen::Settings;
            }
        }
        mRenderer.endCenteredPanel();
    }
}
