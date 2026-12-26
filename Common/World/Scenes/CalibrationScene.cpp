// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Scenes/CalibrationScene.h"

#include <algorithm>
#include <cmath>

#ifdef MAXDOF_CLIENT_BUILD
#include <Jolt/Physics/Body/BodyInterface.h>
#include <OgreItem.h>
#include <OgreSceneManager.h>

#include "Common/World/Maps/HighLevelGraph.h"
#include "Common/World/Maps/Meshes/MeshBuilder.h"
#include "Game/Core/Graphics/PlatformPaths.h"
#include "Game/Core/Utils/MeshProcedures.h"
#include "Game/World/Engine/Audio/Sounds.h"
#endif

namespace MaxDoF::Common::World::Scenes
{
#ifdef MAXDOF_CLIENT_BUILD
    namespace
    {
        constexpr double cOrbitRadiusMeters = 1.0;
        constexpr float cRearCameraDistanceZ = 2.2f;
        constexpr float cLinearThrustNewtons = 12000.0f;
        constexpr double cPi = 3.14159265358979323846;

        double DegreesToRadians(double degrees) noexcept
        {
            return degrees * (cPi / 180.0);
        }

        double RadiansToDegrees(double radians) noexcept
        {
            return radians * (180.0 / cPi);
        }
    }
#endif

    CalibrationScene::CalibrationScene(World::Engine::Manager& worldManager)
        : Scene(worldManager)
    {
    }

    CalibrationScene::~CalibrationScene()
    {
#ifdef MAXDOF_CLIENT_BUILD
        mWorldManager.stopCalibrationSound();
        destroyEchoRoomGeometry();
        destroyVisualNodes();
#endif
    }

    void CalibrationScene::CreateScene()
    {
        mWorldManager.getPhysicsSystem()->SetContactListener(&mBattleLogic.GetMyContactListener());

        if (!mWorldManager.PhysicsHavePlace())
            return;

        mShip = std::make_unique<Ships::Ship>(mWorldManager, 0, 0);
        mBattleLogic.SetShip(mShip.get());

#ifdef MAXDOF_CLIENT_BUILD
        if (mShip->getEntity().graphNode)
            mShip->getEntity().graphNode->setVisible(false, true);

        const std::string dataDir = Game::Core::Graphics::PlatformPaths::getDataPath();
        mDefaultProfile.LoadFromFile(dataDir + "HrtfProfile.cfg");
        mProfile = mDefaultProfile;
        mProfile.LoadFromFile(dataDir + "UserHrtfProfile.cfg");

        createVisualNodes();
        updateSourceWorldPosition();
        applyProfileToAudio();
        mWorldManager.startCalibrationSound(
            Game::World::Engine::Audio::Sounds::cCalibrationNoise,
            mSourceWorldPos,
            !mEchoRoomEnabled
        );
#endif
    }

    void CalibrationScene::Update(float deltaTimeSeconds)
    {
        Scene::Update(deltaTimeSeconds);

#ifdef MAXDOF_CLIENT_BUILD
        if (mAutoOrbitEnabled && !mBlindMetrics.active)
        {
            mAutoOrbitPhaseRad += deltaTimeSeconds * 0.65f;
            mSourceAzimuthDeg = static_cast<float>(RadiansToDegrees(std::fmod(mAutoOrbitPhaseRad, 2.0 * cPi)));
            if (mSourceAzimuthDeg > 180.0f)
                mSourceAzimuthDeg -= 360.0f;
            mSourceElevationDeg = 35.0f * std::sin(mAutoOrbitPhaseRad * 0.5f);
            updateSourceWorldPosition();
        }

        updateBlindTrialTracking(deltaTimeSeconds);
        updateVisualNodesTransform();
#endif
    }

#ifdef MAXDOF_CLIENT_BUILD
    void CalibrationScene::createVisualNodes()
    {
        auto& graphics = mWorldManager.getGraphics();
        auto* sceneManager = graphics.getGraphicsSystem()->getSceneManager();

        const float initialHeadRadius = std::max(0.004f, mProfile.headRadiusMeters);
        mHeadVisualNode = graphics.createTranslucentHeadSphere(
            Types::GraphPose{ Ogre::Vector3::ZERO, Ogre::Quaternion::IDENTITY },
            initialHeadRadius
        );

        mSourceVisualNode = graphics.createBuoySphere(
            Types::GraphPose{ Ogre::Vector3(0.0f, 0.0f, -1.0f), Ogre::Quaternion::IDENTITY },
            0.05f,
            Types::BuoyColor::Yellow
        );

        mStandLightNode = sceneManager->getRootSceneNode(Ogre::SCENE_DYNAMIC)->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        mStandLightNode->setPosition(Ogre::Vector3(0.0f, 4.0f, 4.0f));
        mStandLight = sceneManager->createLight();
        mStandLight->setType(Ogre::Light::LT_POINT);
        mStandLight->setPowerScale(25.0f);
        mStandLight->setAttenuation(100.0f, 1.0f, 0.0f, 0.01f);
        mStandLightNode->attachObject(mStandLight);
    }

    void CalibrationScene::destroyVisualNodes()
    {
        auto& graphics = mWorldManager.getGraphics();
        auto* gfxSys = graphics.getGraphicsSystem();
        auto* sceneManager = gfxSys ? gfxSys->getSceneManager() : nullptr;

        if (mStandLightNode && mStandLight)
            mStandLightNode->detachObject(mStandLight);
        if (mStandLight && sceneManager)
        {
            sceneManager->destroyLight(mStandLight);
            mStandLight = nullptr;
        }
        if (mStandLightNode)
        {
            graphics.destroyNodeRecursively(mStandLightNode);
            mStandLightNode = nullptr;
        }
        if (mHeadVisualNode)
        {
            graphics.destroyNodeRecursively(mHeadVisualNode);
            mHeadVisualNode = nullptr;
        }
        if (mSourceVisualNode)
        {
            graphics.destroyNodeRecursively(mSourceVisualNode);
            mSourceVisualNode = nullptr;
        }
    }
    void CalibrationScene::createEchoRoomGeometry()
    {
        if (!mEchoRoomBodyId.IsInvalid() || !mWorldManager.PhysicsHavePlace())
            return;

        Types::Graph graph;
        Maps::HighLevelGraph highLevelGraph(graph);
        const auto roomHandle = highLevelGraph.AddTetrahedron(JPH::RVec3::sZero(), 18.0);
        for (std::size_t side = 0; side < 4; ++side)
            highLevelGraph.AddCap(roomHandle.ports[side], false);

        Types::MeshData meshData;
        Maps::Meshes::MeshBuilder::CreateMeshData(meshData, graph);
        auto& roomEntity = mWorldManager.createMesh(meshData);
        mEchoRoomBodyId = roomEntity.physId;
        mWorldManager.getPhysicsSystem()->OptimizeBroadPhase();
    }

    void CalibrationScene::destroyEchoRoomGeometry()
    {
        if (mEchoRoomBodyId.IsInvalid())
            return;

        mWorldManager.destroyEntity(mEchoRoomBodyId.GetIndex());
        mEchoRoomBodyId = JPH::BodyID();
        Game::Core::Utils::removeMesh(mWorldManager.getGraphics().cAsteroidMeshName);
    }

    void CalibrationScene::attachCamera(Ogre::Camera* camera)
    {
        mCamera = camera;
        setCameraViewMode(mCameraViewMode);
    }

    void CalibrationScene::setCameraViewMode(CameraViewMode mode)
    {
        mCameraViewMode = mode;
        if (!mCamera || !mShip)
            return;

        if (mCamera->getParentSceneNode())
            mCamera->getParentSceneNode()->detachObject(mCamera);

        if (mCameraViewMode == CameraViewMode::RearObserver)
        {
            resetListenerPoseAndVelocity();
            auto* sceneManager = mWorldManager.getGraphics().getGraphicsSystem()->getSceneManager();
            sceneManager->getRootSceneNode(Ogre::SCENE_DYNAMIC)->attachObject(mCamera);
            mCamera->setPosition(Ogre::Vector3(0.0f, 0.0f, cRearCameraDistanceZ));
            mCamera->setOrientation(Ogre::Quaternion::IDENTITY);
            return;
        }

        mShip->getEntity().graphNode->attachObject(mCamera);
        mCamera->setPosition(Ogre::Vector3::ZERO);
        mCamera->setOrientation(Ogre::Quaternion::IDENTITY);
    }

    Game::World::Ships::AxisMask CalibrationScene::buildCurrentAxisMask() const noexcept
    {
        using Game::World::Ships::AxisMask;

        if (mCameraViewMode == CameraViewMode::RearObserver)
            return AxisMask::StaticLocked();

        if (mBlindMetrics.active)
            return AxisMask::FullRotationOnly();

        switch (mDofTrialMode)
        {
            case DofTrialMode::StaticLocked:    return AxisMask::StaticLocked();
            case DofTrialMode::YawOnly:         return AxisMask::OnlyYaw();
            case DofTrialMode::PitchOnly:       return AxisMask::OnlyPitch();
            case DofTrialMode::RollOnly:        return AxisMask::OnlyRoll();
            case DofTrialMode::FullRotation:    return AxisMask::FullRotationOnly();
            case DofTrialMode::MoveZOnly:       return AxisMask::OnlyMoveZ();
            case DofTrialMode::MoveXOnly:       return AxisMask::OnlyMoveX();
            case DofTrialMode::MoveYOnly:       return AxisMask::OnlyMoveY();
            case DofTrialMode::FullTranslation: return AxisMask::FullTranslationOnly();
            case DofTrialMode::FullSixDof:      return AxisMask::FullSixDof();
        }
        return AxisMask::StaticLocked();
    }

    void CalibrationScene::applyControlInput
    (
        float deltaTimeSeconds,
        const Game::World::Ships::ControllerData& controllerData,
        float mouseSensitivity
    )
    {
        if (!mShip)
            return;

        auto* bodyInterface = mWorldManager.getBodyInterface();
        const JPH::BodyID listenerBodyId = mShip->getEntity().physId;
        if (!bodyInterface || listenerBodyId.IsInvalid())
            return;

        const auto axisMask = buildCurrentAxisMask();
        mKinematicRotationDrive.setMouseSensitivityScale(mouseSensitivity);
        mKinematicRotationDrive.applyKinematicRotation(*bodyInterface, listenerBodyId, controllerData, axisMask);

        mLinearImpulseDrive.applyThrustImpulse(
            *bodyInterface,
            listenerBodyId,
            controllerData.moveDir,
            cLinearThrustNewtons,
            deltaTimeSeconds,
            axisMask
        );
    }

    void CalibrationScene::applyProfileToAudio()
    {
        mWorldManager.setHrtfProfile(mProfile);
        updateVisualNodesTransform();
    }

    void CalibrationScene::resetProfileToDefault()
    {
        mProfile = mDefaultProfile;
        applyProfileToAudio();
    }

    bool CalibrationScene::saveProfileToUserFile() const
    {
        const std::string dataDir = Game::Core::Graphics::PlatformPaths::getDataPath();
        return mProfile.SaveToFile(dataDir + "UserHrtfProfile.cfg");
    }

    void CalibrationScene::setSignalType(SignalType type)
    {
        mSignalType = type;
        const auto soundId = (mSignalType == SignalType::Noise)
            ? Game::World::Engine::Audio::Sounds::cCalibrationNoise
            : Game::World::Engine::Audio::Sounds::cCalibrationImpulse;

        mWorldManager.startCalibrationSound(soundId, mSourceWorldPos, !mEchoRoomEnabled);
    }

    void CalibrationScene::setSignalParam(const std::string& paramName, float value)
    {
        mWorldManager.setCalibrationSoundParam(paramName, value);
    }
    void CalibrationScene::setSourceAnglesDegrees(float azimuthDeg, float elevationDeg)
    {
        mSourceAzimuthDeg = std::clamp(azimuthDeg, -180.0f, 180.0f);
        mSourceElevationDeg = std::clamp(elevationDeg, -90.0f, 90.0f);
        updateSourceWorldPosition();
    }

    void CalibrationScene::updateSourceWorldPosition()
    {
        const double azimuthRad = DegreesToRadians(static_cast<double>(mSourceAzimuthDeg));
        const double elevationRad = DegreesToRadians(static_cast<double>(mSourceElevationDeg));
        const double cosElevation = std::cos(elevationRad);

        const double posX = cOrbitRadiusMeters * cosElevation * std::sin(azimuthRad);
        const double posY = cOrbitRadiusMeters * std::sin(elevationRad);
        const double posZ = -cOrbitRadiusMeters * cosElevation * std::cos(azimuthRad);

        mSourceWorldPos = JPH::RVec3(posX, posY, posZ);
        mWorldManager.setCalibrationSoundPosition(mSourceWorldPos);
    }

    void CalibrationScene::setEchoRoomEnabled(bool enabled)
    {
        if (mEchoRoomEnabled == enabled)
            return;

        mEchoRoomEnabled = enabled;
        if (mEchoRoomEnabled)
            createEchoRoomGeometry();
        else
            destroyEchoRoomGeometry();

        mWorldManager.setCalibrationIgnoreDistanceAndEcho(!mEchoRoomEnabled);
    }

    void CalibrationScene::setDofTrialMode(DofTrialMode mode)
    {
        mDofTrialMode = mode;
        resetListenerPoseAndVelocity();
    }

    void CalibrationScene::resetListenerPoseAndVelocity()
    {
        if (!mShip)
            return;

        auto* bodyInterface = mWorldManager.getBodyInterface();
        const JPH::BodyID listenerBodyId = mShip->getEntity().physId;
        if (!bodyInterface || listenerBodyId.IsInvalid())
            return;

        bodyInterface->SetPositionAndRotation(
            listenerBodyId,
            JPH::RVec3::sZero(),
            JPH::Quat::sIdentity(),
            JPH::EActivation::Activate
        );
        bodyInterface->SetLinearAndAngularVelocity(
            listenerBodyId,
            JPH::Vec3::sZero(),
            JPH::Vec3::sZero()
        );
    }

    void CalibrationScene::startBlindTrial()
    {
        setCameraViewMode(CameraViewMode::FirstPerson);
        resetListenerPoseAndVelocity();
        mAutoOrbitEnabled = false;

        std::uniform_real_distribution<float> azimuthDist(-180.0f, 180.0f);
        std::uniform_real_distribution<float> sinElevDist(-1.0f, 1.0f);
        const float randomAzimuth = azimuthDist(mRng);
        const float randomElevation = static_cast<float>(RadiansToDegrees(std::asin(sinElevDist(mRng))));
        setSourceAnglesDegrees(randomAzimuth, randomElevation);

        const JPH::Vec3 startLookDir(0.0f, 0.0f, -1.0f);
        const JPH::Vec3 targetDir = JPH::Vec3(mSourceWorldPos).Normalized();
        const float dotProduct = std::clamp(startLookDir.Dot(targetDir), -1.0f, 1.0f);

        mPreviousLookDir = startLookDir;
        mBlindMetrics = BlindTrialMetrics{
            .active = true,
            .completed = false,
            .optimalArcDegrees = static_cast<float>(RadiansToDegrees(std::acos(dotProduct))),
            .actualPathDegrees = 0.0f,
            .trajectoryEfficiencyPercent = 0.0f,
            .finalErrorDegrees = 0.0f,
            .elapsedSeconds = 0.0f
        };
    }

    void CalibrationScene::confirmBlindTrialAim()
    {
        if (!mBlindMetrics.active || !mShip)
            return;

        auto* bodyInterface = mWorldManager.getBodyInterface();
        const JPH::BodyID listenerBodyId = mShip->getEntity().physId;
        const JPH::Quat listenerRot = bodyInterface->GetRotation(listenerBodyId);
        const JPH::RVec3 listenerPos = bodyInterface->GetPosition(listenerBodyId);

        const JPH::Vec3 currentLookDir = (listenerRot * (-JPH::Vec3::sAxisZ())).Normalized();
        const JPH::Vec3 toTargetDir = JPH::Vec3(mSourceWorldPos - listenerPos).Normalized();
        const float dotProduct = std::clamp(currentLookDir.Dot(toTargetDir), -1.0f, 1.0f);

        mBlindMetrics.finalErrorDegrees = static_cast<float>(RadiansToDegrees(std::acos(dotProduct)));
        const float denominator = mBlindMetrics.actualPathDegrees + mBlindMetrics.finalErrorDegrees;
        mBlindMetrics.trajectoryEfficiencyPercent = (denominator > 1e-3f)
            ? std::clamp((mBlindMetrics.optimalArcDegrees / denominator) * 100.0f, 0.0f, 100.0f)
            : 100.0f;
        mBlindMetrics.active = false;
        mBlindMetrics.completed = true;
    }

    void CalibrationScene::cancelBlindTrial()
    {
        mBlindMetrics.active = false;
    }

    void CalibrationScene::updateBlindTrialTracking(float deltaTimeSeconds)
    {
        if (!mBlindMetrics.active || !mShip)
            return;

        mBlindMetrics.elapsedSeconds += deltaTimeSeconds;

        auto* bodyInterface = mWorldManager.getBodyInterface();
        const JPH::Quat listenerRot = bodyInterface->GetRotation(mShip->getEntity().physId);
        const JPH::Vec3 currentLookDir = (listenerRot * (-JPH::Vec3::sAxisZ())).Normalized();

        const float stepDot = std::clamp(mPreviousLookDir.Dot(currentLookDir), -1.0f, 1.0f);
        mBlindMetrics.actualPathDegrees += static_cast<float>(RadiansToDegrees(std::acos(stepDot)));
        mPreviousLookDir = currentLookDir;
    }

    void CalibrationScene::updateVisualNodesTransform()
    {
        if (!mShip)
            return;

        auto* bodyInterface = mWorldManager.getBodyInterface();
        const JPH::RVec3 listenerPos = bodyInterface->GetPosition(mShip->getEntity().physId);

        if (mHeadVisualNode)
        {
            const bool showHeadSphere = (mCameraViewMode == CameraViewMode::RearObserver);
            mHeadVisualNode->setVisible(showHeadSphere, true);
            const float visualDiameterMeters = std::max(0.008f, mProfile.headRadiusMeters * 2.0f);
            mHeadVisualNode->setScale(Ogre::Vector3(visualDiameterMeters, visualDiameterMeters, visualDiameterMeters));
            mHeadVisualNode->setPosition(Ogre::Vector3::ZERO);
            mHeadVisualNode->_getFullTransformUpdated();
        }

        if (mSourceVisualNode)
        {
            const bool showSourceSphere = !mBlindMetrics.active;
            mSourceVisualNode->setVisible(showSourceSphere, true);
            const JPH::Vec3 relativeSourcePos = JPH::Vec3(mSourceWorldPos - listenerPos);
            mSourceVisualNode->setPosition(
                relativeSourcePos.GetX(),
                relativeSourcePos.GetY(),
                relativeSourcePos.GetZ()
            );
            mSourceVisualNode->_getFullTransformUpdated();
        }
    }
#endif
}
