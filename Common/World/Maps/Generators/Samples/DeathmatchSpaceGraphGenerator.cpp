// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/DeathmatchSpaceGraphGenerator.h"

#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void DeathmatchSpaceGraphGenerator::GenerateGraph(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 10.0f;
        const auto& nodesBaseIndex = graph.nodes.size();
        Meshes::Tetrahedron tetrahedron;
        Meshes::Pipe pipe;

        tetrahedron.GenerateVetrices(offset, cArenaRadius);
        tetrahedron.FillGraph(graph,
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

        tetrahedron.GenerateVetrices(offset, cArenaRadius * 5);
        tetrahedron.FillGraph(graph,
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

        for (size_t i = 0; i < 4; ++i)
        {
            const auto& tetrahedronNode0 = graph.nodes[nodesBaseIndex];
            const auto& tetrahedronNode1 = graph.nodes[nodesBaseIndex + 1];
            const auto vk = Meshes::Tetrahedron::GetTrianglesVertexKeys()[i];
            pipe.FillGraph
            (
                graph,
                {
                    .begin = 
                    {
                        tetrahedronNode0.vertexKeys[vk[0]],
                        tetrahedronNode0.vertexKeys[vk[1]],
                        tetrahedronNode0.vertexKeys[vk[2]]
                    },
                    .end = 
                    {
                        tetrahedronNode1.vertexKeys[vk[0]],
                        tetrahedronNode1.vertexKeys[vk[1]],
                        tetrahedronNode1.vertexKeys[vk[2]]
                    }
                }
            );
        }
    }
}
