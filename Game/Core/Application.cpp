// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/Core/Application.h"

#include <algorithm>
#include <chrono>
#include <thread>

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

    void Application::initialize(const Ogre::String& windowTitle)
    {
        mGraphicsSystem = std::make_unique<Graphics::MaxDoFGraphicsSystem>();
        mGame = std::make_unique<MdfGame>();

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

    void Application::run(const Ogre::String &windowTitle)
    {
#ifdef MaxDoF_PROFILER_APPLICATION
        auto tApp = profiler.Measure("Application::run");
#endif

        initialize(windowTitle);

        constexpr double cMinDeltaTime = 1e-6;
        constexpr double cOneMicrosecond = 0.000001;

        bool vsyncEnabled = true;
        if( Ogre::RenderSystem *rs = mGraphicsSystem->getRoot()->getRenderSystem() )
        {
            const auto &opts = rs->getConfigOptions();
            if( auto it = opts.find( "VSync" ); it != opts.end() )
                vsyncEnabled = ( it->second.currentValue == "Yes" );
        }

        uint64_t targetFrameUs = 16667;
        int refreshRateHz = 60;
        SDL_DisplayMode displayMode{};
        const int displayIndex = std::max( 0, SDL_GetWindowDisplayIndex( mGraphicsSystem->getWindowManager().getSdlWindow() ) );
        if( SDL_GetCurrentDisplayMode( displayIndex, &displayMode ) == 0 && displayMode.refresh_rate > 0 )
        {
            refreshRateHz = displayMode.refresh_rate;
            targetFrameUs = static_cast<uint64_t>( 1000000.0 / static_cast<double>( refreshRateHz ) );
        }
        mGame->setPhysicsFrequencyHz( refreshRateHz );

        const double nominalDelta = targetFrameUs * cOneMicrosecond;
        const double maxDeltaTime = 0.1;

        mTimer.reset();
        uint64_t startTime = mTimer.getMicroseconds();
        double timeSinceLast = nominalDelta;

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

                if( mGame->consumeTimerReset() )
                {
                    startTime = mTimer.getMicroseconds();
                    timeSinceLast = nominalDelta;
                }
#ifdef MaxDoF_PROFILER_APPLICATION
            }
#endif

            if( !mGraphicsSystem->getRoot()->renderOneFrame() )
                break;

            uint64_t endTime = mTimer.getMicroseconds();
            if( vsyncEnabled )
            {
                while( ( endTime - startTime ) < targetFrameUs )
                {
                    const uint64_t remainingUs = targetFrameUs - ( endTime - startTime );
                    if( remainingUs > 1500 )
                        std::this_thread::sleep_for( std::chrono::microseconds( remainingUs - 1000 ) );
                    endTime = mTimer.getMicroseconds();
                }
            }

            const uint64_t rawUs = endTime - startTime;
            timeSinceLast = std::clamp( rawUs * cOneMicrosecond, cMinDeltaTime, maxDeltaTime );
            startTime = endTime;
        }

        shutdown();
    }

}
