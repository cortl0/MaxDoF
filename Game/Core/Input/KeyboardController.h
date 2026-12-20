// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <SDL_events.h>
#include <OgreVector3.h>

namespace MaxDoF::Game::Core::Input
{
    class KeyboardController
    {
        bool mWASD[4];
        bool mSlideUpDown[2];
        mutable bool mBuoyCycleTriggered{ false };
        mutable bool mInteractTriggered{ false };

    public:
        struct KeyboardRawState
        {
            bool w{ false };
            bool a{ false };
            bool s{ false };
            bool d{ false };
            bool pageUp{ false };
            bool pageDown{ false };
            bool buoyCycle{ false };
            bool interact{ false };
        };

        KeyboardController();
        KeyboardRawState getRawState() const;

        bool keyPressed( const SDL_KeyboardEvent &arg );
        bool keyReleased( const SDL_KeyboardEvent &arg );
        void reset();
    };
}
