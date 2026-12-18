// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#ifdef MAXDOF_CLIENT_BUILD
#include <OgreCamera.h>
#include "Game/World/Ships/Dashboard.h"
#endif

#include "Common/Types/Telemetry.h"
#include "Common/World/Engine/Manager.h"

#ifdef MAXDOF_CLIENT_BUILD
#include "Game/World/Ships/ControllerData.h"
#endif

namespace MaxDoF::Common::World::Ships
{
    class Ship
    {
        World::Engine::Manager& mWorldManager;
        Types::Entity mEntity;
#ifdef MAXDOF_CLIENT_BUILD
        Game::World::Ships::Dashboard mDashboard;
        Ogre::SceneNode* mLightNode{};
        Ogre::Light* mLight{};
#endif
        int mNumBullets{250};
        float mFireCooldown{};

    public:
        Ship(World::Engine::Manager&);
        ~Ship();
#ifdef MAXDOF_CLIENT_BUILD
        void connectCameraToShip(Ogre::Camera*);
#endif
        const Types::Entity& getEntity() const { return mEntity; }
#ifdef MAXDOF_CLIENT_BUILD
        void update(float timeSinceLastFrame, const Types::Telemetry&, const Game::World::Ships::ControllerData&);
#endif
        void CreateBullet(float timeSinceLast, bool needCreate);
        Types::Entity& createShipEntity();
    };
}
