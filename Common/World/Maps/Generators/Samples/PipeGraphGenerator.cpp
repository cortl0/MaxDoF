// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/PipeGraphGenerator.h"

#include "Common/World/Maps/Meshes/Constants.h"
#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators::Generators
{
    void PipeGraphGenerator::GenerateGraph(Types::Level::Graph& graph)
    {
        const double pipePos = 15.0;
        const double pipePosZ = 75.0;

        World::Maps::Generators::PipeGraphGenerator::GenerateGraph(graph, {pipePos, pipePos, -pipePosZ}, JPH::Quat{0.0f, 0.0f, 0.25881905f, 0.96592583f},
            false, true,
        {
            .begin
            {
                .key = graph.triangles.size()
            },
            .end
            {
                .key = graph.triangles.size() + 1
            },
            true
        });

        World::Maps::Generators::PipeGraphGenerator::GenerateGraph(graph, {-pipePos, pipePos, -pipePosZ}, JPH::Quat{0.0f, 0.0f, -0.25881905f, 0.96592583f},
            false, true,
            {
                .begin
                {
                    .key = graph.triangles.size()
                },
                .end
                {
                    .key = graph.triangles.size() + 1
                },
                true
            }
        );

        World::Maps::Generators::PipeGraphGenerator::GenerateGraph(graph, {pipePos, -pipePos, -pipePosZ}, JPH::Quat{0.0f, 0.0f, 0.25881905f, 0.96592583f},
            true, false,
            {
                .begin
                {
                    .key = graph.triangles.size()
                },
                .end
                {
                    .key = graph.triangles.size() + 1
                },
                false
            }
        );

        World::Maps::Generators::PipeGraphGenerator::GenerateGraph(graph, {-pipePos, -pipePos, -pipePosZ}, JPH::Quat{0.0f, 0.0f, -0.25881905f, 0.96592583f},
            true, false,
            {
                .begin
                {
                    .key = graph.triangles.size()
                },
                .end
                {
                    .key = graph.triangles.size() + 1
                },
                false
            }
        );
    }

    void PipeGraphGenerator::GenerateGraph(
        Types::Level::Graph& graph,
        JPH::RVec3 halfSize,
        JPH::Quat endRotation,
        bool beginFlip,
        bool endFlip,
        const World::Maps::World::Maps::Meshes::Pipe::Config& config
    )
    {
        World::Maps::World::Maps::Meshes::Triangle triangle0, triangle1;
        World::Maps::World::Maps::Meshes::Pipe pipe;
        const float cPipeRadius = World::Maps::Meshes::cMinTriangleEdgeLength * 2.0;
        const float cPipeLength = 50.0f;
        JPH::RVec3 pBegin(0.0f, 0.0f, -cPipeLength / 2.0f);
        JPH::RVec3 pEnd(0.0f, 0.0f, cPipeLength / 2.0f);
        triangle0.GenerateRegularTriangleVertices(cPipeRadius);
        triangle1.SetVertices(triangle0.GetVertices());
        triangle0.Translate(pBegin + halfSize);
        triangle1.RotateAroundPivot(pBegin, endRotation);
        triangle1.Translate(pEnd + halfSize);
        triangle0.FillGraph(graph, {Types::Level::Graph::Triangle::Type::cSolidRock, beginFlip});
        triangle1.FillGraph(graph, {Types::Level::Graph::Triangle::Type::cSolidRock, endFlip});
        pipe.FillGraph(graph, config);
    }

}
