// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Ships/AngularImpulseDrive.h"

#include <algorithm>

#include <Jolt/Physics/Body/BodyInterface.h>

namespace MaxDoF::Game::World::Ships
{
    bool AngularImpulseDrive::applyRotationTorque
    (
        JPH::BodyInterface& bodyInterface,
        const JPH::BodyID& bodyId,
        const ControllerData& controllerData,
        float& inOutAvailableThrustNewtons,
        float deltaTimeSeconds,
        const AxisMask& axisMask
    ) const
    {
        if (bodyId.IsInvalid() || inOutAvailableThrustNewtons <= 0.0f)
            return false;

        const float scaledHorizontalDelta = -controllerData.mouse_dx * mMouseSensitivityScale;
        const float scaledVerticalDelta = -controllerData.mouse_dy * mMouseSensitivityScale;

        if (scaledHorizontalDelta == 0.0f && scaledVerticalDelta == 0.0f)
            return false;

        const float pitchTorque = axisMask.allowPitch ? (scaledVerticalDelta * mPitchSensitivity) : 0.0f;
        float yawTorque = 0.0f;
        float rollTorque = 0.0f;

        if (controllerData.rightMouseButtonPressed)
        {
            if (axisMask.allowRoll)
                rollTorque = scaledHorizontalDelta * mRollSensitivity;
        }
        else
        {
            if (axisMask.allowYaw)
                yawTorque = scaledHorizontalDelta * mYawSensitivity;
        }

        const JPH::Vec3 localTorque(pitchTorque, yawTorque, rollTorque);
        if (localTorque.LengthSq() <= 1e-10f)
            return false;

        const JPH::Quat bodyOrientation = bodyInterface.GetRotation(bodyId);
        JPH::Vec3 worldTorque = bodyOrientation * localTorque;

        const float safeDeltaTime = std::max(deltaTimeSeconds, 1e-4f);
        float requiredThrustNewtons = worldTorque.Length() / safeDeltaTime;
        if (requiredThrustNewtons > inOutAvailableThrustNewtons)
        {
            requiredThrustNewtons = inOutAvailableThrustNewtons;
            worldTorque = worldTorque.Normalized() * (inOutAvailableThrustNewtons * safeDeltaTime);
        }

        bodyInterface.AddAngularImpulse(bodyId, worldTorque);
        inOutAvailableThrustNewtons -= requiredThrustNewtons;
        return true;
    }
}
