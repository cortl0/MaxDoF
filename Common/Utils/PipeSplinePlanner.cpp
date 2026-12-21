// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/Utils/PipeSplinePlanner.h"

#include <algorithm>
#include <cmath>

#include <Jolt/Math/Quat.h>

#include "Common/Utils/PipeMath.h"

namespace MaxDoF::Common::Utils
{
    namespace
    {
        JPH::RVec3 EvalBezierPos(
            const JPH::RVec3& p0, const JPH::RVec3& p1,
            const JPH::RVec3& p2, const JPH::RVec3& p3,
            double t)
        {
            double u = 1.0 - t;
            return p0 * (u * u * u) + p1 * (3.0 * u * u * t) + p2 * (3.0 * u * t * t) + p3 * (t * t * t);
        }

        JPH::RVec3 EvalBezierDeriv(
            const JPH::RVec3& p0, const JPH::RVec3& p1,
            const JPH::RVec3& p2, const JPH::RVec3& p3,
            double t)
        {
            double u = 1.0 - t;
            return (p1 - p0) * (3.0 * u * u) + (p2 - p1) * (6.0 * u * t) + (p3 - p2) * (3.0 * t * t);
        }

        Types::PhysPose ExtractTriPose(const Types::Graph::TriangleVertices& tri, double& outDiameter)
        {
            const JPH::RVec3 center = (tri[0] + tri[1] + tri[2]) / 3.0;
            const JPH::Vec3 normal  = RVec3_To_Vec3((tri[1] - tri[0]).Cross(tri[2] - tri[0])).Normalized();

            const JPH::Vec3 toV0 = RVec3_To_Vec3(tri[0] - center);
            const JPH::Vec3 up   = (toV0 - normal * toV0.Dot(normal)).Normalized();
            const JPH::Vec3 right = up.Cross(normal).Normalized();

            const JPH::Mat44 rotMat(
                JPH::Vec4(right,  0.0f),
                JPH::Vec4(up,     0.0f),
                JPH::Vec4(normal, 0.0f),
                JPH::Vec4(0.0f, 0.0f, 0.0f, 1.0f)
            );

            const double rSum = (tri[0] - center).Length() + (tri[1] - center).Length() + (tri[2] - center).Length();
            outDiameter = 2.0 * (rSum / 3.0);

            return {center, rotMat.GetQuaternion().Normalized()};
        }

        bool IsPointBehind(const Types::PhysPose& inPose, JPH::RVec3Arg inPoint)
        {
            JPH::Vec3 forward = inPose.orientation * JPH::Vec3(0.0f, 0.0f, -1.0f);
            JPH::Vec3 toPoint = JPH::Vec3(inPoint - inPose.position);
            return forward.Dot(toPoint) < 0.0f;
        }

        Types::PhysPose EvaluatePoseAtArc(
            double targetArc,
            const std::vector<double>& arcTable,
            const std::vector<JPH::Quat>& rotTable,
            const JPH::RVec3& p0, const JPH::RVec3& p1,
            const JPH::RVec3& p2, const JPH::RVec3& p3,
            const JPH::Vec3& flowA,
            float totalTwistAngle)
        {
            const int cSamples = static_cast<int>(arcTable.size()) - 1;
            const double clampedArc = std::clamp(targetArc, 0.0, arcTable.back());

            auto it = std::lower_bound(arcTable.begin(), arcTable.end(), clampedArc);
            int s = static_cast<int>(std::distance(arcTable.begin(), it));
            s = std::clamp(s, 1, cSamples);

            const double aPrev = arcTable[s - 1];
            const double aCurr = arcTable[s];
            const double span  = aCurr - aPrev;
            const double frac  = (span > 1e-9) ? std::clamp((clampedArc - aPrev) / span, 0.0, 1.0) : 0.0;

            const double uPrev = static_cast<double>(s - 1) / static_cast<double>(cSamples);
            const double uCurr = static_cast<double>(s) / static_cast<double>(cSamples);
            const double u     = uPrev + frac * (uCurr - uPrev);

            const JPH::RVec3 pos = EvalBezierPos(p0, p1, p2, p3, u);
            const JPH::Vec3 dir  = RVec3_To_Vec3(EvalBezierDeriv(p0, p1, p2, p3, u)).NormalizedOr(flowA);

            const JPH::Quat q0 = rotTable[s - 1];
            const JPH::Quat q1 = (q0.Dot(rotTable[s]) < 0.0f) ? -rotTable[s] : rotTable[s];
            const JPH::Quat baseRot  = q0.SLERP(q1, static_cast<float>(frac)).Normalized();
            const JPH::Quat twistRot = JPH::Quat::sRotation(dir, totalTwistAngle * static_cast<float>(u));

            return {pos, (twistRot * baseRot).Normalized()};
        }
    }

    std::optional<std::vector<Types::PhysPose>> PipeSplinePlanner::Plan
    (
        const Types::Graph::TriangleVertices& startTri,
        const Types::Graph::TriangleVertices& endTri,
        double turnAndTwistDeg,
        double minRingLengthFactor,
        double minSegmentLengthFactor
    )
    {
        constexpr int cSamples = 256;

        double diamA = 0.0;
        double diamB = 0.0;
        const Types::PhysPose startPose = ExtractTriPose(startTri, diamA);
        const Types::PhysPose endPose = ExtractTriPose(endTri, diamB);

        const JPH::RVec3 p0 = startPose.position;
        const JPH::RVec3 p3 = endPose.position;

        const JPH::Vec3 flowA = -RVec3_To_Vec3((startTri[1] - startTri[0]).Cross(startTri[2] - startTri[0])).Normalized();
        const JPH::Vec3 flowB = -RVec3_To_Vec3((endTri[1] - endTri[0]).Cross(endTri[2] - endTri[0])).Normalized();

        const double dotFlow = std::clamp(static_cast<double>(flowA.Dot(flowB)), -1.0, 1.0);
        double angle = std::acos(dotFlow);
        const double length = (p0 - p3).Length();
        const auto pointBehind = IsPointBehind(startPose, endPose.position);
        angle = pointBehind ? JPH::JPH_PI * 2.0 - angle : angle;
        const JPH::RVec3 p1 = p0 + Vec3_To_RVec3(flowA) * length * (0.5 + angle / JPH::JPH_PI);
        const JPH::RVec3 p2 = p3 - Vec3_To_RVec3(flowB) * length * (0.5 + angle / JPH::JPH_PI);

        const double avgDiameter = 0.5 * (diamA + diamB);
        const double minDist = minSegmentLengthFactor * avgDiameter;
        if (length < minDist)
            return std::nullopt;

        if (pointBehind && (p2 - p1).Length() < minDist)
            return std::nullopt;

        // 1. Проходим по 256 точкам кривой, накапливая длину дуги, суммарный угол поворота и параллельный перенос
        std::vector<double> arcTable(cSamples + 1, 0.0);
        std::vector<double> cumAngleTable(cSamples + 1, 0.0);
        std::vector<JPH::Quat> rotTable(cSamples + 1, startPose.orientation);

        JPH::RVec3 prevPt = p0;
        JPH::Vec3 prevDir = flowA;
        for (int s = 1; s <= cSamples; ++s)
        {
            const double u = static_cast<double>(s) / cSamples;
            const JPH::RVec3 pt = EvalBezierPos(p0, p1, p2, p3, u);
            arcTable[s] = arcTable[s - 1] + (pt - prevPt).Length();

            const JPH::Vec3 currDir = (s == cSamples)
                ? flowB
                : RVec3_To_Vec3(EvalBezierDeriv(p0, p1, p2, p3, u)).NormalizedOr(prevDir);

            const double dAngle = std::acos(std::clamp(static_cast<double>(prevDir.Dot(currDir)), -1.0, 1.0));
            cumAngleTable[s] = cumAngleTable[s - 1] + dAngle;
            rotTable[s] = (JPH::Quat::sFromTo(prevDir, currDir) * rotTable[s - 1]).Normalized();

            prevPt = pt;
            prevDir = currDir;
        }

        // 2. Вычисляем общий угол закрутки (twist) на финише
        const JPH::Vec3 rawStartUp = RVec3_To_Vec3(startTri[0] - p0).Normalized();
        JPH::Vec3 transportedUp = (rotTable.back() * startPose.orientation.Inversed()) * rawStartUp;
        transportedUp = (transportedUp - flowB * transportedUp.Dot(flowB)).Normalized();

        const JPH::Vec3 rawEndUp = RVec3_To_Vec3(endTri[0] - p3).Normalized();
        const JPH::Vec3 targetUp = (rawEndUp - flowB * rawEndUp.Dot(flowB)).Normalized();

        const double cosTwist = std::clamp(static_cast<double>(transportedUp.Dot(targetUp)), -1.0, 1.0);
        const double sinTwist = static_cast<double>(transportedUp.Cross(targetUp).Dot(flowB));
        const float totalTwistAngle = static_cast<float>(std::atan2(sinTwist, cosTwist));
        const double absTotalTwist = std::abs(static_cast<double>(totalTwistAngle));

        // 3. Делим общий угол на равные шаги <= turnAndTwistDeg с ограничением по минимальной длине кольца
        const double maxStepRad = JPH::DegreesToRadians(std::max(turnAndTwistDeg, 1.0));
        const double totalCombinedAngle = cumAngleTable.back() + absTotalTwist;

        std::vector<Types::PhysPose> poses;
        std::vector<double> placedArcs;
        int numSegments = static_cast<int>(std::ceil(totalCombinedAngle / maxStepRad));

        const double minRingLength = minRingLengthFactor * avgDiameter;
        if (minRingLength > 1e-6)
        {
            const int maxSegmentsByLength = std::max(1, static_cast<int>(std::floor(arcTable.back() / minRingLength)));
            numSegments = std::min(numSegments, maxSegmentsByLength);
        }

        if (numSegments <= 1)
            return poses;

        const double actualStepRad = totalCombinedAngle / static_cast<double>(numSegments);
        poses.reserve(static_cast<std::size_t>(numSegments - 1));

        int placed = 0;
        double nextTargetAngle = actualStepRad;
        for (int s = 1; s <= cSamples && placed < numSegments - 1; ++s)
        {
            const double uPrev = static_cast<double>(s - 1) / cSamples;
            const double uCurr = static_cast<double>(s) / cSamples;

            const double aPrev = cumAngleTable[s - 1] + absTotalTwist * uPrev;
            const double aCurr = cumAngleTable[s] + absTotalTwist * uCurr;

            while (aCurr >= nextTargetAngle && placed < numSegments - 1)
            {
                const double span = aCurr - aPrev;
                const double frac = (span > 1e-9) ? std::clamp((nextTargetAngle - aPrev) / span, 0.0, 1.0) : 0.0;
                const double u = uPrev + frac * (uCurr - uPrev);

                const JPH::RVec3 pos = EvalBezierPos(p0, p1, p2, p3, u);
                const JPH::Vec3 dir = RVec3_To_Vec3(EvalBezierDeriv(p0, p1, p2, p3, u)).NormalizedOr(flowA);

                const JPH::Quat q0 = rotTable[s - 1];
                const JPH::Quat q1 = (q0.Dot(rotTable[s]) < 0.0f) ? -rotTable[s] : rotTable[s];
                const JPH::Quat baseRot = q0.SLERP(q1, static_cast<float>(frac)).Normalized();
                const JPH::Quat twistRot = JPH::Quat::sRotation(dir, totalTwistAngle * static_cast<float>(u));

                poses.push_back({pos, (twistRot * baseRot).Normalized()});
                placedArcs.push_back(arcTable[s - 1] + frac * (arcTable[s] - arcTable[s - 1]));
                ++placed;
                nextTargetAngle = actualStepRad * static_cast<double>(placed + 1);
            }
        }

        // Выравниваем два последних сегмента перед целевым треугольником,
        // если финальный сегмент получился короче предпоследнего
        if (!poses.empty())
        {
            const JPH::RVec3 prevPos = (poses.size() >= 2) ? poses[poses.size() - 2].position : p0;
            const double prevSegLen  = (poses.back().position - prevPos).Length();
            const double lastSegLen  = (p3 - poses.back().position).Length();

            if (lastSegLen < prevSegLen)
            {
                const double prevArc = (placedArcs.size() >= 2) ? placedArcs[placedArcs.size() - 2] : 0.0;
                const double midArc  = 0.5 * (prevArc + arcTable.back());
                poses.back() = EvaluatePoseAtArc(
                    midArc, arcTable, rotTable, p0, p1, p2, p3, flowA, totalTwistAngle
                );
            }
        }

        return poses;
    }
}
