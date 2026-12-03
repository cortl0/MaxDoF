// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/Samples/TriangleGraphGenerator.h"

#include "Common/World/Maps/Meshes/Triangle.h"
#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators::Generators
{
    void TriangleGraphGenerator::GenerateGraph(Types::Level::Graph& graph, const JPH::RVec3& offset)
    {
        World::Maps::World::Maps::Meshes::Triangle triangle;
        const float cRadius = 1.0f;
        triangle.GenerateRegularTriangleVertices(cRadius);
        triangle.Scale(25.0);
        triangle.Translate(offset);
        triangle.FillGraph(graph, {Types::Level::Graph::Triangle::Type::cSolidRock, true});
        triangle.Translate({0.0, 0.0, -10.0});
        triangle.FillGraph(graph, {Types::Level::Graph::Triangle::Type::cSolidRock, false});
    }
}
