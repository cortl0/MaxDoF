// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

#include "Game/World/Ships/AxisMask.h"
#include "Game/World/Ships/ControllerData.h"

namespace JPH
{
    class BodyInterface;
}

namespace MaxDoF::Game::World::Ships
{
    class AngularImpulseDrive
    {
        float mPitchSensitivity{ 0.4f };
        float mYawSensitivity{ 0.16f };
        float mRollSensitivity{ 0.24f };
        float mMouseSensitivityScale{ 1.0f };

    public:
        AngularImpulseDrive() = default;
        AngularImpulseDrive(float pitchSensitivity, float yawSensitivity, float rollSensitivity) noexcept
            : mPitchSensitivity(pitchSensitivity)
            , mYawSensitivity(yawSensitivity)
            , mRollSensitivity(rollSensitivity)
        {
        }

        void setMouseSensitivityScale(float scale) noexcept
        {
            mMouseSensitivityScale = scale;
        }

        bool applyRotationTorque
        (
            JPH::BodyInterface& bodyInterface,
            const JPH::BodyID& bodyId,
            const ControllerData& controllerData,
            float& inOutAvailableThrustNewtons,
            float deltaTimeSeconds,
            const AxisMask& axisMask = AxisMask::FullSixDof()
        ) const;
    };
}
