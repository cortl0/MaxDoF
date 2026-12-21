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
#include <utility>
#include <vector>

#include "Common/Utils/PipeMath.h"
#include "Common/World/Maps/Meshes/Tetrahedron.h"
#include "Common/World/Maps/Meshes/Triangle.h"

namespace MaxDoF::Common::World::Maps::Generators
{
    namespace
    {
        struct BoundingCapsule
        {
            JPH::RVec3 a{JPH::RVec3::sZero()};
            JPH::RVec3 b{JPH::RVec3::sZero()};
            double radius = 0.0;
            std::uint32_t chainId = 0;
            std::size_t stepIndex = 0;
            std::optional<TopologyGraph::RoomId> ownerRoom{};
            bool isRoomSpoke = false;
        };

        double DistSqPointSegment(const JPH::RVec3& p, const JPH::RVec3& a, const JPH::RVec3& b) noexcept
        {
            const JPH::RVec3 ab = b - a;
            const JPH::RVec3 ap = p - a;
            const double abLenSq = ab.LengthSq();
            if (abLenSq <= 1e-12)
                return ap.LengthSq();

            const double t = std::clamp(ap.Dot(ab) / abLenSq, 0.0, 1.0);
            const JPH::RVec3 closest = a + ab * t;
            return (p - closest).LengthSq();
        }

        double DistSqSegments(
            const JPH::RVec3& p1, const JPH::RVec3& q1,
            const JPH::RVec3& p2, const JPH::RVec3& q2) noexcept
        {
            const JPH::RVec3 d1 = q1 - p1;
            const JPH::RVec3 d2 = q2 - p2;
            const JPH::RVec3 r  = p1 - p2;
            const double a = d1.LengthSq();
            const double e = d2.LengthSq();
            const double f = d2.Dot(r);

            if (a <= 1e-12 && e <= 1e-12)
                return r.LengthSq();
            if (a <= 1e-12)
                return DistSqPointSegment(p1, p2, q2);
            if (e <= 1e-12)
                return DistSqPointSegment(p2, p1, q1);

            const double c = d1.Dot(r);
            const double b = d1.Dot(d2);
            const double denom = a * e - b * b;

            double s = 0.0;
            if (denom > 1e-12)
                s = std::clamp((b * f - c * e) / denom, 0.0, 1.0);

            double t = (b * s + f) / e;
            if (t < 0.0)
            {
                t = 0.0;
                s = std::clamp(-c / a, 0.0, 1.0);
            }
            else if (t > 1.0)
            {
                t = 1.0;
                s = std::clamp((b - c) / a, 0.0, 1.0);
            }

            const JPH::RVec3 c1 = p1 + d1 * s;
            const JPH::RVec3 c2 = p2 + d2 * t;
            return (c1 - c2).LengthSq();
        }
        class CapsuleRegistry
        {
        public:
            bool Intersects(
                const BoundingCapsule& candidate,
                std::size_t skipRecentSteps = 1,
                std::optional<TopologyGraph::RoomId> ignoreRoomA = std::nullopt,
                std::optional<TopologyGraph::RoomId> ignoreRoomB = std::nullopt) const noexcept
            {
                for (const auto& existing : mCapsules)
                {
                    // Игнорируем сам родительский тетраэдр и его собственные безусловные патрубки
                    if (existing.ownerRoom.has_value())
                    {
                        const auto room = existing.ownerRoom.value();
                        if ((ignoreRoomA.has_value() && room == ignoreRoomA.value()) ||
                            (ignoreRoomB.has_value() && room == ignoreRoomB.value()))
                        {
                            continue;
                        }
                    }

                    if (candidate.chainId != 0 && existing.chainId == candidate.chainId)
                    {
                        const std::size_t diff = (candidate.stepIndex >= existing.stepIndex)
                            ? (candidate.stepIndex - existing.stepIndex)
                            : (existing.stepIndex - candidate.stepIndex);
                        if (diff <= skipRecentSteps)
                            continue;
                    }

                    const double rSum = candidate.radius + existing.radius;
                    if (DistSqSegments(candidate.a, candidate.b, existing.a, existing.b) < rSum * rSum)
                        return true;
                }
                return false;
            }

            void Add(const BoundingCapsule& cap)
            {
                mCapsules.push_back(cap);
            }

            std::size_t Size() const noexcept { return mCapsules.size(); }
            void Resize(std::size_t count) noexcept { if (count < mCapsules.size()) mCapsules.resize(count); }

        private:
            std::vector<BoundingCapsule> mCapsules;
        };

        JPH::Vec3 RandomUnitVec3(std::mt19937& rng)
        {
            std::uniform_real_distribution<float> zDist(-1.0f, 1.0f);
            std::uniform_real_distribution<float> angleDist(0.0f, 2.0f * JPH::JPH_PI);

            const float z = zDist(rng);
            const float phi = angleDist(rng);
            const float r = std::sqrt(std::max(0.0f, 1.0f - z * z));

            return JPH::Vec3(r * std::cos(phi), r * std::sin(phi), z);
        }

        JPH::Quat RandomConeRotation(std::mt19937& rng, float maxAngleDeg)
        {
            std::uniform_real_distribution<float> angleDist(-maxAngleDeg, maxAngleDeg);
            return JPH::Quat::sRotation(RandomUnitVec3(rng), JPH::DegreesToRadians(angleDist(rng))).Normalized();
        }

        std::vector<BoundingCapsule> BuildSegmentCapsules(
            const std::vector<Types::PhysPose>& fullPoses,
            double pipeRadius,
            std::uint32_t chainId,
            std::size_t& inOutStepIndex)
        {
            std::vector<BoundingCapsule> result;
            if (fullPoses.size() < 2)
                return result;

            result.reserve(fullPoses.size() - 1);
            for (std::size_t i = 0; i + 1 < fullPoses.size(); ++i)
            {
                result.push_back(BoundingCapsule{
                    .a = fullPoses[i].position,
                    .b = fullPoses[i + 1].position,
                    .radius = pipeRadius,
                    .chainId = chainId,
                    .stepIndex = inOutStepIndex++,
                    .ownerRoom = std::nullopt,
                    .isRoomSpoke = false
                });
            }
            return result;
        }
        HighLevelGraph::TetrahedronHandle AddTetrahedronAtPort(
            HighLevelGraph& hlGraph,
            Types::Graph& graph,
            const Meshes::Triangle& targetTri,
            double tetrahedronRadius,
            JPH::RVec3& outCenter,
            JPH::Quat& outRotation)
        {
            Meshes::Tetrahedron refTet;
            refTet.GenerateVertices(JPH::RVec3::sZero(), tetrahedronRadius);
            const auto& refVerts = refTet.GetVertices();
            const auto& sides = Meshes::Tetrahedron::GetTrianglesVertexKeys();

            Meshes::Triangle refSide0;
            refSide0.SetVertices({
                refVerts[sides[0][0]],
                refVerts[sides[0][1]],
                refVerts[sides[0][2]]
            });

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
            const JPH::Vec3 refUp = JPH::Vec3(
                alignNormalRot * JPH::Vec3(refVerts[sides[0][0]] - refMid)
            ).Normalized();

            const JPH::RVec3 dstMid = targetTri.CalculateMiddle();
            const JPH::Vec3 dstUp = JPH::Vec3(
                targetTri.GetVertices()[0] - dstMid
            ).Normalized();

            const float cosRoll = std::clamp(refUp.Dot(dstUp), -1.0f, 1.0f);
            const float sinRoll = refUp.Cross(dstUp).Dot(dstNormalVec);
            const JPH::Quat rollRot = JPH::Quat::sRotation(dstNormalVec, std::atan2(sinRoll, cosRoll));

            outRotation = (rollRot * alignNormalRot).Normalized();

            const JPH::RVec3 rotatedSide0Mid = JPH::RVec3(outRotation * JPH::Vec3(refMid));
            outCenter = dstMid - rotatedSide0Mid;

            auto handle = hlGraph.AddTetrahedron(outCenter, tetrahedronRadius);
            const std::size_t vertBase = graph.vertices.size() - 4;
            for (std::size_t v = 0; v < 4; ++v)
            {
                const JPH::RVec3 local = graph.vertices[vertBase + v] - outCenter;
                graph.vertices[vertBase + v] = outCenter + JPH::RVec3(outRotation * JPH::Vec3(local));
            }

            return handle;
        }
    }

    GeneratedWorld AsteroidWorldGenerator::GenerateWorld(
        const JPH::RVec3& offset,
        const TopologyGenConfig& config)
    {
        std::random_device rd;
        return GenerateWorld(offset, rd(), config);
    }

    GeneratedWorld AsteroidWorldGenerator::GenerateWorld(
        const JPH::RVec3& offset,
        std::uint32_t seed,
        const TopologyGenConfig& config)
    {
        HighLevelGraph::Config hlConfig;
        hlConfig.defaultTurnAndTwistDeg = static_cast<double>(config.maxAngleDeg);
        hlConfig.minSegmentLengthFactor = config.minSegmentLengthFactor;
        hlConfig.flipNormals            = config.flipNormals;
        hlConfig.enforceCurvature       = true;

        GeneratedWorld world(hlConfig);
        world.topologyGraph.config = config;

        auto& graph   = world.lowLevelGraph;
        auto& hlGraph = world.highLevelGraph;
        auto& topo    = world.topologyGraph;

        const float cRadius = config.pipeDiameter * 0.5f;
        const double cTetrahedronRadius = static_cast<double>(cRadius) * 2.1213203;
        const double cSpokeLength       = cTetrahedronRadius * config.hubSpokeLengthFactor;
        const double cSafePipeRadius    = static_cast<double>(cRadius) * config.capsuleSafetyFactor;
        const double cSafeTetRadius     = cTetrahedronRadius * config.capsuleSafetyFactor;

        const double cMinLength = config.minSegmentLengthFactor * static_cast<double>(config.pipeDiameter);
        const double cMaxLength = config.maxSegmentLengthFactor * static_cast<double>(config.pipeDiameter);

        std::mt19937 rng(seed);
        std::uniform_int_distribution<int> segmentCountDist(config.minBranchSegments, config.maxBranchSegments);
        std::uniform_real_distribution<double> lengthDist(cMinLength, cMaxLength);

        CapsuleRegistry capsules;
        std::uint32_t nextChainId = 1;
        auto registerRoom = [&](
            const JPH::RVec3& center,
            const JPH::Quat& rot,
            const HighLevelGraph::TetrahedronHandle& handle) -> TopologyGraph::RoomId
        {
            const TopologyGraph::RoomId roomId = topo.rooms.size();
            TopologyGraph::RoomNode room;
            room.id = roomId;
            room.center = center;
            room.orientation = rot;
            room.boundingRadius = cTetrahedronRadius;
            room.slice = handle.slice;

            for (std::size_t side = 0; side != 4; ++side)
                room.ports[side].hlPortId = handle.ports[side];

            topo.rooms.push_back(std::move(room));
            capsules.Add(BoundingCapsule{
                .a = center,
                .b = center,
                .radius = cSafeTetRadius,
                .chainId = 0,
                .stepIndex = 0,
                .ownerRoom = roomId,
                .isRoomSpoke = false
            });
            return roomId;
        };

        auto rootHandle = hlGraph.AddTetrahedron(offset, cTetrahedronRadius);
        const TopologyGraph::RoomId rootRoomId = registerRoom(offset, JPH::Quat::sIdentity(), rootHandle);

        struct OpenBranchPort
        {
            TopologyGraph::RoomId roomId = 0;
            std::size_t roomPortIndex = 0;
            HighLevelGraph::PortId hlPortId = 0;
            std::uint32_t chainId = 0;
            bool occupied = false;
        };

        std::vector<OpenBranchPort> portPool;
        for (std::size_t side = 0; side != 4; ++side)
        {
            portPool.push_back({rootRoomId, side, rootHandle.ports[side], nextChainId++, false});
        }

        // 1. Круговой обход незанятых портов до набора maxRooms комнат
        std::size_t poolCursor = 0;
        while (static_cast<int>(topo.rooms.size()) < config.maxRooms)
        {
            // Ищем следующий незанятый порт по кругу
            std::size_t selectedIdx = portPool.size();
            for (std::size_t step = 0; step < portPool.size(); ++step)
            {
                const std::size_t idx = (poolCursor + step) % portPool.size();
                if (!portPool[idx].occupied)
                {
                    selectedIdx = idx;
                    poolCursor = (idx + 1) % portPool.size();
                    break;
                }
            }

            if (selectedIdx >= portPool.size())
                break;

            OpenBranchPort& startBranch = portPool[selectedIdx];

            // Запоминаем состояние графов и реестра капсул для чистого отката при неудаче
            const std::size_t branchSavedVertices = graph.vertices.size();
            const std::size_t branchSavedNodes    = graph.nodes.size();
            const std::size_t branchSavedPorts    = hlGraph.GetPortCount();
            const std::size_t branchSavedCapsules = capsules.Size();

            auto rollbackBranch = [&]()
            {
                graph.vertices.resize(branchSavedVertices);
                while (graph.nodes.size() > branchSavedNodes)
                    graph.nodes.pop_back();
                hlGraph.RollbackPorts(branchSavedPorts);
                capsules.Resize(branchSavedCapsules);
            };

            Meshes::Triangle rootFaceTri;
            rootFaceTri.SetVertices(graph, hlGraph.GetPortKeys(startBranch.hlPortId));
            const JPH::RVec3 rootFaceMid = rootFaceTri.CalculateMiddle();
            const JPH::RVec3 rootOutDir  = -rootFaceTri.CalculateNormal();

            Meshes::Triangle spokeTipTri = rootFaceTri;
            spokeTipTri.Translate(rootOutDir * cSpokeLength);

            const BoundingCapsule outSpokeCap{
                .a = rootFaceMid,
                .b = spokeTipTri.CalculateMiddle(),
                .radius = cSafePipeRadius,
                .chainId = startBranch.chainId,
                .stepIndex = 0,
                .ownerRoom = startBranch.roomId,
                .isRoomSpoke = true
            };

            if (capsules.Intersects(outSpokeCap, 1, startBranch.roomId))
            {
                rollbackBranch();
                continue;
            }

            capsules.Add(outSpokeCap);
            const auto spokeTipPort = hlGraph.RegisterCustomTriangle(spokeTipTri.GetVertices());
            const auto spokeHandle  = hlGraph.Connect(startBranch.hlPortId, spokeTipPort, false, 0, false, config.flipNormals);

            HighLevelGraph::PortId currentPort = spokeTipPort;
            Meshes::Triangle currentTri = spokeTipTri;

            TopologyGraph::CorridorEdge corridor;
            corridor.id = topo.corridors.size();
            corridor.type = TopologyGraph::CorridorType::Branch;
            corridor.fromRoom = startBranch.roomId;
            corridor.fromPortIndex = startBranch.roomPortIndex;
            corridor.beginHlPort = startBranch.hlPortId;
            corridor.radius = cRadius;
            corridor.pathPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(startBranch.hlPortId)));
            corridor.pathPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(spokeTipPort)));
            corridor.totalLength += cSpokeLength;
            corridor.segmentSlices.push_back(spokeHandle.slice);

            std::size_t chainStep = 1;
            bool branchSucceeded = false;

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

                const JPH::Quat deltaRot = RandomConeRotation(rng, config.maxAngleDeg);
                const JPH::Vec3 stepDirVec = (deltaRot * flowVec).Normalized();
                const JPH::RVec3 stepOffset = JPH::RVec3(stepDirVec.GetX(), stepDirVec.GetY(), stepDirVec.GetZ()) * length;

                Meshes::Triangle nextTri = currentTri;
                nextTri.Translate(stepOffset);

                const JPH::Vec3 symFlowVec = (stepDirVec * (2.0f * flowVec.Dot(stepDirVec)) - flowVec).Normalized();
                const JPH::Quat symAlignRot = JPH::Quat::sFromTo(stepDirVec, symFlowVec).Normalized();
                nextTri.RotateAroundPivot(nextTri.CalculateMiddle(), (symAlignRot * deltaRot).Normalized());

                const auto candidatePort = hlGraph.RegisterCustomTriangle(nextTri.GetVertices());
                const auto intermediatePosesOpt = hlGraph.PreviewConnection(currentPort, candidatePort, true, 0, false);
                if (!intermediatePosesOpt.has_value())
                    break;

                const auto& intermediatePoses = intermediatePosesOpt.value();

                std::vector<Types::PhysPose> segFullPoses;
                segFullPoses.reserve(intermediatePoses.size() + 2);
                segFullPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(currentPort)));
                segFullPoses.insert(segFullPoses.end(), intermediatePoses.begin(), intermediatePoses.end());
                segFullPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(candidatePort)));

                std::size_t tempStep = chainStep;
                const auto segCapsules = BuildSegmentCapsules(
                    segFullPoses, cSafePipeRadius, startBranch.chainId, tempStep
                );

                bool hasCollision = false;
                for (const auto& cap : segCapsules)
                {
                    if (capsules.Intersects(cap, 1, startBranch.roomId))
                    {
                        hasCollision = true;
                        break;
                    }
                }

                const bool isLastSeg = (seg == numSegments - 1);
                BoundingCapsule inSpokeCap{};
                BoundingCapsule tetCap{};

                if (!hasCollision && isLastSeg)
                {
                    const JPH::RVec3 entryDir = -nextTri.CalculateNormal();
                    const JPH::RVec3 entryStart = nextTri.CalculateMiddle();
                    const JPH::RVec3 entryEnd   = entryStart + entryDir * cSpokeLength;
                    const JPH::RVec3 tetCenter  = entryEnd + entryDir * (cTetrahedronRadius / 3.0);

                    inSpokeCap = BoundingCapsule{
                        .a = entryStart,
                        .b = entryEnd,
                        .radius = cSafePipeRadius,
                        .chainId = startBranch.chainId,
                        .stepIndex = tempStep++,
                        .ownerRoom = std::nullopt,
                        .isRoomSpoke = true
                    };
                    tetCap = BoundingCapsule{
                        .a = tetCenter,
                        .b = tetCenter,
                        .radius = cSafeTetRadius,
                        .chainId = startBranch.chainId,
                        .stepIndex = tempStep++,
                        .ownerRoom = std::nullopt,
                        .isRoomSpoke = false
                    };

                    if (capsules.Intersects(inSpokeCap, 3) || capsules.Intersects(tetCap, 3, startBranch.roomId))
                        hasCollision = true;
                }

                if (hasCollision)
                    break;

                for (const auto& cap : segCapsules)
                    capsules.Add(cap);
                chainStep = tempStep;

                for (std::size_t p = 1; p < segFullPoses.size(); ++p)
                {
                    corridor.totalLength += (segFullPoses[p].position - segFullPoses[p - 1].position).Length();
                    corridor.pathPoses.push_back(segFullPoses[p]);
                }

                const auto pipeHandle = hlGraph.CommitConnection(
                    currentPort, candidatePort, intermediatePoses, 0, false, config.flipNormals
                );
                corridor.segmentSlices.push_back(pipeHandle.slice);
                currentPort = candidatePort;
                currentTri = nextTri;

                if (isLastSeg)
                {
                    Meshes::Triangle tetBaseTri = nextTri;
                    tetBaseTri.Translate(-nextTri.CalculateNormal() * cSpokeLength);
                    const auto tetBasePort = hlGraph.RegisterCustomTriangle(tetBaseTri.GetVertices());
                    const auto inSpokeHandle = hlGraph.Connect(currentPort, tetBasePort, false, 0, false, config.flipNormals);

                    JPH::RVec3 tetCenter{};
                    JPH::Quat tetRot{};
                    auto junction = AddTetrahedronAtPort(hlGraph, graph, tetBaseTri, cTetrahedronRadius, tetCenter, tetRot);
                    const TopologyGraph::RoomId newRoomId = registerRoom(tetCenter, tetRot, junction);

                    inSpokeCap.ownerRoom = newRoomId;
                    capsules.Add(inSpokeCap);
                    topo.rooms[startBranch.roomId].ports[startBranch.roomPortIndex].spokeSlice = spokeHandle.slice;
                    topo.rooms[startBranch.roomId].ports[startBranch.roomPortIndex].state = TopologyGraph::PortState::ConnectedToCorridor;
                    topo.rooms[startBranch.roomId].ports[startBranch.roomPortIndex].corridorId = corridor.id;
                    topo.rooms[newRoomId].ports[0].spokeSlice = inSpokeHandle.slice;
                    topo.rooms[newRoomId].ports[0].state = TopologyGraph::PortState::ConnectedToCorridor;
                    topo.rooms[newRoomId].ports[0].corridorId = corridor.id;
                    corridor.segmentSlices.push_back(inSpokeHandle.slice);
                    corridor.pathPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(tetBasePort)));
                    corridor.totalLength += cSpokeLength;
                    corridor.endHlPort = junction.ports[0];
                    corridor.toRoom = newRoomId;
                    corridor.toPortIndex = 0;
                    topo.corridors.push_back(std::move(corridor));
                    startBranch.occupied = true;
                    branchSucceeded = true;
                    for (std::size_t branch = 1; branch != 4; ++branch)
                    portPool.push_back({newRoomId, branch, junction.ports[branch], nextChainId++, false});
                }
            }
            if (!branchSucceeded)
            {
                rollbackBranch();
            }
        }

        // Собираем все оставшиеся незанятыми порты для замыкания циклов и финальной герметизации
        std::vector<OpenBranchPort> openPorts;
        for (const auto& p : portPool)
        {
            if (!p.occupied)
                openPorts.push_back(p);
        }

        // Перед финальной стыковкой закрываем заглушками большую часть свободных граней тетраэдров,
        // оставляя только часть (loopClosureProbability) для образования умеренного числа петель
        std::uniform_real_distribution<double> loopProbDist(0.0, 1.0);
        std::vector<OpenBranchPort> loopCandidatePorts;

        for (const auto& op : openPorts)
        {
            if (loopProbDist(rng) < config.loopClosureProbability)
            {
                loopCandidatePorts.push_back(op);
            }
            else
            {
                const auto capSlice = hlGraph.AddCap(op.hlPortId, config.flipNormals);
                auto& roomPort = topo.rooms[op.roomId].ports[op.roomPortIndex];
                roomPort.state = TopologyGraph::PortState::Capped;
                roomPort.capSlice = capSlice;
            }
        }
        openPorts = std::move(loopCandidatePorts);

        // 2. Замыкаем оставшиеся свободные грани комнат через ленивые патрубки (без "ёжиков" на незамкнутых)
        struct FreeRoomPort
        {
            TopologyGraph::RoomId roomId = 0;
            std::size_t roomPortIndex = 0;
            HighLevelGraph::PortId hlPortId = 0;
            std::uint32_t chainId = 0;
            Meshes::Triangle faceTri{};
            Meshes::Triangle spokeTipTri{};
            bool resolved = false;
        };

        std::vector<FreeRoomPort> freePorts;
        freePorts.reserve(openPorts.size());
        for (const auto& op : openPorts)
        {
            Meshes::Triangle faceTri;
            faceTri.SetVertices(graph, hlGraph.GetPortKeys(op.hlPortId));
            Meshes::Triangle tipTri = faceTri;
            tipTri.Translate(-faceTri.CalculateNormal() * cSpokeLength);

            freePorts.push_back(FreeRoomPort{
                .roomId = op.roomId,
                .roomPortIndex = op.roomPortIndex,
                .hlPortId = op.hlPortId,
                .chainId = op.chainId,
                .faceTri = faceTri,
                .spokeTipTri = tipTri,
                .resolved = false
            });
        }

        const double cMaxLoopRadius = config.maxLoopConnectRadiusFactor * static_cast<double>(config.pipeDiameter);
        const double cMinLoopRadius = 2.0 * static_cast<double>(config.pipeDiameter);

        for (std::size_t i = 0; i < freePorts.size(); ++i)
        {
            if (freePorts[i].resolved)
                continue;

            const JPH::RVec3 posA = freePorts[i].spokeTipTri.CalculateMiddle();
            const JPH::RVec3 dirA = -freePorts[i].spokeTipTri.CalculateNormal();

            struct Candidate
            {
                std::size_t index = 0;
                double score = 0.0;
            };
            std::vector<Candidate> candidates;

            for (std::size_t j = i + 1; j < freePorts.size(); ++j)
            {
                if (freePorts[j].resolved)
                    continue;
                if (freePorts[i].chainId == freePorts[j].chainId)
                    continue;

                const JPH::RVec3 posB = freePorts[j].spokeTipTri.CalculateMiddle();
                const JPH::RVec3 dirB = -freePorts[j].spokeTipTri.CalculateNormal();

                const JPH::RVec3 delta = posB - posA;
                if (std::abs(delta.GetX()) > cMaxLoopRadius ||
                    std::abs(delta.GetY()) > cMaxLoopRadius ||
                    std::abs(delta.GetZ()) > cMaxLoopRadius)
                {
                    continue;
                }

                const double dist = delta.Length();
                if (dist < cMinLoopRadius || dist > cMaxLoopRadius)
                    continue;

                const JPH::RVec3 toB = delta / dist;
                const double cosToB = dirA.Dot(toB);
                const double dirDot = dirA.Dot(dirB);

                if (cosToB < 0.0 && std::abs(dirDot) > (1.0 - config.collinearEpsilon))
                    continue;

                const double cosB = dirB.Dot(-toB);
                const double alignmentFactor = std::max(0.2, (cosToB + cosB + 2.0) * 0.25);
                candidates.push_back({j, dist / alignmentFactor});
            }

            std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
                return a.score < b.score;
            });
            if (candidates.size() > config.maxLoopCandidates)
                candidates.resize(config.maxLoopCandidates);

            bool connected = false;
            for (const auto& cand : candidates)
            {
                const std::size_t j = cand.index;
                const std::uint32_t loopChainId = nextChainId++;

                const BoundingCapsule spokeACap{
                    .a = freePorts[i].faceTri.CalculateMiddle(),
                    .b = posA,
                    .radius = cSafePipeRadius,
                    .chainId = loopChainId,
                    .stepIndex = 0,
                    .ownerRoom = freePorts[i].roomId,
                    .isRoomSpoke = true
                };
                if (capsules.Intersects(spokeACap, 1, freePorts[i].roomId))
                    continue;

                const std::size_t savedVertexCount = graph.vertices.size();
                const auto tipPortA = hlGraph.RegisterCustomTriangle(freePorts[i].spokeTipTri.GetVertices());

                Meshes::Triangle targetTipTri = freePorts[j].spokeTipTri;
                targetTipTri.Flip();
                const auto flippedTipPortB = hlGraph.RegisterCustomTriangle(targetTipTri.GetVertices());

                const auto intermediatePosesOpt = hlGraph.PreviewConnection(
                    tipPortA, flippedTipPortB, true, 0, true
                );
                if (!intermediatePosesOpt.has_value())
                {
                    graph.vertices.resize(savedVertexCount);
                    continue;
                }
                const auto& intermediatePoses = intermediatePosesOpt.value();

                std::vector<Types::PhysPose> loopPoses;
                loopPoses.reserve(intermediatePoses.size() + 2);
                loopPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(tipPortA)));
                loopPoses.insert(loopPoses.end(), intermediatePoses.begin(), intermediatePoses.end());
                loopPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(flippedTipPortB)));

                std::size_t loopStep = 1;
                auto loopCapsules = BuildSegmentCapsules(loopPoses, cSafePipeRadius, loopChainId, loopStep);

                const BoundingCapsule spokeBCap{
                    .a = freePorts[j].spokeTipTri.CalculateMiddle(),
                    .b = freePorts[j].faceTri.CalculateMiddle(),
                    .radius = cSafePipeRadius,
                    .chainId = loopChainId,
                    .stepIndex = loopStep++,
                    .ownerRoom = freePorts[j].roomId,
                    .isRoomSpoke = true
                };

                bool hasCollision = capsules.Intersects(spokeBCap, 1, freePorts[j].roomId);
                if (!hasCollision)
                {
                    for (const auto& cap : loopCapsules)
                    {
                        if (capsules.Intersects(cap, 1, freePorts[i].roomId, freePorts[j].roomId))
                        {
                            hasCollision = true;
                            break;
                        }
                    }
                }

                if (hasCollision)
                {
                    graph.vertices.resize(savedVertexCount);
                    continue;
                }

                capsules.Add(spokeACap);
                for (const auto& cap : loopCapsules)
                    capsules.Add(cap);
                capsules.Add(spokeBCap);

                const auto spokeAHandle = hlGraph.Connect(freePorts[i].hlPortId, tipPortA, false, 0, false, config.flipNormals);
                const auto pipeHandle   = hlGraph.CommitConnection(tipPortA, flippedTipPortB, intermediatePoses, 0, true, config.flipNormals);

                const auto tipPortB     = hlGraph.RegisterCustomTriangle(freePorts[j].spokeTipTri.GetVertices());
                const auto spokeBHandle = hlGraph.Connect(freePorts[j].hlPortId, tipPortB, false, 0, false, config.flipNormals);

                TopologyGraph::CorridorEdge loopEdge;
                loopEdge.id = topo.corridors.size();
                loopEdge.type = TopologyGraph::CorridorType::LoopClosure;
                loopEdge.fromRoom = freePorts[i].roomId;
                loopEdge.fromPortIndex = freePorts[i].roomPortIndex;
                loopEdge.toRoom = freePorts[j].roomId;
                loopEdge.toPortIndex = freePorts[j].roomPortIndex;
                loopEdge.beginHlPort = freePorts[i].hlPortId;
                loopEdge.endHlPort = freePorts[j].hlPortId;
                loopEdge.radius = cRadius;
                loopEdge.pathPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(freePorts[i].hlPortId)));
                loopEdge.pathPoses.insert(loopEdge.pathPoses.end(), loopPoses.begin(), loopPoses.end());
                loopEdge.pathPoses.push_back(Utils::CalculatePoseFromVertices(graph, hlGraph.GetPortKeys(freePorts[j].hlPortId)));
                for (std::size_t p = 1; p < loopEdge.pathPoses.size(); ++p)
                    loopEdge.totalLength += (loopEdge.pathPoses[p].position - loopEdge.pathPoses[p - 1].position).Length();
                loopEdge.segmentSlices = {spokeAHandle.slice, pipeHandle.slice, spokeBHandle.slice};

                auto& rpA = topo.rooms[freePorts[i].roomId].ports[freePorts[i].roomPortIndex];
                rpA.state = TopologyGraph::PortState::ConnectedToCorridor;
                rpA.corridorId = loopEdge.id;
                rpA.spokeSlice = spokeAHandle.slice;

                auto& rpB = topo.rooms[freePorts[j].roomId].ports[freePorts[j].roomPortIndex];
                rpB.state = TopologyGraph::PortState::ConnectedToCorridor;
                rpB.corridorId = loopEdge.id;
                rpB.spokeSlice = spokeBHandle.slice;

                topo.corridors.push_back(std::move(loopEdge));

                freePorts[i].resolved = true;
                freePorts[j].resolved = true;
                connected = true;
                break;
            }

            if (!connected)
            {
                freePorts[i].resolved = true;
                const auto capSlice = hlGraph.AddCap(freePorts[i].hlPortId, config.flipNormals);

                auto& roomPort = topo.rooms[freePorts[i].roomId].ports[freePorts[i].roomPortIndex];
                roomPort.state = TopologyGraph::PortState::Capped;
                roomPort.capSlice = capSlice;
            }
        }

        return world;
    }

    void AsteroidWorldGenerator::GenerateGraph(Types::Graph& graph, const JPH::RVec3& offset)
    {
        std::random_device rd;
        GenerateGraph(graph, offset, rd());
    }

    void AsteroidWorldGenerator::GenerateGraph(Types::Graph& graph, const JPH::RVec3& offset, std::uint32_t seed)
    {
        GeneratedWorld world = GenerateWorld(offset, seed);
        graph = std::move(world.lowLevelGraph);
    }
}