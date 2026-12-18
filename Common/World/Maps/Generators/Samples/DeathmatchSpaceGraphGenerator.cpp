// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/DeathmatchSpaceGraphGenerator.h"

#include "Common/World/Maps/HighLevelGraph.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void DeathmatchSpaceGraphGenerator::GenerateGraph(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 10.0f;
        HighLevelGraph hlGraph(graph);

        auto innerArena = hlGraph.AddTetrahedron(offset, cArenaRadius);
        auto outerArena = hlGraph.AddTetrahedron(offset, cArenaRadius * 5.0);

        for (std::size_t i = 0; i < 4; ++i)
        {
            hlGraph.Connect(innerArena.ports[i], outerArena.ports[i], false, 0, false, false);
        }
    }
}
