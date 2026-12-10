// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstddef>
#include <cstdint>

namespace MaxDoF::Game::World::Engine::Audio
{
    // =========================================================================
    // ЦЕНТРАЛЬНЫЕ НАСТРОЙКИ 3D-АКУСТИКИ И ЭХА
    // =========================================================================
    struct AcousticConfig
    {
        // --- Физика среды ---
        static constexpr double cSpeedOfSound       = 343.0;  // Скорость звука (м/с)
        static constexpr double cHeadRadiusMeters   = 0.0875; // Радиус головы слушателя (м) для расчёта ITD

        // --- Трассировка лучей (Jolt Raycast) ---
        static constexpr int    cNumRays            = 12;     // Число лучей из источника (вершины икосаэдра)
        static constexpr int    cMaxBounceOrder     = 5;      // Глубина отскоков на каждый луч (12 * 3 = 36 отскоков)
        static constexpr double cMaxRayDist         = 350.0;  // Максимальная длина одного сегмента луча (м)
        static constexpr double cMaxTotalPath       = 900.0;  // Максимальный суммарный путь эха (м)
        static constexpr float  cWallOffset         = 0.05f;  // Отступ точки отскока от нормали стены (м)
        static constexpr double cOcclusionMargin    = 0.55;   // Запас на радиус сферы корабля при проверке перекрытий (м)
        static constexpr float  cEngineTracePeriod  = 0.05f;  // Период обновления трассировки двигателя (сек, 0.05 = 20 Гц)

        // --- Баланс громкости и затухания ---
        static constexpr float  cReflectionBoost    = 5.5f;   // Общее усиление отражённого звука (эха)
        static constexpr float  cBounceNormPower    = 0.15f;  // Степень нормировки по числу отскоков (1 / N^power)
        static constexpr float  cExplosionMinDist   = 1.5f;   // Радиус полной громкости взрыва (м)
        static constexpr float  cExplosionGain      = 1.2f;   // Усиление синтезатора взрыва
        static constexpr float  cBarrelMinDist      = 1.5f;   // Радиус полной громкости столкновения (м)
        static constexpr float  cBarrelGain         = 1.0f;   // Усиление синтезатора столкновения
        static constexpr float  cLaunchMinDist      = 0.7f;   // Радиус полной громкости выстрела (м)
        static constexpr float  cLaunchGain         = 0.30f;  // Усиление синтезатора выстрела
        static constexpr float  cEngineMinDist      = 0.5f;   // Радиус полной громкости двигателя (м)
        static constexpr float  cEngineGain         = 0.12f;  // Усиление синтезатора двигателя
    };

    // Системные константы аудиопотока
    constexpr int cAudioSampleRate = 48000;
    constexpr int cAudioFrameSize  = 512;

    constexpr double cMaxDelaySeconds   = 3.0;
    constexpr size_t cRingBufferSize    = 1u << 18; // 262144 сэмплов (~5.46 сек при 48 кГц)
    constexpr size_t cRingBufferMask    = cRingBufferSize - 1;
    constexpr size_t cMaxAcousticBounces = static_cast<size_t>(AcousticConfig::cNumRays * AcousticConfig::cMaxBounceOrder);
    constexpr int    cMaxSourceParams   = 16;

    struct AudioVec3
    {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
    };

    struct AudioQuat
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;
    };

    struct AcousticBounce
    {
        AudioVec3 hitWorldPos{};    // Точка на стене, откуда звук идёт в уши слушателя
        double pathBeforeHit = 0.0; // Суммарное расстояние от источника до этой точки стены (м)
    };

    struct BinauralPathState
    {
        double prevDelaySamples = -1.0;
        float prevGainL = 0.0f;
        float prevGainR = 0.0f;
        float lpStateL = 0.0f;
        float lpStateR = 0.0f;
        float rearStateL = 0.0f;
        float rearStateR = 0.0f;

        void Reset() noexcept
        {
            prevDelaySamples = -1.0;
            prevGainL = 0.0f;
            prevGainR = 0.0f;
            lpStateL = 0.0f;
            lpStateR = 0.0f;
            rearStateL = 0.0f;
            rearStateR = 0.0f;
        }
    };

    struct DspParamEntry
    {
        int paramIndex = -1;
        float value = 0.0f;
    };
}
