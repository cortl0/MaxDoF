// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Maps/Generators/AsteroidWorldGenerator.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <random>
#include <vector>

#include "Common/World/Maps/HighLevelGraph.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    namespace
    {
        JPH::Vec3 RandomUnitVec3(std::mt19937& rng)
        {
            std::uniform_real_distribution<float> zDist(-1.0f, 1.0f);
            std::uniform_real_distribution<float> angleDist(0.0f, 2.0f * JPH::JPH_PI);

            const float z = zDist(rng);
            const float phi = angleDist(rng);
            const float r = std::sqrt(std::max(0.0f, 1.0f - z * z));

            return JPH::Vec3(r * std::cos(phi), r * std::sin(phi), z);
        }

        JPH::Quat RandomConeDeviation(std::mt19937& rng, const JPH::Vec3& forward, float maxAngleDeg)
        {
            std::uniform_real_distribution<float> angleDist(0.0f, maxAngleDeg);

            JPH::Vec3 axis = RandomUnitVec3(rng).Cross(forward);
            if (axis.LengthSq() < 1e-6f)
                axis = forward.GetNormalizedPerpendicular();
            else
                axis = axis.Normalized();

            return JPH::Quat::sRotation(axis, JPH::DegreesToRadians(angleDist(rng)));
        }

        // Размещает тетраэдр так, чтобы его грань 0 находилась в позе targetTri,
        // а её внутренняя нормаль смотрела навстречу трубе (-targetTri.CalculateNormal())
        HighLevelGraph::TetrahedronHandle AddTetrahedronAtPort(
            HighLevelGraph& hlGraph,
            Types::Graph& graph,
            const Meshes::Triangle& targetTri,
            double tetrahedronRadius)
        {
            Meshes::Tetrahedron refTet;
            refTet.GenerateVertices(JPH::RVec3::sZero(), tetrahedronRadius);
            const auto& refVerts = refTet.GetVertices();
            const auto& sides = Meshes::Tetrahedron::GetTrianglesVertexKeys();

            Meshes::Triangle refSide0;
            refSide0.SetVertices({refVerts[sides[0][0]], refVerts[sides[0][1]], refVerts[sides[0][2]]});

            const JPH::RVec3 refN = refSide0.CalculateNormal();
            const JPH::RVec3 dstN = -targetTri.CalculateNormal();
            const JPH::Vec3 refNormalVec(
                static_cast<float>(refN.GetX()),
                static_cast<float>(refN.GetY()),
                static_cast<float>(refN.GetZ())
            );
            const JPH::Vec3 dstNormalVec(
                static_cast<float>(dstN.GetX()),
                static_cast<float>(dstN.GetY()),
                static_cast<float>(dstN.GetZ())
            );

            const JPH::Quat alignNormalRot = JPH::Quat::sFromTo(refNormalVec, dstNormalVec).Normalized();

            const JPH::RVec3 refMid = refSide0.CalculateMiddle();
            const JPH::Vec3 refUp = JPH::Vec3(alignNormalRot * JPH::Vec3(refVerts[sides[0][0]] - refMid)).Normalized();

            const JPH::RVec3 dstMid = targetTri.CalculateMiddle();
            const JPH::Vec3 dstUp = JPH::Vec3(targetTri.GetVertices()[0] - dstMid).Normalized();

            const float cosRoll = std::clamp(refUp.Dot(dstUp), -1.0f, 1.0f);
            const float sinRoll = refUp.Cross(dstUp).Dot(dstNormalVec);
            const JPH::Quat rollRot = JPH::Quat::sRotation(dstNormalVec, std::atan2(sinRoll, cosRoll));

            const JPH::Quat totalRot = (rollRot * alignNormalRot).Normalized();

            const JPH::RVec3 rotatedSide0Mid = JPH::RVec3(totalRot * JPH::Vec3(refMid));
            const JPH::RVec3 tetCenter = dstMid - rotatedSide0Mid;

            auto handle = hlGraph.AddTetrahedron(tetCenter, tetrahedronRadius);
            const std::size_t vertBase = graph.vertices.size() - 4;
            for (std::size_t v = 0; v < 4; ++v)
            {
                const JPH::RVec3 local = graph.vertices[vertBase + v] - tetCenter;
                graph.vertices[vertBase + v] = tetCenter + JPH::RVec3(totalRot * JPH::Vec3(local));
            }

            return handle;
        }
    }

    void AsteroidWorldGenerator::GenerateGraph(Types::Graph& graph, const JPH::RVec3& offset)
    {
        std::random_device rd;
        GenerateGraph(graph, offset, rd());
    }

    void AsteroidWorldGenerator::GenerateGraph(Types::Graph& graph, const JPH::RVec3& offset, std::uint32_t seed)
    {
        constexpr int cMaxTetrahedrons = 20;
        constexpr float cDiameter = 1.0f;
        constexpr float cRadius = cDiameter * 0.5f;
        constexpr double cMinLength = (5.0 - 5.0) * cDiameter;
        constexpr double cMaxLength = (5.0 + 5.0) * cDiameter;
        constexpr float cMaxDirDeviationDeg = 30.0f;
        constexpr float cMaxBendDeg = 30.0f;
        constexpr float cMaxTwistDeg = 30.0f;
        constexpr bool cFlipNormals = true;

        std::mt19937 rng(seed);
        std::uniform_int_distribution<int> segmentCountDist(1, 5);
        std::uniform_real_distribution<double> lengthDist(cMinLength, cMaxLength);
        std::uniform_real_distribution<float> twistDegDist(-cMaxTwistDeg, cMaxTwistDeg);

        HighLevelGraph hlGraph(graph);

        const double cTetrahedronRadius = static_cast<double>(cRadius) * 2.1213203;
        auto rootRoom = hlGraph.AddTetrahedron(offset, cTetrahedronRadius);
        int tetrahedronCount = 1;

        std::deque<HighLevelGraph::PortId> openPorts;
        for (std::size_t side = 0; side < 4; ++side)
            openPorts.push_back(rootRoom.ports[side]);

        while (!openPorts.empty() && tetrahedronCount < cMaxTetrahedrons)
        {
            HighLevelGraph::PortId currentPort = openPorts.front();
            openPorts.pop_front();

            Meshes::Triangle currentTri;
            currentTri.SetVertices(graph, hlGraph.GetPortKeys(currentPort));

            const int numSegments = segmentCountDist(rng);
            for (int seg = 0; seg < numSegments; ++seg)
            {
                const double length = lengthDist(rng);
                const JPH::RVec3 flowDir = -currentTri.CalculateNormal();
                const JPH::Vec3 flowVec(
                    static_cast<float>(flowDir.GetX()),
                    static_cast<float>(flowDir.GetY()),
                    static_cast<float>(flowDir.GetZ())
                );

                const JPH::Quat stepDirRot = RandomConeDeviation(rng, flowVec, cMaxDirDeviationDeg);
                const JPH::Vec3 stepDirVec = (stepDirRot * flowVec).Normalized();
                const JPH::RVec3 stepOffset = JPH::RVec3(stepDirVec.GetX(), stepDirVec.GetY(), stepDirVec.GetZ()) * length;

                Meshes::Triangle nextTri = currentTri;
                nextTri.Translate(stepOffset);

                const JPH::RVec3 pivot = nextTri.CalculateMiddle();

                const JPH::Quat bendRot = RandomConeDeviation(rng, flowVec, cMaxBendDeg);
                const JPH::Vec3 bentFlowVec = (bendRot * flowVec).Normalized();
                const JPH::Quat twistRot = JPH::Quat::sRotation(bentFlowVec, JPH::DegreesToRadians(twistDegDist(rng)));

                nextTri.RotateAroundPivot(pivot, (twistRot * bendRot).Normalized());

                if (seg == numSegments - 1)
                {
                    auto junction = AddTetrahedronAtPort(hlGraph, graph, nextTri, cTetrahedronRadius);
                    ++tetrahedronCount;

                    Meshes::Triangle entryTri;
                    entryTri.SetVertices(graph, hlGraph.GetPortKeys(junction.ports[0]));
                    entryTri.Flip();
                    const auto entryPort = hlGraph.RegisterCustomTriangle(entryTri.GetVertices());

                    hlGraph.Connect(currentPort, entryPort, true, 0, true, cFlipNormals);

                    for (std::size_t branch = 1; branch < 4; ++branch)
                        openPorts.push_back(junction.ports[branch]);
                }
                else
                {
                    const auto nextPort = hlGraph.RegisterCustomTriangle(nextTri.GetVertices());
                    hlGraph.Connect(currentPort, nextPort, true, 0, false, cFlipNormals);

                    currentPort = nextPort;
                    currentTri = nextTri;
                }
            }
        }

        // 1. Сначала ко всем пустым портам пристыковываем прямые обрезки труб
        constexpr double cStubLength = 3.0 * cDiameter;

        struct StubEnd
        {
            HighLevelGraph::PortId port{};
            Meshes::Triangle triangle{};
            bool connected = false;
        };

        std::vector<StubEnd> stubs;
        stubs.reserve(openPorts.size());

        for (HighLevelGraph::PortId emptyPort : openPorts)
        {
            Meshes::Triangle tri;
            tri.SetVertices(graph, hlGraph.GetPortKeys(emptyPort));
            tri.Translate(-tri.CalculateNormal() * cStubLength);

            const auto stubPort = hlGraph.RegisterCustomTriangle(tri.GetVertices());
            hlGraph.Connect(emptyPort, stubPort, false, 0, false, cFlipNormals);

            stubs.push_back({stubPort, tri, false});
        }

        // 2. Замыкаем ВСЕ обрезки попарно единым гладким сплайном (сначала близкие встречные, затем остальные)
        while (true)
        {
            std::size_t idxA = stubs.size();
            for (std::size_t i = 0; i < stubs.size(); ++i)
            {
                if (!stubs[i].connected)
                {
                    idxA = i;
                    break;
                }
            }
            if (idxA >= stubs.size())
                break;

            const JPH::RVec3 posA = stubs[idxA].triangle.CalculateMiddle();
            const JPH::RVec3 dirA = -stubs[idxA].triangle.CalculateNormal();

            std::size_t bestIdx = stubs.size();
            double bestScore = std::numeric_limits<double>::max();

            for (std::size_t j = idxA + 1; j < stubs.size(); ++j)
            {
                if (stubs[j].connected)
                    continue;

                const JPH::RVec3 posB = stubs[j].triangle.CalculateMiddle();
                const JPH::RVec3 dirB = -stubs[j].triangle.CalculateNormal();

                const JPH::RVec3 delta = posB - posA;
                const double dist = delta.Length();
                const JPH::RVec3 toB = (dist > 1e-6) ? (delta / dist) : dirA;

                const double cosA = dirA.Dot(toB);
                const double cosB = dirB.Dot(-toB);

                // Штрафуем разворот, но не запрещаем его — поэтому пара найдётся всегда
                const double alignmentFactor = std::max(0.15, (cosA + cosB + 2.0) * 0.25);
                const double score = dist / alignmentFactor;

                if (score < bestScore)
                {
                    bestScore = score;
                    bestIdx = j;
                }
            }

            if (bestIdx >= stubs.size())
                break;

            stubs[idxA].connected = true;
            stubs[bestIdx].connected = true;

            Meshes::Triangle targetTri = stubs[bestIdx].triangle;
            targetTri.Flip();

            const auto flippedTargetPort = hlGraph.RegisterCustomTriangle(targetTri.GetVertices());
            hlGraph.Connect(stubs[idxA].port, flippedTargetPort, true, 0, true, cFlipNormals);
        }
    }
}
