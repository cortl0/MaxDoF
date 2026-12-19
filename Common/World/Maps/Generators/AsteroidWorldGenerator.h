// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstdint>

#include "Common/Types/LevelGraph.h"
#include "Common/World/Maps/TopologyGraph.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    class AsteroidWorldGenerator
    {
    public:
        AsteroidWorldGenerator() = delete;

        static GeneratedWorld GenerateWorld(
            const JPH::RVec3& offset,
            const TopologyGenConfig& config = {}
        );

        static GeneratedWorld GenerateWorld(
            const JPH::RVec3& offset,
            std::uint32_t seed,
            const TopologyGenConfig& config = {}
        );

        static void GenerateGraph(Types::Graph& graph, const JPH::RVec3& offset);
        static void GenerateGraph(Types::Graph& graph, const JPH::RVec3& offset, std::uint32_t seed);
    };
}
