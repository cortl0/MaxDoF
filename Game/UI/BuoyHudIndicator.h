// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <OgreOverlayContainer.h>
#include <OgreOverlayElement.h>
#include <OgreTextAreaOverlayElement.h>

#include "Common/World/Engine/BuoyRegistry.h"
#include "Game/System/Localization/LocalizationManager.h"

namespace MaxDoF::Game::UI
{
    class BuoyHudIndicator
    {
    public:
        void Create(Ogre::v1::OverlayContainer* parentRoot);
        void UpdateLayout(float screenHeightPx);
        void UpdateState
        (
            const Common::World::Engine::BuoyRegistry&,
            const System::Localization::LocalizationManager*
        );
    private:
        Ogre::v1::OverlayElement* mColorSwatch{ nullptr };
        Ogre::v1::TextAreaOverlayElement* mLabelText{ nullptr };
        Ogre::v1::TextAreaOverlayElement* mLabelShadow{ nullptr };
        std::string mLastLangCode{};

        bool mVisible{ false };
        uint32_t mLastNumber{ 0 };
        std::string mLastName{};
        Common::Types::BuoyColor mLastColor{ Common::Types::BuoyColor::Blue };
    };
}
