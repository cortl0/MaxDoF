// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <Jolt/Jolt.h>

namespace MaxDoF::Common::Types
{
    struct Graph
    {
        using KeyType = std::size_t;

        using Vertex = JPH::RVec3;
        using VertexKey = KeyType;
        using VertexKeys = std::vector<VertexKey>;

        using TriangleVertices = std::array<Vertex, 3>;
        using TriangleVertexKeys = std::array<VertexKey, 3>;

        struct Node
        {
            using Key = KeyType;

            enum class Type
            {
                cUnDefined,
                cAntiprism,
                cTriangle
            };

            Node
            (
                Type type,
                VertexKeys& vertexKeys
            ) :
                type(type),
                vertexKeys(vertexKeys)
            {
            }

            Type type{};
            VertexKeys vertexKeys;
        };

        using Nodes = std::vector<Node>;
        using Vertices = std::vector<Vertex>;

        Nodes nodes;
        Vertices vertices;

    public:
        template <typename VertexContainer>
        inline void AddVertices(const VertexContainer& a)
        {
            for(const auto& vertex : a)
                vertices.emplace_back(vertex);
        }

        inline void AddNode
        (
            Node::Type type,
            VertexKeys&& vertexKeys
        )
        {
            nodes.emplace_back
            (
                type,
                vertexKeys
            );
        }

        inline const Vertex& GetVertex(const VertexKey vertexKey) const
        {
            return vertices[vertexKey];
        }

        inline const Node& GetNode(const Node::Key nodeKey) const
        {
            return nodes[nodeKey];
        }
    };
}
