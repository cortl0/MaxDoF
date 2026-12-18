// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/PipeGraphGenerator.h"

#include "Common/World/Maps/HighLevelGraph.h"
#include "Common/World/Maps/Meshes/Constants.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void PipeGraphGenerator::GenerateGraph(Types::Graph& graph)
    {
        const double pipePos = 15.0;
        const double pipePosZ = 75.0;

        PipeGraphGenerator::GenerateGraph
        (
            graph, {pipePos, pipePos, -pipePosZ},
            JPH::Quat{0.0f, 0.0f, 0.25881905f, 0.96592583f},
            true, false, false
        );

        PipeGraphGenerator::GenerateGraph
        (
            graph, {-pipePos, pipePos, -pipePosZ},
            JPH::Quat{0.0f, 0.0f, -0.25881905f, 0.96592583f},
            true, false, false
        );

        PipeGraphGenerator::GenerateGraph(
            graph, {pipePos, -pipePos, -pipePosZ},
            JPH::Quat{0.0f, 0.0f, 0.25881905f, 0.96592583f},
            false, true, true
        );

        PipeGraphGenerator::GenerateGraph(
            graph, {-pipePos, -pipePos, -pipePosZ},
            JPH::Quat{0.0f, 0.0f, -0.25881905f, 0.96592583f},
            false, true, true
        );
    }

    void PipeGraphGenerator::GenerateGraph(
        Types::Graph& graph,
        JPH::RVec3 offset,
        JPH::Quat endRotation,
        bool beginTriangleFlip,
        bool endTriangleFlip,
        bool pipeFlip
    )
    {
        HighLevelGraph hlGraph(graph);
        Meshes::Triangle triangle0, triangle1;

        const float cPipeRadius = World::Maps::Meshes::cMinTriangleEdgeLength * 2.0f;
        const float cPipeLength = 50.0f;
        JPH::RVec3 pBegin(0.0f, 0.0f, cPipeLength / 2.0f);
        JPH::RVec3 pEnd(0.0f, 0.0f, -cPipeLength / 2.0f);

        triangle0.GenerateRegularTriangleVertices(cPipeRadius);
        triangle1.SetVertices(triangle0.GetVertices());
        triangle0.Translate(pBegin + offset);
        triangle1.RotateAroundPivot(pBegin, endRotation);
        triangle1.Translate(pEnd + offset);

        if (beginTriangleFlip)
            triangle0.Flip();

        auto beginPort = hlGraph.RegisterCustomTriangle(triangle0.GetVertices(), false);
        hlGraph.AddCap(beginPort, false);

        if (endTriangleFlip)
            triangle1.Flip();

        auto endPort = hlGraph.RegisterCustomTriangle(triangle1.GetVertices(), false);
        hlGraph.AddCap(endPort, false);

        if (pipeFlip)
        {
            auto swappedBegin = triangle0;
            swappedBegin.Flip();
            beginPort = hlGraph.RegisterCustomTriangle(swappedBegin.GetVertices(), false);
        }

        hlGraph.Connect(beginPort, endPort, false, 0, false, pipeFlip);
    }
}
