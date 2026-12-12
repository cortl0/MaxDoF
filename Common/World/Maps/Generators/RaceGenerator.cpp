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
        Engine::Manager& manager,
        const Types::Graph::VertexKeys& vertexKeys,
        bool flip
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
        const JPH::Vec3 cPoseCubeHalfSize(0.5f, 0.5f, 0.5f);
        if(flip)
            std::swap(triangleVertexKeysBegin[1], triangleVertexKeysBegin[2]);
        for (std::size_t i = 1; i < plan.poses.size(); ++i)
        {
            if(!(i % 3) && (manager.PhysicsHavePlace()))
            {
                manager.createCube(
                    Types::Entity::Type::cOtherObject,
                    plan.poses[i],
                    cPoseCubeHalfSize,
                    1000.0f,
                    true
                );
            }

            if(flip)
                triangle.SetVertices
                ({
                    graph.GetVertex(vertexKeys[0]),
                    graph.GetVertex(vertexKeys[2]),
                    graph.GetVertex(vertexKeys[1])
                });
            else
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

    void RaceGenerator::GenerateGraph
    (
        Types::Graph& graph,
        Engine::Manager& manager,
        const JPH::RVec3 offset
    )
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
            manager,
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
            manager,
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

    void RaceGenerator::GenerateGraphPipe
    (
        Types::Graph& graph,
        Engine::Manager& manager,
        const JPH::RVec3 offset
    )
    {
        const float cArenaRadius = 5.0f;
        Meshes::Triangle triangle;
        Meshes::Pipe pipe;

        auto vertexBaseIndex = graph.vertices.size();
        triangle.GenerateRegularTriangleVertices(cArenaRadius);
        triangle.Translate(offset);
        triangle.FillGraphVertices(graph);
        triangle.RotateAroundPivot(triangle.CalculateMiddle(), JPH::Quat(0.0f, 0.0f, 1.0f, 1.0f).Normalized());
        triangle.Translate(-triangle.CalculateNormal() * cArenaRadius * 50.0f);
        triangle.Translate({50.0f, 50.0f, 0.0f});
        // triangle.Flip();
        triangle.FillGraphVertices(graph);

        auto vertexBegin = vertexBaseIndex + 0;
        auto vertexEnd = vertexBaseIndex + 3;
        GenerateGraph
        (
            graph,
            manager,
            {
                vertexBegin,
                vertexBegin + 1,
                vertexBegin + 2,
                vertexEnd,
                vertexEnd + 1,
                vertexEnd + 2
            }
        );

        vertexBegin = graph.vertices.size() - 3;
        vertexEnd = vertexBegin + 3;
        triangle.SetVertices
        ({
            graph.vertices[vertexBegin],
            graph.vertices[vertexBegin + 1],
            graph.vertices[vertexBegin + 2]
        });
        triangle.ScaleAroundPivot(triangle.CalculateMiddle(triangle.GetVertices()), 2.0f);
        triangle.FillGraphVertices(graph);
        pipe.FillGraph
        (
            graph,
            {
                .begin =
                {
                    vertexBegin,
                    vertexBegin + 1,
                    vertexBegin + 2
                },
                .end =
                {
                    vertexEnd,
                    vertexEnd + 1,
                    vertexEnd + 2
                }
            }
        );
        vertexBegin = graph.vertices.size() - 3;
        vertexEnd = vertexBegin + 3;
        triangle.Translate(triangle.CalculateNormal() * cArenaRadius * 50.0f);
        triangle.Translate({-50.0f, -50.0f, 0.0f});
        triangle.RotateAroundPivot(triangle.CalculateMiddle(), JPH::Quat(0.0f, 0.0f, -1.0f, 1.0f).Normalized());
        triangle.FillGraphVertices(graph);
        GenerateGraph
        (
            graph,
            manager,
            {
                vertexBegin,
                vertexBegin + 2,
                vertexBegin + 1,
                vertexEnd,
                vertexEnd + 2,
                vertexEnd + 1
            },
            true
        );
        
        vertexBegin = graph.vertices.size() - 3;
        pipe.FillGraph
        (
            graph,
            {
                .begin =
                {
                    vertexBegin,
                    vertexBegin + 1,
                    vertexBegin + 2
                },
                .end =
                {
                    vertexBaseIndex,
                    vertexBaseIndex + 1,
                    vertexBaseIndex + 2
                }
            }
        );
    }
}
