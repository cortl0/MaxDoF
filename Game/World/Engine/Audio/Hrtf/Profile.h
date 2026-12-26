// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <string>
#include "AudioExport.h"

namespace MaxDoF::Game::World::Engine::Audio::Hrtf
{
    struct MAXDOF_AUDIO_API Profile
    {
        // Режим стенда: отключает пространственные задержки ITD/ILD и угловые искажения,
        // оставляя активными только баланс L/R и индивидуальную частотную коррекцию каналов
        bool bypassSpatialHrtf = false;

        // Межушный баланс громкости (дБ): отрицательные значения усиливают левый канал / ослабляют правый,
        // положительные — наоборот. Расширенный диапазон [-60..+60] дБ для компенсации тугоухости и асимметрии.
        float earBalanceDb = 0.0f;

        // Геометрия головы и межушная разница уровней
        float headRadiusMeters   = 0.0875f; // Радиус головы (м) для ITD: [0.0005 .. 0.5] м (диаметр 1 мм .. 1 м)
        float ildStrength        = 0.85f;   // Сила панорамирования по уровню [0.0 .. 1.0]
        float headShadowCutoffHz = 1600.0f; // Частота затенения дальнего уха головой (Гц): [200 .. 16000]

        // Ушная раковина и слуховой канал (раздельно для левого и правого уха, Гц / дБ / Q)
        float pinnaNotchDownLeftHz     = 5600.0f;
        float pinnaNotchDownRightHz    = 5600.0f;
        float pinnaNotchHorizonLeftHz  = 8000.0f;
        float pinnaNotchHorizonRightHz = 8000.0f;
        float pinnaNotchUpLeftHz       = 10800.0f;
        float pinnaNotchUpRightHz      = 10800.0f;
        float pinnaNotchDepthLeftDb    = -14.0f;
        float pinnaNotchDepthRightDb   = -14.0f;
        float pinnaNotchQLeft          = 3.2f;
        float pinnaNotchQRight         = 3.2f;

        // Ориентация перед / зад и верх / низ
        float frontPresenceFreqHz = 3200.0f; // Центральная частота резонанса присутствия спереди (Гц)
        float frontPresenceGainDb = 3.0f;    // Подъём присутствия спереди (дБ)
        float rearLowpassHz       = 3800.0f; // Частота среза при звуке сзади (Гц)
        float topShelfGainDb      = 3.5f;    // Яркость высоких частот сверху (дБ)
        float bottomShelfGainDb   = -4.5f;   // Приглушение высоких частот снизу (дБ)

        bool LoadFromFile(const std::string& filePath);
        bool SaveToFile(const std::string& filePath) const;
    };
}
