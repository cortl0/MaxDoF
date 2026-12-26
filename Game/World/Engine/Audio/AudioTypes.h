// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

namespace MaxDoF::Game::World::Engine::Audio
{
    struct AcousticConfig
    {
        // --- Физика среды ---
        static constexpr double cSpeedOfSound       = 343.0;  // Скорость звука (м/с)
        static constexpr double cHeadRadiusMeters   = 0.0875; // Радиус головы слушателя (м) для расчёта ITD

        // --- Трассировка лучей ---
        static constexpr int    cNumRays            = 12;     // Число лучей из источника (вершины икосаэдра)
        static constexpr int    cMaxBounceOrder     = 3;      // Глубина отскоков на каждый луч
        static constexpr double cMaxRayDist         = 1000.0; // Максимальная длина одного сегмента луча (м)
        static constexpr double cMaxTotalPath       = 1000.0; // Максимальный суммарный путь эха (м)
        static constexpr float  cWallOffset         = 0.05f;  // Отступ точки отскока от нормали стены (м)
        static constexpr double cOcclusionMargin    = 0.55;   // Запас на радиус сферы корабля при проверке перекрытий (м)
        static constexpr float  cEngineTracePeriod  = 0.10f;  // Период обновления трассировки двигателя (сек)

        // --- Баланс громкости и затухания ---
        static constexpr float  cReflectionBoost    = 5.0f;   // Общее усиление отражённого звука (эха)
        static constexpr float  cBounceNormPower    = 0.50f;  // Степень нормировки по числу отскоков (1 / N^power)
        static constexpr float  cExplosionMinDist   = 1.5f;   // Радиус полной громкости взрыва (м)
        static constexpr float  cExplosionGain      = 1.2f;   // Усиление синтезатора взрыва
        static constexpr float  cBarrelMinDist      = 1.5f;   // Радиус полной громкости столкновения (м)
        static constexpr float  cBarrelGain         = 1.0f;   // Усиление синтезатора столкновения
        static constexpr float  cLaunchMinDist      = 0.7f;   // Радиус полной громкости выстрела (м)
        static constexpr float  cLaunchGain         = 0.30f;  // Усиление синтезатора выстрела
        static constexpr float  cEngineMinDist      = 1.0f;   // Радиус полной громкости двигателя (м)
        static constexpr float  cEngineGain         = 0.02f;  // Усиление синтезатора двигателя
        static constexpr float  cBuoyPingMinDist    = 2.0f;   // Радиус полной громкости внешнего пинга буя (м)
        static constexpr float  cBuoyPingGain       = 1.0f;   // Усиление внешнего пинга буя (с эхом)
        static constexpr float  cBuoyRadioGain      = 0.1f;  // Фиксированная тихая громкость радиопинга в наушниках
        static constexpr float  cVictoryGain        = 0.22f;  // Громкость победной мелодии в наушниках

        // --- Качество звука ---
        bool fullHrtfForReflections = false;
    };

    enum class VoiceBufferMode : uint8_t
    {
        ContinuousRing, // Непрерывный звук (двигатель, эмитер)
        OneShotLinear   // Конечный импульсный звук (выстрел, взрыв, удар) — точный буфер по declare duration
    };

    constexpr int cAudioSampleRate = 48000;
    constexpr int cAudioFrameSize  = 512;

    constexpr size_t cRingBufferSize     = 1u << 16;  // 65536 сэмплов (~1.36 сек для кольцевых звуков)
    constexpr size_t cRingBufferMask     = cRingBufferSize - 1;
    constexpr size_t cMaxAcousticBounces = 24;
    constexpr int    cMaxSourceParams    = 16;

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

    struct RayHitResult
    {
        bool hit = false;
        double fraction = 1.0;
        AudioVec3 hitPos{};
        AudioVec3 hitNormal{};
    };

    using RayCastFunc = std::function<RayHitResult(const AudioVec3& origin, const AudioVec3& dir, double maxDist)>;

    struct AcousticBounce
    {
        AudioVec3 hitWorldPos{};    // Точка на стене, откуда звук идёт в уши слушателя
        double pathBeforeHit = 0.0; // Суммарное расстояние от источника до этой точки стены (м)
    };

    struct DspParamEntry
    {
        int paramIndex = -1;
        float value = 0.0f;
    };
}
