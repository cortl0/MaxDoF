// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <vector>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

#include "Common/World/Engine/Manager.h"

namespace MaxDoF::Common::World::GameLogic
{
    class TurretSystem
    {
    public:
        explicit TurretSystem(World::Engine::Manager& worldManager) noexcept;

        void RegisterTurret(JPH::BodyID bodyId);
        void RemoveTurret(JPH::uint32 bodyIndex) noexcept;
        void Clear() noexcept;

        void Update(float timeSinceLast);

    private:
        struct TurretRecord
        {
            JPH::BodyID bodyId{};
            JPH::RVec3 position{JPH::RVec3::sZero()};
            float fireCooldown = 0.0f;
        };

        JPH::RVec3 ComputeInterceptPoint(
            const JPH::RVec3& turretPos,
            const JPH::RVec3& shipPos,
            const JPH::Vec3& shipVel
        ) const noexcept;

        bool HasLineOfSightToShip(const JPH::RVec3& turretPos, const JPH::RVec3& shipPos) const;
        bool IsPathClearToPoint(const JPH::RVec3& turretPos, const JPH::RVec3& targetPos) const;
        void FireAtPoint(const JPH::RVec3& turretPos, const JPH::RVec3& targetPos);

        World::Engine::Manager& mWorldManager;
        std::vector<TurretRecord> mTurrets;

        static constexpr float cTurretRadius       = 1.0f;
        static constexpr float cDetectionRange     = 100.0f;  // Дистанция обнаружения (м)
        static constexpr float cReloadInterval     = 2.0f;    // Интервал между выстрелами (сек)
        static constexpr float cBulletRadius       = 0.1f;
        static constexpr float cBulletMass         = 10.0f;
        static constexpr float cBulletSpeed        = 100.0f;
    };
}
