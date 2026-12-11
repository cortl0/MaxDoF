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
        std::string Trim(const std::string& s)
        {
            const auto first = s.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
                return "";
            const auto last = s.find_last_not_of(" \t\r\n");
            return s.substr(first, last - first + 1);
        }
    }

    bool Profile::LoadFromFile(const std::string& filePath)
    {
        std::ifstream file(filePath);
        if (!file.is_open())
            return false;

        std::string line;
        while (std::getline(file, line))
        {
            line = Trim(line);
            if (line.empty() || line[0] == '#' || line[0] == ';')
                continue;

            const auto eq = line.find('=');
            if (eq == std::string::npos)
                continue;

            const std::string key = Trim(line.substr(0, eq));
            const std::string valStr = Trim(line.substr(eq + 1));
            if (key.empty() || valStr.empty())
                continue;

            try
            {
                const float val = std::stof(valStr);
                if (key == "head_radius_m")             headRadiusMeters    = std::clamp(val, 0.05f, 0.15f);
                else if (key == "ild_strength")         ildStrength         = std::clamp(val, 0.0f, 1.0f);
                else if (key == "head_shadow_cutoff_hz")headShadowCutoffHz  = std::clamp(val, 400.0f, 8000.0f);
                else if (key == "pinna_notch_down_hz")  pinnaNotchDownHz    = std::clamp(val, 2500.0f, 9000.0f);
                else if (key == "pinna_notch_horizon_hz")pinnaNotchHorizonHz = std::clamp(val, 4000.0f, 12000.0f);
                else if (key == "pinna_notch_up_hz")    pinnaNotchUpHz      = std::clamp(val, 6000.0f, 16000.0f);
                else if (key == "pinna_notch_depth_db") pinnaNotchDepthDb   = std::clamp(val, -24.0f, 0.0f);
                else if (key == "pinna_notch_q")        pinnaNotchQ         = std::clamp(val, 0.5f, 10.0f);
                else if (key == "front_presence_gain_db")frontPresenceGainDb = std::clamp(val, -6.0f, 12.0f);
                else if (key == "rear_lowpass_hz")      rearLowpassHz       = std::clamp(val, 1200.0f, 12000.0f);
                else if (key == "top_shelf_gain_db")    topShelfGainDb      = std::clamp(val, -12.0f, 12.0f);
                else if (key == "bottom_shelf_gain_db") bottomShelfGainDb   = std::clamp(val, -18.0f, 6.0f);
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
        std::ofstream file(filePath, std::ios::trunc);
        if (!file.is_open())
            return false;

        file << "# 3D Head & Pinna HRTF Profile\n"
             << "head_radius_m = " << headRadiusMeters << "\n"
             << "ild_strength = " << ildStrength << "\n"
             << "head_shadow_cutoff_hz = " << headShadowCutoffHz << "\n"
             << "pinna_notch_down_hz = " << pinnaNotchDownHz << "\n"
             << "pinna_notch_horizon_hz = " << pinnaNotchHorizonHz << "\n"
             << "pinna_notch_up_hz = " << pinnaNotchUpHz << "\n"
             << "pinna_notch_depth_db = " << pinnaNotchDepthDb << "\n"
             << "pinna_notch_q = " << pinnaNotchQ << "\n"
             << "front_presence_gain_db = " << frontPresenceGainDb << "\n"
             << "rear_lowpass_hz = " << rearLowpassHz << "\n"
             << "top_shelf_gain_db = " << topShelfGainDb << "\n"
             << "bottom_shelf_gain_db = " << bottomShelfGainDb << "\n";
        return true;
    }
}
