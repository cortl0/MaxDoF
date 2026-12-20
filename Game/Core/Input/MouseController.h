// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <SDL_events.h>

namespace MaxDoF::Game::Core::Input
{
    class MouseController
    {
        float mRelativeX{};
        float mRelativeY{};
        bool mWheelUpTriggered{};

    public:
        MouseController();

        void mouseMoved( const SDL_Event &arg );
        void mouseWheel( const SDL_Event &arg );
        void reset();

        float getRelativeX() const { return mRelativeX; }
        float getRelativeY() const { return mRelativeY; }
        bool isWheelUpTriggered() const { return mWheelUpTriggered; }
        bool isLeftButtonPressed() const;
        bool isRightButtonPressed() const;
    };
}
