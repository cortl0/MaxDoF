// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/BuoyHudIndicator.h"

#include <algorithm>
#include <cstdio>

#include <OgreHlmsManager.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreOverlayManager.h>
#include <OgreRoot.h>

#include "Game/UI/UiScale.h"

namespace MaxDoF::Game::UI
{
    namespace
    {
        Ogre::ColourValue ToOgreColor(Common::Types::BuoyColor color) noexcept
        {
            using Common::Types::BuoyColor;
            switch (color)
            {
                case BuoyColor::Red:    return Ogre::ColourValue(1.00f, 0.20f, 0.20f, 1.0f);
                case BuoyColor::Blue:   return Ogre::ColourValue(0.20f, 0.55f, 1.00f, 1.0f);
                case BuoyColor::Green:  return Ogre::ColourValue(0.20f, 1.00f, 0.30f, 1.0f);
                case BuoyColor::Yellow: return Ogre::ColourValue(1.00f, 0.90f, 0.15f, 1.0f);
                case BuoyColor::Cyan:   return Ogre::ColourValue(0.15f, 1.00f, 0.95f, 1.0f);
            }
            return Ogre::ColourValue(0.20f, 0.55f, 1.00f, 1.0f);
        }

        Ogre::String EnsureHudSwatchMaterial(Common::Types::BuoyColor color)
        {
            const Ogre::String matName = Ogre::String("HudBuoySwatch_") +
                Common::World::Engine::BuoyRegistry::ColorToString(color);

            auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();
            auto* hlmsUnlit = static_cast<Ogre::HlmsUnlit*>(hlmsManager->getHlms(Ogre::HLMS_UNLIT));
            if (!hlmsUnlit->getDatablock(matName))
            {
                auto* db = static_cast<Ogre::HlmsUnlitDatablock*>(
                    hlmsUnlit->createDatablock(matName, matName, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec())
                );
                db->setUseColour(true);
                db->setColour(ToOgreColor(color));

                Ogre::HlmsMacroblock macro = *db->getMacroblock();
                macro.mDepthCheck = false;
                macro.mDepthWrite = false;
                db->setMacroblock(macro);
            }
            return matName;
        }

        const char* ColorKey(Common::Types::BuoyColor color) noexcept
        {
            using Common::Types::BuoyColor;
            switch (color)
            {
                case BuoyColor::Red:    return "buoy.color.red";
                case BuoyColor::Blue:   return "buoy.color.blue";
                case BuoyColor::Green:  return "buoy.color.green";
                case BuoyColor::Yellow: return "buoy.color.yellow";
                case BuoyColor::Cyan:   return "buoy.color.cyan";
            }
            return "buoy.color.blue";
        }
    }

    void BuoyHudIndicator::Create(Ogre::v1::OverlayContainer* parentRoot)
    {
        auto& overlayManager = Ogre::v1::OverlayManager::getSingleton();

        mColorSwatch = overlayManager.createOverlayElement("Panel", "ArmedBuoyHudSwatch");
        mColorSwatch->setMetricsMode(Ogre::v1::GMM_PIXELS);
        mColorSwatch->setMaterialName(EnsureHudSwatchMaterial(Common::Types::BuoyColor::Blue));
        mColorSwatch->hide();

        mLabelShadow = static_cast<Ogre::v1::TextAreaOverlayElement*>(
            overlayManager.createOverlayElement("TextArea", "ArmedBuoyHudShadow")
        );
        mLabelShadow->setMetricsMode(Ogre::v1::GMM_PIXELS);
        mLabelShadow->setFontName("HudCyrillicFont");
        mLabelShadow->setAlignment(Ogre::v1::TextAreaOverlayElement::Center);
        mLabelShadow->setColour(Ogre::ColourValue::Black);
        mLabelShadow->hide();

        mLabelText = static_cast<Ogre::v1::TextAreaOverlayElement*>(
            overlayManager.createOverlayElement("TextArea", "ArmedBuoyHudText")
        );
        mLabelText->setMetricsMode(Ogre::v1::GMM_PIXELS);
        mLabelText->setFontName("HudCyrillicFont");
        mLabelText->setAlignment(Ogre::v1::TextAreaOverlayElement::Center);
        mLabelText->setColour(Ogre::ColourValue(0.95f, 0.95f, 0.95f, 1.0f));
        mLabelText->hide();

        parentRoot->addChild(mColorSwatch);
        parentRoot->addChild(mLabelShadow);
        parentRoot->addChild(mLabelText);

        UpdateLayout(UiScale::cReferenceHeight);
    }

    void BuoyHudIndicator::UpdateLayout(float screenHeightPx)
    {
        const float scale = UiScale::GetScale(screenHeightPx);
        const float fontHeight = UiScale::GetHudFontSize(screenHeightPx);
        const float offsetY = 64.0f * scale;
        const float swatchSize = std::max(12.0f, 18.0f * scale);
        const float shadowOffset = std::max(1.0f, 2.0f * scale);

        if (mColorSwatch)
        {
            mColorSwatch->setDimensions(swatchSize, swatchSize);
            mColorSwatch->setPosition(-swatchSize * 0.5f, offsetY - swatchSize - 4.0f * scale);
        }
        if (mLabelText)
        {
            mLabelText->setCharHeight(fontHeight);
            mLabelText->setPosition(0.0f, offsetY);
        }
        if (mLabelShadow)
        {
            mLabelShadow->setCharHeight(fontHeight);
            mLabelShadow->setPosition(shadowOffset, offsetY + shadowOffset);
        }
    }

    void BuoyHudIndicator::UpdateState
    (
        const Common::World::Engine::BuoyRegistry& registry,
        const System::Localization::LocalizationManager* loc
    )
    {
        const auto armedNum = registry.GetArmedBuoyNumber();
        const auto* rec = armedNum.has_value() ? registry.FindByNumber(armedNum.value()) : nullptr;

        if (!rec)
        {
            if (mVisible)
            {
                mVisible = false;
                if (mColorSwatch) mColorSwatch->hide();
                if (mLabelText)   mLabelText->hide();
                if (mLabelShadow) mLabelShadow->hide();
            }
            return;
        }

        const std::string langCode = loc ? loc->getCurrentLanguageCode() : "en";
        if (!mVisible || mLastNumber != rec->number || mLastName != rec->name || mLastColor != rec->color || mLastLangCode != langCode)
        {
            mVisible = true;
            mLastNumber = rec->number;
            mLastName = rec->name;
            mLastColor = rec->color;
            mLastLangCode = langCode;

            const std::string& fmt = loc ? loc->get("buoy.hud.armed") : std::string("Armed: #%u %s [%s]");
            const std::string& colName = loc ? loc->get(ColorKey(rec->color))
                : std::string(Common::World::Engine::BuoyRegistry::ColorToString(rec->color));

            char buf[192];
            std::snprintf(buf, sizeof(buf), fmt.c_str(), rec->number, rec->name.c_str(), colName.c_str());

            if (mColorSwatch)
            {
                mColorSwatch->setMaterialName(EnsureHudSwatchMaterial(rec->color));
                mColorSwatch->show();
            }
            if (mLabelText)
            {
                mLabelText->setCaption(Ogre::v1::DisplayString(buf));
                mLabelText->show();
            }
            if (mLabelShadow)
            {
                mLabelShadow->setCaption(Ogre::v1::DisplayString(buf));
                mLabelShadow->show();
            }
        }
    }
}
