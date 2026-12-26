// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/MdfGame.h"

#include <OgreGpuProgramManager.h>
#include <OgreHlmsManager.h>
#include <OgreOverlay.h>
#include <OgreOverlayManager.h>
#include <OgreRoot.h>
#include <OgreSceneManager.h>
#include <OgreTextureGpuManager.h>
#include <OgreWindow.h>

#include "Common/World/Scenes/CalibrationScene.h"
#include "Common/World/Scenes/SceneQuest.h"
#include "Common/World/Scenes/SceneRace.h"
#include "Common/World/Scenes/SceneTest.h"

#include "Common/Utils/SystemUtils.h"

namespace MaxDoF::Game
{
    MdfGame::MdfGame()
        : mTextOverlayManager()
    {
    }

    MdfGame::~MdfGame()
    {
        unloadScene();
        mMenuManager.reset();
        mMenuRenderer.shutdown();
    }

#ifdef MAXDOF_CLIENT_BUILD
    void MdfGame::_notifyGraphicsSystem( Core::Graphics::MaxDoFGraphicsSystem *graphicsSystem )
    {
        mGraphicsSystem = graphicsSystem;
        mWorldManager.getGraphics()._notifyGraphicsSystem( mGraphicsSystem );
        mTextOverlayManager._notifyRoot( mGraphicsSystem->getRoot() );
    }
#endif

    void MdfGame::initializeMenu()
    {
        mSettingsManager.load();
        mLocalizationManager.initialize
        (
            mSettingsManager.getDefaultLanguage(),
            mSettingsManager.getCurrentLanguage()
        );
        mWorldManager.setTranslator
        (
            [this](const std::string& key) -> const std::string&
            {
                return mLocalizationManager.get(key);
            }
        );
        mWorldManager.getGraphics().getTextOverlayManager().setLocalization(&mLocalizationManager);
        mTextOverlayManager.setLocalization(&mLocalizationManager);
        mWorldManager.initialize( mMaxBodiesLimit );
        const std::string reflHrtfStr = mSettingsManager.getString( "audio_full_reflection_hrtf", "false" );
        const bool fullReflHrtf = ( reflHrtfStr == "true" || reflHrtfStr == "1" );
        mWorldManager.setFullReflectionHrtf( fullReflHrtf );

        float reflBoost = 2.0f;
        try
        {
            reflBoost = std::stof( mSettingsManager.getString( "audio_reflection_boost", "5.0" ) );
        }
        catch( ... )
        {
            reflBoost = 2.0f;
        }

        try
        {
            mMouseSensitivity = std::clamp( std::stof( mSettingsManager.getString( "mouse_sensitivity", "1.0" ) ), 0.1f, 10.0f );
        }
        catch( ... )
        {
            mMouseSensitivity = 1.0f;
        }

        mWorldManager.setReflectionBoost( reflBoost );

#ifdef MAXDOF_CLIENT_BUILD
        mWorldManager.getGraphics().getTextOverlayManager().createCrosshair();
        mTextOverlayManager.createDebugTextOverlay();

        mGraphicsSystem->getSceneManager()->setForwardClustered(
            true, 4, 4, 24, 8, 1, 1, 0.05f, 500.0f
        );

        mMenuRenderer.initialize(
            mGraphicsSystem->getWindowManager().getSdlWindow(),
            mGraphicsSystem->getSceneManager(),
            mGraphicsSystem->getImguiManager()
        );
#endif

        mMenuManager = std::make_unique<UI::Menu::MenuManager>
        (
            mMenuRenderer,
            mLocalizationManager,
            mSettingsManager,
            UI::Menu::MenuManager::Callbacks{
                .onStartScene = [this]( UI::Menu::SceneSelection selection, const Common::Types::QuestConfig& questConfig )
                {
                    startScene( selection, questConfig );
                },
                .onExitApplication = [this]()
                {
                    mQuitRequested = true;
                },
                .onAudioSettingsChanged = [this]( float reflectionBoost, bool fullReflectionHrtf )
                {
                    mWorldManager.setReflectionBoost( reflectionBoost );
                    mWorldManager.setFullReflectionHrtf( fullReflectionHrtf );
                },
                .onMouseSensitivityChanged = [this]( float sensitivity )
                {
                    mMouseSensitivity = sensitivity;
                    if( mShipController )
                        mShipController->setMouseSensitivity( mMouseSensitivity );
                }
            }
        );

        // Входим в состояние меню: скрываем игровой HUD и освобождаем мышь
        mState = GameState::Menu;
        mMenuRenderer.setActive( true );
        mGraphicsSystem->getWindowManager().setRelativeMouseMode( false );

        if( auto *ov = Ogre::v1::OverlayManager::getSingleton().getByName( "CrosshairOverlay" ) )
            ov->hide();
        if( auto *ov = Ogre::v1::OverlayManager::getSingleton().getByName( "DebugText" ) )
            ov->hide();
    }

    void MdfGame::connectControllerToShip()
    {
        mShipController = std::make_unique<World::Ships::ShipController>(
            mScene->GetShip(), mWorldManager.getBodyInterface()
        );
        mShipController->setMouseSensitivity( mMouseSensitivity );
    }

    void MdfGame::startScene( UI::Menu::SceneSelection selection, const Common::Types::QuestConfig& questConfig )
    {
        mCurrentSceneSelection = selection;
        unloadScene();
        mWorldManager.getGraphics().regenerateSceneTextures();
        mBuoySelectorOpen = false;
        mBuoySelectorWindow.ResetSelection();

        switch( selection )
        {
            case UI::Menu::SceneSelection::QuestScene:
                mScene = std::make_unique<Common::World::Scenes::SceneQuest>( mWorldManager, questConfig );
                break;

            case UI::Menu::SceneSelection::RaceScene:
                mScene = std::make_unique<Common::World::Scenes::SceneRace>( mWorldManager );
                break;

            case UI::Menu::SceneSelection::TestScene:
                mScene = std::make_unique<Common::World::Scenes::SceneTest>( mWorldManager );
                break;

            case UI::Menu::SceneSelection::CalibrationScene:
                mScene = std::make_unique<Common::World::Scenes::CalibrationScene>( mWorldManager );
                break;

            default:
                MaxDoF_LOG_AND_ABORT( "scene not found" )
                break;
        }

        mScene->CreateScene();
        mTextOverlayManager.setSceneObjectivesKey( mScene->GetObjectivesLocalizationKey() );

        const bool isCalibration = ( selection == UI::Menu::SceneSelection::CalibrationScene );
        if( isCalibration )
        {
            auto *calibrationScene = static_cast<Common::World::Scenes::CalibrationScene *>( mScene.get() );
            calibrationScene->attachCamera( mGraphicsSystem->getCamera() );
            mCalibrationWindow.resetState();
            mCalibrationUiOpen = true;
        }
        else
        {
            mScene->GetShip().connectCameraToShip( mGraphicsSystem->getCamera() );
            connectControllerToShip();
        }

        mState = GameState::InGame;
        mMenuRenderer.setActive( isCalibration );
        if( !isCalibration )
            mMenuRenderer.renderEmptyFrameIfNeeded();
        mGraphicsSystem->getWindowManager().setRelativeMouseMode( !isCalibration );

        SDL_PumpEvents();
        SDL_GetRelativeMouseState( nullptr, nullptr );
        mIgnoreNextMouseMotion = true;

        mTextOverlayManager.setOverlayMode( UI::TextOverlayManager::DebugOverlayMode::Hidden );

        if( auto *ov = Ogre::v1::OverlayManager::getSingleton().getByName( "CrosshairOverlay" ) )
            ov->show();
        if( auto *ov = Ogre::v1::OverlayManager::getSingleton().getByName( "DebugText" ) )
            ov->show();

        if( mGraphicsSystem && mGraphicsSystem->getRoot() )
        {
            if( Ogre::RenderSystem *rs = mGraphicsSystem->getRoot()->getRenderSystem();
                rs && rs->getTextureGpuManager() )
            {
                rs->getTextureGpuManager()->waitForStreamingCompletion();
            }
        }

        mKeyboardController.reset();
        mMouseController.reset();
        mResetFrameTimer = true;
    }

    void MdfGame::unloadScene()
    {
        if( !mScene )
            return;

        mExitConfirmOpen = false;

        Ogre::Camera *camera = mGraphicsSystem ? mGraphicsSystem->getCamera() : nullptr;
        if( mGraphicsSystem && camera )
        {
            if( camera && camera->getParentSceneNode() )
                camera->getParentSceneNode()->detachObject( camera );

            mGraphicsSystem->getSceneManager()->getRootSceneNode( Ogre::SCENE_DYNAMIC )->attachObject( camera );

            camera->setPosition( Ogre::Vector3( 0, 5, 15 ) );
            camera->lookAt( Ogre::Vector3( 0, 0, 0 ) );
        }

        mShipController.reset();
        mScene.reset();
        mWorldManager.resetWorld();

        mKeyboardController.reset();
        mMouseController.reset();

        mState = GameState::Menu;
        if( mMenuManager )
            mMenuManager->resetToMain();
        mMenuRenderer.setActive( true );

        if( mGraphicsSystem )
            mGraphicsSystem->getWindowManager().setRelativeMouseMode( false );

        if( auto *ov = Ogre::v1::OverlayManager::getSingleton().getByName( "CrosshairOverlay" ) )
            ov->hide();
        if( auto *ov = Ogre::v1::OverlayManager::getSingleton().getByName( "DebugText" ) )
            ov->hide();

        mWorldManager.getGraphics().getTextOverlayManager().setInteractHint( "" );
        mWorldManager.getGraphics().getTextOverlayManager().setTargetBrackets( false, 0.0f, 0.0f, 0.0f );
        mBuoySelectorOpen = false;
        mWorldManager.getGraphics().getTextOverlayManager().getEventChatLog().Clear();
        mResetFrameTimer = true;
    }

    Ogre::String GetKeysString(const World::Ships::ControllerData& d)
    {
        Ogre::String s;

        {
            if(d.moveDir.y > 0.0f)
                s += " SPACE\n";
            else
                s += " space\n";

            if(d.moveDir.z < 0.0f)
                s += "   W\n";
            else
                s += "   w\n";

            if(d.moveDir.x < 0.0f)
                s += " A";
            else
                s += " a";

            if(d.moveDir.z > 0.0f)
                s += " S";
            else
                s += " s";

            if(d.moveDir.x > 0.0f)
                s += " D\n";
            else
                s += " d\n";

            if(d.moveDir.y < 0.0f)
                s += " SHIFT\n\n\n";
            else
                s += " shift\n\n\n";
        }

        {
            if(d.leftMouseButtonPressed)
                s += "LMB ";
            else
                s += "lmb ";

            if(d.rightMouseButtonPressed)
                s += "RMB\n";
            else
                s += "rmb\n";
        }

        {
            constexpr int coef_dx{16};
            constexpr int coef_dy{8};
            constexpr int size{5};
            s += "m_dx [";

            for(int i = -size; i <= +size; ++i)
                if(static_cast<int>(d.mouse_dx) / coef_dx < i && i < 0)
                    s += "*";
                else if(static_cast<int>(d.mouse_dx) / coef_dx > i && i > 0)
                    s += "*";
                else
                    s += " ";

            s += "]\nm_dy [";

            for(int i = -size; i <= +size; ++i)
                if(static_cast<int>(-d.mouse_dy) / coef_dy < i && i < 0)
                    s += "*";
                else if(static_cast<int>(-d.mouse_dy) / coef_dy > i && i > 0)
                    s += "*";
                else
                    s += " ";

            s += "]\n";
        }
        return s;
    }

    void MdfGame::setExitConfirmOpen( bool open )
    {
        if (mExitConfirmOpen == open)
            return;

        mExitConfirmOpen = open;
        if (mExitConfirmOpen)
        {
            mKeyboardController.reset();
            mMouseController.reset();
            if (mGraphicsSystem)
                mGraphicsSystem->getWindowManager().setRelativeMouseMode(false);
        }
        else
        {
            mMenuRenderer.setActive(false);
            if (mGraphicsSystem)
            {
                mGraphicsSystem->getWindowManager().setRelativeMouseMode(true);
                mIgnoreNextMouseMotion = true;
            }
        }
    }

    void MdfGame::toggleBuoySelector()
    {
        mBuoySelectorOpen = !mBuoySelectorOpen;
        if (mBuoySelectorOpen)
        {
            mKeyboardController.reset();
            mMouseController.reset();
            if (mGraphicsSystem)
                mGraphicsSystem->getWindowManager().setRelativeMouseMode(false);
        }
        else
        {
            mMenuRenderer.setActive(false);
            if (mGraphicsSystem)
            {
                mGraphicsSystem->getWindowManager().setRelativeMouseMode(true);
                mIgnoreNextMouseMotion = true;
            }
        }
    }

    void MdfGame::update(float timeSinceLast)
    {
        if( mState == GameState::Menu )
        {
            if( mMenuManager )
                mMenuManager->render( timeSinceLast );
            return;
        }

        auto data = mInputTranslator.translate( &mKeyboardController, &mMouseController );
        mMouseController.reset();

        if (mBuoySelectorOpen)
        {
            data.mouse_dx = 0.0f;
            data.mouse_dy = 0.0f;
            data.leftMouseButtonPressed = false;
            data.rightMouseButtonPressed = false;

            const auto renderRes = mBuoySelectorWindow.Render
            (
                mMenuRenderer,
                mWorldManager.getBuoyRegistry(),
                mLocalizationManager,
                timeSinceLast
            );
            if (renderRes.armedForLaunchNumber.has_value() && mScene)
                mScene->GetShip().armBuoyFromMenu(renderRes.armedForLaunchNumber.value());
            if (renderRes.closeRequested)
                toggleBuoySelector();
        }
        else
        {
            mMenuRenderer.renderEmptyFrameIfNeeded();
        }

        if (mExitConfirmOpen)
        {
            data.mouse_dx = 0.0f;
            data.mouse_dy = 0.0f;
            data.leftMouseButtonPressed = false;
            data.rightMouseButtonPressed = false;

            const auto res = UI::ConfirmDialogWindow::Render(
                mMenuRenderer,
                mLocalizationManager,
                mLocalizationManager.get("confirm.exit_mission"),
                timeSinceLast
            );
            if (res == UI::ConfirmDialogWindow::Result::Yes)
            {
                unloadScene();
                return;
            }
            if (res == UI::ConfirmDialogWindow::Result::No)
            {
                setExitConfirmOpen(false);
            }
        }

        if (mCurrentSceneSelection == UI::Menu::SceneSelection::CalibrationScene)
        {
            auto* calibrationScene = static_cast<Common::World::Scenes::CalibrationScene*>(mScene.get());
            if (mCalibrationUiOpen)
            {
                data.mouse_dx = 0.0f;
                data.mouse_dy = 0.0f;
            }

            if (!mExitConfirmOpen)
            {
                mCalibrationWindow.render(
                    mMenuRenderer,
                    *calibrationScene,
                    mLocalizationManager,
                    mCalibrationUiOpen,
                    timeSinceLast
                );
            }

            if (const auto& window = mGraphicsSystem->getRenderWindow())
            {
                const Ogre::uint32 height = window->getHeight();
                if (height > 0)
                {
                    mWorldManager.getGraphics().getTextOverlayManager()
                        .updateLayout(static_cast<float>(height));
                }
            }

            calibrationScene->applyControlInput(timeSinceLast, data, mMouseSensitivity);
            mWorldManager.update(timeSinceLast, mScene->GetShip().getEntity().physId);
            mScene->Update(timeSinceLast);
            mWorldManager.getGraphics().getTextOverlayManager().updateChat(timeSinceLast);
            return;
        }

        if (!mScene->GetShip().isAlive())
        {
            data = World::Ships::ControllerData{};
            if (mBuoySelectorOpen)
                toggleBuoySelector();
        }

        if( mShipController )
        {
            if (const auto& window = mGraphicsSystem->getRenderWindow())
            {
                Ogre::uint32 height = window->getHeight();
                if(height > 0)
                {
                    mWorldManager.getGraphics().getTextOverlayManager()
                        .updateLayout( static_cast<float>(height) );
                }
            }
            mShipController->update( timeSinceLast, data );
        }

        mWorldManager.update( timeSinceLast, mScene->GetShip().getEntity().physId );
        mScene->Update(timeSinceLast);

#ifdef MAXDOF_CLIENT_BUILD
        auto telemetry = mShipController->getTelemetry( timeSinceLast );
        using OverlayMode = UI::TextOverlayManager::DebugOverlayMode;
        Ogre::String keyPressed = ( mTextOverlayManager.getOverlayMode() == OverlayMode::TelemetryOnly )
            ? GetKeysString( data )
            : Ogre::String{};
        mTextOverlayManager.generateDebugText( timeSinceLast, telemetry, keyPressed );

        mScene->GetShip().update( timeSinceLast, telemetry, data );
        mWorldManager.getGraphics().getTextOverlayManager().updateChat(timeSinceLast);
#endif
    }

    bool MdfGame::handleEvent( const SDL_Event &evt )
    {
        if( mState == GameState::Menu )
        {
            mMenuRenderer.processEvent( evt );

            if( evt.type == SDL_KEYUP && evt.key.keysym.scancode == SDL_SCANCODE_ESCAPE )
            {
                if( mMenuManager && mMenuManager->handleEscape() )
                    return true;
            }
            return false;
        }

        if (mState == GameState::InGame && mExitConfirmOpen)
        {
            mMenuRenderer.processEvent(evt);

            if (evt.type == SDL_KEYUP && evt.key.keysym.scancode == SDL_SCANCODE_ESCAPE)
                setExitConfirmOpen(false);

            return false;
        }

        if (mState == GameState::InGame && mBuoySelectorOpen)
        {
            mMenuRenderer.processEvent(evt);

            if (evt.type == SDL_KEYUP &&
                (evt.key.keysym.scancode == SDL_SCANCODE_TAB || evt.key.keysym.scancode == SDL_SCANCODE_ESCAPE))
            {
                toggleBuoySelector();
            }
            return false;
        }

        if (mState == GameState::InGame && mCurrentSceneSelection == UI::Menu::SceneSelection::CalibrationScene)
        {
            auto* calibrationScene = static_cast<Common::World::Scenes::CalibrationScene*>(mScene.get());
            if (mCalibrationUiOpen)
            {
                mMenuRenderer.processEvent(evt);
                if (evt.type == SDL_KEYUP)
                    return keyReleased(evt.key);
                return false;
            }

            if (evt.type == SDL_KEYUP &&
                calibrationScene->getBlindTrialMetrics().active &&
                (evt.key.keysym.scancode == SDL_SCANCODE_RETURN || evt.key.keysym.scancode == SDL_SCANCODE_SPACE))
            {
                calibrationScene->confirmBlindTrialAim();
                mCalibrationUiOpen = true;
                mKeyboardController.reset();
                mMouseController.reset();
                if (mGraphicsSystem)
                    mGraphicsSystem->getWindowManager().setRelativeMouseMode(false);
                return false;
            }
        }

        switch( evt.type )
        {
            case SDL_KEYDOWN:
                if( evt.key.repeat == 0 )
                    keyPressed( evt.key );
                break;

            case SDL_KEYUP:
                return keyReleased( evt.key );

            case SDL_MOUSEMOTION:
                mouseMoved( evt );
                break;

            case SDL_MOUSEWHEEL:
                mMouseController.mouseWheel( evt );
                break;

            default:
                break;
        }
        return false;
    }

    void MdfGame::keyPressed( const SDL_KeyboardEvent &arg )
    {
        mKeyboardController.keyPressed( arg );
    }

    bool MdfGame::keyReleased( const SDL_KeyboardEvent &arg )
    {
        if( arg.keysym.scancode == SDL_SCANCODE_ESCAPE )
        {
            if (mCurrentSceneSelection == UI::Menu::SceneSelection::QuestScene && mScene->GetShip().isAlive())
                setExitConfirmOpen(true);
            else
                unloadScene();
            return false;
        }
        else if( arg.keysym.scancode == SDL_SCANCODE_TAB )
        {
            if (mCurrentSceneSelection == UI::Menu::SceneSelection::CalibrationScene)
            {
                mCalibrationUiOpen = !mCalibrationUiOpen;
                mKeyboardController.reset();
                mMouseController.reset();
                if (mGraphicsSystem)
                {
                    mGraphicsSystem->getWindowManager().setRelativeMouseMode(!mCalibrationUiOpen);
                    if (!mCalibrationUiOpen)
                        mIgnoreNextMouseMotion = true;
                }
                return false;
            }
            toggleBuoySelector();
            return false;
        }
        else if
        (
            (
                arg.keysym.scancode == SDL_SCANCODE_F1 ||
                arg.keysym.scancode == SDL_SCANCODE_F2 ||
                arg.keysym.scancode == SDL_SCANCODE_F3
            ) &&
            ( arg.keysym.mod & ~( KMOD_NUM | KMOD_CAPS ))
            == 0
        )
        {
#ifdef MAXDOF_CLIENT_BUILD
        if( mShipController )
        {
            using OverlayMode = UI::TextOverlayManager::DebugOverlayMode;
            OverlayMode targetMode = OverlayMode::TelemetryOnly;

            if( arg.keysym.scancode == SDL_SCANCODE_F1 )
                targetMode = OverlayMode::SceneObjectives;
            else if( arg.keysym.scancode == SDL_SCANCODE_F2 )
                targetMode = OverlayMode::Controls;
            else if( arg.keysym.scancode == SDL_SCANCODE_F3 )
                targetMode = OverlayMode::TelemetryOnly;

            const OverlayMode currentMode = mTextOverlayManager.getOverlayMode();
            const OverlayMode nextMode = ( currentMode == targetMode ) ? OverlayMode::Hidden : targetMode;
            mTextOverlayManager.setOverlayMode( nextMode );

            auto telemetry = mShipController->getTelemetry( 0.0f );
            mTextOverlayManager.generateDebugText( 0.0f, telemetry, {} );

            if( nextMode != OverlayMode::Hidden )
            {
                auto telemetry = mShipController->getTelemetry( 0.0f );
                mTextOverlayManager.generateDebugText( 0.0f, telemetry, {} );
            }
        }
#endif
        }
        else
        {
            mKeyboardController.keyReleased( arg );
        }
        return false;
    }

    void MdfGame::mouseMoved( const SDL_Event &arg )
    {
        if( mIgnoreNextMouseMotion )
        {
            mIgnoreNextMouseMotion = false;
            return;
        }
        mMouseController.mouseMoved( arg );
    }
}
