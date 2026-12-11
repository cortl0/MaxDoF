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
        // Геометрия головы и межушная разница уровней
        float headRadiusMeters     = 0.0875f; // Радиус головы (м) для ITD
        float ildStrength          = 0.85f;   // Сила панорамирования по уровню [0..1]
        float headShadowCutoffHz   = 1600.0f; // Частота затенения дальнего уха головой (Гц)

        // Ушная раковина (Pinna Notch) — главный ориентир высоты (верх / низ)
        float pinnaNotchDownHz     = 5600.0f; // Частота провала при звуке строго снизу (ny = -1)
        float pinnaNotchHorizonHz  = 8000.0f; // Частота провала на уровне горизонта (ny = 0)
        float pinnaNotchUpHz       = 10800.0f;// Частота провала при звуке строго сверху (ny = +1)
        float pinnaNotchDepthDb    = -14.0f;  // Глубина выреза (дБ)
        float pinnaNotchQ          = 3.2f;    // Ширина (добротность) выреза

        // Ориентация перед / зад и верх / низ
        float frontPresenceGainDb  = 3.0f;    // Подъём присутствия спереди (~3.5 кГц)
        float rearLowpassHz        = 3800.0f; // Приглушение ВЧ при звуке сзади (Гц)
        float topShelfGainDb       = 3.5f;    // Яркость высоких частот сверху (дБ)
        float bottomShelfGainDb    = -4.5f;   // Приглушение высоких частот снизу (дБ)

        bool LoadFromFile(const std::string& filePath);
        bool SaveToFile(const std::string& filePath) const;
    };
}
