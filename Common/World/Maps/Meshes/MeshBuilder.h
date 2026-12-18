// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/Types/LevelGraph.h"
#include "Common/Types/MeshData.h"

namespace MaxDoF::Common::World::Maps::Meshes
{
    class MeshBuilder
    {
        struct UVVertex
        {
            JPH::RVec3 pos;
            float u, v;
        };

    public:
        static void AddNonPlanarQuad
        (
            Types::MeshData &meshData,
            bool reverseDiagonal,
            const UVVertex &a,
            const UVVertex &b, const UVVertex &c, const UVVertex &d
        );
        static void AddTriangle(Types::MeshData& meshData, const UVVertex& p0, const UVVertex& p1, const UVVertex& p2);
        static void AddTriangle
        (
            Types::MeshData&,
            const Types::Graph&,
            const Types::Graph::VertexKeys&
        );
        static void AddAntiprism
        (
            Types::MeshData&,
            const Types::Graph&,
            const Types::Graph::VertexKeys&
        );

        static void CreateMeshData(Types::MeshData&, const Types::Graph&);
    };
}
