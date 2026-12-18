// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <OgreQuaternion.h>
#include <OgreSceneManager.h>

#include "Game/World/Engine/Graphics.h"
#include "Common/Types/Telemetry.h"

namespace MaxDoF::Game::World::Ships
{
    class Dashboard
    {
        Ogre::SceneManager* mSceneMgr{};
        Game::World::Engine::Graphics& mGraphics;
        Ogre::SceneNode* mDashboardNode{};
        Ogre::SceneNode* mGyroscopeNode{};
        Ogre::SceneNode* mAngularVelocityNode{};
        Ogre::SceneNode* mVelocityNode{};
        Ogre::SceneNode* mVelocityCenterNode{};
        Ogre::SceneNode* mDeskNode{};

        Ogre::SceneNode* mLightNode{};
        Ogre::Light* mLight{};
        Ogre::Quaternion mGyroscopeOrientationOld{Ogre::Quaternion::IDENTITY};

        void CreateArrow
        (
            Ogre::SceneNode* parent,
            const Ogre::Quaternion& orientation
        );

        void CreateGyroscope();

      public:
        Dashboard(Ogre::SceneManager* sceneMgr, Ogre::SceneNode* parentNode, const Ogre::Vector3& position, Game::World::Engine::Graphics&);
        ~Dashboard();
        void update(const Common::Types::Telemetry&);
    };
}
