// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Ships/KinematicRotationDrive.h"

#include <Jolt/Physics/Body/BodyInterface.h>

namespace MaxDoF::Game::World::Ships
{
    JPH::Quat KinematicRotationDrive::computeUpdatedOrientation
    (
        const JPH::Quat& currentOrientation,
        const ControllerData& controllerData,
        const AxisMask& axisMask
    ) const noexcept
    {
        const float stepScale = mRadiansPerPixel * mMouseSensitivityScale;
        const float horizontalRadians = -controllerData.mouse_dx * stepScale;
        const float verticalRadians = -controllerData.mouse_dy * stepScale;

        JPH::Quat updatedOrientation = currentOrientation;

        if (axisMask.allowPitch && verticalRadians != 0.0f)
        {
            const JPH::Quat pitchDelta = JPH::Quat::sRotation(JPH::Vec3::sAxisX(), verticalRadians);
            updatedOrientation = (updatedOrientation * pitchDelta).Normalized();
        }

        if (controllerData.rightMouseButtonPressed)
        {
            if (axisMask.allowRoll && horizontalRadians != 0.0f)
            {
                const JPH::Quat rollDelta = JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), horizontalRadians);
                updatedOrientation = (updatedOrientation * rollDelta).Normalized();
            }
        }
        else
        {
            if (axisMask.allowYaw && horizontalRadians != 0.0f)
            {
                const JPH::Quat yawDelta = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), horizontalRadians);
                updatedOrientation = (updatedOrientation * yawDelta).Normalized();
            }
        }

        return updatedOrientation;
    }

    bool KinematicRotationDrive::applyKinematicRotation
    (
        JPH::BodyInterface& bodyInterface,
        const JPH::BodyID& bodyId,
        const ControllerData& controllerData,
        const AxisMask& axisMask
    ) const
    {
        if (bodyId.IsInvalid())
            return false;

        if (controllerData.mouse_dx == 0.0f && controllerData.mouse_dy == 0.0f)
            return false;

        const JPH::Quat currentOrientation = bodyInterface.GetRotation(bodyId);
        const JPH::Quat updatedOrientation = computeUpdatedOrientation(
            currentOrientation,
            controllerData,
            axisMask
        );

        bodyInterface.SetRotation(bodyId, updatedOrientation, JPH::EActivation::Activate);
        bodyInterface.SetAngularVelocity(bodyId, JPH::Vec3::sZero());
        return true;
    }
}
