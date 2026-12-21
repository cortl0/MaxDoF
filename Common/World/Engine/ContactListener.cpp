// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Engine/ContactListener.h"

#include <iostream>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/Collision/ContactListener.h>

namespace MaxDoF::Common::World::Engine
{
    void MyContactListener::OnContactAdded
    (
        const JPH::Body &inBody1,
        const JPH::Body &inBody2,
        const JPH::ContactManifold &inManifold,
        JPH::ContactSettings &ioSettings
    )
    {
        JPH::Vec3 localAvg = JPH::Vec3::sZero();
        const auto& points = inManifold.mRelativeContactPointsOn1;

        if (!points.empty())
        {
            for (const JPH::Vec3& p : points)
                localAvg += p;

            localAvg /= static_cast<float>(points.size());
        }

        JPH::RVec3 worldPoint = inManifold.mBaseOffset + localAvg;
        JPH::Vec3 normal = inManifold.mWorldSpaceNormal;
        if (normal.LengthSq() > 1e-6f)
            normal = normal.Normalized();
        else
            normal = JPH::Vec3::sAxisY();

        // Если одно из тел — статический меш уровня, извлекаем треугольник по SubShapeID,
        // проецируем усреднённую точку контакта на его плоскость и берём нормаль грани
        const JPH::Body* meshBody = nullptr;
        JPH::SubShapeID meshSubShapeID;
        if (inBody1.GetShape()->GetSubType() == JPH::EShapeSubType::Mesh)
        {
            meshBody = &inBody1;
            meshSubShapeID = inManifold.mSubShapeID1;
        }
        else if (inBody2.GetShape()->GetSubType() == JPH::EShapeSubType::Mesh)
        {
            meshBody = &inBody2;
            meshSubShapeID = inManifold.mSubShapeID2;
        }

        if (meshBody != nullptr)
        {
            JPH::Shape::SupportingFace face;
            meshBody->GetShape()->GetSupportingFace(
                meshSubShapeID,
                JPH::Vec3::sAxisY(),
                JPH::Vec3::sReplicate(1.0f),
                JPH::Mat44::sRotation(meshBody->GetRotation()),
                face
            );

            if (face.size() >= 3)
            {
                JPH::Vec3 triNormal = (face[1] - face[0]).Cross(face[2] - face[0]);
                if (triNormal.LengthSq() > 1e-8f)
                {
                    triNormal = triNormal.Normalized();
                    if (triNormal.Dot(normal) < 0.0f)
                        triNormal = -triNormal;

                    // Опускаем перпендикуляр из усреднённой точки контакта на плоскость треугольника
                    JPH::Vec3 contactRel = JPH::Vec3(worldPoint - meshBody->GetCenterOfMassPosition());
                    float signedDistToPlane = (contactRel - face[0]).Dot(triNormal);
                    worldPoint -= JPH::RVec3(triNormal * signedDistToPlane);
                    normal = triNormal;
                }
            }
        }

        std::lock_guard<std::mutex> lock(mMutex);

        mContacts.push_back({
            inBody1.GetID(),
            inBody2.GetID(),
            inBody1.GetUserData(),
            inBody2.GetUserData(),
            worldPoint,
            normal,
            .impactSpeed =
                (inBody1.GetLinearVelocity() -
                inBody2.GetLinearVelocity()).Length()
        });

        // const float impactSpeed = (inBody1.GetLinearVelocity() - inBody2.GetLinearVelocity()).Length();
    }

    void optimize(std::vector<ContactData>& data)
    {
        for (auto& contact : data) {
            if (contact.body1.GetIndex() > contact.body2.GetIndex()) {
                std::swap(contact.body1, contact.body2);
                std::swap(contact.userData1, contact.userData2);
            }
        }

        std::sort(data.begin(), data.end());
        data.erase(std::unique(data.begin(), data.end()), data.end());
    }

    std::vector<ContactData> MyContactListener::FlushContacts()
    {
        std::vector<ContactData> output;

        {
            std::lock_guard<std::mutex> lock(mMutex);
            output.swap(mContacts);
        }

        // TODO: Когда сцена вырастет надо понять нужна ли эта оптимизация.
        optimize(output);

        return output;
    }
}
