// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/Types/LevelGraph.h"
#include "Common/World/Engine/Manager.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    class RaceGenerator
    {
    public:
        RaceGenerator() = delete;

        static void GenerateGraph
        (
            Types::Graph&,
            Engine::Manager&,
            const Types::Graph::VertexKeys&,
            bool flip = false
        );

        static void GenerateGraph
        (
            Types::Graph&,
            Engine::Manager&,
            const JPH::RVec3 offset
        );
        static void GenerateGraphPipe
        (
            Types::Graph& graph,
            Engine::Manager&,
            const JPH::RVec3 offset
        );
    };
}
