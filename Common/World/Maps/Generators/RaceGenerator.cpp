// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/RaceGenerator.h"

#include "Common/World/Maps/Meshes/Constants.h"
#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/World/Maps/Meshes/Triangle.h"
#include "Common/Utils/PipeMath.h"
#include "Common/Utils/PipeSplinePlanner.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    void RaceGenerator::GenerateGraph
    (
        Types::Graph& graph,
        const Types::Graph::VertexKeys& vertexKeys
    )
    {
        float cPipeDiameter;
        {
            auto a = graph.GetVertex(vertexKeys[0]);
            auto b = graph.GetVertex(vertexKeys[1]);
            auto c = graph.GetVertex(vertexKeys[2]);
            auto averageLength = ((a - b).Length() + (b - c).Length() + (c - a).Length()) / 3;
            cPipeDiameter = averageLength;
        }

        auto triangleVertexKeysBegin = Types::Graph::Triangle::VertexKeys
        {
            vertexKeys[0],
            vertexKeys[1],
            vertexKeys[2]
        };

        auto triangleVertexKeysEnd = Types::Graph::Triangle::VertexKeys
        {
            vertexKeys[3],
            vertexKeys[4],
            vertexKeys[5]
        };

        const auto plan = Utils::PipeSplinePlanner::Plan(
            Utils::CalculatePoseFromVertices(graph, triangleVertexKeysBegin),
            Utils::CalculatePoseFromVertices(graph, triangleVertexKeysEnd),
            {
                .pipeDiameter      = cPipeDiameter,
                .maxTurnDeg        = 15.0f,
                .maxTwistPerSegDeg = 15.0f,
                .minBendRadius     = cPipeDiameter * 4.0
            }
        );

        Meshes::Triangle triangle;
        Meshes::Pipe pipe;
        const Meshes::Pipe::Config config{};

        for (std::size_t i = 1; i < plan.poses.size(); ++i)
        {
            triangle.SetVertices
            ({
                graph.GetVertex(vertexKeys[0]),
                graph.GetVertex(vertexKeys[1]),
                graph.GetVertex(vertexKeys[2])
            });

            triangle.Translate(plan.poses[i].position - plan.poses[0].position);
            triangle.RotateAroundPivot(plan.poses[i].position, plan.poses[i].orientation * plan.poses[0].orientation.Inversed());
            triangle.FillGraphVertices(graph);

            Meshes::Pipe::Config cfg = config;
            cfg.begin = triangleVertexKeysBegin;
            cfg.end =
            {
                graph.vertices.size() - 3,
                graph.vertices.size() - 2,
                graph.vertices.size() - 1,
            };
            pipe.FillGraph(graph, cfg);

            triangleVertexKeysBegin =
            {
                graph.vertices.size() - 3,
                graph.vertices.size() - 2,
                graph.vertices.size() - 1,
            };
        }
    }

    void RaceGenerator::GenerateGraph(Types::Graph& graph, const JPH::RVec3 offset)
    {
        const float cArenaRadius = 50.0f;
        const auto& tetrahedronIndex = graph.nodes.size();
        Meshes::Tetrahedron tetrahedron;
        Meshes::Triangle triangle;
        Meshes::Pipe pipe;

        tetrahedron.GenerateVetrices(offset, cArenaRadius);
        tetrahedron.FillGraph(graph);
        auto vertexBaseIndex = graph.vertices.size();

        for (std::size_t i = 0; i < 4; ++i)
        {
            const auto vk = Meshes::Tetrahedron::GetTrianglesVertexKeys()[i];
            const auto& tetrahedronNode = graph.nodes[tetrahedronIndex];
            triangle.SetVertices
            (
                Types::Graph::Triangle::Vertices
                {
                    graph.vertices[tetrahedronNode.vertexKeys[vk[0]]],
                    graph.vertices[tetrahedronNode.vertexKeys[vk[1]]],
                    graph.vertices[tetrahedronNode.vertexKeys[vk[2]]]
                }
            );
            triangle.ScaleAroundPivot(triangle.CalculateMiddle(triangle.GetVertices()), 0.5f);
            triangle.Translate(-triangle.CalculateNormal() * cArenaRadius);
            triangle.FillGraphVertices(graph);
            pipe.FillGraph(graph,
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

        auto vertexBegin = vertexBaseIndex + 0;
        auto vertexEnd = vertexBaseIndex + 3;
        GenerateGraph
        (
            graph,
            {
                vertexBegin,
                vertexBegin + 1,
                vertexBegin + 2,
                vertexEnd,
                vertexEnd + 2,
                vertexEnd + 1
            }
        );
        vertexBegin = vertexBaseIndex + 6;
        vertexEnd = vertexBaseIndex + 9;
        GenerateGraph
        (
            graph,
            {
                vertexBegin,
                vertexBegin + 1,
                vertexBegin + 2,
                vertexEnd,
                vertexEnd + 2,
                vertexEnd + 1
            }
        );
        return;
/*
        const auto& tetrahedronIndex1 = graph.nodes.size();
        {
            Meshes::Tetrahedron tetrahedron;
            tetrahedron.GenerateVetrices(JPH::RVec3::sZero(), cArenaRadius * 6.0f);

            tetrahedron.FillGraph(graph,
                {
                    .sides
                    {{
                        {Types::Graph::Triangle::Type::cSolidRock, false},
                        {Types::Graph::Triangle::Type::cSolidRock, false},
                        {Types::Graph::Triangle::Type::cOpenSpace, false},
                        {Types::Graph::Triangle::Type::cOpenSpace, false}
                    }}
                }
            );
        }

        for (std::size_t i = 2; i < 4; ++i)
        {
            const auto& pipeNode0 = graph.nodes[pipeIndex0 + i];
            const auto& tetrahedronNode1 = graph.nodes[tetrahedronIndex1];
            pipe.FillGraph
            (
                graph,
                {
                    .begin = graph.GetTriangleVertexKeys(pipeNode0.vertexKeys[1]),
                    .end = graph.GetTriangleVertexKeys(tetrahedronNode1.vertexKeys[i])
                }
            );
        }
*/
    }
}
