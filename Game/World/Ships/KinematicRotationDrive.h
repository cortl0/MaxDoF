// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Physics/Body/BodyID.h>

#include "Game/World/Ships/AxisMask.h"
#include "Game/World/Ships/ControllerData.h"

namespace JPH
{
    class BodyInterface;
}

namespace MaxDoF::Game::World::Ships
{
    class KinematicRotationDrive
    {
        float mRadiansPerPixel{ 0.0022f };
        float mMouseSensitivityScale{ 1.0f };

    public:
        void setMouseSensitivityScale(float scale) noexcept
        {
            mMouseSensitivityScale = scale;
        }

        JPH::Quat computeUpdatedOrientation
        (
            const JPH::Quat& currentOrientation,
            const ControllerData& controllerData,
            const AxisMask& axisMask
        ) const noexcept;

        bool applyKinematicRotation
        (
            JPH::BodyInterface& bodyInterface,
            const JPH::BodyID& bodyId,
            const ControllerData& controllerData,
            const AxisMask& axisMask
        ) const;
    };
}
