// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <random>

#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Vec3.h>
#include <Jolt/Physics/Body/BodyID.h>

#include "Common/World/Scenes/Scene.h"

#ifdef MAXDOF_CLIENT_BUILD
#include <OgreCamera.h>
#include <OgreSceneNode.h>
#include "Game/World/Engine/Audio/Hrtf/Profile.h"
#include "Game/World/Ships/AxisMask.h"
#include "Game/World/Ships/ControllerData.h"
#include "Game/World/Ships/KinematicRotationDrive.h"
#include "Game/World/Ships/LinearImpulseDrive.h"
#endif

namespace MaxDoF::Common::World::Scenes
{
    class CalibrationScene final : public Scene
    {
    public:
        enum class CameraViewMode
        {
            FirstPerson = 0,
            RearObserver = 1
        };

        enum class SignalType
        {
            Noise = 0,
            Impulse = 1
        };

        enum class DofTrialMode
        {
            StaticLocked = 0,
            YawOnly = 1,
            PitchOnly = 2,
            RollOnly = 3,
            FullRotation = 4,
            MoveZOnly = 5,
            MoveXOnly = 6,
            MoveYOnly = 7,
            FullTranslation = 8,
            FullSixDof = 9
        };

        struct BlindTrialMetrics
        {
            bool active = false;
            bool completed = false;
            float optimalArcDegrees = 0.0f;
            float actualPathDegrees = 0.0f;
            float trajectoryEfficiencyPercent = 0.0f;
            float finalErrorDegrees = 0.0f;
            float elapsedSeconds = 0.0f;
        };

        explicit CalibrationScene(World::Engine::Manager& worldManager);
        ~CalibrationScene() override;

        void CreateScene() override;
        const char* GetObjectivesLocalizationKey() const noexcept override
        {
            return "help.scene.calibration";
        }
        void Update(float deltaTimeSeconds) override;

#ifdef MAXDOF_CLIENT_BUILD
        void attachCamera(Ogre::Camera* camera);
        void applyControlInput(float deltaTimeSeconds, const Game::World::Ships::ControllerData& controllerData, float mouseSensitivity);

        Game::World::Engine::Audio::Hrtf::Profile& getProfile() noexcept { return mProfile; }
        const Game::World::Engine::Audio::Hrtf::Profile& getProfile() const noexcept { return mProfile; }
        void applyProfileToAudio();
        void resetProfileToDefault();
        bool saveProfileToUserFile() const;

        void setCameraViewMode(CameraViewMode mode);
        CameraViewMode getCameraViewMode() const noexcept { return mCameraViewMode; }

        void setSignalType(SignalType type);
        SignalType getSignalType() const noexcept { return mSignalType; }

        void setSignalParam(const std::string& paramName, float value);

        void setSourceAnglesDegrees(float azimuthDeg, float elevationDeg);
        float getSourceAzimuthDegrees() const noexcept { return mSourceAzimuthDeg; }
        float getSourceElevationDegrees() const noexcept { return mSourceElevationDeg; }

        void setAutoOrbitEnabled(bool enabled) noexcept { mAutoOrbitEnabled = enabled; }
        bool isAutoOrbitEnabled() const noexcept { return mAutoOrbitEnabled; }

        void setEchoRoomEnabled(bool enabled);
        bool isEchoRoomEnabled() const noexcept { return mEchoRoomEnabled; }

        void setDofTrialMode(DofTrialMode mode);
        DofTrialMode getDofTrialMode() const noexcept { return mDofTrialMode; }
        void resetListenerPoseAndVelocity();

        void startBlindTrial();
        void confirmBlindTrialAim();
        void cancelBlindTrial();
        const BlindTrialMetrics& getBlindTrialMetrics() const noexcept { return mBlindMetrics; }
#endif

    private:
#ifdef MAXDOF_CLIENT_BUILD
        void createVisualNodes();
        void destroyVisualNodes();
        void createEchoRoomGeometry();
        void destroyEchoRoomGeometry();
        void updateSourceWorldPosition();
        void updateVisualNodesTransform();
        void updateBlindTrialTracking(float deltaTimeSeconds);
        Game::World::Ships::AxisMask buildCurrentAxisMask() const noexcept;

        Game::World::Engine::Audio::Hrtf::Profile mProfile{};
        Game::World::Engine::Audio::Hrtf::Profile mDefaultProfile{};
        Game::World::Ships::KinematicRotationDrive mKinematicRotationDrive{};
        Game::World::Ships::LinearImpulseDrive mLinearImpulseDrive{};

        Ogre::Camera* mCamera{ nullptr };
        Ogre::SceneNode* mHeadVisualNode{ nullptr };
        Ogre::SceneNode* mSourceVisualNode{ nullptr };
        Ogre::Light* mStandLight{ nullptr };
        Ogre::SceneNode* mStandLightNode{ nullptr };
        JPH::BodyID mEchoRoomBodyId{};

        CameraViewMode mCameraViewMode{ CameraViewMode::FirstPerson };
        SignalType mSignalType{ SignalType::Noise };
        DofTrialMode mDofTrialMode{ DofTrialMode::StaticLocked };

        float mSourceAzimuthDeg{ 0.0f };
        float mSourceElevationDeg{ 0.0f };
        bool mAutoOrbitEnabled{ false };
        float mAutoOrbitPhaseRad{ 0.0f };
        bool mEchoRoomEnabled{ false };

        JPH::RVec3 mSourceWorldPos{ 0.0, 0.0, -1.0 };
        JPH::Vec3 mPreviousLookDir{ 0.0f, 0.0f, -1.0f };
        BlindTrialMetrics mBlindMetrics{};
        std::mt19937 mRng{ std::random_device{}() };
#endif
    };
}
