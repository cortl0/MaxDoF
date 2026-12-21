// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/ShipStatusHud.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <OgreHlmsManager.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreOverlayContainer.h>
#include <OgreOverlayManager.h>
#include <OgreRoot.h>

#include "Game/UI/UiScale.h"

namespace MaxDoF::Game::UI
{
    namespace
    {
        Ogre::String EnsureSolidUiMaterial(const Ogre::String& matName, const Ogre::ColourValue& colour)
        {
            auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();
            auto* hlmsUnlit = static_cast<Ogre::HlmsUnlit*>(hlmsManager->getHlms(Ogre::HLMS_UNLIT));
            if (!hlmsUnlit->getDatablock(matName))
            {
                auto* db = static_cast<Ogre::HlmsUnlitDatablock*>(
                    hlmsUnlit->createDatablock(matName, matName, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec())
                );
                db->setUseColour(true);
                db->setColour(colour);

                Ogre::HlmsMacroblock macro = *db->getMacroblock();
                macro.mDepthCheck = false;
                macro.mDepthWrite = false;
                db->setMacroblock(macro);
            }
            return matName;
        }
    }

    void ShipStatusHud::Create(Ogre::v1::Overlay* parentOverlay)
    {
        if (!parentOverlay)
            return;

        auto& overlayManager = Ogre::v1::OverlayManager::getSingleton();

        auto* statusRoot = static_cast<Ogre::v1::OverlayContainer*>(
            overlayManager.createOverlayElement("Panel", "ShipStatusRootPanel")
        );
        statusRoot->setMetricsMode(Ogre::v1::GMM_PIXELS);
        statusRoot->setDimensions(0.0f, 0.0f);
        statusRoot->setHorizontalAlignment(Ogre::v1::GHA_RIGHT);
        statusRoot->setVerticalAlignment(Ogre::v1::GVA_BOTTOM);
        statusRoot->setLeft(0.0f);
        statusRoot->setTop(0.0f);

        const Ogre::String bgMat = EnsureSolidUiMaterial(
            "ShipStatusHpBgMat", Ogre::ColourValue(0.12f, 0.14f, 0.16f, 1.0f)
        );
        EnsureSolidUiMaterial("ShipStatusHpHighMat", Ogre::ColourValue(0.20f, 0.90f, 0.35f, 1.0f));
        EnsureSolidUiMaterial("ShipStatusHpMedMat",  Ogre::ColourValue(1.00f, 0.80f, 0.15f, 1.0f));
        EnsureSolidUiMaterial("ShipStatusHpLowMat",  Ogre::ColourValue(1.00f, 0.22f, 0.22f, 1.0f));

        mHpBarBg = overlayManager.createOverlayElement("Panel", "ShipStatusHpBarBg");
        mHpBarBg->setMetricsMode(Ogre::v1::GMM_PIXELS);
        mHpBarBg->setMaterialName(bgMat);

        mHpBarFill = overlayManager.createOverlayElement("Panel", "ShipStatusHpBarFill");
        mHpBarFill->setMetricsMode(Ogre::v1::GMM_PIXELS);
        mHpBarFill->setMaterialName("ShipStatusHpHighMat");

        auto createTextArea = [&](const Ogre::String& name, const Ogre::ColourValue& col)
        {
            auto* elem = static_cast<Ogre::v1::TextAreaOverlayElement*>(
                overlayManager.createOverlayElement("TextArea", name)
            );
            elem->setMetricsMode(Ogre::v1::GMM_PIXELS);
            elem->setFontName("HudCyrillicFont");
            elem->setAlignment(Ogre::v1::TextAreaOverlayElement::Right);
            elem->setColour(col);
            return elem;
        };

        mHpShadow      = createTextArea("ShipStatusHpShadow", Ogre::ColourValue::Black);
        mHpText        = createTextArea("ShipStatusHpText", Ogre::ColourValue(0.95f, 0.98f, 1.0f, 1.0f));
        mDetailsShadow = createTextArea("ShipStatusDetailsShadow", Ogre::ColourValue::Black);
        mDetailsText   = createTextArea("ShipStatusDetailsText", Ogre::ColourValue(0.80f, 0.90f, 0.95f, 1.0f));

        statusRoot->addChild(mHpBarBg);
        statusRoot->addChild(mHpBarFill);
        statusRoot->addChild(mHpShadow);
        statusRoot->addChild(mHpText);
        statusRoot->addChild(mDetailsShadow);
        statusRoot->addChild(mDetailsText);

        parentOverlay->add2D(statusRoot);
        UpdateLayout(UiScale::cReferenceHeight);
    }

    void ShipStatusHud::UpdateLayout(float screenHeightPx)
    {
        mLastScreenHeight = screenHeightPx;
        const float scale = UiScale::GetScale(screenHeightPx);
        const float fontHeight = UiScale::GetHudFontSize(screenHeightPx) * 0.85f;
        const float rightMargin = 24.0f * scale;
        const float bottomMargin = 28.0f * scale;
        const float barWidth = 240.0f * scale;
        const float barHeight = std::max(10.0f, 14.0f * scale);
        const float pad = 2.0f * scale;
        const float shadowOffset = std::max(1.0f, 2.0f * scale);

        const float detailsBlockHeight = (fontHeight + 4.0f * scale) * 4.0f;
        const float barTop = -(bottomMargin + detailsBlockHeight + barHeight + 8.0f * scale);
        const float hpTextTop = barTop - fontHeight - 4.0f * scale;
        const float detailsTop = -(bottomMargin + detailsBlockHeight);

        if (mHpBarBg)
        {
            mHpBarBg->setDimensions(barWidth, barHeight);
            mHpBarBg->setPosition(-rightMargin - barWidth, barTop);
        }
        if (mHpBarFill)
        {
            const float ratio = (mLastHpRatio >= 0.0f) ? mLastHpRatio : 1.0f;
            const float innerWidth = std::max(0.0f, (barWidth - pad * 2.0f) * ratio);
            mHpBarFill->setDimensions(innerWidth, std::max(2.0f, barHeight - pad * 2.0f));
            mHpBarFill->setPosition(-rightMargin - barWidth + pad, barTop + pad);
        }
        if (mHpText)
        {
            mHpText->setCharHeight(fontHeight);
            mHpText->setPosition(-rightMargin, hpTextTop);
        }
        if (mHpShadow)
        {
            mHpShadow->setCharHeight(fontHeight);
            mHpShadow->setPosition(-rightMargin + shadowOffset, hpTextTop + shadowOffset);
        }
        if (mDetailsText)
        {
            mDetailsText->setCharHeight(fontHeight);
            mDetailsText->setPosition(-rightMargin, detailsTop);
        }
        if (mDetailsShadow)
        {
            mDetailsShadow->setCharHeight(fontHeight);
            mDetailsShadow->setPosition(-rightMargin + shadowOffset, detailsTop + shadowOffset);
        }
    }

    void ShipStatusHud::UpdateState
    (
        const ShipStatusSnapshot& status,
        const System::Localization::LocalizationManager* loc
    )
    {
        const float ratio = (status.maxHp > 0.0f) ? std::clamp(status.hp / status.maxHp, 0.0f, 1.0f) : 0.0f;
        const HealthZone zone = (ratio > 0.60f) ? HealthZone::High
                              : (ratio > 0.30f) ? HealthZone::Medium
                                                : HealthZone::Low;

        if (zone != mLastZone && mHpBarFill)
        {
            mLastZone = zone;
            if (zone == HealthZone::High)
                mHpBarFill->setMaterialName("ShipStatusHpHighMat");
            else if (zone == HealthZone::Medium)
                mHpBarFill->setMaterialName("ShipStatusHpMedMat");
            else
                mHpBarFill->setMaterialName("ShipStatusHpLowMat");
        }

        if (std::abs(ratio - mLastHpRatio) > 0.001f)
        {
            mLastHpRatio = ratio;
            const float scale = UiScale::GetScale(mLastScreenHeight);
            const float barWidth = 240.0f * scale;
            const float barHeight = std::max(10.0f, 14.0f * scale);
            const float pad = 2.0f * scale;
            if (mHpBarFill)
            {
                const float innerWidth = std::max(0.0f, (barWidth - pad * 2.0f) * ratio);
                mHpBarFill->setDimensions(innerWidth, std::max(2.0f, barHeight - pad * 2.0f));
            }
        }

        const int currMassInt = static_cast<int>(std::round(status.massKg));
        const int prevMassInt = static_cast<int>(std::round(mLastSnapshot.massKg));

        const std::string langCode = loc ? loc->getCurrentLanguageCode() : "en";
        const bool textChanged =
            !mHasLastSnapshot ||
            mLastLangCode != langCode ||
            static_cast<int>(std::ceil(status.hp)) != static_cast<int>(std::ceil(mLastSnapshot.hp)) ||
            currMassInt != prevMassInt ||
            status.bullets != mLastSnapshot.bullets ||
            status.beaconsInHold != mLastSnapshot.beaconsInHold ||
            status.hasArtifact != mLastSnapshot.hasArtifact;

        if (!textChanged)
            return;

        mLastSnapshot = status;
        mLastLangCode = langCode;
        mHasLastSnapshot = true;

        const std::string& hullFmt = loc ? loc->get("hud.hull") : std::string("HULL: %d / %d");
        char hpBuf[96];
        std::snprintf(hpBuf, sizeof(hpBuf), hullFmt.c_str(),
            static_cast<int>(std::ceil(std::max(0.0f, status.hp))),
            static_cast<int>(std::ceil(status.maxHp)));

        if (mHpText)   mHpText->setCaption(Ogre::v1::DisplayString(hpBuf));
        if (mHpShadow) mHpShadow->setCaption(Ogre::v1::DisplayString(hpBuf));

        const std::string& ammoFmt    = loc ? loc->get("hud.ammo") : std::string("Ammo: %d");
        const std::string& beaconsFmt = loc ? loc->get("hud.beacons") : std::string("Beacons: %zu");
        const std::string& massFmt    = loc ? loc->get("hud.mass") : std::string("Mass: %d kg");
        const std::string& cargoStr   = loc
            ? loc->get(status.hasArtifact ? "hud.cargo_artifact" : "hud.cargo_empty")
            : std::string(status.hasArtifact ? "Cargo: Artifact (+150 kg)" : "Cargo: Empty");

        char line1[64], line2[64], line3[64], detailsBuf[320];
        std::snprintf(line1, sizeof(line1), ammoFmt.c_str(), status.bullets);
        std::snprintf(line2, sizeof(line2), beaconsFmt.c_str(), status.beaconsInHold);
        std::snprintf(line3, sizeof(line3), massFmt.c_str(), currMassInt);
        std::snprintf(detailsBuf, sizeof(detailsBuf), "%s\n%s\n%s\n%s", line1, line2, line3, cargoStr.c_str());

        if (mDetailsText)   mDetailsText->setCaption(Ogre::v1::DisplayString(detailsBuf));
        if (mDetailsShadow) mDetailsShadow->setCaption(Ogre::v1::DisplayString(detailsBuf));
    }
}
