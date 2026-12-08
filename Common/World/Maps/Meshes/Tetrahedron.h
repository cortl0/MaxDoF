// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/Types/LevelGraph.h"
#include "Primitive.h"

namespace MaxDoF::Common::World::Maps::Meshes
{
    class Tetrahedron : public Primitive
    {
    public:
        using Vertices = std::array<Types::Graph::Vertex, 4>;
        using TrianglesVertexKeys = std::array<Types::Graph::Triangle::VertexKeys, 4>;

        struct Config
        {
            struct Side
            {
                bool flip{};
            };

            std::array<Side, 4> sides;
        };

    private:
        Vertices mVertices;
        static constexpr TrianglesVertexKeys mTrianglesVertexKeys
        {{
            {0, 2, 1}, // Грань 0 Левая
            {0, 1, 3}, // Грань 1 Правая
            {2, 0, 3}, // Грань 2 Нижняя
            {2, 3, 1}  // Грань 3 Переднияя
        }};

    public:
        Tetrahedron();

        static constexpr TrianglesVertexKeys GetTrianglesVertexKeys() noexcept
        { return mTrianglesVertexKeys; }

        const Vertices& GetVertices() const noexcept { return mVertices; }
        void GenerateVetrices(JPH::RVec3 offset, double tetrahedronSphereRadius);
        void AddTriangle(Types::Graph &graph, std::size_t vertexBaseIndex, std::size_t numSide, bool flip) const;
        void FillGraph(Types::Graph &) const;
    };
}
