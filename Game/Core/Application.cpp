// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/Core/Application.h"

#include <algorithm>
#include <SDL.h>
#include <OgreRoot.h>
#include <OgreWindow.h>

// #define MaxDoF_PROFILER_APPLICATION
#ifdef MaxDoF_PROFILER_APPLICATION
#include "Common/Utils/Profiler.h"
#endif

namespace MaxDoF::Game::Core
{
#ifdef MaxDoF_PROFILER_APPLICATION
    MaxDoF::Common::Utils::Profiler profiler;
#endif

    Application::~Application()
    {
        shutdown();
    }

    void Application::initialize( const Ogre::String &windowTitle, const Ogre::String &helpDescription )
    {
        mGraphicsSystem = std::make_unique<Graphics::MaxDoFGraphicsSystem>();
        mGame = std::make_unique<MdfGame>( helpDescription );

        mGame->_notifyGraphicsSystem( mGraphicsSystem.get() );
        mGraphicsSystem->initialize( windowTitle );
        mGame->initializeMenu();
    }

    void Application::shutdown()
    {
        mGame.reset();
        if( mGraphicsSystem )
        {
            mGraphicsSystem->deinitialize();
            mGraphicsSystem.reset();
        }
    }

    void Application::processEvents()
    {
        SDL_Event evt;
        while( SDL_PollEvent( &evt ) )
        {
            if( evt.type == SDL_QUIT )
            {
                mQuit = true;
            }
            else if( mGame )
            {
                if( mGame->handleEvent( evt ) )
                    mQuit = true;
            }
        }
    }

    void Application::run( const Ogre::String &windowTitle, const Ogre::String &helpDescription )
    {
#ifdef MaxDoF_PROFILER_APPLICATION
    auto tApp = profiler.Measure("Application::run");
#endif

        initialize( windowTitle, helpDescription );

        constexpr double cMinDeltaTime = 1e-6;
        constexpr double cMaxDeltaTime = 0.1;
        constexpr double cOneMicrosecond = 0.000001;

        mTimer.reset();
        uint64_t startTime = mTimer.getMicroseconds();
        double timeSinceLast = 1.0 / 60.0;

        while( !mQuit )
        {
            processEvents();

            if( mQuit || mGraphicsSystem->getRenderWindow()->isClosed() )
                break;

#ifdef MaxDoF_PROFILER_APPLICATION
{
    auto tGame = profiler.Measure("mGame->update");
#endif
            mGame->update( static_cast<float>( timeSinceLast ) );
            if( mGame->isQuitRequested() )
                break;
#ifdef MaxDoF_PROFILER_APPLICATION
}
#endif

            if( !mGraphicsSystem->getRoot()->renderOneFrame() )
                break;

            const uint64_t endTime = mTimer.getMicroseconds();
            const double rawDelta = ( endTime - startTime ) * cOneMicrosecond;
            timeSinceLast = std::clamp( rawDelta, cMinDeltaTime, cMaxDeltaTime );
            startTime = endTime;
        }

        shutdown();
    }
}
