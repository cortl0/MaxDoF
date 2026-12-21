// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "Common/Types/LevelGraph.h"
#include "Common/Types/Poses.h"
#include "Common/Utils/PipeSplinePlanner.h"

namespace MaxDoF::Common::World::Maps
{
    class HighLevelGraph
    {
    public:
        using PortId = std::size_t;

        struct Config
        {
            double defaultTurnAndTwistDeg    = Utils::PipeSplinePlanner::cDefaultTurnAndTwistDeg;
            double minRingLengthFactor       = Utils::PipeSplinePlanner::cDefaultMinRingLengthFactor;
            double minSegmentLengthFactor    = Utils::PipeSplinePlanner::cDefaultMinSegmentLengthFactor;
            bool flipNormals                 = false;
            bool enforceCurvature            = false;
        };

        struct GraphSlice
        {
            std::size_t firstVertex = 0;
            std::size_t vertexCount = 0;
            std::size_t firstNode   = 0;
            std::size_t nodeCount   = 0;
        };

        struct Port
        {
            Types::Graph::TriangleVertexKeys vertexKeys{};
        };

        struct TetrahedronHandle
        {
            std::array<PortId, 4> ports{};
            GraphSlice slice{};
        };

        struct PipeHandle
        {
            PortId beginPort = 0;
            PortId endPort   = 0;
            GraphSlice slice{};
        };

        explicit HighLevelGraph(Types::Graph& targetGraph) noexcept
            : mGraph(targetGraph)
        {
        }

        HighLevelGraph(Types::Graph& targetGraph, Config config) noexcept
            : mGraph(targetGraph)
            , mConfig(config)
        {
        }

        const Config& GetConfig() const noexcept { return mConfig; }
        Types::Graph& GetLowLevelGraph() noexcept { return mGraph; }
        const Types::Graph& GetLowLevelGraph() const noexcept { return mGraph; }
        std::size_t GetPortCount() const noexcept { return mPorts.size(); }
        TetrahedronHandle AddTetrahedron(const JPH::RVec3& center, double radius);
        PipeHandle AddStraightPipe(const JPH::RVec3& startPos, const JPH::RVec3& endPos, float radius, const JPH::Quat& rot = JPH::Quat::sIdentity());
        PortId RegisterCustomTriangle(const Types::Graph::TriangleVertices& vertices);
        void RollbackPorts(std::size_t count) noexcept { if (count < mPorts.size()) mPorts.resize(count); }

        GraphSlice AddCap(PortId portId, bool flip = false);

        std::optional<std::vector<Types::PhysPose>> PreviewConnection
        (
            PortId fromPort,
            PortId toPort,
            bool useSpline = true,
            uint8_t phaseShift = 0,
            bool autoPhaseShift = false
        ) const;

        PipeHandle CommitConnection
        (
            PortId fromPort,
            PortId toPort,
            const std::vector<Types::PhysPose>& intermediatePoses,
            uint8_t phaseShift = 0,
            bool autoPhaseShift = false,
            bool flip = false
        );

        PipeHandle Connect
        (
            PortId fromPort,
            PortId toPort,
            bool useSpline = true,
            uint8_t phaseShift = 0,
            bool autoPhaseShift = false,
            bool flip = false
        );

        const Types::Graph::TriangleVertexKeys& GetPortKeys(PortId portId) const noexcept
        {
            return mPorts[portId].vertexKeys;
        }

        Types::Graph::TriangleVertices GetPortVertices(PortId portId) const noexcept
        {
            const auto& keys = mPorts[portId].vertexKeys;
            return {
                mGraph.GetVertex(keys[0]),
                mGraph.GetVertex(keys[1]),
                mGraph.GetVertex(keys[2])
            };
        }

    private:
        PortId CreatePort(const Types::Graph::TriangleVertexKeys& keys);

        Types::Graph& mGraph;
        Config mConfig{};
        std::vector<Port> mPorts;
    };
}
