// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/Core/Input/ControllerTranslator.h"

#include <OgreVector3.h>

#include "Game/Core/Input/KeyboardController.h"
#include "Game/Core/Input/MouseController.h"

namespace MaxDoF::Game::Core::Input
{
    World::Ships::ControllerData ControllerTranslator::translate(
        const KeyboardController* keyboard,
        const MouseController* mouse)
    {
        World::Ships::ControllerData outData;

        KeyboardController::KeyboardRawState keys = keyboard->getRawState();

        int moveZ = keys.s - keys.w;
        int moveX = keys.d - keys.a;
        int moveY = keys.pageUp - keys.pageDown;

        outData.moveDir = Ogre::Vector3( static_cast<float>(moveX),
                                        static_cast<float>(moveY),
                                        static_cast<float>(moveZ) );
        outData.selectOrCycleBuoyTriggered = keys.buoyCycle;
        outData.interactTriggered = keys.interact;

        if( mouse )
        {
            outData.mouse_dx = mouse->getRelativeX();
            outData.mouse_dy = mouse->getRelativeY();
            outData.selectPrimaryWeaponTriggered = mouse->isWheelUpTriggered();
            outData.leftMouseButtonPressed = mouse->isLeftButtonPressed();
            outData.rightMouseButtonPressed = mouse->isRightButtonPressed();
        }

        return outData;
    }
}
