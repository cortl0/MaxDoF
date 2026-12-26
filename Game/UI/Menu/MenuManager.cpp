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

        try
        {
            mQuestConfig.maxRooms   = std::clamp( std::stoi( mSettings.getString( "quest_max_rooms", "15" ) ), 2, 200 );
            mQuestConfig.numBullets = std::clamp( std::stoi( mSettings.getString( "quest_num_bullets", "250" ) ), 0, 5000 );
            mQuestConfig.numBuoys   = std::clamp( std::stoi( mSettings.getString( "quest_num_buoys", "10" ) ), 0, 200 );
        }
        catch( ... )
        {
            mQuestConfig = Common::Types::QuestConfig{};
        }

        try
        {
            mMouseSensitivity = std::clamp( std::stof( mSettings.getString( "mouse_sensitivity", "1.0" ) ), 0.1f, 10.0f );
        }
        catch( ... )
        {
            mMouseSensitivity = 1.0f;
        }
    }

    bool MenuManager::handleEscape()
    {
        if( mCurrentScreen == Screen::AudioSettings )
        {
            mCurrentScreen = Screen::Settings;
            return false;
        }
        if( mCurrentScreen == Screen::Settings || mCurrentScreen == Screen::QuestSetup )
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
        else if( mCurrentScreen == Screen::QuestSetup )
            renderQuestSetupScreen();
        else if( mCurrentScreen == Screen::Settings )
            renderSettingsScreen();
        else
            renderAudioSettingsScreen();

        mRenderer.endFrame();
    }

    void MenuManager::renderMainScreen()
    {
        if( mRenderer.beginCenteredPanel( "MaxDoF_MainMenu", 360.0f, 0.0f ) )
        {
            mRenderer.titleText( "MaxDoF" );
            mRenderer.spacing( 16.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_quest" ) ) )
            {
                mCurrentScreen = Screen::QuestSetup;
            }

            mRenderer.spacing( 6.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_race" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::RaceScene, mQuestConfig );
            }

            mRenderer.spacing( 6.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_test" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::TestScene, mQuestConfig );
            }

            mRenderer.spacing( 6.0f );

            if( mRenderer.button( mLocalization.get( "menu.scene_calibration" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::CalibrationScene, mQuestConfig );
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

    void MenuManager::renderQuestSetupScreen()
    {
        if( mRenderer.beginCenteredPanel( "MaxDoF_QuestSetupMenu", 400.0f, 0.0f ) )
        {
            mRenderer.titleText( mLocalization.get( "quest.title" ) );
            mRenderer.spacing( 14.0f );

            if( mRenderer.inputInt( mLocalization.get( "quest.rooms" ), mQuestConfig.maxRooms, 2, 200 ) )
            {
                mSettings.setUserString( "quest_max_rooms", std::to_string( mQuestConfig.maxRooms ) );
            }

            mRenderer.spacing( 8.0f );

            if( mRenderer.inputInt( mLocalization.get( "quest.bullets" ), mQuestConfig.numBullets, 0, 5000 ) )
            {
                mSettings.setUserString( "quest_num_bullets", std::to_string( mQuestConfig.numBullets ) );
            }

            mRenderer.spacing( 8.0f );

            if( mRenderer.inputInt( mLocalization.get( "quest.buoys" ), mQuestConfig.numBuoys, 0, 200 ) )
            {
                mSettings.setUserString( "quest_num_buoys", std::to_string( mQuestConfig.numBuoys ) );
            }

            mRenderer.spacing( 20.0f );

            if( mRenderer.button( mLocalization.get( "quest.start" ) ) )
            {
                if( mCallbacks.onStartScene )
                    mCallbacks.onStartScene( SceneSelection::QuestScene, mQuestConfig );
            }

            mRenderer.spacing( 6.0f );

            if( mRenderer.button( mLocalization.get( "settings.back" ) ) )
            {
                mCurrentScreen = Screen::Main;
            }
        }
        mRenderer.endCenteredPanel();
    }

    void MenuManager::renderSettingsScreen()
    {
        if( mRenderer.beginCenteredPanel( "MaxDoF_SettingsMenu", 380.0f, 0.0f ) )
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

            if( mRenderer.sliderFloat( mLocalization.get( "settings.mouse_sensitivity" ), mMouseSensitivity, 0.1f, 10.0f ) )
            {
                char buf[32];
                std::snprintf( buf, sizeof( buf ), "%.2f", mMouseSensitivity );
                mSettings.setUserString( "mouse_sensitivity", buf );
                if( mCallbacks.onMouseSensitivityChanged )
                    mCallbacks.onMouseSensitivityChanged( mMouseSensitivity );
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
        if( mRenderer.beginCenteredPanel( "MaxDoF_AudioSettingsMenu", 420.0f, 0.0f ) )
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
