// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/DeathmatchAsteroidRotGraphGenerator.h"

#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators::Generators
{
    void DeathmatchAsteroidRotGraphGenerator::GenerateGraph(Types::Level::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 5.0f;
        const auto& triangleBaseIndex = graph.triangles.size();
        const auto& nodeBaseIndex = graph.nodes.size();
        World::Maps::World::Maps::Meshes::Tetrahedron tetrahedron;
        World::Maps::World::Maps::Meshes::Triangle triangle;
        World::Maps::World::Maps::Meshes::Pipe pipe;

        tetrahedron.GenerateVetrices(offset, cArenaRadius);
        tetrahedron.FillGraph(graph,
            {
                .sides
                {{
                    {Types::Level::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Level::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Level::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Level::Graph::Triangle::Type::cOpenSpace, false}
                }}
            }
        );

        tetrahedron.GenerateVetrices(offset, cArenaRadius * 10.0);
        tetrahedron.FillGraph(graph,
            {
                .sides
                {{
                    {Types::Level::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Level::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Level::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Level::Graph::Triangle::Type::cOpenSpace, false}
                }}
            }
        );

        for (size_t i = 0; i < 4; ++i)
        {
            const auto& tetrahedronNode = graph.nodes[nodeBaseIndex];
            triangle.SetVertices(graph, graph.triangles[triangleBaseIndex + i]);
            auto normal = triangle.CalculateNormal();
            triangle.RotateAroundPivot(triangle.CalculateMiddle(), triangle.CalculateRotationQuat(-normal, -15.0f));
            triangle.Translate(-normal * cArenaRadius * 1.0);
            triangle.FillGraph(graph, {Types::Level::Graph::Triangle::Type::cOpenSpace, false});
            pipe.FillGraph(graph,
                {
                    .begin
                    {
                        .key = tetrahedronNode.triangleKeys[i]
                    },
                    .end
                    {
                        .key = graph.triangles.size() - 1
                    },
                    false
                }
            );
        }

        for (size_t i = 0; i < 4; ++i)
        {
            const auto& pipeNode = graph.nodes[nodeBaseIndex + 2 + i];
            const auto& tetrahedronNode = graph.nodes[nodeBaseIndex + 1];
            pipe.FillGraph(graph,
                {
                    .begin
                    {
                        .key = pipeNode.triangleKeys[1]
                    },
                    .end
                    {
                        .key = tetrahedronNode.triangleKeys[i]
                    },
                    false
                }
            );
        }
    }
}
