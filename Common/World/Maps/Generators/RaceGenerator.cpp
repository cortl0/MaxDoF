// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/RaceGenerator.h"

#include "Common/World/Maps/HighLevelGraph.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void RaceGenerator::GenerateGraph
    (
        Types::Graph& graph,
        const JPH::RVec3 offset
    )
    {
        const float cArenaRadius = 50.0f;
        HighLevelGraph hlGraph(graph);

        auto centerRoom = hlGraph.AddTetrahedron(offset, cArenaRadius);

        std::array<HighLevelGraph::PortId, 4> stubEnds{};
        for (std::size_t i = 0; i < 4; ++i)
        {
            Meshes::Triangle tri;
            tri.SetVertices(graph, hlGraph.GetPortKeys(centerRoom.ports[i]));
            tri.ScaleAroundPivot(tri.CalculateMiddle(), 0.5f);
            tri.Translate(-tri.CalculateNormal() * cArenaRadius);

            auto outPort = hlGraph.RegisterCustomTriangle(tri.GetVertices());
            hlGraph.Connect(centerRoom.ports[i], outPort, false);

            if (i % 2 == 1)
            {
                tri.Flip();
                outPort = hlGraph.RegisterCustomTriangle(tri.GetVertices());
            }

            stubEnds[i] = outPort;
            // stubEnds[i] = centerRoom.ports[i];
        }

        hlGraph.Connect(stubEnds[0], stubEnds[1], true, 0, false, false);
        hlGraph.Connect(stubEnds[2], stubEnds[3], true, 1, false, false);
    }

    void RaceGenerator::GenerateGraphPipe
    (
        Types::Graph& graph,
        const JPH::RVec3 offset
    )
    {
        const float cArenaRadius = 5.0f;
        HighLevelGraph hlGraph(graph);

        // 1. Внутренние сечения
        Meshes::Triangle innerStart;
        innerStart.GenerateRegularTriangleVertices(cArenaRadius);
        innerStart.Translate(offset);

        Meshes::Triangle innerEnd = innerStart;
        innerEnd.Translate(JPH::RVec3(100.0, 100.0, -100.0));
        innerEnd.RotateAroundPivot(innerEnd.CalculateMiddle(), JPH::Quat{0,0,1,4}.Normalized());

        // 2. Внешние сечения (простое масштабирование без Flip!)
        Meshes::Triangle outerStart = innerStart;
        outerStart.ScaleAroundPivot(outerStart.CalculateMiddle(), 2.0f);

        Meshes::Triangle outerEnd = innerEnd;
        outerEnd.ScaleAroundPivot(outerEnd.CalculateMiddle(), 2.0f);

        auto inStartPort  = hlGraph.RegisterCustomTriangle(innerStart.GetVertices());
        auto inEndPort    = hlGraph.RegisterCustomTriangle(innerEnd.GetVertices());
        auto outStartPort = hlGraph.RegisterCustomTriangle(outerStart.GetVertices());
        auto outEndPort   = hlGraph.RegisterCustomTriangle(outerEnd.GetVertices());

        // 3. Внутренний туннель (flip = false -> нормали внутрь)
        hlGraph.Connect(inStartPort, inEndPort, true, 0, false, false);

        // 4. Внешний кожух по той же траектории (flip = true -> нормали наружу)
        hlGraph.Connect(outStartPort, outEndPort, true, 0, false, true);

        // 5. Торцевые фланцы на старте и финише (нормали наружу от толстой стенки)
        hlGraph.Connect(outStartPort, inStartPort, false, 0, false, false);
        hlGraph.Connect(inEndPort, outEndPort, false, 0, false, false);
    }
}
