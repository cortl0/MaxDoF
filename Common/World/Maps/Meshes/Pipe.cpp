// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Pipe.h"

#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Meshes
{
    void Pipe::FillGraph(Types::Level::Graph& graph, const Config& config) const
    {
        graph.AddNode
        (
            Types::Level::Graph::Node::Type::cAntiprism,
            config.flip,
            config.end.flip,
            Types::Level::Graph::Node::TriangleKeys
            {
                config.begin.key,
                config.end.key
            }
        );
    }
}
