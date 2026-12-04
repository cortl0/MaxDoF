// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Meshes/MeshBuilder.h"

#include <random>

#include "Common/Utils/SystemUtils.h"

namespace MaxDoF::Common::World::Maps::Meshes
{
    void MeshBuilder::AddNonPlanarQuad(Types::MeshData& meshData, bool reverseDiagonal,
        const UVVertex& a, const UVVertex& b, const UVVertex& c, const UVVertex& d)
    {
        if(reverseDiagonal)
        {
            AddTriangle(meshData, a, b, c);
            AddTriangle(meshData, a, c, d);
        }
        else
        {
            AddTriangle(meshData, a, b, d);
            AddTriangle(meshData, b, c, d);
        }
    }

    void MeshBuilder::AddTriangle(Types::MeshData& meshData, const UVVertex& p0, const UVVertex& p1, const UVVertex& p2)
    {
        std::array<UVVertex, 3> pts = { p0, p1, p2 };
        for (int i = 0; i < 3; ++i)
        {
            Types::MeshData::Vertex v;
            v.x = pts[i].pos.GetX();
            v.y = pts[i].pos.GetY();
            v.z = pts[i].pos.GetZ();
#ifdef MAXDOF_CLIENT_BUILD
            v.u  = pts[i].u;
            v.v  = pts[i].v;
#endif
            meshData.vertexKeys.push_back(meshData.vertices.size());
            meshData.vertices.push_back(v);
        }
    }

    void MeshBuilder::AddAntiprism
    (
        Types::MeshData& meshData,
        const Types::Graph& graph,
        const Types::Graph::VertexKeys& vertexKeys
    )
    {
        // 1. Заполняем позиции вершин для обоих торцов
        std::array<JPH::DVec3, 3> triangleA, triangleB;

        for (int i = 0; i < 3; ++i)
        {
            triangleA[i] = graph.vertices[vertexKeys[i]];
            triangleB[i] = graph.vertices[vertexKeys[i + 3]];
        }

        for (int i = 0; i < 3; ++i)
        {
            auto a = triangleA[i % 3];
            auto b = triangleA[(i + 1) % 3];
            auto c = triangleB[(i + 1) % 3];
            auto d = triangleB[i % 3];

            auto ab = b - a;
            auto ad = d - a;
            auto bc = c - b;
            auto bd = d - b;

            // 1. Задаём 2D-базис (U, V) в плоскости треугольника ABD
            auto u_axis = ab.Normalized();
            auto normal_abd = ab.Cross(ad).Normalized();
            auto v_axis = normal_abd.Cross(u_axis); // Уже единичный, т.к. normal_abd и u_axis ортонормированы

            // 2. Координаты вершин A, B, D
            float bu = static_cast<float>(ab.Length());
            float du = static_cast<float>(u_axis.Dot(ad));
            float dv = static_cast<float>(v_axis.Dot(ad));

            // 3. Разворачиваем треугольник BDC в плоскость ABD вокруг ребра BD
            auto bd_dir = bd.Normalized();
            // Перпендикуляр к BD в плоскости ABD (направлен в сторону от точки A, чтобы треугольники не наложились)
            auto bd_perp_2d = bd_dir.Cross(normal_abd);

            // Проекция BC вдоль BD и длина перпендикулярной части BC к BD
            double bc_along_bd = bc.Dot(bd_dir);
            double bc_perp_len = (bc - bd_dir * bc_along_bd).Length();

            // Восстанавливаем вектор BC на плоскости развёртки
            auto bc_planar = bd_dir * bc_along_bd + bd_perp_2d * bc_perp_len;

            // Координаты C = B + bc_planar
            float cu = bu + static_cast<float>(u_axis.Dot(bc_planar));
            float cv = static_cast<float>(v_axis.Dot(bc_planar));

            UVVertex uva{ a, 0.0f, 0.0f };
            UVVertex uvb{ b,   bu, 0.0f };
            UVVertex uvd{ d,   du,   dv };
            UVVertex uvc{ c,   cu,   cv };

            AddNonPlanarQuad(meshData, false, uva, uvb, uvc, uvd);
        }
    }

    void MeshBuilder::CreateMeshData
    (
        Types::MeshData& meshData,
        const Types::Graph& graph
    )
    {
        for(const auto& node : graph.nodes)
        {
            // =========================================================================
            // ЭТАП 1: СБОРКА СЛОЖНОЙ ОБЪЕМНОЙ ГЕОМЕТРИИ (СТЕНЫ ТРУБ)
            // =========================================================================
            if(node.type == Types::Graph::Node::Type::cAntiprism)
            {
                if(node.vertexKeys.size() < 2)
                    MaxDoF_LOG_AND_ABORT("bad data")

                AddAntiprism(meshData, graph, node.vertexKeys);
            }
        }

        // =========================================================================
        // ЭТАП 2: УНИВЕРСАЛЬНАЯ СБОРКА ЗАГЛУШЕК ДЛЯ АБСОЛЮТНО ВСЕХ УЗЛОВ ГРАФА
        // =========================================================================
        for (const auto& triangle : graph.triangles)
        {
            // Если грань официально ведет в монолитный камень — строим заглушку!
            if (triangle.type == Types::Graph::Triangle::Type::cSolidRock)
            {
                const auto& pos0 = graph.vertices[triangle.vertexKeys[0]];
                const auto& pos1 = graph.vertices[triangle.vertexKeys[1]];
                const auto& pos2 = graph.vertices[triangle.vertexKeys[2]];

                // 1. Строим ортонормированный базис (оси U и V в плоскости треугольника)
                auto edge1 = pos1 - pos0;
                auto edge2 = pos2 - pos0;

                float len1 = edge1.Length();
                // Защита от вырожденного треугольника
                auto axisU = (len1 > 0.0001f) ? (edge1 / len1) : edge1;

                // Нормаль плоскости и перпендикулярная ось V внутри этой же плоскости
                auto normal = edge1.Cross(edge2).Normalized();
                auto axisV = normal.Cross(axisU);

                // 2. Проецируем вершины на локальные оси в метрах (1.0f = 1 метр)
                // Вершина 0 — начало координат (0, 0)
                // Вершина 1 лежит строго на оси U на расстоянии len1
                // Вершина 2 получает точные координаты (u, v) без искажения углов
                float u2 = edge2.Dot(axisU);
                float v2 = edge2.Dot(axisV);

                MeshBuilder::UVVertex p0{ pos0, 0.0f, 0.0f };
                MeshBuilder::UVVertex p1{ pos1, len1, 0.0f };
                MeshBuilder::UVVertex p2{ pos2, u2,   v2   };

                AddTriangle(meshData, p0, p1, p2);
            }
        }
    }
}
