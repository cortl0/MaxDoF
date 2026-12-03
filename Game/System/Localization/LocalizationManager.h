// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace MaxDoF::Game::System::Localization
{
    struct LanguageInfo
    {
        std::string code;
        std::string displayName;
        std::string filePath;
    };

    class LocalizationManager
    {
        std::string mBaseDir;
        std::string mRegistryPath{ "Data/Localization/languages.cfg" };
        std::vector<LanguageInfo> mLanguages;
        std::string mCurrentLanguageCode;
        std::string mDefaultLanguageCode;

        std::unordered_map<std::string, std::string> mDefaultStrings;
        std::unordered_map<std::string, std::string> mCurrentStrings;

        void loadRegistry();
        void loadLanguageFile( const std::string &langCode, std::unordered_map<std::string, std::string> &target );
        const LanguageInfo *findLanguage( const std::string &code ) const;

    public:
        void initialize( const std::string &defaultLang, const std::string &currentLang );
        void setLanguage( const std::string &langCode );

        const std::string &getCurrentLanguageCode() const noexcept { return mCurrentLanguageCode; }
        const std::vector<LanguageInfo> &getAvailableLanguages() const noexcept { return mLanguages; }
        const std::string &get( const std::string &key ) const;
    };
}
