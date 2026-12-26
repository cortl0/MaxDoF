// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/CalibrationWindow.h"

#include <algorithm>
#include <cstdio>

#include "Game/UI/UiScale.h"

namespace MaxDoF::Game::UI
{
    namespace
    {
        constexpr float cTooltipDelaySeconds = 0.25f;
    }

    void CalibrationWindow::resetState() noexcept
    {
        mCurrentStep = 0;
        mSignalTilt = 0.0f;
        mSignalSoftness = 0.15f;
        mSignalPulseRate = 2.5f;
        mSignalPulseDepth = 0.35f;
        mShowCustomSignalEq = false;
        mCustomEqFreqHz = 3500.0f;
        mCustomEqGainDb = 0.0f;
        mCustomEqQ = 2.0f;
        mSaveNotificationVisible = false;
        mSaveNotificationTimer = 0.0f;
        mHoveredItemId = 0;
        mHoveredDurationSeconds = 0.0f;
    }

    void CalibrationWindow::renderTooltipWithDelay(const char* tooltipText, float deltaTimeSeconds)
    {
        if (!tooltipText || tooltipText[0] == '\0')
            return;

        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            return;

        const ImGuiID currentId = ImGui::GetItemID();
        if (mHoveredItemId != currentId)
        {
            mHoveredItemId = currentId;
            mHoveredDurationSeconds = 0.0f;
            return;
        }

        mHoveredDurationSeconds += std::max(0.0f, deltaTimeSeconds);
        if (mHoveredDurationSeconds < cTooltipDelaySeconds)
            return;

        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0f);
        ImGui::TextUnformatted(tooltipText);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }

    void CalibrationWindow::render
    (
        Menu::ImGuiMenuRenderer& renderer,
        Common::World::Scenes::CalibrationScene& scene,
        const System::Localization::LocalizationManager& loc,
        bool uiInteractiveMode,
        float deltaTimeSeconds
    )
    {
        if (!ImGui::IsAnyItemHovered())
        {
            mHoveredItemId = 0;
            mHoveredDurationSeconds = 0.0f;
        }

        if (mSaveNotificationVisible)
        {
            mSaveNotificationTimer -= deltaTimeSeconds;
            if (mSaveNotificationTimer <= 0.0f)
                mSaveNotificationVisible = false;
        }

        renderer.setActive(true);
        renderer.beginFrame(deltaTimeSeconds);

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float screenWidth = viewport ? viewport->Size.x : 1920.0f;
        const float screenHeight = viewport ? viewport->Size.y : UiScale::cReferenceHeight;
        const float uiScale = UiScale::GetScale(screenHeight);

        if (!uiInteractiveMode)
        {
            ImGui::SetNextWindowPos(ImVec2(screenWidth * 0.5f, 24.0f * uiScale), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
            ImGui::SetNextWindowBgAlpha(0.75f);
            constexpr ImGuiWindowFlags bannerFlags =
                ImGuiWindowFlags_NoResize |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoCollapse |
                ImGuiWindowFlags_NoSavedSettings |
                ImGuiWindowFlags_NoTitleBar |
                ImGuiWindowFlags_AlwaysAutoResize |
                ImGuiWindowFlags_NoInputs;

            if (ImGui::Begin("MaxDoF_CalibrationFlightBanner", nullptr, bannerFlags))
            {
                ImGui::TextUnformatted(loc.get("calib.banner.flight_mode").c_str());
                const auto& metrics = scene.getBlindTrialMetrics();
                if (metrics.active)
                {
                    ImGui::TextColored(
                        ImVec4(1.0f, 0.85f, 0.25f, 1.0f),
                        "%s",
                        loc.get("calib.banner.blind_active").c_str()
                    );
                }
            }
            ImGui::End();
            renderer.endFrame();
            return;
        }

        const float panelWidth = std::min(screenWidth * 0.44f, 640.0f * uiScale);
        const float panelMaxHeight = screenHeight - 48.0f * uiScale;
        ImGui::SetNextWindowPos(ImVec2(24.0f * uiScale, 24.0f * uiScale), ImGuiCond_Always);
        ImGui::SetNextWindowSizeConstraints(ImVec2(panelWidth, 200.0f * uiScale), ImVec2(panelWidth, panelMaxHeight));
        ImGui::SetNextWindowBgAlpha(0.92f);

        constexpr ImGuiWindowFlags windowFlags =
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_AlwaysAutoResize;

        if (ImGui::Begin(loc.get("calib.window_title").c_str(), nullptr, windowFlags))
        {
            renderHeaderControls(scene, loc, deltaTimeSeconds);
            ImGui::Separator();

            if (mCurrentStep == 0)
                renderStepPrepareAndBalance(scene, loc, deltaTimeSeconds);
            else if (mCurrentStep == 1)
                renderStepHorizontalAndHead(scene, loc, deltaTimeSeconds);
            else if (mCurrentStep == 2)
                renderStepElevationAndFrontBack(scene, loc, deltaTimeSeconds);
            else if (mCurrentStep == 3)
                renderStepTrials(scene, loc, false, deltaTimeSeconds);
            else
                renderStepTrials(scene, loc, true, deltaTimeSeconds);
        }
        ImGui::End();

        renderer.endFrame();
    }
    void CalibrationWindow::renderHeaderControls
    (
        Common::World::Scenes::CalibrationScene& scene,
        const System::Localization::LocalizationManager& loc,
        float deltaTimeSeconds
    )
    {
        using Common::World::Scenes::CalibrationScene;

        const char* stepKeys[5] = {
            "calib.step.0",
            "calib.step.1",
            "calib.step.2",
            "calib.step.3",
            "calib.step.4"
        };

        for (int idx = 0; idx < 5; ++idx)
        {
            if (idx > 0)
                ImGui::SameLine();

            const bool isSelected = (mCurrentStep == idx);
            if (isSelected)
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));

            if (ImGui::Button(loc.get(stepKeys[idx]).c_str()))
            {
                mCurrentStep = idx;
                scene.cancelBlindTrial();
                scene.getProfile().bypassSpatialHrtf = (mCurrentStep == 0);
                scene.applyProfileToAudio();
                scene.setEchoRoomEnabled(mCurrentStep == 4);
                if (mCurrentStep == 0)
                    scene.setSourceAnglesDegrees(0.0f, 0.0f);
            }

            if (isSelected)
                ImGui::PopStyleColor();
        }

        ImGui::Spacing();

        int cameraModeIndex = static_cast<int>(scene.getCameraViewMode());
        if (ImGui::RadioButton(loc.get("calib.cam.first_person").c_str(), &cameraModeIndex, 0))
            scene.setCameraViewMode(CalibrationScene::CameraViewMode::FirstPerson);
        renderTooltipWithDelay(loc.get("calib.tip.cam_first").c_str(), deltaTimeSeconds);

        ImGui::SameLine();
        if (ImGui::RadioButton(loc.get("calib.cam.rear_observer").c_str(), &cameraModeIndex, 1))
            scene.setCameraViewMode(CalibrationScene::CameraViewMode::RearObserver);
        renderTooltipWithDelay(loc.get("calib.tip.cam_rear").c_str(), deltaTimeSeconds);

        ImGui::SameLine();
        if (ImGui::Button(loc.get("calib.btn.save").c_str()))
        {
            if (scene.saveProfileToUserFile())
            {
                mSaveNotificationVisible = true;
                mSaveNotificationTimer = 3.0f;
            }
        }
        renderTooltipWithDelay(loc.get("calib.tip.save").c_str(), deltaTimeSeconds);

        ImGui::SameLine();
        if (ImGui::Button(loc.get("calib.btn.reset").c_str()))
        {
            scene.resetProfileToDefault();
            scene.getProfile().bypassSpatialHrtf = (mCurrentStep == 0);
            scene.applyProfileToAudio();
        }
        renderTooltipWithDelay(loc.get("calib.tip.reset").c_str(), deltaTimeSeconds);

        if (mSaveNotificationVisible)
        {
            ImGui::TextColored(ImVec4(0.30f, 1.0f, 0.45f, 1.0f), "%s", loc.get("calib.msg.saved").c_str());
        }
    }

    void CalibrationWindow::renderStepPrepareAndBalance
    (
        Common::World::Scenes::CalibrationScene& scene,
        const System::Localization::LocalizationManager& loc,
        float deltaTimeSeconds
    )
    {
        using Common::World::Scenes::CalibrationScene;

        ImGui::TextWrapped("%s", loc.get("calib.headphones_notice").c_str());
        ImGui::Spacing();

        int signalIndex = static_cast<int>(scene.getSignalType());
        if (ImGui::RadioButton(loc.get("calib.signal.noise").c_str(), &signalIndex, 0))
            scene.setSignalType(CalibrationScene::SignalType::Noise);
        ImGui::SameLine();
        if (ImGui::RadioButton(loc.get("calib.signal.impulse").c_str(), &signalIndex, 1))
            scene.setSignalType(CalibrationScene::SignalType::Impulse);

        if (ImGui::SliderFloat(loc.get("calib.signal.tilt").c_str(), &mSignalTilt, -1.0f, 1.0f, "%.2f"))
            scene.setSignalParam("tilt", mSignalTilt);
        renderTooltipWithDelay(loc.get("calib.tip.signal_tilt").c_str(), deltaTimeSeconds);

        if (ImGui::SliderFloat(loc.get("calib.signal.softness").c_str(), &mSignalSoftness, 0.0f, 1.0f, "%.2f"))
            scene.setSignalParam("softness", mSignalSoftness);
        renderTooltipWithDelay(loc.get("calib.tip.signal_softness").c_str(), deltaTimeSeconds);

        if (ImGui::SliderFloat(loc.get("calib.signal.pulse_rate").c_str(), &mSignalPulseRate, 0.0f, 8.0f, "%.2f Hz"))
            scene.setSignalParam("pulse_rate", mSignalPulseRate);
        renderTooltipWithDelay(loc.get("calib.tip.signal_pulse_rate").c_str(), deltaTimeSeconds);

        if (scene.getSignalType() == CalibrationScene::SignalType::Noise)
        {
            if (ImGui::SliderFloat(loc.get("calib.signal.pulse_depth").c_str(), &mSignalPulseDepth, 0.0f, 1.0f, "%.2f"))
                scene.setSignalParam("pulse_depth", mSignalPulseDepth);

            ImGui::Checkbox(loc.get("calib.signal.custom_eq_toggle").c_str(), &mShowCustomSignalEq);
            renderTooltipWithDelay(loc.get("calib.tip.custom_eq").c_str(), deltaTimeSeconds);

            if (mShowCustomSignalEq)
            {
                if (ImGui::SliderFloat(loc.get("calib.signal.eq_freq").c_str(), &mCustomEqFreqHz, 40.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic))
                    scene.setSignalParam("eq_freq", mCustomEqFreqHz);

                if (ImGui::SliderFloat(loc.get("calib.signal.eq_gain").c_str(), &mCustomEqGainDb, -24.0f, 24.0f, "%.1f dB"))
                    scene.setSignalParam("eq_gain", mCustomEqGainDb);

                if (ImGui::SliderFloat(loc.get("calib.signal.eq_q").c_str(), &mCustomEqQ, 0.3f, 12.0f, "%.2f"))
                    scene.setSignalParam("eq_q", mCustomEqQ);
            }
        }

        ImGui::Separator();
        auto& profile = scene.getProfile();
        if (ImGui::SliderFloat(loc.get("calib.param.ear_balance").c_str(), &profile.earBalanceDb, -60.0f, 60.0f, "%.1f dB"))
            scene.applyProfileToAudio();
        renderTooltipWithDelay(loc.get("calib.tip.ear_balance").c_str(), deltaTimeSeconds);
    }

    void CalibrationWindow::renderStepHorizontalAndHead
    (
        Common::World::Scenes::CalibrationScene& scene,
        const System::Localization::LocalizationManager& loc,
        float deltaTimeSeconds
    )
    {
        using Common::World::Scenes::CalibrationScene;

        int signalIndex = static_cast<int>(scene.getSignalType());
        if (ImGui::RadioButton(loc.get("calib.signal.noise").c_str(), &signalIndex, 0))
            scene.setSignalType(CalibrationScene::SignalType::Noise);
        ImGui::SameLine();
        if (ImGui::RadioButton(loc.get("calib.signal.impulse").c_str(), &signalIndex, 1))
            scene.setSignalType(CalibrationScene::SignalType::Impulse);

        bool autoOrbit = scene.isAutoOrbitEnabled();
        if (ImGui::Checkbox(loc.get("calib.orbit.auto").c_str(), &autoOrbit))
            scene.setAutoOrbitEnabled(autoOrbit);

        float azimuth = scene.getSourceAzimuthDegrees();
        if (ImGui::SliderFloat(loc.get("calib.orbit.azimuth").c_str(), &azimuth, -180.0f, 180.0f, "%.1f deg"))
        {
            scene.setAutoOrbitEnabled(false);
            scene.setSourceAnglesDegrees(azimuth, scene.getSourceElevationDegrees());
        }

        ImGui::Separator();
        auto& profile = scene.getProfile();

        float headDiameterMeters = profile.headRadiusMeters * 2.0f;
        if (ImGui::SliderFloat(loc.get("calib.param.head_diameter").c_str(), &headDiameterMeters, 0.001f, 1.0f, "%.3f m", ImGuiSliderFlags_Logarithmic))
        {
            profile.headRadiusMeters = headDiameterMeters * 0.5f;
            scene.applyProfileToAudio();
        }
        renderTooltipWithDelay(loc.get("calib.tip.head_diameter").c_str(), deltaTimeSeconds);

        if (ImGui::SliderFloat(loc.get("calib.param.ild_strength").c_str(), &profile.ildStrength, 0.0f, 1.0f, "%.2f"))
            scene.applyProfileToAudio();
        renderTooltipWithDelay(loc.get("calib.tip.ild_strength").c_str(), deltaTimeSeconds);

        if (ImGui::SliderFloat(loc.get("calib.param.head_shadow").c_str(), &profile.headShadowCutoffHz, 200.0f, 16000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic))
            scene.applyProfileToAudio();
        renderTooltipWithDelay(loc.get("calib.tip.head_shadow").c_str(), deltaTimeSeconds);
    }
    void CalibrationWindow::renderStepElevationAndFrontBack
    (
        Common::World::Scenes::CalibrationScene& scene,
        const System::Localization::LocalizationManager& loc,
        float deltaTimeSeconds
    )
    {
        bool autoOrbit = scene.isAutoOrbitEnabled();
        if (ImGui::Checkbox(loc.get("calib.orbit.auto").c_str(), &autoOrbit))
            scene.setAutoOrbitEnabled(autoOrbit);

        float azimuth = scene.getSourceAzimuthDegrees();
        float elevation = scene.getSourceElevationDegrees();
        bool anglesChanged = false;
        if (ImGui::SliderFloat(loc.get("calib.orbit.azimuth").c_str(), &azimuth, -180.0f, 180.0f, "%.1f deg"))
            anglesChanged = true;
        if (ImGui::SliderFloat(loc.get("calib.orbit.elevation").c_str(), &elevation, -90.0f, 90.0f, "%.1f deg"))
            anglesChanged = true;
        if (anglesChanged)
        {
            scene.setAutoOrbitEnabled(false);
            scene.setSourceAnglesDegrees(azimuth, elevation);
        }

        ImGui::Separator();
        auto& profile = scene.getProfile();
        bool changed = false;

        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_down_l").c_str(), &profile.pinnaNotchDownLeftHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_down").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_down_r").c_str(), &profile.pinnaNotchDownRightHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_down").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_hor_l").c_str(), &profile.pinnaNotchHorizonLeftHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_hor").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_hor_r").c_str(), &profile.pinnaNotchHorizonRightHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_hor").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_up_l").c_str(), &profile.pinnaNotchUpLeftHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_up").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_up_r").c_str(), &profile.pinnaNotchUpRightHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_up").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_depth_l").c_str(), &profile.pinnaNotchDepthLeftDb, -30.0f, 0.0f, "%.1f dB");
        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_depth_r").c_str(), &profile.pinnaNotchDepthRightDb, -30.0f, 0.0f, "%.1f dB");
        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_q_l").c_str(), &profile.pinnaNotchQLeft, 0.3f, 15.0f, "%.2f");
        changed |= ImGui::SliderFloat(loc.get("calib.param.notch_q_r").c_str(), &profile.pinnaNotchQRight, 0.3f, 15.0f, "%.2f");

        ImGui::Separator();
        changed |= ImGui::SliderFloat(loc.get("calib.param.front_freq").c_str(), &profile.frontPresenceFreqHz, 800.0f, 8000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.front_presence").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.front_gain").c_str(), &profile.frontPresenceGainDb, -6.0f, 15.0f, "%.1f dB");
        renderTooltipWithDelay(loc.get("calib.tip.front_presence").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.rear_lowpass").c_str(), &profile.rearLowpassHz, 800.0f, 16000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.rear_lowpass").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.top_shelf").c_str(), &profile.topShelfGainDb, -18.0f, 15.0f, "%.1f dB");
        renderTooltipWithDelay(loc.get("calib.tip.top_shelf").c_str(), deltaTimeSeconds);

        changed |= ImGui::SliderFloat(loc.get("calib.param.bottom_shelf").c_str(), &profile.bottomShelfGainDb, -18.0f, 15.0f, "%.1f dB");
        renderTooltipWithDelay(loc.get("calib.tip.bottom_shelf").c_str(), deltaTimeSeconds);

        if (changed)
            scene.applyProfileToAudio();
    }

    void CalibrationWindow::renderStepTrials
    (
        Common::World::Scenes::CalibrationScene& scene,
        const System::Localization::LocalizationManager& loc,
        bool withEchoRoom,
        float deltaTimeSeconds
    )
    {
        using Common::World::Scenes::CalibrationScene;

        scene.setEchoRoomEnabled(withEchoRoom);

        const char* dofItems[10] = {
            loc.get("calib.dof.static").c_str(),
            loc.get("calib.dof.yaw").c_str(),
            loc.get("calib.dof.pitch").c_str(),
            loc.get("calib.dof.roll").c_str(),
            loc.get("calib.dof.rot3").c_str(),
            loc.get("calib.dof.move_z").c_str(),
            loc.get("calib.dof.move_x").c_str(),
            loc.get("calib.dof.move_y").c_str(),
            loc.get("calib.dof.move3").c_str(),
            loc.get("calib.dof.full6").c_str()
        };

        int currentDof = static_cast<int>(scene.getDofTrialMode());
        if (ImGui::Combo(loc.get("calib.dof.label").c_str(), &currentDof, dofItems, 10))
            scene.setDofTrialMode(static_cast<CalibrationScene::DofTrialMode>(currentDof));
        renderTooltipWithDelay(loc.get("calib.tip.dof_mode").c_str(), deltaTimeSeconds);

        if (ImGui::Button(loc.get("calib.btn.reset_pose").c_str()))
            scene.resetListenerPoseAndVelocity();
        renderTooltipWithDelay(loc.get("calib.tip.reset_pose").c_str(), deltaTimeSeconds);

        ImGui::Separator();
        if (ImGui::Button(loc.get("calib.btn.start_blind").c_str()))
            scene.startBlindTrial();
        renderTooltipWithDelay(loc.get("calib.tip.blind_test").c_str(), deltaTimeSeconds);

        const auto& metrics = scene.getBlindTrialMetrics();
        if (metrics.completed)
        {
            char metricsBuffer[320];
            std::snprintf(
                metricsBuffer,
                sizeof(metricsBuffer),
                loc.get("calib.blind.result_fmt").c_str(),
                metrics.finalErrorDegrees,
                metrics.optimalArcDegrees,
                metrics.actualPathDegrees,
                metrics.trajectoryEfficiencyPercent,
                metrics.elapsedSeconds
            );
            ImGui::TextWrapped("%s", metricsBuffer);
        }
    }
}
