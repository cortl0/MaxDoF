// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <Jolt/Jolt.h>

namespace MaxDoF::Common::Types::Level
{
    struct Graph
    {
        using KeyType = std::size_t;
        using Vertex = JPH::RVec3;
        using VertexKey = KeyType;

        struct Triangle
        {
            using Key = KeyType;
            using VertexKeys = std::array<VertexKey, 3>;
            using Vertices = std::array<Vertex, 3>;

            enum class Type : int
            {
                cOpenSpace,
                cSolidRock
            };

            Triangle
            (
                Triangle::Type type,
                Triangle::VertexKeys& vertexKeys
            ) :
                type(type),
                vertexKeys(vertexKeys)
            {
            }

            VertexKeys vertexKeys;
            Type type;
        };

        struct Node
        {
            using Key = KeyType;
            using TriangleKeys = std::vector<Triangle::Key>;

            enum class Type
            {
                cUnDefined,
                cAntiprism,
                cTetrahedron
            };

            Node
            (
                Type type,
                bool inverted,
                bool invertedAntiprismEnd,
                TriangleKeys& triangleKeys
            ) :
                type(type),
                inverted(inverted),
                invertedAntiprismEnd(invertedAntiprismEnd),
                triangleKeys(triangleKeys)
            {
            }

            Type type{};
            bool inverted{};
            bool invertedAntiprismEnd{};
            TriangleKeys triangleKeys;
        };

        using Nodes = std::vector<Node>;
        using Triangles = std::vector<Triangle>;
        using Vertices = std::vector<Vertex>;

    // private:
        Nodes nodes;
        Triangles triangles;
        Vertices vertices;

    public:
        template <typename VertexContainer>
        inline void AddVertices(const VertexContainer& a)
        {
            for(const auto& vertex : a)
                vertices.emplace_back(vertex);
        }

        inline void AddTriangle(Triangle::Type type, Triangle::VertexKeys&& vertexKeys)
        {
            triangles.emplace_back
            (
                type,
                vertexKeys
            );
        }

        inline void AddNode
        (
            Node::Type type,
            bool inverted,
            bool invertedAntiprismEnd,
            Node::TriangleKeys&& triangleKeys
        )
        {
            nodes.emplace_back
            (
                type,
                inverted,
                invertedAntiprismEnd,
                triangleKeys
            );
        }

        inline const Vertex& GetVertex(const VertexKey vertexKey) const
        {
            return vertices[vertexKey];
        }

        inline const Triangle::VertexKeys& GetTriangleVertexKeys(const Triangle::Key triangleKey) const
        {
            return triangles[triangleKey].vertexKeys;
        }

        inline const Node& GetNode(const Node::Key nodeKey) const
        {
            return nodes[nodeKey];
        }

        inline Triangle::Vertices GetTriangleVertices(const Triangle::Key triangleKey) const
        {
            return Triangle::Vertices
            {
                vertices[triangles[triangleKey].vertexKeys[0]],
                vertices[triangles[triangleKey].vertexKeys[1]],
                vertices[triangles[triangleKey].vertexKeys[2]]
            };
        }
    };
}
