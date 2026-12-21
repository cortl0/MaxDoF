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

    void TurretSystem::FireAtShip(const JPH::RVec3& turretPos, const JPH::RVec3& shipPos)
    {
        if (!mWorldManager.PhysicsHavePlace())
            return;

        const JPH::RVec3 toShip = shipPos - turretPos;
        const double dist = toShip.Length();
        if (dist <= 1e-4)
            return;

        const JPH::Vec3 aimDir(
            static_cast<float>(toShip.GetX() / dist),
            static_cast<float>(toShip.GetY() / dist),
            static_cast<float>(toShip.GetZ() / dist)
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
            if (HasLineOfSightToShip(turretPos, shipPos))
            {
                FireAtShip(turretPos, shipPos);
                turret.fireCooldown = cReloadInterval;
            }
        }
    }
}
