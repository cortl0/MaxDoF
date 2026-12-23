// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Vec3.h>

#include "Game/World/Ships/ControllerData.h"
#include "Common/Types/Telemetry.h"
#include "Common/World/Ships/Ship.h"

// Добавляем опережающие объявления Jolt, чтобы не перегружать заголовок
namespace JPH {
    class BodyInterface;
    class BodyID;
}

namespace MaxDoF::Game::World::Ships
{
    class ShipController
    {
        Common::World::Ships::Ship& mShip;
        JPH::BodyInterface*   mBodyInterface{ nullptr };

        const float           mSensitivityPitch{ 0.4f };   // При умножении на дельту мыши получаем Ньютоны
        const float           mSensitivityYaw{ 0.16f };     // При умножении на дельту мыши получаем Ньютоны
        const float           mSensitivityRoll{ 0.24f };    // При умножении на дельту мыши получаем Ньютоны
        const float           mThrustMultiplier;            // Сила тяги маршевых двигателей в Ньютонах

        JPH::Vec3 mShipPreviousPosition{-JPH::Vec3::sZero()};
        JPH::Quat mShipPreviousOrientation{JPH::Quat::sIdentity()};
        float mMouseSensitivityScale{ 1.0f };

        const float CalculateMaxEngineForce(float radius, float mass) noexcept;
        bool updateMouse
        (
            float& thrustMultiplier,
            float timeSinceLast,
            const ControllerData &mControllerData,
            const JPH::BodyID& shipBodyID
        );
        bool updateKeyboard
        (
            float thrustMultiplier,
            float timeSinceLast,
            const ControllerData &mControllerData,
            const JPH::BodyID &shipBodyID
        );

    public:
        ShipController(Common::World::Ships::Ship&, JPH::BodyInterface* bodyInterface);
        void setMouseSensitivity(float scale) noexcept { mMouseSensitivityScale = scale; }
        Common::Types::Telemetry getTelemetry(float timeDelta);
        bool update(float timeSinceLast, const ControllerData &mControllerData);
    };
}
