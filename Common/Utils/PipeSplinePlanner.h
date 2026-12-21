// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <optional>
#include <vector>
#include "Common/Types/LevelGraph.h"
#include "Common/Types/Poses.h"

namespace MaxDoF::Common::Utils
{
    class PipeSplinePlanner
    {
    public:
            // [ 2.0 .. 180.0 ] = полный диапазон
            // [ 15.0 .. 60.0 ] = типичный диапазон
            // 2.0 = идеально гладкие туннели
            // 180.0 = невероятно ломаные туннели последней стадии
        static constexpr double cDefaultTurnAndTwistDeg{30.0};
        static constexpr double cDefaultMinRingLengthFactor{0.5};
        static constexpr double cDefaultMinSegmentLengthFactor{2.0};

        static std::optional<std::vector<Types::PhysPose>> Plan
        (
            const Types::Graph::TriangleVertices& startTri,
            const Types::Graph::TriangleVertices& endTri,
            double turnAndTwistDeg = cDefaultTurnAndTwistDeg,
            double minRingLengthFactor = cDefaultMinRingLengthFactor,
            double minSegmentLengthFactor = cDefaultMinSegmentLengthFactor,
            bool enforceCurvature = false
        );
    };
}
