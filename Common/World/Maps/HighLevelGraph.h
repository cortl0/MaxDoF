// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <cstdint>
#include <vector>
#include "Common/Types/LevelGraph.h"
#include "Common/World/Engine/Manager.h"

namespace MaxDoF::Common::World::Maps
{
    class HighLevelGraph
    {
    public:
        using PortId = std::size_t;

        struct Port
        {
            Types::Graph::TriangleVertexKeys vertexKeys{};
            bool isTargetEnd = false; // true для грани тетраэдра или торца end трубы
        };

        struct TetrahedronHandle
        {
            std::array<PortId, 4> ports{};
        };

        struct PipeHandle
        {
            PortId beginPort = 0;
            PortId endPort   = 0;
        };

        explicit HighLevelGraph(Types::Graph& targetGraph) noexcept
            : mGraph(targetGraph)
        {
        }

        // 1. Создание базовых узлов
        TetrahedronHandle AddTetrahedron(const JPH::RVec3& center, double radius);
        PipeHandle AddStraightPipe(const JPH::RVec3& startPos, const JPH::RVec3& endPos, float radius, const JPH::Quat& rot = JPH::Quat::sIdentity());
        PortId RegisterCustomTriangle(const Types::Graph::TriangleVertices& vertices, bool isTargetEnd = false);

        // 2. Явное добавление заглушки на выбранный порт
        void AddCap(PortId portId, bool flip = false);

        // 3. Соединение двух портов прямой или сплайновой трубой
        PipeHandle Connect
        (
            Engine::Manager& manager,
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

    private:
        PortId CreatePort(const Types::Graph::TriangleVertexKeys& keys, bool isTargetEnd);

        Types::Graph& mGraph;
        std::vector<Port> mPorts;
    };
}
