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

        // Строит позу по треугольнику: position = центр, normal = (v1 - v0) × (v2 - v0), up = к вершине v[0]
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

        float GetAngleBetweenPrecise(JPH::QuatArg inQ1, JPH::QuatArg inQ2)
        {
            JPH::Quat rel = inQ1.Conjugated() * inQ2;

            JPH::Vec3 axis;
            float angle;
            rel.GetAxisAngle(axis, angle); // Гарантированно возвращает angle в [0, pi]
            
            return angle;
        }

        bool IsPointBehind(const Types::PhysPose& inPose, JPH::RVec3Arg inPoint)
        {
            // Направление «вперёд» в мировых координатах (для правосторонней системы с -Z вперёд)
            JPH::Vec3 forward = inPose.orientation * JPH::Vec3(0.0f, 0.0f, -1.0f);

            // Вектор от позы к целевой точке (приводим к float-вектору Vec3, так как RVec3 может быть double)
            JPH::Vec3 toPoint = JPH::Vec3(inPoint - inPose.position);

            // Если скалярное произведение < 0, угол между векторами больше 90° (точка позади)
            return forward.Dot(toPoint) < 0.0f;
        }
    }

    std::vector<Types::PhysPose> PipeSplinePlanner::Plan
    (
        const Types::Graph::TriangleVertices& startTri,
        const Types::Graph::TriangleVertices& endTri,
        double turnAndTwistDeg
    )
    {
        constexpr int cSamples = 256;

        double diamA = 0.0;
        double diamB = 0.0;
        const Types::PhysPose startPose = ExtractTriPose(startTri, diamA);
        const Types::PhysPose endPose = ExtractTriPose(endTri, diamB);

        const JPH::RVec3 p0 = startPose.position;
        const JPH::RVec3 p3 = endPose.position;

        // Направление движения вдоль трубы — против нормалей согласованных треугольников
        const JPH::Vec3 flowA = -RVec3_To_Vec3((startTri[1] - startTri[0]).Cross(startTri[2] - startTri[0])).Normalized();
        const JPH::Vec3 flowB = -RVec3_To_Vec3((endTri[1] - endTri[0]).Cross(endTri[2] - endTri[0])).Normalized();

        auto angle = GetAngleBetweenPrecise(startPose.orientation, endPose.orientation);
        const double length = (p0 - p3).Length();
        const auto pointBehind = IsPointBehind(startPose, endPose.position);
        angle = pointBehind ? JPH::JPH_PI * 2.0 - angle : angle;
        const JPH::RVec3 p1 = p0 + Vec3_To_RVec3(flowA) * length * (0.5 + angle / JPH::JPH_PI);
        const JPH::RVec3 p2 = p3 - Vec3_To_RVec3(flowB) * length * (0.5 + angle / JPH::JPH_PI);

        // 1. Интегрируем длину дуги, кривизну и параллельный перенос ориентации
        std::vector<double> arcTable(cSamples + 1, 0.0);
        std::vector<JPH::Quat> rotTable(cSamples + 1, startPose.orientation);

        double maxCurvature = 0.0;
        JPH::RVec3 prevPt = p0;
        JPH::Vec3 prevDir = flowA;

        for (int s = 1; s <= cSamples; ++s)
        {
            double u = static_cast<double>(s) / cSamples;
            JPH::RVec3 pt = EvalBezierPos(p0, p1, p2, p3, u);
            double ds = (pt - prevPt).Length();
            arcTable[s] = arcTable[s - 1] + ds;

            JPH::Vec3 currDir = (s == cSamples)
                ? flowB
                : RVec3_To_Vec3(EvalBezierDeriv(p0, p1, p2, p3, u)).NormalizedOr(prevDir);

            double dAngle = std::acos(std::clamp(static_cast<double>(prevDir.Dot(currDir)), -1.0, 1.0));
            maxCurvature = std::max(maxCurvature, dAngle / std::max(ds, 1e-9));

            rotTable[s] = (JPH::Quat::sFromTo(prevDir, currDir) * rotTable[s - 1]).Normalized();
            prevPt = pt;
            prevDir = currDir;
        }

        const double totalLength = arcTable.back();

        // 2. Вычисляем угол крена по вектору на нулевую вершину v[0] (строго ортогонально flowB)
        const JPH::Vec3 rawStartUp = RVec3_To_Vec3(startTri[0] - p0).Normalized();
        JPH::Vec3 transportedUp = (rotTable.back() * startPose.orientation.Inversed()) * rawStartUp;
        transportedUp = (transportedUp - flowB * transportedUp.Dot(flowB)).Normalized();

        const JPH::Vec3 rawEndUp = RVec3_To_Vec3(endTri[0] - p3).Normalized();
        const JPH::Vec3 targetUp = (rawEndUp - flowB * rawEndUp.Dot(flowB)).Normalized();

        double cosTwist = std::clamp(static_cast<double>(transportedUp.Dot(targetUp)), -1.0, 1.0);
        double sinTwist = static_cast<double>(transportedUp.Cross(targetUp).Dot(flowB));
        const float totalTwistAngle = static_cast<float>(std::atan2(sinTwist, cosTwist));

        const int N = std::max(1, static_cast<int>(std::ceil(360.0 / std::max(turnAndTwistDeg, 1.0))));
        const double segmentLen = totalLength / N;

        // 4. Возвращаем только промежуточные позы [1 .. N - 1]
        std::vector<Types::PhysPose> poses;
        poses.reserve(N - 1);

        for (int i = 1; i < N; ++i)
        {
            double targetS = i * segmentLen;
            auto it = std::lower_bound(arcTable.begin(), arcTable.end(), targetS);
            int k = std::clamp(static_cast<int>(std::distance(arcTable.begin(), it)), 1, cSamples);

            double frac = (targetS - arcTable[k - 1]) / std::max(arcTable[k] - arcTable[k - 1], 1e-9);
            double u = (static_cast<double>(k - 1) + frac) / cSamples;

            JPH::RVec3 pos = EvalBezierPos(p0, p1, p2, p3, u);
            JPH::Vec3  dir = RVec3_To_Vec3(EvalBezierDeriv(p0, p1, p2, p3, u)).NormalizedOr(flowA);

            JPH::Quat q0 = rotTable[k - 1];
            JPH::Quat q1 = (q0.Dot(rotTable[k]) < 0.0f) ? -rotTable[k] : rotTable[k];
            JPH::Quat baseRot  = q0.SLERP(q1, static_cast<float>(frac)).Normalized();
            JPH::Quat twistRot = JPH::Quat::sRotation(dir, totalTwistAngle * static_cast<float>(u));

            poses.push_back({pos, (twistRot * baseRot).Normalized()});
        }

        return poses;
    }
}
