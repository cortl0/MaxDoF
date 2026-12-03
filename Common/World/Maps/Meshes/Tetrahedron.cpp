// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Tetrahedron.h"

#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Meshes
{
    Tetrahedron::Tetrahedron()
    {
    }

    void Tetrahedron::GenerateVetrices(JPH::RVec3 offset, double tetrahedronSphereRadius)
    {
        constexpr double sqrt3 = 1.7320508;
        constexpr double sqrt6 = 2.4494897;

        // Длина ребра правильного тетраэдра при заданном радиусе описанной сферы
        const double edgeLength = (4.0 / sqrt6) * tetrahedronSphereRadius;

        // Радиус описанной окружности грани (размер прохода трубы)
        const double gateSize = edgeLength / sqrt3;

        // Расчет пространственного положения плоскостей для Z-ориентированного тетраэдра
        const double zBack = tetrahedronSphereRadius;            // Одиночная вершина сзади (в плюсе по Z)
        const double zFront = -tetrahedronSphereRadius / 3.0;    // Плоскость основания впереди (в минусе по Z)

        // Высоты для правильного треугольника основания на фронтальной плоскости XY
        const double yTop = gateSize;                  // Верхняя точка основания (смотрит вверх по Y)
        const double yBottom = -gateSize / 2.0;       // Нижняя линия основания

        mVertices = {
            JPH::RVec3(0.0f, 0.0f, zBack) + offset,                     // Вершина 0 (Сзади, на оси +Z)
            JPH::RVec3(0.0f, yTop, zFront) + offset,                    // Вершина 1 (Вперед-вверх)
            JPH::RVec3(-edgeLength / 2.0f, yBottom, zFront) + offset,   // Вершина 2 (Вперед-влево-вниз)
            JPH::RVec3(edgeLength / 2.0f, yBottom, zFront) + offset     // Вершина 3 (Вперед-вправо-вниз)
        };
    }

    void Tetrahedron::FillGraph(Types::Level::Graph& graph, const Config& config) const
    {
        const auto vertexBaseIndex = graph.vertices.size();
        const auto triangleBaseIndex = graph.triangles.size();
        graph.AddVertices(mVertices);

        for(std::size_t i = 0; i < 4; ++i)
        {
            if(config.sides[i].flip)
                graph.AddTriangle
                (
                    config.sides[i].type,
                    Types::Level::Graph::Triangle::VertexKeys
                    {
                        mTrianglesVertexKeys[i][0] + vertexBaseIndex,
                        mTrianglesVertexKeys[i][2] + vertexBaseIndex,
                        mTrianglesVertexKeys[i][1] + vertexBaseIndex
                    }
                );
            else
                graph.AddTriangle
                (
                    config.sides[i].type,
                    Types::Level::Graph::Triangle::VertexKeys
                    {
                        mTrianglesVertexKeys[i][0] + vertexBaseIndex,
                        mTrianglesVertexKeys[i][1] + vertexBaseIndex,
                        mTrianglesVertexKeys[i][2] + vertexBaseIndex
                    }
                );
        }

        graph.AddNode
        (
            Types::Level::Graph::Node::Type::cTetrahedron, false, false,
            Types::Level::Graph::Node::TriangleKeys
            {
                triangleBaseIndex,
                triangleBaseIndex + 1,
                triangleBaseIndex + 2,
                triangleBaseIndex + 3
            }
        );
    }
}
