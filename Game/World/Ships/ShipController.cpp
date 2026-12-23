// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Ships/ShipController.h"

#include <algorithm>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyInterface.h>

#include "Common/Utils/Converters.h"
#include "Common/Types/Telemetry.h"

namespace MaxDoF::Game::World::Ships
{
    ShipController::ShipController(Common::World::Ships::Ship& ship, JPH::BodyInterface* bodyInterface) :
        mShip(ship),
        mBodyInterface(bodyInterface),
        mThrustMultiplier(CalculateMaxEngineForce(0.5f, 1000.0f))
    {
    }

    // Возвращает максимальную тягу реактора (Н) по радиусу (м) и массе (кг) корабля
    const float ShipController::CalculateMaxEngineForce(float radius, float mass) noexcept
    {
        constexpr float cRefRadius = 0.5f;      // Эталонный радиус (м)
        constexpr float cRefMass   = 1000.0f;   // Эталонная масса (кг)
        constexpr float cRefForce  = 20000.0f;  // Эталонная тяга (Н)

        // Площадь сопел растёт пропорционально r², а удельная тяговооружённость зависит от плотности (m / r³)
        const float areaRatio = (radius * radius) / (cRefRadius * cRefRadius);
        const float refDensity = cRefMass / (cRefRadius * cRefRadius * cRefRadius);
        const float density = mass / (radius * radius * radius);

        return cRefForce * areaRatio * (density / refDensity);
    }

    Common::Types::Telemetry ShipController::ShipController::getTelemetry(float timeDelta)
    {
        const auto& shipEntity = mShip.getEntity();
        JPH::Vec3 position = JPH::Vec3(mBodyInterface->GetPosition(shipEntity.physId));
        JPH::Quat orientation = mBodyInterface->GetRotation(shipEntity.physId);
        JPH::Vec3 floatDirection = orientation * -JPH::Vec3::sAxisZ();
        JPH::RVec3 direction(floatDirection);
        JPH::Vec3 angularVelocity = Common::Utils::getLocalAngularVelocities(mShipPreviousOrientation, orientation, timeDelta);
        JPH::Vec3 linearVelocity = Common::Utils::getLocalLinearVelocities(mShipPreviousPosition, position, orientation, timeDelta);
        mShipPreviousPosition = position;
        mShipPreviousOrientation = orientation;
        return Common::Types::Telemetry
        {
            .position = Common::Types::Telemetry::Vector
            {
                .x = position.GetX(),
                .y = position.GetY(),
                .z = position.GetZ()
            },
            .direction = Common::Types::Telemetry::Vector
            {
                .x = static_cast<float>(direction.GetX()),
                .y = static_cast<float>(direction.GetY()),
                .z = static_cast<float>(direction.GetZ())
            },
            .localVelocity = Common::Types::Telemetry::Vector
            {
                .x = linearVelocity.GetX(),
                .y = linearVelocity.GetY(),
                .z = linearVelocity.GetZ()
            },
            .localAngularVelocity = Common::Types::Telemetry::Vector
            {
                .x = angularVelocity.GetX(),
                .y = angularVelocity.GetY(),
                .z = angularVelocity.GetZ()
            }
        };
    }

    bool ShipController::updateKeyboard
    (
        float thrustMultiplier,
        float timeSinceLast,
        const ControllerData& mControllerData,
        const JPH::BodyID& shipBodyID
    )
    {
        if(mControllerData.moveDir != Ogre::Vector3::ZERO)
        {
            JPH::Vec3 localThrust = JPH::Vec3
            {
                mControllerData.moveDir.x,
                mControllerData.moveDir.y,
                mControllerData.moveDir.z
            };
            localThrust = localThrust.Normalized();
            JPH::Vec3 globalThrustDirection = mBodyInterface->GetRotation(shipBodyID) * localThrust;

            JPH::Vec3 joltForce
            (
                globalThrustDirection.GetX(),
                globalThrustDirection.GetY(),
                globalThrustDirection.GetZ()
            );

            joltForce *= (thrustMultiplier);
            mBodyInterface->AddForce(shipBodyID, joltForce);
            return true;
        }

        return false;
    }

    bool ShipController::updateMouse
    (
        float& thrustMultiplier,
        float timeSinceLast,
        const ControllerData& mControllerData,
        const JPH::BodyID& shipBodyID
    )
    {
        float mCameraYaw = -mControllerData.mouse_dx * mMouseSensitivityScale;
        float mCameraPitch = -mControllerData.mouse_dy * mMouseSensitivityScale;
        mShip.CreateBullet(timeSinceLast, mControllerData.leftMouseButtonPressed);

        if(mCameraYaw != 0.0f || mCameraPitch != 0.0f)
        {
            mCameraPitch *= mSensitivityPitch;
            JPH::Quat body_rotation = mBodyInterface->GetRotation(shipBodyID);
            JPH::Vec3 global_torque;

            if(mControllerData.rightMouseButtonPressed)
            {
                float mCameraRoll = mCameraYaw * mSensitivityRoll;
                const JPH::Vec3 local_torque(mCameraPitch, 0.0f, mCameraRoll);
                global_torque = body_rotation * local_torque;
            }
            else
            {
                mCameraYaw *= mSensitivityYaw;
                const JPH::Vec3 local_torque(mCameraPitch, mCameraYaw, 0.0f);
                global_torque = body_rotation * local_torque;
            }
            
            // Привязываем чувствительность к эталонному шагу 1/60 сек, чтобы поведение не зависело от FPS
            constexpr float cRefDeltaTime = 1.0f / 60.0f;
            const float dtScale = (timeSinceLast > 0.0f) ? (timeSinceLast / cRefDeltaTime) : 1.0f;
            global_torque *= dtScale;

            auto global_torque_length_imp = global_torque.Length() / std::max(timeSinceLast, 1e-6f);
            if(global_torque_length_imp > thrustMultiplier)
            {
                global_torque_length_imp = thrustMultiplier;
                global_torque = global_torque.Normalized() * (thrustMultiplier * timeSinceLast);
            }

            mBodyInterface->AddAngularImpulse(shipBodyID, global_torque);
            thrustMultiplier -= global_torque_length_imp;
            return true;
        }

        return false;
    }

    bool ShipController::update(float timeSinceLast, const ControllerData& mControllerData)
    {
        const auto& shipEntity = mShip.getEntity();

        if(!shipEntity.graphNode || !mBodyInterface || shipEntity.physId.IsInvalid())
            return false;

        auto thrustMultiplier = mThrustMultiplier;
        bool m = updateMouse(thrustMultiplier, timeSinceLast, mControllerData, shipEntity.physId);
        bool k = updateKeyboard(thrustMultiplier, timeSinceLast, mControllerData, shipEntity.physId);
        return k || m;
    }
}
