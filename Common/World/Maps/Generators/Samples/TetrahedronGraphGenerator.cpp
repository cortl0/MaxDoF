// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/TetrahedronGraphGenerator.h"

#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"

namespace MaxDoF::Common::World::Maps::Generators::Generators
{
    void TetrahedronGraphGenerator::GenerateGraph(Types::Level::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 50.0f;
        World::Maps::World::Maps::Meshes::Tetrahedron tetrahedron;
        tetrahedron.GenerateVetrices(offset, cArenaRadius);
        tetrahedron.FillGraph(graph,
            {
                .sides
                {{
                    {Types::Level::Graph::Triangle::Type::cSolidRock, false},
                    {Types::Level::Graph::Triangle::Type::cSolidRock, false},
                    {Types::Level::Graph::Triangle::Type::cSolidRock, false},
                    {Types::Level::Graph::Triangle::Type::cSolidRock, false}
                }}
            }
        );
    }

    void TetrahedronGraphGenerator::GenerateInvertedGraph(Types::Level::Graph& graph, JPH::RVec3 offset)
    {
        const float cArenaRadius = 10.0f;
        World::Maps::World::Maps::Meshes::Tetrahedron tetrahedron;
        tetrahedron.GenerateVetrices(offset, cArenaRadius);
        tetrahedron.FillGraph(graph,
            {
                .sides
                {{
                    {Types::Level::Graph::Triangle::Type::cSolidRock, true},
                    {Types::Level::Graph::Triangle::Type::cSolidRock, true},
                    {Types::Level::Graph::Triangle::Type::cSolidRock, true},
                    {Types::Level::Graph::Triangle::Type::cSolidRock, true}
                }}
            }
        );
    }
}
