// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include <Jolt/Jolt.h>

#include "Common/Types/LevelGraph.h"
#include "Common/Types/Poses.h"
#include "Common/World/Maps/HighLevelGraph.h"

namespace MaxDoF::Common::World::Maps
{
    struct TopologyGenConfig
    {
        int maxRooms                      = 15;
        float pipeDiameter                = 30.0f;

        int minBranchSegments             = 2;
        int maxBranchSegments             = 5;
        double minSegmentLengthFactor     = 3.0;
        double maxSegmentLengthFactor     = 7.0;

        float maxAngleDeg                 = 30.0f;

        double hubSpokeLengthFactor       = 2.0; // Длина патрубка при подключении к грани (в радиусах тетраэдра)
        double capsuleSafetyFactor        = 2.0; // Запас радиуса ограничивающей капсулы

        double maxLoopConnectRadiusFactor = 35.0; // Макс. дистанция поиска соседа для замыкания (в диаметрах)
        std::size_t maxLoopCandidates     = 6;
        double collinearEpsilon           = 0.01;
        double loopClosureProbability     = 0.15; // Доля свободных граней тетраэдров, участвующих в замыкании петель (остальные сразу глушатся)

        bool flipNormals                  = false;
    };

    struct TopologyGraph
    {
        using RoomId     = std::size_t;
        using CorridorId = std::size_t;

        enum class PortState : uint8_t
        {
            Open,
            ConnectedToCorridor,
            Capped
        };

        enum class CorridorType : uint8_t
        {
            Branch,
            LoopClosure,
            DeadEnd
        };

        struct RoomPortInfo
        {
            HighLevelGraph::PortId hlPortId = 0;
            PortState state = PortState::Open;
            std::optional<CorridorId> corridorId{};
            HighLevelGraph::GraphSlice spokeSlice{};
            HighLevelGraph::GraphSlice capSlice{};
        };

        struct RoomNode
        {
            RoomId id = 0;
            JPH::RVec3 center{JPH::RVec3::sZero()};
            JPH::Quat orientation{JPH::Quat::sIdentity()};
            double boundingRadius = 0.0;
            std::array<RoomPortInfo, 4> ports{};
            HighLevelGraph::GraphSlice slice{};
        };

        struct CorridorEdge
        {
            CorridorId id = 0;
            CorridorType type = CorridorType::Branch;
            RoomId fromRoom = 0;
            std::size_t fromPortIndex = 0;
            std::optional<RoomId> toRoom{};
            std::optional<std::size_t> toPortIndex{};

            HighLevelGraph::PortId beginHlPort = 0;
            HighLevelGraph::PortId endHlPort   = 0;

            float radius = 0.0f;
            double totalLength = 0.0;
            std::vector<Types::PhysPose> pathPoses{};
            std::vector<HighLevelGraph::GraphSlice> segmentSlices{};
            HighLevelGraph::GraphSlice endCapSlice{};
        };

        TopologyGenConfig config{};
        std::vector<RoomNode> rooms{};
        std::vector<CorridorEdge> corridors{};
    };

    struct GeneratedWorld
    {
        Types::Graph lowLevelGraph{};
        HighLevelGraph highLevelGraph;
        TopologyGraph topologyGraph{};

        explicit GeneratedWorld(HighLevelGraph::Config hlConfig = {}) noexcept
            : highLevelGraph(lowLevelGraph, hlConfig)
        {
        }
    };
}
