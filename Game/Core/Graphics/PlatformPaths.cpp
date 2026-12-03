// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "PlatformPaths.h"

#include <filesystem>

#include <SDL_filesystem.h>

#include <OgrePlatform.h>

#if OGRE_PLATFORM == OGRE_PLATFORM_LINUX
#    include <cerrno>
#    include <cstdio>
#    include <cstdlib>
#    include <pwd.h>
#    include <sys/stat.h>
#    include <sys/types.h>
#    include <unistd.h>
#elif OGRE_PLATFORM == OGRE_PLATFORM_WIN32
#    include <shlobj.h>
#endif

namespace MaxDoF::Game::Core::Graphics
{
    Ogre::String PlatformPaths::getDataPath()
    {
        static Ogre::String dataDir = []() -> Ogre::String {
            std::filesystem::path base( getResourcePath() );
            std::error_code ec;
            if( std::filesystem::exists( base / "Data", ec ) )
                return ( base / "Data" ).string() + "/";
            if( std::filesystem::exists( base / "../Data", ec ) )
                return ( base / "../Data" ).lexically_normal().string() + "/";
            return ( base / "Data" ).string() + "/";
        }();
        return dataDir;
    }

    Ogre::String PlatformPaths::getResourcePath()
    {
    #if OGRE_PLATFORM == OGRE_PLATFORM_ANDROID
        return "Data/";
    #else
        static Ogre::String baseDir = []() -> Ogre::String {
            char *basePath = SDL_GetBasePath();
            if( basePath )
            {
                Ogre::String res( basePath );
                SDL_free( basePath );
                return res;
            }
            return "./";
        }();
        return baseDir;
    #endif
    }

    Ogre::String PlatformPaths::getWriteAccessFolder()
    {
        Ogre::String writeFolder;

#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
        writeFolder = "/";
        TCHAR path[MAX_PATH];
        if( SUCCEEDED( SHGetFolderPath( NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, path ) ) )
        {
#    if defined( _UNICODE ) || defined( UNICODE )
            int size_needed = WideCharToMultiByte( CP_OEMCP, 0, path, (int)wcslen( path ), NULL, 0, NULL, NULL );
            writeFolder = std::string( size_needed, 0 );
            WideCharToMultiByte( CP_OEMCP, 0, path, (int)wcslen( path ), &writeFolder[0], size_needed, NULL, NULL );
#    else
            TCHAR oemPath[MAX_PATH];
            CharToOem( path, oemPath );
            writeFolder = std::string( oemPath );
#    endif
            writeFolder += "/MaxDoF/";

            if( !CreateDirectoryA( writeFolder.c_str(), NULL ) &&
                GetLastError() != ERROR_ALREADY_EXISTS )
            {
                writeFolder = "";
            }
        }
#elif OGRE_PLATFORM == OGRE_PLATFORM_LINUX
        const char *homeDir = getenv( "HOME" );
        if( homeDir == 0 )
            homeDir = getpwuid( getuid() )->pw_dir;
        writeFolder = homeDir;
        writeFolder += "/.config";
        int result = mkdir( writeFolder.c_str(), S_IRWXU | S_IRWXG );
        int errorReason = errno;

        if( result && errorReason != EEXIST )
        {
            printf( "Error. Failing to create path '%s'. Do you have access rights?", writeFolder.c_str() );
            writeFolder = "";
        }
        else
        {
            writeFolder += "/MaxDoF/";
            result = mkdir( writeFolder.c_str(), S_IRWXU | S_IRWXG );
            errorReason = errno;

            if( result && errorReason != EEXIST )
            {
                printf( "Error. Failing to create path '%s'. Do you have access rights?", writeFolder.c_str() );
                writeFolder = "";
            }
        }
#endif
        return writeFolder;
    }
}

