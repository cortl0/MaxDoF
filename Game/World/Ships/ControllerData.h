// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <OgreVector3.h>

namespace MaxDoF::Game::World::Ships
{
    struct ControllerData
    {
        float mouse_dx{};
        float mouse_dy{};
        bool leftMouseButtonPressed{};
        bool rightMouseButtonPressed{};
        Ogre::Vector3 moveDir{Ogre::Vector3::ZERO};
    };
}
