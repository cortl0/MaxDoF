// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <string>
#include <unordered_map>

namespace MaxDoF::Game::System::Settings
{
    class SettingsManager
    {
        std::string mBaseDir;
        std::string mDefaultConfigPath{ "Data/Settings.cfg" };
        std::string mUserConfigPath{ "Data/UserSettings.cfg" };

        std::unordered_map<std::string, std::string> mDefaultValues;
        std::unordered_map<std::string, std::string> mUserValues;

        void parseFile( const std::string &path, std::unordered_map<std::string, std::string> &target, bool required );

    public:
        void load();
        void saveUserSettings() const;

        std::string getString( const std::string &key, const std::string &fallback = "" ) const;
        void setUserString( const std::string &key, const std::string &value );

        std::string getDefaultLanguage() const;
        std::string getCurrentLanguage() const;
        void setCurrentLanguage( const std::string &langCode );
    };
}
