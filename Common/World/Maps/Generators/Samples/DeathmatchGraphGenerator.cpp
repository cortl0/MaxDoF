// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/DeathmatchGraphGenerator.h"

#include "Common/World/Maps/HighLevelGraph.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void DeathmatchGraphGenerator::GenerateGraph(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 50.0f;
        HighLevelGraph hlGraph(graph);

        auto arena = hlGraph.AddTetrahedron(offset, cArenaRadius);

        for (std::size_t i = 0; i < 4; ++i)
        {
            Meshes::Triangle triangle;
            triangle.SetVertices(graph, hlGraph.GetPortKeys(arena.ports[i]));
            triangle.Translate(-triangle.CalculateNormal() * cArenaRadius);

            auto endPort = hlGraph.RegisterCustomTriangle(triangle.GetVertices(), false);
            hlGraph.AddCap(endPort);
            hlGraph.Connect(arena.ports[i], endPort, false);
        }
    }
}
