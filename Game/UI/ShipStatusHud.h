// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstddef>

#include <OgreOverlay.h>
#include <OgreOverlayElement.h>
#include <OgreTextAreaOverlayElement.h>

#include "Game/System/Localization/LocalizationManager.h"

namespace MaxDoF::Game::UI
{
    struct ShipStatusSnapshot
    {
        float hp = 100.0f;
        float maxHp = 100.0f;
        float massKg = 1000.0f;
        int bullets = 0;
        std::size_t beaconsInHold = 0;
        bool hasArtifact = false;
    };

    class ShipStatusHud
    {
    public:
        void Create(Ogre::v1::Overlay* parentOverlay);
        void UpdateLayout(float screenHeightPx);
        void UpdateState
        (
            const ShipStatusSnapshot&,
            const System::Localization::LocalizationManager*
        );
    private:
        enum class HealthZone
        {
            None,
            High,
            Medium,
            Low
        };

        Ogre::v1::OverlayElement* mHpBarBg{ nullptr };
        Ogre::v1::OverlayElement* mHpBarFill{ nullptr };
        Ogre::v1::TextAreaOverlayElement* mHpText{ nullptr };
        Ogre::v1::TextAreaOverlayElement* mHpShadow{ nullptr };
        Ogre::v1::TextAreaOverlayElement* mDetailsText{ nullptr };
        Ogre::v1::TextAreaOverlayElement* mDetailsShadow{ nullptr };

        float mLastScreenHeight{ 1080.0f };
        float mLastHpRatio{ -1.0f };
        HealthZone mLastZone{ HealthZone::None };
        ShipStatusSnapshot mLastSnapshot{};
        bool mHasLastSnapshot{ false };
        std::string mLastLangCode{};
    };
}
