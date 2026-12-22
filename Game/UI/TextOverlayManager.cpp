// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/TextOverlayManager.h"

#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>

#include <OgreFontManager.h>
#include <OgreFrameStats.h>
#include <OgreOverlay.h>
#include <OgreOverlayContainer.h>
#include <OgreOverlayManager.h>
#include <OgreHlmsManager.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreWindow.h>

#include "Game/UI/UiScale.h"
#include "version.h"
namespace MaxDoF::Game::UI
{
    namespace
    {
        void EnsureHudCyrillicFont()
        {
            auto& fontMgr = Ogre::FontManager::getSingleton();
            if (!fontMgr.getByName("HudCyrillicFont"))
            {
                Ogre::FontPtr font = fontMgr.create("HudCyrillicFont", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
                font->setType(Ogre::FT_TRUETYPE);
                font->setSource("Fonts/DejaVuSans.ttf");
                font->setTrueTypeSize(32);
                font->setTrueTypeResolution(96);
                font->addCodePointRange(Ogre::Font::CodePointRange(32, 126));
                font->addCodePointRange(Ogre::Font::CodePointRange(0x0400, 0x04FF));
                font->load();
            }
        }
    }

    void TextOverlayManager::_notifyRoot( Ogre::Root *root )
    {
        mRoot = root;
    }

    void TextOverlayManager::createDebugTextOverlay()
    {
        EnsureHudCyrillicFont();

        Ogre::v1::OverlayManager &overlayManager = Ogre::v1::OverlayManager::getSingleton();
        Ogre::v1::Overlay *overlay = overlayManager.create( "DebugText" );

        Ogre::v1::OverlayContainer *panel = static_cast<Ogre::v1::OverlayContainer *>(
            overlayManager.createOverlayElement( "Panel", "DebugPanel" ) );
        mDebugText = static_cast<Ogre::v1::TextAreaOverlayElement *>(
            overlayManager.createOverlayElement( "TextArea", "DebugText" ) );
        mDebugText->setFontName( "HudCyrillicFont" );
        mDebugText->setCharHeight( 0.025f );

        mDebugTextShadow = static_cast<Ogre::v1::TextAreaOverlayElement *>(
            overlayManager.createOverlayElement( "TextArea", "0DebugTextShadow" ) );
        mDebugTextShadow->setFontName( "HudCyrillicFont" );
        mDebugTextShadow->setCharHeight( 0.025f );
        mDebugTextShadow->setColour( Ogre::ColourValue::Black );
        mDebugTextShadow->setPosition( 0.002f, 0.002f );

        panel->addChild( mDebugTextShadow );
        panel->addChild( mDebugText );
        overlay->add2D( panel );
        overlay->show();
    }

    void TextOverlayManager::generateDebugText
    (
        float timeSinceLast,
        const Common::Types::Telemetry& telemetry,
        const Ogre::String& inputData
    )
    {
        Ogre::String finalText;
        finalText += "MaxDoF Version: ";
        finalText += MaxDoF_VERSION_STRING;
        finalText += "\n\n";

        if( mOverlayMode == DebugOverlayMode::Hidden )
        {
            if( mLocalization )
            {
                finalText += mLocalization->get( "help.hotkeys_bar" );
                finalText += "\n";
            }
        }
        else if( mOverlayMode == DebugOverlayMode::SceneObjectives && mLocalization )
        {
            finalText += mLocalization->get( mSceneObjectivesKey );
            finalText += "\n";
        }
        else if( mOverlayMode == DebugOverlayMode::Controls && mLocalization )
        {
            finalText += mLocalization->get( "help.controls.body" );
            finalText += "\n";
        }
        else
        {
            Ogre::Root *root = mRoot ? mRoot : Ogre::Root::getSingletonPtr();
            const Ogre::FrameStats *frameStats = root->getFrameStats();
            char buffer[512];
            std::snprintf
            (
                buffer, sizeof(buffer),
                "Frame time:\t%.3f ms\n"
                "Frame FPS:\t%.3f\n"
                "Avg time:\t%.3f ms\n"
                "Avg FPS:\t%.3f\n",
                timeSinceLast * 1000.0f, (timeSinceLast > 0.0f) ? (1.0f / timeSinceLast) : 0.0f,
                frameStats->getRollingAverage() * 1000.0,
                frameStats->getRollingAverageFps()
            );
            finalText += buffer;
            finalText += "\n\n";
            finalText += inputData;
            finalText += "\n\n";

            char telemetryBuffer[512];
            std::snprintf
            (
                telemetryBuffer, sizeof(telemetryBuffer),
                "Position:\nx[%07.3f]\ny[%07.3f]\nz[%07.3f]\n\n"
                "Direction:\nx[%07.3f]\ny[%07.3f]\nz[%07.3f]\n\n"
                "Velocity:\nx[%07.3f]\ny[%07.3f]\nz[%07.3f]\n\n",
                telemetry.position.x, telemetry.position.y, telemetry.position.z,
                telemetry.direction.x, telemetry.direction.y, telemetry.direction.z,
                telemetry.localVelocity.x, telemetry.localVelocity.y, telemetry.localVelocity.z
            );
            finalText += telemetryBuffer;
        }

        mDebugText->setCaption( Ogre::v1::DisplayString( finalText.c_str() ) );
        mDebugTextShadow->setCaption( Ogre::v1::DisplayString( finalText.c_str() ) );
    }

    void TextOverlayManager::createCrosshair()
    {
        auto& fontMgr = Ogre::FontManager::getSingleton();
        if (!fontMgr.getByName("HudCyrillicFont"))
        {
            Ogre::FontPtr font = fontMgr.create("HudCyrillicFont", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
            font->setType(Ogre::FT_TRUETYPE);
            font->setSource("Fonts/DejaVuSans.ttf");
            font->setTrueTypeSize(32);
            font->setTrueTypeResolution(96);
            font->addCodePointRange(Ogre::Font::CodePointRange(32, 126));
            font->addCodePointRange(Ogre::Font::CodePointRange(0x0400, 0x04FF));
            font->load();
        }

        Ogre::Root* root = mRoot ? mRoot : Ogre::Root::getSingletonPtr();
        Ogre::HlmsManager* hlmsManager = root->getHlmsManager();

        // 1. ПРОГРАММНОЕ СОЗДАНИЕ МАТЕРИАЛА ДЛЯ ЛИНИЙ ПРИЦЕЛА
        Ogre::HlmsUnlit* hlmsUnlit = static_cast<Ogre::HlmsUnlit*>(hlmsManager->getHlms(Ogre::HLMS_UNLIT));
        Ogre::String materialName = "CrosshairMaterial";

        Ogre::HlmsDatablock* datablock = hlmsUnlit->getDatablock(materialName);
        if (!datablock)
        {
            Ogre::HlmsUnlitDatablock* unlitDatablock = static_cast<Ogre::HlmsUnlitDatablock*>(
                hlmsUnlit->createDatablock(materialName, materialName, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec())
            );

            // Устанавливаем чисто белый цвет прицела
            unlitDatablock->setUseColour(true);
            unlitDatablock->setColour(Ogre::ColourValue(1.0f, 1.0f, 1.0f, 1.0f));

            // Отключаем проверку глубины Z-буфера, чтобы прицел всегда рисовался поверх 3D-мира
            Ogre::HlmsMacroblock macroblock = *unlitDatablock->getMacroblock();
            macroblock.mDepthCheck = false;
            macroblock.mDepthWrite = false;
            unlitDatablock->setMacroblock(macroblock);
        }

        // 2. СОЗДАНИЕ 2D ИНТЕРФЕЙСА ПЕРЕКРЕСТИЯ
        auto& overlayManager = Ogre::v1::OverlayManager::getSingleton();

        // Создаем невидимый корневой контейнер. Он жестко зафиксирует центр экрана.
        auto* crosshairRoot = static_cast<Ogre::v1::OverlayContainer*>(
            overlayManager.createOverlayElement("Panel", "CrosshairRootPanel")
        );
        crosshairRoot->setMetricsMode(Ogre::v1::GMM_PIXELS);
        crosshairRoot->setDimensions(0.0f, 0.0f); // Размер нулевой, это просто точка привязки
        crosshairRoot->setHorizontalAlignment(Ogre::v1::GHA_CENTER);
        crosshairRoot->setVerticalAlignment(Ogre::v1::GVA_CENTER);
        crosshairRoot->setLeft(0.0f);
        crosshairRoot->setTop(0.0f);

        // --- Создаем 4 луча перекрестия (левый, правый, верхний, нижний) и центральную точку ---
        for (size_t i = 0; i < mCrosshairArms.size(); ++i)
        {
            const Ogre::String armName = "CrosshairArm_" + std::to_string(i);
            auto* arm = overlayManager.createOverlayElement("Panel", armName);
            arm->setMetricsMode(Ogre::v1::GMM_PIXELS);
            arm->setMaterialName(materialName);
            crosshairRoot->addChild(arm);
            mCrosshairArms[i] = arm;
        }
        mCrosshairCenterDot = overlayManager.createOverlayElement("Panel", "CrosshairCenterDot");
        mCrosshairCenterDot->setMetricsMode(Ogre::v1::GMM_PIXELS);
        mCrosshairCenterDot->setMaterialName(materialName);
        crosshairRoot->addChild(mCrosshairCenterDot);

        // Добавляем всю конструкцию на слой оверлея и включаем отображение
        auto* crosshairOverlay = overlayManager.create("CrosshairOverlay");
        crosshairOverlay->add2D(crosshairRoot);

        {
            auto* bracketsRoot = static_cast<Ogre::v1::OverlayContainer*>
            (
                overlayManager.createOverlayElement("Panel", "TargetBracketsRootPanel")
            );
            bracketsRoot->setMetricsMode(Ogre::v1::GMM_RELATIVE);
            bracketsRoot->setPosition(0.0f, 0.0f);
            bracketsRoot->setDimensions(1.0f, 1.0f);
            crosshairOverlay->add2D(bracketsRoot);

            for (size_t i = 0; i < mTargetBracketSegments.size(); ++i)
            {
                const Ogre::String elemName = "TargetBracketSeg_" + std::to_string(i);
                auto* seg = overlayManager.createOverlayElement("Panel", elemName);
                seg->setMetricsMode(Ogre::v1::GMM_PIXELS);
                seg->setHorizontalAlignment(Ogre::v1::GHA_LEFT);
                seg->setVerticalAlignment(Ogre::v1::GVA_TOP);
                seg->setMaterialName(materialName);
                seg->hide();
                bracketsRoot->addChild(seg);
                mTargetBracketSegments[i] = seg;
            }
        }

        {
            mInteractHintShadow = static_cast<Ogre::v1::TextAreaOverlayElement*>(
                overlayManager.createOverlayElement("TextArea", "CrosshairInteractHintShadow")
            );
            mInteractHintShadow->setMetricsMode(Ogre::v1::GMM_PIXELS);
            mInteractHintShadow->setFontName("HudCyrillicFont");
            mInteractHintShadow->setCharHeight(20.0f);
            mInteractHintShadow->setAlignment(Ogre::v1::TextAreaOverlayElement::Center);
            mInteractHintShadow->setColour(Ogre::ColourValue::Black);
            mInteractHintShadow->setPosition(2.0f, 24.0f);

            mInteractHintText = static_cast<Ogre::v1::TextAreaOverlayElement*>(
                overlayManager.createOverlayElement("TextArea", "CrosshairInteractHintText")
            );
            mInteractHintText->setMetricsMode(Ogre::v1::GMM_PIXELS);
            mInteractHintText->setFontName("HudCyrillicFont");
            mInteractHintText->setCharHeight(20.0f);
            mInteractHintText->setAlignment(Ogre::v1::TextAreaOverlayElement::Center);
            mInteractHintText->setColour(Ogre::ColourValue(0.3f, 1.0f, 0.5f, 1.0f));
            mInteractHintText->setPosition(0.0f, 22.0f);

            crosshairRoot->addChild(mInteractHintShadow);
            crosshairRoot->addChild(mInteractHintText);
        }

        mBuoyHudIndicator.Create(crosshairRoot);
        float initialHeight = UiScale::cReferenceHeight;
        if (auto* autoWin = root ? root->getAutoCreatedWindow() : nullptr;
            autoWin && autoWin->getHeight() > 0)
            initialHeight = static_cast<float>(autoWin->getHeight());

        updateLayout(initialHeight);
        crosshairOverlay->show();
        mEventChatLog.Create(crosshairOverlay);
        mShipStatusHud.Create(crosshairOverlay);
    }

    void TextOverlayManager::setInteractHint( const Ogre::String& hint )
    {
        if (mLastHint == hint)
            return;
        mLastHint = hint;

        if (mInteractHintText)
            mInteractHintText->setCaption(Ogre::v1::DisplayString(hint.c_str()));
        if (mInteractHintShadow)
            mInteractHintShadow->setCaption(Ogre::v1::DisplayString(hint.c_str()));
    }

    void TextOverlayManager::setTargetBrackets( bool visible, float centerX, float centerY, float halfSizePx )
    {
        if (!mTargetBracketSegments[0])
            return;

        if (!visible)
        {
            if (!mBracketsVisible)
                return;
            mBracketsVisible = false;
            for (auto* seg : mTargetBracketSegments)
                seg->hide();
            return;
        }
        mBracketsVisible = true;

        const float scale = UiScale::GetScale(mLastScreenHeight) * 2.0f;
        const float cThickness = std::max(2.0f, 4.0f * scale);
        const float armLen = std::clamp(halfSizePx * 0.55f, 12.0f * scale, 36.0f * scale);

        const float left   = centerX - halfSizePx;
        const float right  = centerX + halfSizePx;
        const float top    = centerY - halfSizePx;
        const float bottom = centerY + halfSizePx;

        // 0-1: Верхний-левый угол
        mTargetBracketSegments[0]->setPosition(left, top);
        mTargetBracketSegments[0]->setDimensions(armLen, cThickness);
        mTargetBracketSegments[1]->setPosition(left, top);
        mTargetBracketSegments[1]->setDimensions(cThickness, armLen);

        // 2-3: Верхний-правый угол
        mTargetBracketSegments[2]->setPosition(right - armLen, top);
        mTargetBracketSegments[2]->setDimensions(armLen, cThickness);
        mTargetBracketSegments[3]->setPosition(right - cThickness, top);
        mTargetBracketSegments[3]->setDimensions(cThickness, armLen);

        // 4-5: Нижний-левый угол
        mTargetBracketSegments[4]->setPosition(left, bottom - cThickness);
        mTargetBracketSegments[4]->setDimensions(armLen, cThickness);
        mTargetBracketSegments[5]->setPosition(left, bottom - armLen);
        mTargetBracketSegments[5]->setDimensions(cThickness, armLen);

        // 6-7: Нижний-правый угол
        mTargetBracketSegments[6]->setPosition(right - armLen, bottom - cThickness);
        mTargetBracketSegments[6]->setDimensions(armLen, cThickness);
        mTargetBracketSegments[7]->setPosition(right - cThickness, bottom - armLen);
        mTargetBracketSegments[7]->setDimensions(cThickness, armLen);

        for (auto* seg : mTargetBracketSegments)
            seg->show();
    }

    void TextOverlayManager::updateBuoyHud( const Common::World::Engine::BuoyRegistry& registry )
    {
        mBuoyHudIndicator.UpdateState(registry, mLocalization);
    }

    void TextOverlayManager::updateLayout( float screenHeightPx )
    {
        if (std::abs(mLastScreenHeight - screenHeightPx) < 0.5f)
            return;
        mLastScreenHeight = screenHeightPx;

        const float scale = UiScale::GetScale( screenHeightPx );
        const float fontHeight = UiScale::GetHudFontSize( screenHeightPx );
        const float offsetY = 28.0f * scale;
        const float shadowOffset = std::max(1.0f, 2.0f * scale);

        const float armLength = std::max(8.0f, 14.0f * scale);
        const float lineWidth = std::max(1.0f, 1.0f * scale);
        const float gap       = std::max(5.0f, 16.0f * scale);
        const float dotSize   = std::max(1.0f, 2.0f * scale);

        if (mCrosshairArms[0])
        {
            // 0: Левый луч
            mCrosshairArms[0]->setDimensions(armLength, lineWidth);
            mCrosshairArms[0]->setPosition(-gap - armLength, -lineWidth * 0.5f);

            // 1: Правый луч
            mCrosshairArms[1]->setDimensions(armLength, lineWidth);
            mCrosshairArms[1]->setPosition(gap, -lineWidth * 0.5f);

            // 2: Верхний луч
            mCrosshairArms[2]->setDimensions(lineWidth, armLength);
            mCrosshairArms[2]->setPosition(-lineWidth * 0.5f, -gap - armLength);

            // 3: Нижний луч
            mCrosshairArms[3]->setDimensions(lineWidth, armLength);
            mCrosshairArms[3]->setPosition(-lineWidth * 0.5f, gap);
        }

        if (mCrosshairCenterDot)
        {
            mCrosshairCenterDot->setDimensions(dotSize, dotSize);
            mCrosshairCenterDot->setPosition(-dotSize * 0.5f, -dotSize * 0.5f);
        }

        if (mInteractHintText)
        {
            mInteractHintText->setCharHeight(fontHeight);
            mInteractHintText->setPosition(0.0f, offsetY);
        }
        if (mInteractHintShadow)
        {
            mInteractHintShadow->setCharHeight(fontHeight);
            mInteractHintShadow->setPosition(shadowOffset, offsetY + shadowOffset);
        }
        mBuoyHudIndicator.UpdateLayout(screenHeightPx);
        mEventChatLog.UpdateLayout(screenHeightPx);
        mShipStatusHud.UpdateLayout(screenHeightPx);
    }
}
