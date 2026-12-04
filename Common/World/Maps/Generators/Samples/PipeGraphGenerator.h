// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/Types/LevelGraph.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    class PipeGraphGenerator
    {
    public:
        PipeGraphGenerator() = delete;

        static void GenerateGraph(Types::Graph&);
        static void GenerateGraph
        (
            Types::Graph&,
            JPH::RVec3 offset,
            JPH::Quat endRotation,
            bool beginTriangleFlip,
            bool endTriangleFlip,
            bool pipeFlip
        );
    };
}

