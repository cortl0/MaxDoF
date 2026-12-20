// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/Core/Input/KeyboardController.h"

#include <cstring>

namespace MaxDoF::Game::Core::Input
{
    KeyboardController::KeyboardController()
    {
        reset();
    }

    void KeyboardController::reset()
    {
        std::memset( mWASD, 0, sizeof( mWASD ) );
        std::memset( mSlideUpDown, 0, sizeof( mSlideUpDown ) );
        mBuoyCycleTriggered = false;
        mInteractTriggered = false;
    }

    bool KeyboardController::keyPressed( const SDL_KeyboardEvent &arg )
    {
        if( arg.keysym.scancode == SDL_SCANCODE_W )
            mWASD[0] = true;
        else if( arg.keysym.scancode == SDL_SCANCODE_A )
            mWASD[1] = true;
        else if( arg.keysym.scancode == SDL_SCANCODE_S )
            mWASD[2] = true;
        else if( arg.keysym.scancode == SDL_SCANCODE_D )
            mWASD[3] = true;
        else if( arg.keysym.scancode == SDL_SCANCODE_SPACE )
            mSlideUpDown[0] = true;
        else if( arg.keysym.scancode == SDL_SCANCODE_LSHIFT )
            mSlideUpDown[1] = true;
        else if( arg.keysym.scancode == SDL_SCANCODE_5 )
            mBuoyCycleTriggered = true;
        else if( arg.keysym.scancode == SDL_SCANCODE_F )
            mInteractTriggered = true;
        else
            return false;

        return true;
    }

    bool KeyboardController::keyReleased( const SDL_KeyboardEvent &arg )
    {
        if( arg.keysym.scancode == SDL_SCANCODE_W )
            mWASD[0] = false;
        else if( arg.keysym.scancode == SDL_SCANCODE_A )
            mWASD[1] = false;
        else if( arg.keysym.scancode == SDL_SCANCODE_S )
            mWASD[2] = false;
        else if( arg.keysym.scancode == SDL_SCANCODE_D )
            mWASD[3] = false;
        else if( arg.keysym.scancode == SDL_SCANCODE_SPACE )
            mSlideUpDown[0] = false;
        else if( arg.keysym.scancode == SDL_SCANCODE_LSHIFT )
            mSlideUpDown[1] = false;
        else
            return false;

        return true;
    }

    KeyboardController::KeyboardRawState KeyboardController::getRawState() const
    {
        KeyboardRawState state;
        state.w         = mWASD[0];
        state.a         = mWASD[1];
        state.s         = mWASD[2];
        state.d         = mWASD[3];
        state.pageUp    = mSlideUpDown[0];
        state.pageDown  = mSlideUpDown[1];
        state.buoyCycle = mBuoyCycleTriggered;
        state.interact  = mInteractTriggered;

        mBuoyCycleTriggered = false;
        mInteractTriggered = false;

        return state;
    }
}
