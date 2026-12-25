// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "SdlWindowManager.h"

#include <SDL_syswm.h>
#include <OgreCommon.h>
#include <OgreException.h>
#include <OgreStdHeaders.h>
#include <OgreStringConverter.h>
#include <OgreWindow.h>

namespace MaxDoF::Game::Core::Graphics
{
    SdlWindowManager::~SdlWindowManager()
    {
        destroyWindow();
    }

    void SdlWindowManager::createWindow( const Ogre::String &title, int width, int height, bool fullscreen )
    {
        SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, "0");
        SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SCALING, "0");
        SDL_SetHint( SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "1" );

        if( SDL_Init( SDL_INIT_TIMER | SDL_INIT_VIDEO | SDL_INIT_EVENTS ) != 0 )
        {
            OGRE_EXCEPT( Ogre::Exception::ERR_INTERNAL_ERROR,
                         "Cannot initialize SDL2: " + Ogre::String( SDL_GetError() ),
                         "SdlWindowManager::createWindow" );
        }

        uint32_t flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
        if( fullscreen )
            flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

        mWindow = SDL_CreateWindow( title.c_str(),
                                    SDL_WINDOWPOS_CENTERED,
                                    SDL_WINDOWPOS_CENTERED,
                                    width, height, flags );
        if( !mWindow )
        {
            OGRE_EXCEPT( Ogre::Exception::ERR_INTERNAL_ERROR,
                         "Failed to create SDL window: " + Ogre::String( SDL_GetError() ),
                         "SdlWindowManager::createWindow" );
        }
    }

    void SdlWindowManager::destroyWindow()
    {
        if( mWindow )
        {
            SDL_DestroyWindow( mWindow );
            mWindow = nullptr;
            SDL_Quit();
        }
    }

    void SdlWindowManager::populateOgreWindowParams( Ogre::NameValuePairList &params ) const
    {
        static SDL_SysWMinfo wmInfo;
        SDL_VERSION( &wmInfo.version );
        if( !SDL_GetWindowWMInfo( mWindow, &wmInfo ) )
        {
            OGRE_EXCEPT( Ogre::Exception::ERR_INTERNAL_ERROR,
                         "Failed to get SDL window WM info.",
                         "SdlWindowManager::populateOgreWindowParams" );
        }

#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
        params.insert( { "externalWindowHandle", Ogre::StringConverter::toString( reinterpret_cast<size_t>( wmInfo.info.win.window ) ) } );
#elif OGRE_PLATFORM == OGRE_PLATFORM_LINUX
        params.insert( { "externalWindowHandle", Ogre::StringConverter::toString( static_cast<size_t>( wmInfo.info.x11.window ) ) } );
        params.insert( { "SDL2x11", Ogre::StringConverter::toString( reinterpret_cast<size_t>( &wmInfo.info.x11 ) ) } );
#endif
    }

    void SdlWindowManager::setRelativeMouseMode( bool enabled )
    {
        if( mWindow )
        {
            SDL_RaiseWindow( mWindow );
            SDL_SetWindowGrab( mWindow, enabled ? SDL_TRUE : SDL_FALSE );
        }
        SDL_SetRelativeMouseMode( enabled ? SDL_TRUE : SDL_FALSE );
    }
}
