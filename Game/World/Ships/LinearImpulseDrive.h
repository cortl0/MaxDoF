// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <OgreVector3.h>

#include "Game/World/Ships/AxisMask.h"

namespace JPH
{
    class BodyInterface;
}

namespace MaxDoF::Game::World::Ships
{
    class LinearImpulseDrive
    {
    public:
        bool applyThrustImpulse
        (
            JPH::BodyInterface& bodyInterface,
            const JPH::BodyID& bodyId,
            const Ogre::Vector3& localDirection,
            float availableThrustNewtons,
            float deltaTimeSeconds,
            const AxisMask& axisMask = AxisMask::FullSixDof()
        ) const;
    };
}
