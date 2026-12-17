// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/HighLevelGraph.h"

#include <limits>
#include <utility>

#include "Common/Utils/PipeMath.h"
#include "Common/Utils/PipeSplinePlanner.h"
#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps
{
    namespace
    {
        // Канонический флип: v[0] остаётся якорем фазы, меняются только v[1] и v[2]
        Types::Graph::TriangleVertexKeys PrepareTargetKeys(
            const Types::Graph::TriangleVertexKeys& rawKeys,
            uint8_t shift,
            bool needFlip)
        {
            Types::Graph::TriangleVertexKeys res = {
                rawKeys[shift % 3],
                rawKeys[(shift + 1) % 3],
                rawKeys[(shift + 2) % 3]
            };

            if (needFlip)
                std::swap(res[1], res[2]);

            return res;
        }

        // Автоподбор сдвига {0, 1, 2} по минимальной сумме квадратов длин продольных рёбер
        // В HighLevelGraph.cpp замените FindBestPhaseShift на вариант с учётом поворота трассы:
        uint8_t FindBestPhaseShift(
            const Types::Graph& graph,
            const Types::Graph::TriangleVertexKeys& fromKeys,
            const Types::Graph::TriangleVertexKeys& rawToKeys,
            bool needFlip)
        {
            const JPH::RVec3 centerA = (graph.GetVertex(fromKeys[0]) + graph.GetVertex(fromKeys[1]) + graph.GetVertex(fromKeys[2])) / 3.0;
            const JPH::RVec3 centerB = (graph.GetVertex(rawToKeys[0]) + graph.GetVertex(rawToKeys[1]) + graph.GetVertex(rawToKeys[2])) / 3.0;

            const JPH::Vec3 dirA = -Utils::CalculatePoseFromVertices(graph, fromKeys).orientation.RotateAxisZ();
            const auto baseTarget = PrepareTargetKeys(rawToKeys, 0, needFlip);
            const JPH::Vec3 dirB = -Utils::CalculatePoseFromVertices(graph, baseTarget).orientation.RotateAxisZ();

            // Параллельно переносим радиус-векторы вершин старта на плоскость финиша
            const JPH::Quat transport = JPH::Quat::sFromTo(dirA, dirB);
            std::array<JPH::Vec3, 3> transportedRelA;
            for (int i = 0; i < 3; ++i)
                transportedRelA[i] = transport * Utils::RVec3_To_Vec3(graph.GetVertex(fromKeys[i]) - centerA);

            uint8_t bestShift = 0;
            double minCost = std::numeric_limits<double>::max();

            for (uint8_t s = 0; s < 3; ++s)
            {
                auto candidate = PrepareTargetKeys(rawToKeys, s, needFlip);
                double cost = 0.0;
                for (int i = 0; i < 3; ++i)
                {
                    JPH::Vec3 relB = Utils::RVec3_To_Vec3(graph.GetVertex(candidate[i]) - centerB);
                    cost += (transportedRelA[i] - relB).LengthSq();
                }

                if (cost < minCost)
                {
                    minCost = cost;
                    bestShift = s;
                }
            }
            return bestShift;
        }
    }

    HighLevelGraph::PortId HighLevelGraph::CreatePort(const Types::Graph::TriangleVertexKeys& keys, bool isTargetEnd)
    {
        const PortId id = mPorts.size();
        mPorts.push_back({keys, isTargetEnd});
        return id;
    }

    HighLevelGraph::TetrahedronHandle HighLevelGraph::AddTetrahedron(const JPH::RVec3& center, double radius)
    {
        const auto vertexBase = mGraph.vertices.size();
        Meshes::Tetrahedron tetrahedron;
        tetrahedron.GenerateVetrices(center, radius);
        tetrahedron.FillGraph(mGraph);

        TetrahedronHandle handle;
        const auto& sides = Meshes::Tetrahedron::GetTrianglesVertexKeys();
        for (std::size_t i = 0; i < 4; ++i)
        {
            handle.ports[i] = CreatePort(
                {
                    vertexBase + sides[i][0],
                    vertexBase + sides[i][1],
                    vertexBase + sides[i][2]
                },
                true
            );
        }
        return handle;
    }

    HighLevelGraph::PipeHandle HighLevelGraph::AddStraightPipe(
        const JPH::RVec3& startPos,
        const JPH::RVec3& endPos,
        float radius,
        const JPH::Quat& rot)
    {
        Meshes::Triangle tri;
        tri.GenerateRegularTriangleVertices(radius);
        tri.Rotate(rot);

        const auto baseIdx = mGraph.vertices.size();
        tri.Translate(startPos);
        tri.FillGraphVertices(mGraph);

        tri.Translate(endPos - startPos);
        tri.FillGraphVertices(mGraph);

        Types::Graph::TriangleVertexKeys beginKeys = {baseIdx + 0, baseIdx + 1, baseIdx + 2};
        Types::Graph::TriangleVertexKeys endKeys   = {baseIdx + 3, baseIdx + 4, baseIdx + 5};

        Meshes::Pipe pipe;
        pipe.FillGraph(mGraph, {.begin = beginKeys, .end = endKeys});

        return {
            .beginPort = CreatePort(beginKeys, false),
            .endPort   = CreatePort(endKeys,   true)
        };
    }

    HighLevelGraph::PortId HighLevelGraph::RegisterCustomTriangle(
        const Types::Graph::TriangleVertices& vertices,
        bool isTargetEnd)
    {
        const auto baseIdx = mGraph.vertices.size();
        mGraph.AddVertices(vertices);
        return CreatePort({baseIdx + 0, baseIdx + 1, baseIdx + 2}, isTargetEnd);
    }

    void HighLevelGraph::AddCap(PortId portId, bool flip)
    {
        auto keys = mPorts[portId].vertexKeys;
        if (flip)
            std::swap(keys[1], keys[2]);

        mGraph.AddTriangle(std::move(keys));
    }

    HighLevelGraph::PipeHandle HighLevelGraph::Connect
    (
        Engine::Manager& manager,
        PortId fromPort,
        PortId toPort,
        bool useSpline,
        uint8_t phaseShift,
        bool autoPhaseShift,
        bool flip)
    {
        const auto& srcPort = mPorts[fromPort];
        const auto& dstPort = mPorts[toPort];

        const bool needFlip = dstPort.isTargetEnd ^ flip;
        const uint8_t effectiveShift = autoPhaseShift
            ? FindBestPhaseShift(mGraph, srcPort.vertexKeys, dstPort.vertexKeys, needFlip)
            : phaseShift;

        const Types::Graph::TriangleVertexKeys targetKeys = PrepareTargetKeys(
            dstPort.vertexKeys,
            effectiveShift,
            needFlip
        );

        Meshes::Pipe pipe;

        if (!useSpline)
        {
            pipe.FillGraph(mGraph, {.begin = srcPort.vertexKeys, .end = targetKeys});
            return {fromPort, toPort};
        }

        const Types::Graph::TriangleVertices startTri = {
            mGraph.GetVertex(srcPort.vertexKeys[0]),
            mGraph.GetVertex(srcPort.vertexKeys[1]),
            mGraph.GetVertex(srcPort.vertexKeys[2])
        };
        const Types::Graph::TriangleVertices endTri = {
            mGraph.GetVertex(targetKeys[0]),
            mGraph.GetVertex(targetKeys[1]),
            mGraph.GetVertex(targetKeys[2])
        };

        const JPH::RVec3 startCenter = (startTri[0] + startTri[1] + startTri[2]) / 3.0;
        const JPH::Quat startInvRot  = Utils::CalculatePoseFromVertices(mGraph, srcPort.vertexKeys).orientation.Inversed();

        const auto poses = Utils::PipeSplinePlanner::Plan(startTri, endTri);

        Meshes::Triangle sectionTri;
        Types::Graph::TriangleVertexKeys prevKeys = srcPort.vertexKeys;

        for (const auto& pose : poses)
        {
            manager.createCube
            (
                Types::Entity::Type::cOtherObject, pose,
                JPH::Vec3(0.5f, 0.5f, 0.5f), 1000.0f, true
            );
            sectionTri.SetVertices(startTri);
            sectionTri.Translate(pose.position - startCenter);
            sectionTri.RotateAroundPivot(pose.position, (pose.orientation * startInvRot).Normalized());
            sectionTri.FillGraphVertices(mGraph);

            const auto baseIdx = mGraph.vertices.size();
            Types::Graph::TriangleVertexKeys currKeys = {baseIdx - 3, baseIdx - 2, baseIdx - 1};

            pipe.FillGraph(mGraph, {.begin = prevKeys, .end = currKeys});
            prevKeys = currKeys;
        }

        pipe.FillGraph(mGraph, {.begin = prevKeys, .end = targetKeys});
        return {fromPort, toPort};
    }
}
