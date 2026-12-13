// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/Types/LevelGraph.h"

 namespace MaxDoF::Common::World::Maps::Meshes
{
    class Triangle
    {
    private:
        Types::Graph::TriangleVertices mVertices;

    public:
        const Types::Graph::TriangleVertices& GetVertices() const noexcept { return mVertices; }
        void SetVertices(const Types::Graph::TriangleVertices& vertices) noexcept { this->mVertices = vertices; }
        void SetVertices(const Types::Graph&, const Types::Graph::TriangleVertexKeys&);
        JPH::RVec3 CalculateMiddle() const;
        JPH::RVec3 CalculateMiddle(const Types::Graph::TriangleVertices&) const;
        JPH::RVec3 CalculateNormal() const;
        JPH::RVec3 CalculateNormal(const Types::Graph::TriangleVertices&) const;
        JPH::Quat CalculateRotationQuat(JPH::RVec3 axis, float degrees);
        void FillGraph(Types::Graph&) const;
        void FillGraphVertices(Types::Graph&) const;
        void FillGraphTriangle(Types::Graph&) const;
        void Flip();
        void GenerateRegularTriangleVertices(float radius);
        void Rotate(const JPH::Quat& rotation);
        void RotateAroundPivot(const JPH::RVec3& pivot, const JPH::Quat& rotation);
        void Scale(double factor);
        void ScaleAroundPivot(const JPH::RVec3 &pivot, double factor);
        void Translate(JPH::RVec3 offset);
    };
}
