// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/Types/LevelGraph.h"
#include "Primitive.h"

 namespace MaxDoF::Common::World::Maps::Meshes
{
    class Pipe : public Primitive
    {
    public:
        struct Config
        {
            Types::Graph::Triangle::VertexKeys begin;
            Types::Graph::Triangle::VertexKeys end;
        };

        void FillGraph(Types::Graph&, const Config&) const;
    };
}
