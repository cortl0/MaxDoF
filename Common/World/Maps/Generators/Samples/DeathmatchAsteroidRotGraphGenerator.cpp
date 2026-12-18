// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/DeathmatchAsteroidRotGraphGenerator.h"

#include "Common/World/Maps/HighLevelGraph.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void DeathmatchAsteroidRotGraphGenerator::GenerateGraph(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 5.0f;
        HighLevelGraph hlGraph(graph);

        auto innerArena = hlGraph.AddTetrahedron(offset, cArenaRadius);
        auto outerArena = hlGraph.AddTetrahedron(offset, cArenaRadius * 10.0);

        for (std::size_t i = 0; i < 4; ++i)
        {
            Meshes::Triangle triangle;
            triangle.SetVertices(graph, hlGraph.GetPortKeys(innerArena.ports[i]));

            auto normal = triangle.CalculateNormal();
            triangle.RotateAroundPivot(triangle.CalculateMiddle(), triangle.CalculateRotationQuat(-normal, -15.0f));
            triangle.Translate(-normal * cArenaRadius * 1.0);

            auto midPort = hlGraph.RegisterCustomTriangle(triangle.GetVertices(), false);
            hlGraph.Connect(innerArena.ports[i], midPort, false);
            hlGraph.Connect(midPort, outerArena.ports[i], false, 0, false, true);
        }
    }

    void DeathmatchAsteroidRotGraphGenerator::GenerateGraph1(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 35.0f;
        HighLevelGraph hlGraph(graph);

        auto innerArena = hlGraph.AddTetrahedron(offset, cArenaRadius);
        auto outerArena = hlGraph.AddTetrahedron(offset, cArenaRadius * 1.1f);

        for (std::size_t i = 0; i < 4; ++i)
        {
            Meshes::Triangle triangle;
            triangle.SetVertices(graph, hlGraph.GetPortKeys(innerArena.ports[i]));

            auto normal = triangle.CalculateNormal();
            // triangle.RotateAroundPivot(triangle.CalculateMiddle(), triangle.CalculateRotationQuat(-normal, -15.0f));
            triangle.ScaleAroundPivot(triangle.CalculateMiddle(), 0.1f);
            triangle.Translate(-normal * cArenaRadius * 0.25f);

            auto midPort = hlGraph.RegisterCustomTriangle(triangle.GetVertices(), false);
            hlGraph.Connect(innerArena.ports[i], midPort, false);
            hlGraph.Connect(midPort, outerArena.ports[i], false, 0, false, true);
        }
    }
}
