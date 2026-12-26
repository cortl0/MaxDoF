// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/CalibrationWindow.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>

#include "Game/UI/UiScale.h"

namespace MaxDoF::Game::UI
{
    namespace
    {
        constexpr float cTooltipDelaySeconds = 0.25f;

        bool RenderWrappedButton(const std::string& label, bool isFirstInGroup, bool isHighlighted = false)
        {
            const ImGuiStyle& style = ImGui::GetStyle();
            const float buttonWidth = ImGui::CalcTextSize(label.c_str()).x + style.FramePadding.x * 2.0f;
            const float windowRightEdge = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;

            if (!isFirstInGroup)
            {
                const float nextRightEdge = ImGui::GetItemRectMax().x + style.ItemSpacing.x + buttonWidth;
                if (nextRightEdge < windowRightEdge)
                    ImGui::SameLine();
            }

            if (isHighlighted)
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));

            const bool clicked = ImGui::Button(label.c_str());

            if (isHighlighted)
                ImGui::PopStyleColor();

            return clicked;
        }

        bool RenderFullWidthSliderFloat
        (
            const std::string& label,
            const char* hiddenId,
            float* value,
            float minValue,
            float maxValue,
            const char* format,
            ImGuiSliderFlags flags = 0
        )
        {
            ImGui::TextWrapped("%s", label.c_str());
            ImGui::SetNextItemWidth(-FLT_MIN);
            return ImGui::SliderFloat(hiddenId, value, minValue, maxValue, format, flags);
        }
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

        const float panelWidth = std::min(screenWidth * 0.48f, 700.0f * uiScale);
        const float panelMaxHeight = screenHeight - 48.0f * uiScale;
        ImGui::SetNextWindowPos(ImVec2(24.0f * uiScale, 24.0f * uiScale), ImGuiCond_Always);
        ImGui::SetNextWindowSizeConstraints(ImVec2(panelWidth, 240.0f * uiScale), ImVec2(panelWidth, panelMaxHeight));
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

            const float childMaxHeight = std::max(140.0f * uiScale, panelMaxHeight - 170.0f * uiScale);
            ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, childMaxHeight));
            if (ImGui::BeginChild("MaxDoF_CalibStepScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AutoResizeY))
            {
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
            ImGui::EndChild();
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
            const bool isSelected = (mCurrentStep == idx);
            if (RenderWrappedButton(loc.get(stepKeys[idx]), idx == 0, isSelected))
            {
                mCurrentStep = idx;
                scene.cancelBlindTrial();
                scene.getProfile().bypassSpatialHrtf = (mCurrentStep == 0);
                scene.applyProfileToAudio();
                scene.setEchoRoomEnabled(mCurrentStep == 4);
                if (mCurrentStep == 0)
                    scene.setSourceAnglesDegrees(0.0f, 0.0f);
            }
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

        if (RenderWrappedButton(loc.get("calib.btn.save"), false))
        {
            if (scene.saveProfileToUserFile())
            {
                mSaveNotificationVisible = true;
                mSaveNotificationTimer = 3.0f;
            }
        }
        renderTooltipWithDelay(loc.get("calib.tip.save").c_str(), deltaTimeSeconds);

        if (RenderWrappedButton(loc.get("calib.btn.reset"), false))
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

        if (RenderFullWidthSliderFloat(loc.get("calib.signal.tilt"), "##SignalTilt", &mSignalTilt, -1.0f, 1.0f, "%.2f"))
            scene.setSignalParam("tilt", mSignalTilt);
        renderTooltipWithDelay(loc.get("calib.tip.signal_tilt").c_str(), deltaTimeSeconds);

        if (RenderFullWidthSliderFloat(loc.get("calib.signal.softness"), "##SignalSoft", &mSignalSoftness, 0.0f, 1.0f, "%.2f"))
            scene.setSignalParam("softness", mSignalSoftness);
        renderTooltipWithDelay(loc.get("calib.tip.signal_softness").c_str(), deltaTimeSeconds);

        if (RenderFullWidthSliderFloat(loc.get("calib.signal.pulse_rate"), "##SignalRate", &mSignalPulseRate, 0.0f, 8.0f, "%.2f Hz"))
            scene.setSignalParam("pulse_rate", mSignalPulseRate);
        renderTooltipWithDelay(loc.get("calib.tip.signal_pulse_rate").c_str(), deltaTimeSeconds);

        if (scene.getSignalType() == CalibrationScene::SignalType::Noise)
        {
            if (RenderFullWidthSliderFloat(loc.get("calib.signal.pulse_depth"), "##SignalDepth", &mSignalPulseDepth, 0.0f, 1.0f, "%.2f"))
                scene.setSignalParam("pulse_depth", mSignalPulseDepth);

            ImGui::Checkbox(loc.get("calib.signal.custom_eq_toggle").c_str(), &mShowCustomSignalEq);
            renderTooltipWithDelay(loc.get("calib.tip.custom_eq").c_str(), deltaTimeSeconds);

            if (mShowCustomSignalEq)
            {
                if (RenderFullWidthSliderFloat(loc.get("calib.signal.eq_freq"), "##CustomEqFreq", &mCustomEqFreqHz, 40.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic))
                    scene.setSignalParam("eq_freq", mCustomEqFreqHz);

                if (RenderFullWidthSliderFloat(loc.get("calib.signal.eq_gain"), "##CustomEqGain", &mCustomEqGainDb, -24.0f, 24.0f, "%.1f dB"))
                    scene.setSignalParam("eq_gain", mCustomEqGainDb);

                if (RenderFullWidthSliderFloat(loc.get("calib.signal.eq_q"), "##CustomEqQ", &mCustomEqQ, 0.3f, 12.0f, "%.2f"))
                    scene.setSignalParam("eq_q", mCustomEqQ);
            }
        }

        ImGui::Separator();
        auto& profile = scene.getProfile();
        if (RenderFullWidthSliderFloat(loc.get("calib.param.ear_balance"), "##EarBalance", &profile.earBalanceDb, -60.0f, 60.0f, "%.1f dB"))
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
        if (RenderFullWidthSliderFloat(loc.get("calib.orbit.azimuth"), "##HorizAzimuth", &azimuth, -180.0f, 180.0f, "%.1f deg"))
        {
            scene.setAutoOrbitEnabled(false);
            scene.setSourceAnglesDegrees(azimuth, scene.getSourceElevationDegrees());
        }

        ImGui::Separator();
        auto& profile = scene.getProfile();

        float headDiameterMeters = profile.headRadiusMeters * 2.0f;
        if (RenderFullWidthSliderFloat(loc.get("calib.param.head_diameter"), "##HeadDiameter", &headDiameterMeters, 0.001f, 1.0f, "%.3f m", ImGuiSliderFlags_Logarithmic))
        {
            profile.headRadiusMeters = headDiameterMeters * 0.5f;
            scene.applyProfileToAudio();
        }
        renderTooltipWithDelay(loc.get("calib.tip.head_diameter").c_str(), deltaTimeSeconds);

        if (RenderFullWidthSliderFloat(loc.get("calib.param.ild_strength"), "##IldStrength", &profile.ildStrength, 0.0f, 1.0f, "%.2f"))
            scene.applyProfileToAudio();
        renderTooltipWithDelay(loc.get("calib.tip.ild_strength").c_str(), deltaTimeSeconds);

        if (RenderFullWidthSliderFloat(loc.get("calib.param.head_shadow"), "##HeadShadow", &profile.headShadowCutoffHz, 200.0f, 16000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic))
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
        if (RenderFullWidthSliderFloat(loc.get("calib.orbit.azimuth"), "##ElevAzimuth", &azimuth, -180.0f, 180.0f, "%.1f deg"))
            anglesChanged = true;
        if (RenderFullWidthSliderFloat(loc.get("calib.orbit.elevation"), "##ElevAngle", &elevation, -90.0f, 90.0f, "%.1f deg"))
            anglesChanged = true;
        if (anglesChanged)
        {
            scene.setAutoOrbitEnabled(false);
            scene.setSourceAnglesDegrees(azimuth, elevation);
        }

        ImGui::Separator();
        auto& profile = scene.getProfile();
        bool changed = false;

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_down_l"), "##NotchDownL", &profile.pinnaNotchDownLeftHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_down").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_down_r"), "##NotchDownR", &profile.pinnaNotchDownRightHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_down").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_hor_l"), "##NotchHorL", &profile.pinnaNotchHorizonLeftHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_hor").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_hor_r"), "##NotchHorR", &profile.pinnaNotchHorizonRightHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_hor").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_up_l"), "##NotchUpL", &profile.pinnaNotchUpLeftHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_up").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_up_r"), "##NotchUpR", &profile.pinnaNotchUpRightHz, 1500.0f, 18000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.notch_up").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_depth_l"), "##NotchDepthL", &profile.pinnaNotchDepthLeftDb, -30.0f, 0.0f, "%.1f dB");
        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_depth_r"), "##NotchDepthR", &profile.pinnaNotchDepthRightDb, -30.0f, 0.0f, "%.1f dB");
        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_q_l"), "##NotchQL", &profile.pinnaNotchQLeft, 0.3f, 15.0f, "%.2f");
        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.notch_q_r"), "##NotchQR", &profile.pinnaNotchQRight, 0.3f, 15.0f, "%.2f");

        ImGui::Separator();
        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.front_freq"), "##FrontFreq", &profile.frontPresenceFreqHz, 800.0f, 8000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.front_presence").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.front_gain"), "##FrontGain", &profile.frontPresenceGainDb, -6.0f, 15.0f, "%.1f dB");
        renderTooltipWithDelay(loc.get("calib.tip.front_presence").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.rear_lowpass"), "##RearLP", &profile.rearLowpassHz, 800.0f, 16000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
        renderTooltipWithDelay(loc.get("calib.tip.rear_lowpass").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.top_shelf"), "##TopShelf", &profile.topShelfGainDb, -18.0f, 15.0f, "%.1f dB");
        renderTooltipWithDelay(loc.get("calib.tip.top_shelf").c_str(), deltaTimeSeconds);

        changed |= RenderFullWidthSliderFloat(loc.get("calib.param.bottom_shelf"), "##BottomShelf", &profile.bottomShelfGainDb, -18.0f, 15.0f, "%.1f dB");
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
        ImGui::TextWrapped("%s", loc.get("calib.dof.label").c_str());
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::Combo("##DofModeCombo", &currentDof, dofItems, 10))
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
