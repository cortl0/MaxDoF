// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/HighLevelGraph.h"

#include <limits>
#include <utility>

#include "Common/Utils/PipeMath.h"
#include "Common/World/Maps/Meshes/Pipe.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps
{
    namespace
    {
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

    HighLevelGraph::PortId HighLevelGraph::CreatePort(const Types::Graph::TriangleVertexKeys& keys)
    {
        const PortId id = mPorts.size();
        mPorts.push_back({keys});
        return id;
    }

    HighLevelGraph::TetrahedronHandle HighLevelGraph::AddTetrahedron(const JPH::RVec3& center, double radius)
    {
        const auto vertexBase = mGraph.vertices.size();
        const auto nodeBase   = mGraph.nodes.size();

        Meshes::Tetrahedron tetrahedron;
        tetrahedron.GenerateVertices(center, radius);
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
                }
            );
        }

        handle.slice = GraphSlice{
            .firstVertex = vertexBase,
            .vertexCount = mGraph.vertices.size() - vertexBase,
            .firstNode   = nodeBase,
            .nodeCount   = mGraph.nodes.size() - nodeBase
        };
        return handle;
    }

    HighLevelGraph::PipeHandle HighLevelGraph::AddStraightPipe(
        const JPH::RVec3& startPos,
        const JPH::RVec3& endPos,
        float radius,
        const JPH::Quat& rot)
    {
        const auto vertexBase = mGraph.vertices.size();
        const auto nodeBase   = mGraph.nodes.size();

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
            .beginPort = CreatePort(beginKeys),
            .endPort   = CreatePort(endKeys),
            .slice     = GraphSlice{
                .firstVertex = vertexBase,
                .vertexCount = mGraph.vertices.size() - vertexBase,
                .firstNode   = nodeBase,
                .nodeCount   = mGraph.nodes.size() - nodeBase
            }
        };
    }

    HighLevelGraph::PortId HighLevelGraph::RegisterCustomTriangle(
        const Types::Graph::TriangleVertices& vertices)
    {
        const auto baseIdx = mGraph.vertices.size();
        mGraph.AddVertices(vertices);
        return CreatePort({baseIdx + 0, baseIdx + 1, baseIdx + 2});
    }

    HighLevelGraph::GraphSlice HighLevelGraph::AddCap(PortId portId, bool flip)
    {
        const auto vertexBase = mGraph.vertices.size();
        const auto nodeBase   = mGraph.nodes.size();

        auto keys = mPorts[portId].vertexKeys;
        if (flip)
            std::swap(keys[1], keys[2]);

        mGraph.AddNode
        (
            Types::Graph::Node::Type::cTriangle,
            Types::Graph::VertexKeys{keys[0], keys[1], keys[2]}
        );

        return GraphSlice{
            .firstVertex = vertexBase,
            .vertexCount = mGraph.vertices.size() - vertexBase,
            .firstNode   = nodeBase,
            .nodeCount   = mGraph.nodes.size() - nodeBase
        };
    }
    std::optional<std::vector<Types::PhysPose>> HighLevelGraph::PreviewConnection
    (
        PortId fromPort,
        PortId toPort,
        bool useSpline,
        uint8_t phaseShift,
        bool autoPhaseShift) const
    {
        if (!useSpline)
            return std::vector<Types::PhysPose>{};

        const auto& srcPort = mPorts[fromPort];
        const auto& dstPort = mPorts[toPort];

        const uint8_t effectiveShift = autoPhaseShift
            ? FindBestPhaseShift(mGraph, srcPort.vertexKeys, dstPort.vertexKeys, false)
            : phaseShift;

        const Types::Graph::TriangleVertexKeys rawTargetKeys = PrepareTargetKeys(
            dstPort.vertexKeys,
            effectiveShift,
            false
        );

        const Types::Graph::TriangleVertices startTri = {
            mGraph.GetVertex(srcPort.vertexKeys[0]),
            mGraph.GetVertex(srcPort.vertexKeys[1]),
            mGraph.GetVertex(srcPort.vertexKeys[2])
        };
        const Types::Graph::TriangleVertices endTri = {
            mGraph.GetVertex(rawTargetKeys[0]),
            mGraph.GetVertex(rawTargetKeys[1]),
            mGraph.GetVertex(rawTargetKeys[2])
        };

        return Utils::PipeSplinePlanner::Plan(
            startTri,
            endTri,
            mConfig.defaultTurnAndTwistDeg,
            mConfig.minRingLengthFactor,
            mConfig.minSegmentLengthFactor,
            mConfig.enforceCurvature
        );
    }

    HighLevelGraph::PipeHandle HighLevelGraph::CommitConnection
    (
        PortId fromPort,
        PortId toPort,
        const std::vector<Types::PhysPose>& intermediatePoses,
        uint8_t phaseShift,
        bool autoPhaseShift,
        bool flip)
    {
        const auto vertexBase = mGraph.vertices.size();
        const auto nodeBase   = mGraph.nodes.size();

        const auto& srcPort = mPorts[fromPort];
        const auto& dstPort = mPorts[toPort];

        const uint8_t effectiveShift = autoPhaseShift
            ? FindBestPhaseShift(mGraph, srcPort.vertexKeys, dstPort.vertexKeys, false)
            : phaseShift;

        const Types::Graph::TriangleVertexKeys rawTargetKeys = PrepareTargetKeys(
            dstPort.vertexKeys,
            effectiveShift,
            false
        );

        auto emitSegment = [&](Types::Graph::TriangleVertexKeys a, Types::Graph::TriangleVertexKeys b)
        {
            if (flip)
            {
                std::swap(a[1], a[2]);
                std::swap(b[1], b[2]);
            }
            Meshes::Pipe pipe;
            pipe.FillGraph(mGraph, {.begin = a, .end = b});
        };

        if (intermediatePoses.empty())
        {
            emitSegment(srcPort.vertexKeys, rawTargetKeys);
            return {
                .beginPort = fromPort,
                .endPort   = toPort,
                .slice     = GraphSlice{
                    .firstVertex = vertexBase,
                    .vertexCount = mGraph.vertices.size() - vertexBase,
                    .firstNode   = nodeBase,
                    .nodeCount   = mGraph.nodes.size() - nodeBase
                }
            };
        }

        const Types::Graph::TriangleVertices startTri = {
            mGraph.GetVertex(srcPort.vertexKeys[0]),
            mGraph.GetVertex(srcPort.vertexKeys[1]),
            mGraph.GetVertex(srcPort.vertexKeys[2])
        };

        const JPH::RVec3 startCenter = (startTri[0] + startTri[1] + startTri[2]) / 3.0;
        const JPH::Quat startInvRot  = Utils::CalculatePoseFromVertices(mGraph, srcPort.vertexKeys).orientation.Inversed();

        Meshes::Triangle sectionTri;
        Types::Graph::TriangleVertexKeys prevKeys = srcPort.vertexKeys;

        for (const auto& pose : intermediatePoses)
        {
            sectionTri.SetVertices(startTri);
            sectionTri.Translate(pose.position - startCenter);
            sectionTri.RotateAroundPivot(pose.position, (pose.orientation * startInvRot).Normalized());
            sectionTri.FillGraphVertices(mGraph);

            const auto baseIdx = mGraph.vertices.size();
            Types::Graph::TriangleVertexKeys currKeys = {baseIdx - 3, baseIdx - 2, baseIdx - 1};

            emitSegment(prevKeys, currKeys);
            prevKeys = currKeys;
        }

        emitSegment(prevKeys, rawTargetKeys);
        return {
            .beginPort = fromPort,
            .endPort   = toPort,
            .slice     = GraphSlice{
                .firstVertex = vertexBase,
                .vertexCount = mGraph.vertices.size() - vertexBase,
                .firstNode   = nodeBase,
                .nodeCount   = mGraph.nodes.size() - nodeBase
            }
        };
    }

    HighLevelGraph::PipeHandle HighLevelGraph::Connect
    (
        PortId fromPort,
        PortId toPort,
        bool useSpline,
        uint8_t phaseShift,
        bool autoPhaseShift,
        bool flip)
    {
        const auto posesOpt = PreviewConnection(fromPort, toPort, useSpline, phaseShift, autoPhaseShift);
        return CommitConnection(
            fromPort,
            toPort,
            posesOpt.value_or(std::vector<Types::PhysPose>{}),
            phaseShift,
            autoPhaseShift,
            flip
        );
    }
}
