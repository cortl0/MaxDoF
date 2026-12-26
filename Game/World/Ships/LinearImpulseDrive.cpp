// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Ships/LinearImpulseDrive.h"

#include <Jolt/Physics/Body/BodyInterface.h>

namespace MaxDoF::Game::World::Ships
{
    bool LinearImpulseDrive::applyThrustImpulse
    (
        JPH::BodyInterface& bodyInterface,
        const JPH::BodyID& bodyId,
        const Ogre::Vector3& localDirection,
        float availableThrustNewtons,
        float deltaTimeSeconds,
        const AxisMask& axisMask
    ) const
    {
        if (bodyId.IsInvalid() || availableThrustNewtons <= 0.0f || deltaTimeSeconds <= 0.0f)
            return false;

        JPH::Vec3 filteredLocalThrust
        (
            axisMask.allowMoveX ? localDirection.x : 0.0f,
            axisMask.allowMoveY ? localDirection.y : 0.0f,
            axisMask.allowMoveZ ? localDirection.z : 0.0f
        );

        if (filteredLocalThrust.LengthSq() <= 1e-8f)
            return false;

        filteredLocalThrust = filteredLocalThrust.Normalized();
        const JPH::Quat bodyOrientation = bodyInterface.GetRotation(bodyId);
        const JPH::Vec3 worldThrustDirection = bodyOrientation * filteredLocalThrust;
        const JPH::Vec3 linearImpulse = worldThrustDirection * (availableThrustNewtons * deltaTimeSeconds);

        bodyInterface.AddImpulse(bodyId, linearImpulse);
        return true;
    }
}
