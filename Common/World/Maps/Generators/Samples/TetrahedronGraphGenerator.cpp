// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/TetrahedronGraphGenerator.h"

#include "Common/World/Maps/HighLevelGraph.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void TetrahedronGraphGenerator::GenerateGraph(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 50.0f;
        HighLevelGraph hlGraph(graph);

        auto tetrahedron = hlGraph.AddTetrahedron(offset, cArenaRadius);

        for (std::size_t i = 0; i < 4; ++i)
            hlGraph.AddCap(tetrahedron.ports[i], false);
    }

    void TetrahedronGraphGenerator::GenerateInvertedGraph(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 10.0f;
        HighLevelGraph hlGraph(graph);

        auto tetrahedron = hlGraph.AddTetrahedron(offset, cArenaRadius);

        for (std::size_t i = 0; i < 4; ++i)
            hlGraph.AddCap(tetrahedron.ports[i], true);
    }
}
