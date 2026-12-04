// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/DeathmatchGraphGenerator.h"

#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void DeathmatchGraphGenerator::GenerateGraph(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 50.0f;
        const auto& nodeBaseIndex = graph.nodes.size();
        Meshes::Tetrahedron tetrahedron;
        Meshes::Triangle triangle;
        Meshes::Pipe pipe;

        tetrahedron.GenerateVetrices(offset, cArenaRadius);
        tetrahedron.FillGraph
        (
            graph,
            {
                .sides
                {{
                    {Types::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Graph::Triangle::Type::cOpenSpace, false},
                    {Types::Graph::Triangle::Type::cOpenSpace, false}
                }}
            }
        );

        for (std::size_t i = 0; i < 4; ++i)
        {
            const auto vk = Meshes::Tetrahedron::GetTrianglesVertexKeys()[i];
            const auto& tetrahedronNode = graph.nodes[nodeBaseIndex];
            triangle.SetVertices
            (
                Types::Graph::Triangle::Vertices
                {
                    graph.vertices[tetrahedronNode.vertexKeys[vk[0]]],
                    graph.vertices[tetrahedronNode.vertexKeys[vk[1]]],
                    graph.vertices[tetrahedronNode.vertexKeys[vk[2]]]
                }
            );
            triangle.Translate(-triangle.CalculateNormal() * cArenaRadius);
            triangle.FillGraph(graph, {Types::Graph::Triangle::Type::cSolidRock, false});

            // graph.GetTriangleVertexKeys(tetrahedronNode.vertexKeys[i]);
            pipe.FillGraph
            (
                graph,
                {
                    .begin = 
                    {
                        tetrahedronNode.vertexKeys[vk[0]],
                        tetrahedronNode.vertexKeys[vk[1]],
                        tetrahedronNode.vertexKeys[vk[2]]
                    },
                    .end = graph.GetTriangleVertexKeys(graph.triangles.size() - 1)
                }
            );
        }
    }
}
