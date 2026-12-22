// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/System/Localization/LocalizationManager.h"

#include <fstream>

#include <SDL_filesystem.h>

#include "Common/Utils/SystemUtils.h"
#include "Game/Core/Graphics/PlatformPaths.h"

namespace MaxDoF::Game::System::Localization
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

    void LocalizationManager::loadRegistry()
    {
        mLanguages.clear();

        std::ifstream file( mRegistryPath );
        if( !file.is_open() )
            MaxDoF_LOG_AND_ABORT( "Cannot open languages registry: " + mRegistryPath )

        std::string line;
        while( std::getline( file, line ) )
        {
            line = trim( line );
            if( line.empty() || line[0] == '#' )
                continue;

            const auto eqPos = line.find( '=' );
            const auto pipePos = line.find( '|' );
            if( eqPos == std::string::npos || pipePos == std::string::npos || pipePos < eqPos )
                MaxDoF_LOG_AND_ABORT( "Invalid line in languages.cfg: " + line )

            LanguageInfo info;
            info.code = trim( line.substr( 0, eqPos ) );
            info.displayName = trim( line.substr( eqPos + 1, pipePos - eqPos - 1 ) );
            info.filePath = trim( line.substr( pipePos + 1 ) );

            mLanguages.push_back( std::move( info ) );
        }

        if( mLanguages.empty() )
            MaxDoF_LOG_AND_ABORT( "No languages defined in " + mRegistryPath )
    }

    const LanguageInfo *LocalizationManager::findLanguage( const std::string &code ) const
    {
        for( const auto &lang : mLanguages )
        {
            if( lang.code == code )
                return &lang;
        }
        return nullptr;
    }

    void LocalizationManager::loadLanguageFile(
        const std::string &langCode,
        std::unordered_map<std::string, std::string> &target )
    {
        target.clear();
        const LanguageInfo *info = findLanguage( langCode );
        if( !info )
            MaxDoF_LOG_AND_ABORT( "Language not found in registry: " + langCode )

        std::string relPath = info->filePath;
        if( relPath.rfind( "Data/", 0 ) == 0 )
            relPath.erase( 0, 5 );

        std::ifstream file( mBaseDir + relPath );
        if( !file.is_open() )
            MaxDoF_LOG_AND_ABORT( "Cannot open language file: " + mBaseDir + relPath )

        std::string line;
        while( std::getline( file, line ) )
        {
            line = trim( line );
            if( line.empty() || line[0] == '#' )
                continue;

            const auto eqPos = line.find( '=' );
            if( eqPos == std::string::npos )
                continue;

            const std::string key = trim( line.substr( 0, eqPos ) );
            std::string val = trim( line.substr( eqPos + 1 ) );
            std::size_t pos = 0;
            while ((pos = val.find("\\n", pos)) != std::string::npos)
            {
                val.replace(pos, 2, "\n");
                pos += 1;
            }
            if( !key.empty() )
                target[key] = val;
        }
    }

    void LocalizationManager::initialize( const std::string &defaultLang, const std::string &currentLang )
    {
        if( mBaseDir.empty() )
        {
            mBaseDir = Core::Graphics::PlatformPaths::getDataPath();
            mRegistryPath = mBaseDir + "Localization/languages.cfg";
        }

        mDefaultLanguageCode = defaultLang;
        loadRegistry();
        loadLanguageFile( mDefaultLanguageCode, mDefaultStrings );
        setLanguage( currentLang );
    }

    void LocalizationManager::setLanguage( const std::string &langCode )
    {
        if( langCode == mCurrentLanguageCode && !mCurrentStrings.empty() )
            return;

        mCurrentLanguageCode = langCode;
        if( mCurrentLanguageCode == mDefaultLanguageCode )
        {
            mCurrentStrings = mDefaultStrings;
        }
        else
        {
            loadLanguageFile( mCurrentLanguageCode, mCurrentStrings );
        }
    }

    const std::string &LocalizationManager::get( const std::string &key ) const
    {
        if( auto it = mCurrentStrings.find( key ); it != mCurrentStrings.end() )
            return it->second;

        if( auto it = mDefaultStrings.find( key ); it != mDefaultStrings.end() )
            return it->second;

        MaxDoF_LOG_AND_ABORT( "Missing localization key: " + key )
    }
}
