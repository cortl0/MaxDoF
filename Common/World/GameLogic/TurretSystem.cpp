// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/GameLogic/TurretSystem.h"

#include <algorithm>
#include <cmath>

#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>

#ifdef MAXDOF_CLIENT_BUILD
#include "Game/World/Engine/Audio/Sounds.h"
#endif

namespace MaxDoF::Common::World::GameLogic
{
    namespace
    {
        class TurretLineOfSightFilter final : public JPH::BodyFilter
        {
        public:
            bool ShouldCollideLocked(const JPH::Body& inBody) const override
            {
                const auto type = static_cast<Types::Entity::Type>(inBody.GetUserData());
                return
                    type != Types::Entity::Type::cBullet &&
                    type != Types::Entity::Type::cTurret &&
                    type != Types::Entity::Type::cNavBuoy &&
                    type != Types::Entity::Type::cArtifact;
            }
        };
    }

    TurretSystem::TurretSystem(World::Engine::Manager& worldManager) noexcept
        : mWorldManager(worldManager)
    {
    }

    void TurretSystem::RegisterTurret(JPH::BodyID bodyId)
    {
        if (bodyId.IsInvalid())
            return;

        JPH::RVec3 turretPos = JPH::RVec3::sZero();
        if (auto* bodyInterface = mWorldManager.getBodyInterface(); bodyInterface && bodyInterface->IsAdded(bodyId))
            turretPos = bodyInterface->GetPosition(bodyId);

        mTurrets.push_back(TurretRecord{
            .bodyId = bodyId,
            .position = turretPos,
            .fireCooldown = 0.0f
        });

#ifdef MAXDOF_CLIENT_BUILD
        mWorldManager.CreateSound(turretPos, Game::World::Engine::Audio::Sounds::cMusic);
#endif
    }

    void TurretSystem::RemoveTurret(JPH::uint32 bodyIndex) noexcept
    {
        auto it = std::find_if(mTurrets.begin(), mTurrets.end(), [bodyIndex](const TurretRecord& rec) {
            return rec.bodyId.GetIndex() == bodyIndex;
        });

        if (it != mTurrets.end())
        {
#ifdef MAXDOF_CLIENT_BUILD
            mWorldManager.StopSound(it->position, Game::World::Engine::Audio::Sounds::cMusic);
#endif
            mTurrets.erase(it);
        }
    }

    void TurretSystem::Clear() noexcept
    {
#ifdef MAXDOF_CLIENT_BUILD
        for (const auto& turret : mTurrets)
            mWorldManager.StopSound(turret.position, Game::World::Engine::Audio::Sounds::cMusic);
#endif
        mTurrets.clear();
    }

    JPH::RVec3 TurretSystem::ComputeInterceptPoint(
        const JPH::RVec3& turretPos,
        const JPH::RVec3& shipPos,
        const JPH::Vec3& shipVel) const noexcept
    {
        const JPH::RVec3 relPos = shipPos - turretPos;
        const double rx = relPos.GetX();
        const double ry = relPos.GetY();
        const double rz = relPos.GetZ();

        const double vx = static_cast<double>(shipVel.GetX());
        const double vy = static_cast<double>(shipVel.GetY());
        const double vz = static_cast<double>(shipVel.GetZ());

        const double speed = static_cast<double>(cBulletSpeed);
        const double a = (vx * vx + vy * vy + vz * vz) - (speed * speed);
        const double b = 2.0 * (rx * vx + ry * vy + rz * vz);
        const double c = rx * rx + ry * ry + rz * rz;

        double t = -1.0;
        if (std::abs(a) < 1e-6)
        {
            if (std::abs(b) > 1e-6)
                t = -c / b;
        }
        else
        {
            const double discriminant = b * b - 4.0 * a * c;
            if (discriminant >= 0.0)
            {
                const double sqrtD = std::sqrt(discriminant);
                const double t1 = (-b - sqrtD) / (2.0 * a);
                const double t2 = (-b + sqrtD) / (2.0 * a);

                if (t1 > 0.0 && t2 > 0.0)
                    t = std::min(t1, t2);
                else if (t1 > 0.0)
                    t = t1;
                else if (t2 > 0.0)
                    t = t2;
            }
        }

        // Защита от некорректных/слишком дальних корней (например, при убегании быстрее снаряда)
        const double maxLeadTime = static_cast<double>(cDetectionRange / cBulletSpeed) * 1.5;
        if (t <= 0.0 || t > maxLeadTime)
            return shipPos;

        constexpr double cLeadFactor = 0.5; // 0.0 = без упреждения, 1.0 = полное упреждение
        const double effectiveLeadTime = t * cLeadFactor;

        return shipPos + JPH::RVec3(vx * effectiveLeadTime, vy * effectiveLeadTime, vz * effectiveLeadTime);
    }

    bool TurretSystem::HasLineOfSightToShip(const JPH::RVec3& turretPos, const JPH::RVec3& shipPos) const
    {
        const auto* physSys = mWorldManager.getPhysicsSystem();
        if (!physSys)
            return false;

        const JPH::RVec3 toShip = shipPos - turretPos;
        const double dist = toShip.Length();
        if (dist <= 1e-4 || dist > static_cast<double>(cDetectionRange))
            return false;

        const JPH::Vec3 rayVec(
            static_cast<float>(toShip.GetX()),
            static_cast<float>(toShip.GetY()),
            static_cast<float>(toShip.GetZ())
        );

        const JPH::RRayCast ray(turretPos, rayVec);
        JPH::RayCastResult hit;
        const TurretLineOfSightFilter filter;
        const JPH::BroadPhaseLayerFilter bpFilter;
        const JPH::ObjectLayerFilter objFilter;

        if (!physSys->GetNarrowPhaseQuery().CastRay(ray, hit, bpFilter, objFilter, filter))
            return false;

        return hit.mBodyID == mWorldManager.getShipBodyId();
    }

    bool TurretSystem::IsPathClearToPoint(const JPH::RVec3& turretPos, const JPH::RVec3& targetPos) const
    {
        const auto* physSys = mWorldManager.getPhysicsSystem();
        if (!physSys)
            return false;

        const JPH::RVec3 toTarget = targetPos - turretPos;
        const double dist = toTarget.Length();
        if (dist <= 1e-4)
            return false;

        const JPH::Vec3 rayVec(
            static_cast<float>(toTarget.GetX()),
            static_cast<float>(toTarget.GetY()),
            static_cast<float>(toTarget.GetZ())
        );

        const JPH::RRayCast ray(turretPos, rayVec);
        JPH::RayCastResult hit;
        const TurretLineOfSightFilter filter;
        const JPH::BroadPhaseLayerFilter bpFilter;
        const JPH::ObjectLayerFilter objFilter;

        if (!physSys->GetNarrowPhaseQuery().CastRay(ray, hit, bpFilter, objFilter, filter))
            return true;

        return hit.mBodyID == mWorldManager.getShipBodyId();
    }

    void TurretSystem::FireAtPoint(const JPH::RVec3& turretPos, const JPH::RVec3& targetPos)
    {
        if (!mWorldManager.PhysicsHavePlace())
            return;

        const JPH::RVec3 toTarget = targetPos - turretPos;
        const double dist = toTarget.Length();
        if (dist <= 1e-4)
            return;

        const JPH::Vec3 aimDir(
            static_cast<float>(toTarget.GetX() / dist),
            static_cast<float>(toTarget.GetY() / dist),
            static_cast<float>(toTarget.GetZ() / dist)
        );

        const double muzzleOffset = static_cast<double>(cTurretRadius + cBulletRadius + 0.15f);
        const JPH::RVec3 spawnPos = turretPos + JPH::RVec3(aimDir) * muzzleOffset;
        const JPH::Quat bulletRot = JPH::Quat::sFromTo(-JPH::Vec3::sAxisZ(), aimDir).Normalized();

        auto& bullet = mWorldManager.createSphere(
            Types::Entity::Type::cBullet,
            Types::PhysPose{ spawnPos, bulletRot },
            cBulletRadius,
            cBulletMass,
            true,
            true
        );

        const JPH::Vec3 impulse = aimDir * (cBulletMass * cBulletSpeed);
        mWorldManager.getBodyInterface()->AddImpulse(bullet.physId, impulse);

#ifdef MAXDOF_CLIENT_BUILD
        mWorldManager.CreateSound(spawnPos, Game::World::Engine::Audio::Sounds::cLaunch);
#endif
    }

    void TurretSystem::Update(float timeSinceLast)
    {
        const JPH::BodyID shipId = mWorldManager.getShipBodyId();
        auto* bodyInterface = mWorldManager.getBodyInterface();
        if (!bodyInterface || shipId.IsInvalid() || !bodyInterface->IsAdded(shipId))
            return;

        const JPH::RVec3 shipPos = bodyInterface->GetPosition(shipId);
        const JPH::Vec3 shipVel = bodyInterface->GetLinearVelocity(shipId);

        for (auto& turret : mTurrets)
        {
            if (turret.bodyId.IsInvalid() || !bodyInterface->IsAdded(turret.bodyId))
                continue;

            if (turret.fireCooldown > 0.0f)
            {
                turret.fireCooldown -= timeSinceLast;
                continue;
            }

            const JPH::RVec3 turretPos = bodyInterface->GetPosition(turret.bodyId);
            if (!HasLineOfSightToShip(turretPos, shipPos))
                continue;

            JPH::RVec3 aimPoint = ComputeInterceptPoint(turretPos, shipPos, shipVel);
            if (!IsPathClearToPoint(turretPos, aimPoint))
                aimPoint = shipPos;

            FireAtPoint(turretPos, aimPoint);
            turret.fireCooldown = cReloadInterval;
        }
    }
}
