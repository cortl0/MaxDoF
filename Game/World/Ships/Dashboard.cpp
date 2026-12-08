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
        gyroscope.node = mDashboardNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        CreateArrow(gyroscope.node, qz);
        CreateArrow(gyroscope.node, Ogre::Quaternion::IDENTITY);
        CreateArrow(gyroscope.node, qx);
        gyroscope.node->setScale(0.01f, 0.01f, 0.01f);
        //gyroscope.entity->setCastShadows(false);
        gyroscope.node->setVisible(visible);
    }

    Dashboard::Dashboard(Ogre::SceneManager* sceneMgr, Ogre::SceneNode* parentNode, const Ogre::Vector3& position, Game::World::Engine::Graphics& graphics)
        : mSceneMgr(sceneMgr)
        , mGraphics(graphics)
    {
        mDashboardNode = parentNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        mDashboardNode->setPosition(position);
        mDashboardNode->pitch(-Ogre::Radian(position.y / position.z));

        deskCube.node = mGraphics.createCube(Common::Types::GraphPose
        {
            .position = {0.0f, 0.0f, 0.0f},
            .orientation = Ogre::Quaternion::IDENTITY
        }, Ogre::Vector3{0.5f, 0.5f, 0.5f}, mDashboardNode);
        deskCube.node->setScale(0.06f, 0.025f, 0.001f);
        //deskCube.entity->setCastShadows(false);
        deskCube.node->setVisible(visible);

        CreateGyroscope();
        gyroscope.node->setPosition(-0.015f, 0.0f, height);

        angularVelocityCube.node = mGraphics.createCube(Common::Types::GraphPose{
            .position = {0.0f, 0.0f, height},
            .orientation = Ogre::Quaternion::IDENTITY
        }, {0.5f, 0.5f, 0.5f}, mDashboardNode);
        angularVelocityCube.node->setScale(0.01f, 0.01f, 0.01f);
        //angularVelocityCube.entity->setCastShadows(false);
        angularVelocityCube.node->setVisible(visible);

        velocityCube.node = mDashboardNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        auto qx = Ogre::Quaternion(1, -1, 0, 0);
        qx.normalise();
        CreateArrow(velocityCube.node, qx);

        auto vc = mGraphics.createSphere(Common::Types::GraphPose{
            .position = {0.0f, 0.0f, height},
            .orientation = Ogre::Quaternion::IDENTITY
        }, 0.5f, mDashboardNode);
        vc->setScale({0.2f, 0.2f, 0.2f});
        vc->setPosition(vlosityPoint);
        vc->scale(0.01f, 0.01f, 0.01f);
        angularVelocityCube.node->setScale(0.01f, 0.01f, 0.01f);
        //angularVelocityCube.entity->setCastShadows(false);
        angularVelocityCube.node->setVisible(visible);

        velocityCube.node->setPosition(vlosityPoint);
        velocityCube.node->setScale(0.01f, 0.01f, 0.01f);
        //velocityCube.entity->setCastShadows(false);
        velocityCube.node->setVisible(visible);

        lightNode = mDashboardNode->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        lightNode->setPosition(Ogre::Vector3(0.0f, 0.0f, 0.25f));
        light = mSceneMgr->createLight();
        light->setType(Ogre::Light::LT_POINT);

        // light->setDiffuseColour(Ogre::ColourValue(0.2f, 0.7f, 1.5f));
        // light->setSpecularColour(Ogre::ColourValue(0.5f, 0.8f, 1.5f));
        // light->setPowerScale(5.0f);

        constexpr float lightRadius = 0.5f;
        light->setAttenuation(lightRadius, 1.0f, 0.0f, 0.0f);
        lightNode->attachObject(light);

    }

    Dashboard::~Dashboard() {
/*
        mSceneMgr->destroyLight(light);
        mSceneMgr->destroySceneNode(lightNode);
*/
        // mSceneMgr->destroyEntity(velocityCube.entity);
        mGraphics.destroyNodeRecursively(velocityCube.node);
        // mSceneMgr->destroySceneNode(velocityCube.node);

        // mSceneMgr->destroyEntity(angularVelocityCube.entity);
        mSceneMgr->destroySceneNode(angularVelocityCube.node);

        mGraphics.destroyNodeRecursively(gyroscope.node);
        // mSceneMgr->destroyEntity(gyroscope.entity);
        // mSceneMgr->destroySceneNode(gyroscope.node);
        // mSceneMgr->destroyEntity(deskCube.entity);
        mSceneMgr->destroySceneNode(deskCube.node);
        mSceneMgr->destroySceneNode(mDashboardNode);
    }
/*
    Ogre::Quaternion mirrorOrientation(const Ogre::Quaternion& srcOri, const Ogre::Quaternion& baseOri)
    {
        Ogre::Quaternion localOri = baseOri.Inverse() * srcOri;
        Ogre::Quaternion localMirrored(localOri.w, localOri.x, -localOri.y, -localOri.z);

        // 3. Переводим отзеркаленный локальный кватернион обратно в исходное пространство
        Ogre::Quaternion finalOri = baseOri * localMirrored;

        return finalOri;
    }
*/
    void Dashboard::update(const Common::Types::Telemetry& telemetry)
    {
        auto shipOrientation = gyroscope.node->getParent()->getParent()->getOrientation();
        auto gyroscopeOrientation = shipOrientation.Inverse();
        gyroscope.node->setOrientation(gyroscopeOrientation);
        Ogre::Vector3 localVelocity(telemetry.localVelocity.x, telemetry.localVelocity.y, telemetry.localVelocity.z);
        float l = localVelocity.length();
        if(l>100.0f)
            localVelocity *= 100.0f / l;
        Ogre::Quaternion orientation = Ogre::Vector3::NEGATIVE_UNIT_Z.getRotationTo(localVelocity/20000.0f);
        velocityCube.node->setOrientation(orientation);
        velocityCube.node->setPosition(vlosityPoint + localVelocity/20000.0f);

        static auto gyroscopeOrientationOld = Ogre::Quaternion::IDENTITY;
        // 1. Получаем дельту в локальных координатах гироскопа
        Ogre::Quaternion deltaQ1_local = gyroscopeOrientationOld.Inverse() * gyroscopeOrientation;
        deltaQ1_local.normalise();

        // 2. Переводим дельту гироскопа в МИРОВЫЕ координаты
        // Для этого сопрягаем её с текущим мировым вращением гироскопа
        Ogre::Quaternion deltaQ1_world = gyroscopeOrientation * deltaQ1_local * gyroscopeOrientation.Inverse();

        // 3. Инвертируем мировую дельту (зеркальное вращение в мировом пространстве)
        Ogre::Quaternion inverseDeltaQ1_world = deltaQ1_world.UnitInverse();

        // 4. Применяем мировую дельту к кубу СЛЕВА (так как приращение мировое)
        auto gyroscopeOrientationNew = inverseDeltaQ1_world * angularVelocityCube.node->getOrientation();
        gyroscopeOrientationNew.normalise();

        // angularVelocityCube.node->setOrientation(gyroscopeOrientationNew);
        angularVelocityCube.node->setOrientation(Ogre::Quaternion
            (
                gyroscopeOrientation.w,
                -gyroscopeOrientation.x,
                -gyroscopeOrientation.y,
                gyroscopeOrientation.z
            ));

        gyroscopeOrientationOld = gyroscopeOrientation;
    }
}
