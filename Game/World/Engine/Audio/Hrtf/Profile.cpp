// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Profile.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace MaxDoF::Game::World::Engine::Audio::Hrtf
{
    namespace
    {
        std::string TrimWhitespace(const std::string& text)
        {
            const std::size_t firstIndex = text.find_first_not_of(" \t\r\n");
            if (firstIndex == std::string::npos)
                return "";

            const std::size_t lastIndex = text.find_last_not_of(" \t\r\n");
            return text.substr(firstIndex, lastIndex - firstIndex + 1);
        }
    }

    bool Profile::LoadFromFile(const std::string& filePath)
    {
        std::ifstream inputFile(filePath);
        if (!inputFile.is_open())
            return false;

        std::string line;
        while (std::getline(inputFile, line))
        {
            line = TrimWhitespace(line);
            if (line.empty() || line[0] == '#' || line[0] == ';')
                continue;

            const std::size_t equalsPos = line.find('=');
            if (equalsPos == std::string::npos)
                continue;

            const std::string key = TrimWhitespace(line.substr(0, equalsPos));
            const std::string valueString = TrimWhitespace(line.substr(equalsPos + 1));
            if (key.empty() || valueString.empty())
                continue;

            try
            {
                const float value = std::stof(valueString);

                if (key == "ear_balance_db")
                    earBalanceDb = std::clamp(value, -60.0f, 60.0f);
                else if (key == "head_radius_m")
                    headRadiusMeters = std::clamp(value, 0.0005f, 0.5f);
                else if (key == "ild_strength")
                    ildStrength = std::clamp(value, 0.0f, 1.0f);
                else if (key == "head_shadow_cutoff_hz")
                    headShadowCutoffHz = std::clamp(value, 200.0f, 16000.0f);
                else if (key == "pinna_notch_down_hz")
                {
                    const float clamped = std::clamp(value, 1500.0f, 18000.0f);
                    pinnaNotchDownLeftHz = clamped;
                    pinnaNotchDownRightHz = clamped;
                }
                else if (key == "pinna_notch_down_left_hz")
                    pinnaNotchDownLeftHz = std::clamp(value, 1500.0f, 18000.0f);
                else if (key == "pinna_notch_down_right_hz")
                    pinnaNotchDownRightHz = std::clamp(value, 1500.0f, 18000.0f);
                else if (key == "pinna_notch_horizon_hz")
                {
                    const float clamped = std::clamp(value, 1500.0f, 18000.0f);
                    pinnaNotchHorizonLeftHz = clamped;
                    pinnaNotchHorizonRightHz = clamped;
                }
                else if (key == "pinna_notch_horizon_left_hz")
                    pinnaNotchHorizonLeftHz = std::clamp(value, 1500.0f, 18000.0f);
                else if (key == "pinna_notch_horizon_right_hz")
                    pinnaNotchHorizonRightHz = std::clamp(value, 1500.0f, 18000.0f);
                else if (key == "pinna_notch_up_hz")
                {
                    const float clamped = std::clamp(value, 1500.0f, 18000.0f);
                    pinnaNotchUpLeftHz = clamped;
                    pinnaNotchUpRightHz = clamped;
                }
                else if (key == "pinna_notch_up_left_hz")
                    pinnaNotchUpLeftHz = std::clamp(value, 1500.0f, 18000.0f);
                else if (key == "pinna_notch_up_right_hz")
                    pinnaNotchUpRightHz = std::clamp(value, 1500.0f, 18000.0f);
                else if (key == "pinna_notch_depth_db")
                {
                    const float clamped = std::clamp(value, -30.0f, 0.0f);
                    pinnaNotchDepthLeftDb = clamped;
                    pinnaNotchDepthRightDb = clamped;
                }
                else if (key == "pinna_notch_depth_left_db")
                    pinnaNotchDepthLeftDb = std::clamp(value, -30.0f, 0.0f);
                else if (key == "pinna_notch_depth_right_db")
                    pinnaNotchDepthRightDb = std::clamp(value, -30.0f, 0.0f);
                else if (key == "pinna_notch_q")
                {
                    const float clamped = std::clamp(value, 0.3f, 15.0f);
                    pinnaNotchQLeft = clamped;
                    pinnaNotchQRight = clamped;
                }
                else if (key == "pinna_notch_q_left")
                    pinnaNotchQLeft = std::clamp(value, 0.3f, 15.0f);
                else if (key == "pinna_notch_q_right")
                    pinnaNotchQRight = std::clamp(value, 0.3f, 15.0f);
                else if (key == "front_presence_freq_hz")
                    frontPresenceFreqHz = std::clamp(value, 800.0f, 8000.0f);
                else if (key == "front_presence_gain_db")
                    frontPresenceGainDb = std::clamp(value, -6.0f, 15.0f);
                else if (key == "rear_lowpass_hz")
                    rearLowpassHz = std::clamp(value, 800.0f, 16000.0f);
                else if (key == "top_shelf_gain_db")
                    topShelfGainDb = std::clamp(value, -18.0f, 15.0f);
                else if (key == "bottom_shelf_gain_db")
                    bottomShelfGainDb = std::clamp(value, -18.0f, 15.0f);
            }
            catch (...)
            {
                // Игнорируем некорректные строки
            }
        }
        return true;
    }

    bool Profile::SaveToFile(const std::string& filePath) const
    {
        std::ofstream outputFile(filePath, std::ios::trunc);
        if (!outputFile.is_open())
            return false;

        outputFile << "# 3D Head & Pinna HRTF Profile\n"
                   << "ear_balance_db = " << earBalanceDb << "\n"
                   << "head_radius_m = " << headRadiusMeters << "\n"
                   << "ild_strength = " << ildStrength << "\n"
                   << "head_shadow_cutoff_hz = " << headShadowCutoffHz << "\n"
                   << "pinna_notch_down_left_hz = " << pinnaNotchDownLeftHz << "\n"
                   << "pinna_notch_down_right_hz = " << pinnaNotchDownRightHz << "\n"
                   << "pinna_notch_horizon_left_hz = " << pinnaNotchHorizonLeftHz << "\n"
                   << "pinna_notch_horizon_right_hz = " << pinnaNotchHorizonRightHz << "\n"
                   << "pinna_notch_up_left_hz = " << pinnaNotchUpLeftHz << "\n"
                   << "pinna_notch_up_right_hz = " << pinnaNotchUpRightHz << "\n"
                   << "pinna_notch_depth_left_db = " << pinnaNotchDepthLeftDb << "\n"
                   << "pinna_notch_depth_right_db = " << pinnaNotchDepthRightDb << "\n"
                   << "pinna_notch_q_left = " << pinnaNotchQLeft << "\n"
                   << "pinna_notch_q_right = " << pinnaNotchQRight << "\n"
                   << "front_presence_freq_hz = " << frontPresenceFreqHz << "\n"
                   << "front_presence_gain_db = " << frontPresenceGainDb << "\n"
                   << "rear_lowpass_hz = " << rearLowpassHz << "\n"
                   << "top_shelf_gain_db = " << topShelfGainDb << "\n"
                   << "bottom_shelf_gain_db = " << bottomShelfGainDb << "\n";
        return true;
    }
}
