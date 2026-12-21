// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>

#include <OgreOverlayElement.h>
#include <OgreRoot.h>
#include <OgreTextAreaOverlayElement.h>

#include "Common/Types/Telemetry.h"
#include "Common/World/Engine/BuoyRegistry.h"
#include "Game/System/Localization/LocalizationManager.h"
#include "Game/UI/BuoyHudIndicator.h"
#include "Game/UI/EventChatLog.h"
#include "Game/UI/ShipStatusHud.h"

namespace MaxDoF::Game::UI
{
    class TextOverlayManager
    {
        EventChatLog mEventChatLog;
        ShipStatusHud mShipStatusHud;
        const System::Localization::LocalizationManager* mLocalization{ nullptr };

    protected:
        Ogre::Root *mRoot;
        Ogre::String mHelpDescription;
        Ogre::v1::TextAreaOverlayElement *mDebugText;
        Ogre::v1::TextAreaOverlayElement *mDebugTextShadow;
        std::array<Ogre::v1::OverlayElement*, 4> mCrosshairArms{};
        Ogre::v1::OverlayElement *mCrosshairCenterDot{ nullptr };
        Ogre::v1::TextAreaOverlayElement *mInteractHintText{ nullptr };
        Ogre::v1::TextAreaOverlayElement *mInteractHintShadow{ nullptr };
        std::array<Ogre::v1::OverlayElement*, 8> mTargetBracketSegments{};
        BuoyHudIndicator mBuoyHudIndicator;
        Ogre::String mLastHint;
        bool mBracketsVisible{ false };
        float mLastScreenHeight{ -1.0f };

    public:
        Ogre::uint16 mDisplayHelpMode;
        Ogre::uint16 mNumDisplayHelpModes;

        virtual void createDebugTextOverlay();

        virtual void generateDebugText
        (
            float timeSinceLast,
            const Common::Types::Telemetry&,
            const Ogre::String& inputData
        );
        TextOverlayManager( const Ogre::String &helpDescription );

        virtual ~TextOverlayManager();
        void _notifyRoot( Ogre::Root *root );
        void createCrosshair();
        EventChatLog& getEventChatLog() noexcept { return mEventChatLog; }

        const System::Localization::LocalizationManager*
        getLocalization() const noexcept { return mLocalization; }

        void setLocalization
        (
            const System::Localization::LocalizationManager* loc
        ) noexcept { mLocalization = loc; }

        void setInteractHint( const Ogre::String& hint );
        void setTargetBrackets( bool visible, float centerX, float centerY, float halfSizePx );
        void updateBuoyHud( const Common::World::Engine::BuoyRegistry& registry );
        void updateChat(float deltaTime) { mEventChatLog.Update(deltaTime); }
        void updateLayout( float screenHeightPx );
        
        void updateShipStatus(const ShipStatusSnapshot& status)
        { mShipStatusHud.UpdateState(status, mLocalization); }
    };
}
