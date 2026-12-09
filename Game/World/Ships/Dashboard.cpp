// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Ships/Dashboard.h"

#include <Ogre.h>

namespace MaxDoF::Game::World::Ships
{
    static bool visible = true;
    float height{0.025f};
    Ogre::Vector3 vlosityPoint{0.015f, 0.0f, height};

    void Dashboard::CreateArrow(Ogre::SceneNode* parent, const Ogre::Quaternion& orientation)
    {
        Ogre::SceneNode* arrowNode = parent->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        Ogre::SceneNode* node = mGraphics.createCylinder
        (
            Common::Types::GraphPose
            {
                .position = {0.0f, 0.0f, 0.0f},
                .orientation = Ogre::Quaternion::IDENTITY
            },
            arrowNode
        );
        node->setScale({0.15f, 0.4f, 0.15f});

        node = mGraphics.createCone
        (
            Common::Types::GraphPose
            {
                .position = {0.0f, 0.4f, 0.0f},
                .orientation = Ogre::Quaternion::IDENTITY
            },
            arrowNode
        );
        node->setScale({0.4f, 0.4f, 0.4f});

        arrowNode->setOrientation(orientation);
    }

    void Dashboard::CreateGyroscope()
    {
        auto qx = Ogre::Quaternion(1, -1, 0, 0);
        auto qy = Ogre::Quaternion(1, 0, 1, 0);
        auto qz = Ogre::Quaternion(1, 0, 0, -1);
        qx.normalise();
        qy.normalise();
        qz.normalise();
        mGyroscopeNode = mDashboardNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        CreateArrow(mGyroscopeNode, qz);
        CreateArrow(mGyroscopeNode, Ogre::Quaternion::IDENTITY);
        CreateArrow(mGyroscopeNode, qx);
        mGyroscopeNode->setScale(0.01f, 0.01f, 0.01f);
        //mGyroscopeNode->setCastShadows(false);
        mGyroscopeNode->setVisible(visible);
    }

    Dashboard::Dashboard(Ogre::SceneManager* sceneMgr, Ogre::SceneNode* parentNode, const Ogre::Vector3& position, Game::World::Engine::Graphics& graphics)
        : mSceneMgr(sceneMgr)
        , mGraphics(graphics)
    {
        mDashboardNode = parentNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        mDashboardNode->setPosition(position);
        mDashboardNode->pitch(-Ogre::Radian(position.y / position.z));

        mDeskNode = mGraphics.createCube(Common::Types::GraphPose
        {
            .position = {0.0f, 0.0f, 0.0f},
            .orientation = Ogre::Quaternion::IDENTITY
        }, Ogre::Vector3{0.5f, 0.5f, 0.5f}, mDashboardNode);
        mDeskNode->setScale(0.06f, 0.025f, 0.001f);
        //mDeskNode->setCastShadows(false);
        mDeskNode->setVisible(visible);

        CreateGyroscope();
        mGyroscopeNode->setPosition(-0.015f, 0.0f, height);

        mAngularVelocityNode = mGraphics.createCube(Common::Types::GraphPose{
            .position = {0.0f, 0.0f, height},
            .orientation = Ogre::Quaternion::IDENTITY
        }, {0.5f, 0.5f, 0.5f}, mDashboardNode);
        mAngularVelocityNode->setScale(0.01f, 0.01f, 0.01f);
        //mAngularVelocityNode->setCastShadows(false);
        mAngularVelocityNode->setVisible(visible);

        mVelocityNode = mDashboardNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        auto qx = Ogre::Quaternion(1, -1, 0, 0);
        qx.normalise();
        CreateArrow(mVelocityNode, qx);

        auto vc = mGraphics.createSphere(Common::Types::GraphPose{
            .position = {0.0f, 0.0f, height},
            .orientation = Ogre::Quaternion::IDENTITY
        }, 0.5f, mDashboardNode);
        vc->setScale({0.2f, 0.2f, 0.2f});
        vc->setPosition(vlosityPoint);
        vc->scale(0.01f, 0.01f, 0.01f);
        mAngularVelocityNode->setScale(0.01f, 0.01f, 0.01f);
        //mAngularVelocityNode->setCastShadows(false);
        mAngularVelocityNode->setVisible(visible);

        mVelocityNode->setPosition(vlosityPoint);
        mVelocityNode->setScale(0.01f, 0.01f, 0.01f);
        //mVelocityNode->setCastShadows(false);
        mVelocityNode->setVisible(visible);

        mLightNode = mDashboardNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        mLightNode->setPosition(Ogre::Vector3(0.0f, 0.0f, 0.25f));
        mLight = mSceneMgr->createLight();
        mLight->setType(Ogre::Light::LT_POINT);

        // mLight->setDiffuseColour(Ogre::ColourValue(0.2f, 0.7f, 1.5f));
        // mLight->setSpecularColour(Ogre::ColourValue(0.5f, 0.8f, 1.5f));
        // mLight->setPowerScale(5.0f);

        constexpr float lightRadius = 0.5f;
        mLight->setAttenuation(lightRadius, 1.0f, 0.0f, 0.0f);
        mLightNode->attachObject(mLight);

    }

    Dashboard::~Dashboard()
    {
        if (mLightNode && mLight)
        {
            mLightNode->detachObject(mLight);
        }
        if (mLight)
        {
            mSceneMgr->destroyLight(mLight);
            mLight = nullptr;
        }
        if (mLightNode)
        {
            mSceneMgr->destroySceneNode(mLightNode);
            mLightNode = nullptr;
        }

        mGraphics.destroyNodeRecursively(mVelocityNode);
        mGraphics.destroyNodeRecursively(mAngularVelocityNode);
        mGraphics.destroyNodeRecursively(mGyroscopeNode);
        mGraphics.destroyNodeRecursively(mDeskNode);

        if (mDashboardNode)
        {
            mGraphics.destroyNodeRecursively(mDashboardNode);
            mDashboardNode = nullptr;
        }
    }

    void Dashboard::update(const Common::Types::Telemetry& telemetry)
    {
        auto shipOrientation = mGyroscopeNode->getParent()->getParent()->getOrientation();
        auto gyroscopeOrientation = shipOrientation.Inverse();
        mGyroscopeNode->setOrientation(gyroscopeOrientation);
        Ogre::Vector3 localVelocity(telemetry.localVelocity.x, telemetry.localVelocity.y, telemetry.localVelocity.z);
        float l = localVelocity.length();
        if(l>100.0f)
            localVelocity *= 100.0f / l;
        Ogre::Quaternion orientation = Ogre::Vector3::NEGATIVE_UNIT_Z.getRotationTo(localVelocity/20000.0f);
        mVelocityNode->setOrientation(orientation);
        mVelocityNode->setPosition(vlosityPoint + localVelocity/20000.0f);

        // 1. Получаем дельту в локальных координатах гироскопа
        Ogre::Quaternion deltaQ1_local = mGyroscopeOrientationOld.Inverse() * gyroscopeOrientation;
        deltaQ1_local.normalise();

        // 2. Переводим дельту гироскопа в МИРОВЫЕ координаты
        // Для этого сопрягаем её с текущим мировым вращением гироскопа
        Ogre::Quaternion deltaQ1_world = gyroscopeOrientation * deltaQ1_local * gyroscopeOrientation.Inverse();

        // 3. Инвертируем мировую дельту (зеркальное вращение в мировом пространстве)
        Ogre::Quaternion inverseDeltaQ1_world = deltaQ1_world.UnitInverse();

        // 4. Применяем мировую дельту к кубу СЛЕВА (так как приращение мировое)
        auto gyroscopeOrientationNew = inverseDeltaQ1_world * mAngularVelocityNode->getOrientation();
        gyroscopeOrientationNew.normalise();

        // mAngularVelocityNode->setOrientation(gyroscopeOrientationNew);
        mAngularVelocityNode->setOrientation(Ogre::Quaternion
            (
                gyroscopeOrientation.w,
                -gyroscopeOrientation.x,
                -gyroscopeOrientation.y,
                gyroscopeOrientation.z
            ));

        mGyroscopeOrientationOld = gyroscopeOrientation;
    }
}
