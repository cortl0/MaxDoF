// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/System/Settings/SettingsManager.h"

#include <fstream>

#include <SDL_filesystem.h>

#include "Common/Utils/SystemUtils.h"

namespace MaxDoF::Game::System::Settings
{
    namespace
    {
        std::string trim( const std::string &str )
        {
            const auto first = str.find_first_not_of( " \t\r\n" );
            if( first == std::string::npos )
                return "";
            const auto last = str.find_last_not_of( " \t\r\n" );
            return str.substr( first, last - first + 1 );
        }
    }

    void SettingsManager::parseFile(
        const std::string &path,
        std::unordered_map<std::string, std::string> &target,
        bool required )
    {
        std::ifstream file( path );
        if( !file.is_open() )
        {
            if( required )
                MaxDoF_LOG_AND_ABORT( "Cannot open required config file: " + path )
            return;
        }

        std::string line;
        while( std::getline( file, line ) )
        {
            line = trim( line );
            if( line.empty() || line[0] == '#' || line[0] == ';' )
                continue;

            const auto eqPos = line.find( '=' );
            if( eqPos == std::string::npos )
                continue;

            const std::string key = trim( line.substr( 0, eqPos ) );
            const std::string val = trim( line.substr( eqPos + 1 ) );
            if( !key.empty() )
                target[key] = val;
        }
    }

    void SettingsManager::load()
    {
        if( mBaseDir.empty() )
        {
            char *basePath = SDL_GetBasePath();
            if( basePath )
            {
                mBaseDir = basePath;
                SDL_free( basePath );
            }
            mDefaultConfigPath = mBaseDir + "Data/Settings.cfg";
            mUserConfigPath = mBaseDir + "Data/UserSettings.cfg";
        }

        mDefaultValues.clear();
        mUserValues.clear();

        parseFile( mDefaultConfigPath, mDefaultValues, true );
        parseFile( mUserConfigPath, mUserValues, false );
    }

    void SettingsManager::saveUserSettings() const
    {
        std::ofstream file( mUserConfigPath, std::ios::trunc );
        if( !file.is_open() )
            MaxDoF_LOG_AND_ABORT( "Cannot write user config file: " + mUserConfigPath )

        for( const auto &[key, val] : mUserValues )
        {
            file << key << " = " << val << "\n";
        }
    }

    std::string SettingsManager::getString( const std::string &key, const std::string &fallback ) const
    {
        if( auto it = mUserValues.find( key ); it != mUserValues.end() )
            return it->second;

        if( auto it = mDefaultValues.find( key ); it != mDefaultValues.end() )
            return it->second;

        return fallback;
    }

    void SettingsManager::setUserString( const std::string &key, const std::string &value )
    {
        mUserValues[key] = value;
        saveUserSettings();
    }

    std::string SettingsManager::getDefaultLanguage() const
    {
        std::string lang = getString( "default_language" );
        if( lang.empty() )
            MaxDoF_LOG_AND_ABORT( "default_language is missing in Settings.cfg" )
        return lang;
    }

    std::string SettingsManager::getCurrentLanguage() const
    {
        std::string lang = getString( "current_language" );
        if( lang.empty() )
            return getDefaultLanguage();
        return lang;
    }

    void SettingsManager::setCurrentLanguage( const std::string &langCode )
    {
        setUserString( "current_language", langCode );
    }
}
