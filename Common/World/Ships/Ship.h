// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <optional>

#ifdef MAXDOF_CLIENT_BUILD
#include <OgreCamera.h>

#include "Game/System/Localization/LocalizationManager.h"
#include "Game/World/Ships/Dashboard.h"
#endif

#include "Common/Types/Interactable.h"
#include "Common/Types/Telemetry.h"
#include "Common/World/Engine/Manager.h"

#ifdef MAXDOF_CLIENT_BUILD
#include "Game/World/Ships/ControllerData.h"
#endif

namespace MaxDoF::Common::World::Ships
{
    class Ship
    {
        static constexpr int cDefaultBullets   = 250;
        static constexpr int cDefaultBuoys     = 10;
        static constexpr float cBaseShipMass   = 1000.0f;
        static constexpr float cBulletMass     = 1.0f;
        static constexpr float cBuoyMass       = 5.0f;

        float mReceiverHintCooldown{ 0.0f };
        static constexpr float cMaxShipHp = 100.0f;
        float mHp{cMaxShipHp};
        float mTotalMass{cBaseShipMass};

        World::Engine::Manager& mWorldManager;
        int mNumBullets{cDefaultBullets};
        int mInitialBuoys{cDefaultBuoys};
        float mFireCooldown{};
        bool mBuoyMode{};
        std::optional<JPH::uint32> mTargetedInteractable{};
        Types::Entity mEntity;
        bool mHasArtifact{};
        float mCarriedArtifactRadius{0.45f};
        float mCarriedArtifactMass{150.0f};
        uint32_t mCarriedArtifactValue{};
#ifdef MAXDOF_CLIENT_BUILD
        Game::World::Ships::Dashboard mDashboard;
        Ogre::SceneNode* mLightNode{};
        Ogre::Light* mLight{};
        void LaunchArtifact();
#endif
    public:
        Ship(World::Engine::Manager&, int initialBullets = cDefaultBullets, int initialBuoys = cDefaultBuoys);
        ~Ship();

        void applyDamage(float amount);
#ifdef MAXDOF_CLIENT_BUILD
        void connectCameraToShip(Ogre::Camera*);
        void armBuoyFromMenu(uint32_t buoyNumber);
#endif
        const Types::Entity& getEntity() const { return mEntity; }
        float getHp() const noexcept { return mHp; }
        float getMaxHp() const noexcept { return cMaxShipHp; }
        float getTotalMass() const noexcept { return mTotalMass; }
        void healPercent(float percent);
        bool isAlive() const noexcept { return mHp > 0.0f; }

#ifdef MAXDOF_CLIENT_BUILD
        void update(float timeSinceLastFrame, const Types::Telemetry&, const Game::World::Ships::ControllerData&);
#endif
        void CreateBullet(float timeSinceLast, bool needCreate);
        Types::Entity& createShipEntity();

    private:
        template <typename CreateFn>
        void ejectPayload(float payloadRadius, float payloadMass, float ejectSpeed, CreateFn&& createFn);

#ifdef MAXDOF_CLIENT_BUILD
        void HandleEquipmentInput(const Game::World::Ships::ControllerData&);
#endif
        void updateShipMass(float deltaMass);
        void UpdateTargetHighlight();
    };
}
