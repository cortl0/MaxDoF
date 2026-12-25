// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Math/Real.h>
#include <Jolt/Math/Vec3.h>

namespace MaxDoF::Common::World::Engine
{
    class Manager;
}

namespace MaxDoF::Game::World::Engine
{
    class DisappearEffect
    {
    public:
        static void spawn(
            Common::World::Engine::Manager& manager,
            const JPH::RVec3& worldPos,
            const JPH::Vec3& normal = JPH::Vec3::sAxisY(),
            float maxRadius = 50.0f
        );
        static void clear();
    };
}
