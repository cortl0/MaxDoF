// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/TextOverlayManager.h"

#include <iomanip>
#include <sstream>
#include <string>

#include <OgreFrameStats.h>
#include <OgreOverlay.h>
#include <OgreOverlayContainer.h>
#include <OgreOverlayManager.h>

#include <OgreHlmsManager.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsUnlitDatablock.h>

#include "version.h"

namespace MaxDoF::Game::UI
{
    TextOverlayManager::TextOverlayManager( const Ogre::String &helpDescription ) :
        mRoot( nullptr ),
        mHelpDescription( helpDescription ),
        mDebugText( nullptr ),
        mDebugTextShadow( nullptr ),
        mDisplayHelpMode( 1 ),
        mNumDisplayHelpModes( 2 )
    {
    }

    TextOverlayManager::~TextOverlayManager()
    {
    }

    void TextOverlayManager::_notifyRoot( Ogre::Root *root )
    {
        mRoot = root;
    }

    void TextOverlayManager::createDebugTextOverlay()
    {
        Ogre::v1::OverlayManager &overlayManager = Ogre::v1::OverlayManager::getSingleton();
        Ogre::v1::Overlay *overlay = overlayManager.create( "DebugText" );

        Ogre::v1::OverlayContainer *panel = static_cast<Ogre::v1::OverlayContainer *>(
            overlayManager.createOverlayElement( "Panel", "DebugPanel" ) );
        mDebugText = static_cast<Ogre::v1::TextAreaOverlayElement *>(
            overlayManager.createOverlayElement( "TextArea", "DebugText" ) );
        mDebugText->setFontName( "DebugFont" );
        mDebugText->setCharHeight( 0.025f );

        mDebugTextShadow = static_cast<Ogre::v1::TextAreaOverlayElement *>(
            overlayManager.createOverlayElement( "TextArea", "0DebugTextShadow" ) );
        mDebugTextShadow->setFontName( "DebugFont" );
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
        // finalText += "                                                            Doppler effect and 3D sound test\n";
        finalText += "MaxDoF Version: ";
        finalText += MaxDoF_VERSION_STRING;
        finalText += "\n\n";

        if( mDisplayHelpMode == 0 )
        {
            finalText += mHelpDescription;
            finalText += "\n\nPress F1 to toggle help";
            finalText +=
                "\n\nProtip: Ctrl+F1 will reload PBS shaders (for real time template editing).\n"
                "Ctrl+F2 reloads Unlit shaders.\n"
                "Ctrl+F3 reloads Compute shaders.\n"
                "Note: If the modified templates produce invalid shader code, "
                "crashes or exceptions can happen.\n";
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
        }

        finalText += "\n\n";
        finalText += inputData;
        finalText += "\n\n";

#if(true)
        char telemetryBuffer[512];
        std::snprintf
        (
            telemetryBuffer, sizeof(telemetryBuffer),
            "Position:\nx[%07.3f]\ny[%07.3f]\nz[%07.3f]\n\n"
            "Direction:\nx[%07.3f]\ny[%07.3f]\nz[%07.3f]\n\n"
            "Velocity:\nx[%07.3f]\ny[%07.3f]\nz[%07.3f]\n\n"
            "Angular\nVelocity:\nx[%07.3f]\ny[%07.3f]\nz[%07.3f]\n\n",
            telemetry.position.x, telemetry.position.y, telemetry.position.z,
            telemetry.direction.x, telemetry.direction.y, telemetry.direction.z,
            telemetry.localVelocity.x, telemetry.localVelocity.y, telemetry.localVelocity.z,
            telemetry.localAngularVelocity.x, telemetry.localAngularVelocity.y, telemetry.localAngularVelocity.z
        );
        finalText += telemetryBuffer;
#endif

        mDebugText->setCaption( finalText );
        mDebugTextShadow->setCaption( finalText );
    }

    void TextOverlayManager::createCrosshair()
    {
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

        // Размеры линий перекрестия в пикселях (крестик 24х24 пикселя, толщиной 2)
        float lineLength = 24.0f;
        float lineWidth = 2.0f;

        // --- Создаем горизонтальную линию ---
        auto* horizLine = overlayManager.createOverlayElement("Panel", "CrosshairHorizLine");
        horizLine->setMetricsMode(Ogre::v1::GMM_PIXELS);
        horizLine->setDimensions(lineLength, lineWidth);
        horizLine->setMaterialName(materialName);
        horizLine->setLeft(-lineLength / 2.0f);
        horizLine->setTop(-lineWidth / 2.0f);

        // --- Создаем вертикальную линию ---
        auto* vertLine = overlayManager.createOverlayElement("Panel", "CrosshairVertLine");
        vertLine->setMetricsMode(Ogre::v1::GMM_PIXELS);
        vertLine->setDimensions(lineWidth, lineLength);
        vertLine->setMaterialName(materialName);
        vertLine->setLeft(-lineWidth / 2.0f);
        vertLine->setTop(-lineLength / 2.0f);

        // Прикрепляем обе линии к центральному невидимому родителю
        crosshairRoot->addChild(horizLine);
        crosshairRoot->addChild(vertLine);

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
            mInteractHintShadow->setFontName("DebugFont");
            mInteractHintShadow->setCharHeight(20.0f);
            mInteractHintShadow->setAlignment(Ogre::v1::TextAreaOverlayElement::Center);
            mInteractHintShadow->setColour(Ogre::ColourValue::Black);
            mInteractHintShadow->setPosition(2.0f, 24.0f);

            mInteractHintText = static_cast<Ogre::v1::TextAreaOverlayElement*>(
                overlayManager.createOverlayElement("TextArea", "CrosshairInteractHintText")
            );
            mInteractHintText->setMetricsMode(Ogre::v1::GMM_PIXELS);
            mInteractHintText->setFontName("DebugFont");
            mInteractHintText->setCharHeight(20.0f);
            mInteractHintText->setAlignment(Ogre::v1::TextAreaOverlayElement::Center);
            mInteractHintText->setColour(Ogre::ColourValue(0.3f, 1.0f, 0.5f, 1.0f));
            mInteractHintText->setPosition(0.0f, 22.0f);

            crosshairRoot->addChild(mInteractHintShadow);
            crosshairRoot->addChild(mInteractHintText);
        }

        crosshairOverlay->show();
    }
    void TextOverlayManager::setInteractHint( const Ogre::String& hint )
    {
        if (mLastHint == hint)
            return;
        mLastHint = hint;

        if (mInteractHintText)
            mInteractHintText->setCaption(hint);
        if (mInteractHintShadow)
            mInteractHintShadow->setCaption(hint);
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

        constexpr float cThickness = 8.0f;
        const float armLen = std::clamp(halfSizePx * 0.55f, 12.0f, 36.0f);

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
}
