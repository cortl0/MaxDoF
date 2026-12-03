// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/DeathmatchSpaceGraphGenerator.h"

#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"

namespace MaxDoF::Common::World::Maps::Generators::Generators
{
    void DeathmatchSpaceGraphGenerator::GenerateGraph(Types::Level::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 10.0f;
        const auto& nodesBaseIndex = graph.nodes.size();
        World::Maps::World::Maps::Meshes::Tetrahedron tetrahedron;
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

        tetrahedron.GenerateVetrices(offset, cArenaRadius * 5);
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
            const auto& tetrahedronNode0 = graph.nodes[nodesBaseIndex];
            const auto& tetrahedronNode1 = graph.nodes[nodesBaseIndex + 1];
            pipe.FillGraph(graph,
                {
                    .begin
                    {
                        .key = tetrahedronNode0.triangleKeys[i]
                    },
                    .end
                    {
                        .key = tetrahedronNode1.triangleKeys[i]
                    },
                    true
                }
            );
        }
    }
}
