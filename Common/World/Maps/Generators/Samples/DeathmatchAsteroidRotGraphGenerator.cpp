// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/DeathmatchAsteroidRotGraphGenerator.h"

#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void DeathmatchAsteroidRotGraphGenerator::GenerateGraph(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 5.0f;
        const auto& nodeBaseIndex = graph.nodes.size();
        Meshes::Tetrahedron tetrahedron;
        Meshes::Triangle triangle;
        Meshes::Pipe pipe;

        tetrahedron.GenerateVetrices(offset, cArenaRadius);
        tetrahedron.FillGraph(graph);
        tetrahedron.GenerateVetrices(offset, cArenaRadius * 10.0);
        tetrahedron.FillGraph(graph);

        for (size_t i = 0; i < 4; ++i)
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
            auto normal = triangle.CalculateNormal();
            triangle.RotateAroundPivot(triangle.CalculateMiddle(), triangle.CalculateRotationQuat(-normal, -15.0f));
            triangle.Translate(-normal * cArenaRadius * 1.0);
            triangle.FillGraphVertices(graph);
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
                    .end =
                    {
                        graph.vertices.size() - 3,
                        graph.vertices.size() - 2,
                        graph.vertices.size() - 1,
                    }
                }
            );
        }

        for (size_t i = 0; i < 4; ++i)
        {
            const auto vk = Meshes::Tetrahedron::GetTrianglesVertexKeys()[i];
            const auto& pipeNode = graph.nodes[nodeBaseIndex + 2 + i];
            const auto& tetrahedronNode = graph.nodes[nodeBaseIndex + 1];

            const auto& beginVertexKeys = Types::Graph::Triangle::VertexKeys
            {
                pipeNode.vertexKeys[3] ,pipeNode.vertexKeys[4], pipeNode.vertexKeys[5]
            };

            pipe.FillGraph
            (
                graph,
                {
                    .begin = beginVertexKeys,
                    .end = 
                    {
                        tetrahedronNode.vertexKeys[vk[0]],
                        tetrahedronNode.vertexKeys[vk[1]],
                        tetrahedronNode.vertexKeys[vk[2]]
                    }
                }
            );
        }
    }

    void DeathmatchAsteroidRotGraphGenerator::GenerateGraph1(Types::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 35.0f;
        const auto& nodeBaseIndex = graph.nodes.size();
        Meshes::Tetrahedron tetrahedron;
        Meshes::Triangle triangle;
        Meshes::Pipe pipe;

        tetrahedron.GenerateVetrices(offset, cArenaRadius);
        tetrahedron.FillGraph(graph);
        tetrahedron.GenerateVetrices(offset, cArenaRadius * 1.1f);
        tetrahedron.FillGraph(graph);

        for (size_t i = 0; i < 4; ++i)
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
            auto normal = triangle.CalculateNormal();
            // triangle.RotateAroundPivot(triangle.CalculateMiddle(), triangle.CalculateRotationQuat(-normal, -15.0f));
            triangle.ScaleAroundPivot(triangle.CalculateMiddle(), 0.1f);
            triangle.Translate(-normal * cArenaRadius * 0.25f);
            triangle.FillGraphVertices(graph);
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
                    .end =
                    {
                        graph.vertices.size() - 3,
                        graph.vertices.size() - 2,
                        graph.vertices.size() - 1,
                    }
                }
            );
        }

        for (size_t i = 0; i < 4; ++i)
        {
            const auto vk = Meshes::Tetrahedron::GetTrianglesVertexKeys()[i];
            const auto& pipeNode = graph.nodes[nodeBaseIndex + 2 + i];
            const auto& tetrahedronNode = graph.nodes[nodeBaseIndex + 1];

            const auto& beginVertexKeys = Types::Graph::Triangle::VertexKeys
            {
                pipeNode.vertexKeys[3] ,pipeNode.vertexKeys[4], pipeNode.vertexKeys[5]
            };

            pipe.FillGraph
            (
                graph,
                {
                    .begin = beginVertexKeys,
                    .end = 
                    {
                        tetrahedronNode.vertexKeys[vk[0]],
                        tetrahedronNode.vertexKeys[vk[1]],
                        tetrahedronNode.vertexKeys[vk[2]]
                    }
                }
            );
        }
    }
}
