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
        Engine::Manager& manager,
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

            auto outPort = hlGraph.RegisterCustomTriangle(tri.GetVertices(), false);
            hlGraph.Connect(manager, centerRoom.ports[i], outPort, false);
            stubEnds[i] = outPort;
        }

        hlGraph.Connect(manager, stubEnds[0], stubEnds[1], true, 0, false, true);
        hlGraph.Connect(manager, stubEnds[2], stubEnds[3], true, 1, false, true);

    }

    void RaceGenerator::GenerateGraphPipe
    (
        Types::Graph& graph,
        Engine::Manager& manager,
        const JPH::RVec3 offset
    )
    {
        const float cArenaRadius = 5.0f;
        HighLevelGraph hlGraph(graph);
        Meshes::Triangle tri;

        tri.GenerateRegularTriangleVertices(cArenaRadius);
        tri.Translate(offset);
        auto port0 = hlGraph.RegisterCustomTriangle(tri.GetVertices(), false);

        // tri.RotateAroundPivot(tri.CalculateMiddle(), JPH::Quat(0.0f, 0.0f, 1.0f, 1.0f).Normalized());
        tri.Translate(JPH::RVec3(100.0, 100.0, -100.0));
        auto port1 = hlGraph.RegisterCustomTriangle(tri.GetVertices(), false);

        tri.ScaleAroundPivot(tri.CalculateMiddle(), 2.0f);
        auto port2 = hlGraph.RegisterCustomTriangle(tri.GetVertices(), false);

        tri.Translate(JPH::RVec3(-100.0, -100.0, 100.0));

        // tri.ScaleAroundPivot(tri.CalculateMiddle(), 0.5f);
        // tri.Translate(tri.CalculateNormal() * cArenaRadius * 50.0f + JPH::RVec3(-50.0, -50.0, 0.0));
        // tri.RotateAroundPivot(tri.CalculateMiddle(), JPH::Quat(0.0f, 0.0f, -1.0f, 1.0f).Normalized());
        // auto port3 = hlGraph.RegisterCustomTriangle(tri.GetVertices(), false);

        hlGraph.Connect(manager, port0, port1, true);
        hlGraph.Connect(manager, port1, port2, false);
        // hlGraph.Connect(manager, port2, port3, true);
        // hlGraph.Connect(port3, port0, false);
    }
}
