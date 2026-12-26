// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Ships/ShipController.h"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyInterface.h>

#include "Common/Types/Telemetry.h"
#include "Common/Utils/Converters.h"

namespace MaxDoF::Game::World::Ships
{
    ShipController::ShipController(Common::World::Ships::Ship& ship, JPH::BodyInterface* bodyInterface)
        : mShip(ship)
        , mBodyInterface(bodyInterface)
        , mMaxEngineThrustNewtons(calculateMaxEngineForce(0.5f, 1000.0f))
    {
    }

    float ShipController::calculateMaxEngineForce(float radiusMeters, float massKg) noexcept
    {
        constexpr float cReferenceRadiusMeters = 0.5f;
        constexpr float cReferenceMassKg       = 1000.0f;
        constexpr float cReferenceForceNewtons = 20000.0f;

        const float areaRatio = (radiusMeters * radiusMeters) / (cReferenceRadiusMeters * cReferenceRadiusMeters);
        const float referenceDensity = cReferenceMassKg / (cReferenceRadiusMeters * cReferenceRadiusMeters * cReferenceRadiusMeters);
        const float density = massKg / (radiusMeters * radiusMeters * radiusMeters);

        return cReferenceForceNewtons * areaRatio * (density / referenceDensity);
    }

    Common::Types::Telemetry ShipController::getTelemetry(float deltaTimeSeconds)
    {
        const auto& shipEntity = mShip.getEntity();
        const JPH::Vec3 position = JPH::Vec3(mBodyInterface->GetPosition(shipEntity.physId));
        const JPH::Quat orientation = mBodyInterface->GetRotation(shipEntity.physId);
        const JPH::Vec3 forwardDirection = orientation * (-JPH::Vec3::sAxisZ());
        const JPH::Vec3 angularVelocity = Common::Utils::getLocalAngularVelocities(
            mShipPreviousOrientation,
            orientation,
            deltaTimeSeconds
        );
        const JPH::Vec3 linearVelocity = Common::Utils::getLocalLinearVelocities(
            mShipPreviousPosition,
            position,
            orientation,
            deltaTimeSeconds
        );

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
                .x = forwardDirection.GetX(),
                .y = forwardDirection.GetY(),
                .z = forwardDirection.GetZ()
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

    bool ShipController::update(float deltaTimeSeconds, const ControllerData& controllerData)
    {
        const auto& shipEntity = mShip.getEntity();
        if (!shipEntity.graphNode || !mBodyInterface || shipEntity.physId.IsInvalid())
            return false;

        mShip.CreateBullet(deltaTimeSeconds, controllerData.leftMouseButtonPressed);

        float remainingThrustNewtons = mMaxEngineThrustNewtons;
        const bool rotationApplied = mAngularDrive.applyRotationTorque(
            *mBodyInterface,
            shipEntity.physId,
            controllerData,
            remainingThrustNewtons,
            deltaTimeSeconds
        );

        const bool translationApplied = mLinearDrive.applyThrustImpulse(
            *mBodyInterface,
            shipEntity.physId,
            controllerData.moveDir,
            remainingThrustNewtons,
            deltaTimeSeconds
        );

        return rotationApplied || translationApplied;
    }
}
