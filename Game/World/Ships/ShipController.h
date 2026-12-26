// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Vec3.h>

#include "Common/Types/Telemetry.h"
#include "Common/World/Ships/Ship.h"
#include "Game/World/Ships/AngularImpulseDrive.h"
#include "Game/World/Ships/ControllerData.h"
#include "Game/World/Ships/LinearImpulseDrive.h"

namespace JPH
{
    class BodyInterface;
}

namespace MaxDoF::Game::World::Ships
{
    class ShipController
    {
        Common::World::Ships::Ship& mShip;
        JPH::BodyInterface* mBodyInterface{ nullptr };

        AngularImpulseDrive mAngularDrive{ 0.4f, 0.16f, 0.24f };
        LinearImpulseDrive mLinearDrive{};
        const float mMaxEngineThrustNewtons;

        JPH::Vec3 mShipPreviousPosition{ -JPH::Vec3::sZero() };
        JPH::Quat mShipPreviousOrientation{ JPH::Quat::sIdentity() };

        static float calculateMaxEngineForce(float radiusMeters, float massKg) noexcept;

    public:
        ShipController(Common::World::Ships::Ship& ship, JPH::BodyInterface* bodyInterface);

        void setMouseSensitivity(float scale) noexcept
        {
            mAngularDrive.setMouseSensitivityScale(scale);
        }

        Common::Types::Telemetry getTelemetry(float deltaTimeSeconds);
        bool update(float deltaTimeSeconds, const ControllerData& controllerData);
    };
}
