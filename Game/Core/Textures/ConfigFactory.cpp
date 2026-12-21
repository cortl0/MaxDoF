// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "ConfigFactory.h"

#include <algorithm>
#include <array>

#include "Common/Utils/SystemUtils.h"

namespace MaxDoF::Game::Core::Textures
{
    std::mt19937 ConfigFactory::make_seeded_rng()
    {
        std::random_device rd;
        std::array<std::uint32_t, std::mt19937::state_size> seed_data;
        std::generate(seed_data.begin(), seed_data.end(), std::ref(rd));
        std::seed_seq seq(seed_data.begin(), seed_data.end());
        return std::mt19937(seq);
    }

    Config ConfigFactory::CreateRandom(uint32_t sizePower, uint32_t seed)
    {
        if (sizePower < 1u || sizePower >= 31u)
            MaxDoF_LOG_AND_ABORT("bad data")

        std::mt19937 rng = (seed == 0) ? make_seeded_rng() : std::mt19937(seed);

        std::uniform_int_distribution<uint32_t> formulaDist(0u, 3u);
        const uint32_t maxOffset = 1u << (sizePower - 1u);
        std::uniform_int_distribution<uint32_t> offsetDist(0u, maxOffset);

        Config cfg;
        cfg.size_power  = sizePower;
        cfg.formula     = static_cast<FormulaType>(formulaDist(rng));
        cfg.offset_a    = offsetDist(rng);
        cfg.offset_b    = offsetDist(rng);
        cfg.quant_shift = (sizePower >= 2u) ? std::min<uint32_t>(6u, sizePower - 1u) : 0u;

#if MAXDOF_TEXTURE_PALETTE_MODE == 1
        // Вариант 1: Гармонический HSV (полный круг + аналоговый шаг +-12..40 градусов)
        std::uniform_int_distribution<int32_t> hueDist(0, 359);
        std::uniform_int_distribution<int32_t> stepMagDist(12, 40);
        std::uniform_int_distribution<int32_t> signDist(0, 1);

        cfg.base_hue = hueDist(rng);
        const int32_t sign = (signDist(rng) == 0) ? -1 : 1;
        cfg.hue_step = sign * stepMagDist(rng);

#elif MAXDOF_TEXTURE_PALETTE_MODE == 2
        // Вариант 2: Кураторские минеральные биомы (базальт, медь, песчаник, сланец, лёд, терракота, малахит, титан)
        struct BiomeHueRange
        {
            int32_t minHue;
            int32_t maxHue;
            int32_t minStep;
            int32_t maxStep;
        };

        constexpr std::array<BiomeHueRange, 8> cMineralBiomes{{
            {  15,  32,  -12,  16 }, // Ржавый базальт / охра
            {  34,  48,  -14,  14 }, // Песчаник / золото
            { 150, 175,  -16,  18 }, // Окисленная медь / патина
            { 185, 205,  -15,  15 }, // Ледяной кварц
            { 208, 228,  -16,  16 }, // Синий сланец / титан
            { 255, 278,  -18,  15 }, // Аметистовый обсидиан
            {   4,  16,  -10,  14 }, // Красная терракота / марсианский грунт
            {  95, 130,  -18,  16 }  // Тёмный малахит / оливин
        }};

        std::uniform_int_distribution<std::size_t> biomeDist(0, cMineralBiomes.size() - 1);
        const auto& biome = cMineralBiomes[biomeDist(rng)];

        std::uniform_int_distribution<int32_t> hueDist(biome.minHue, biome.maxHue);
        std::uniform_int_distribution<int32_t> stepDist(biome.minStep, biome.maxStep);

        cfg.base_hue = hueDist(rng);
        cfg.hue_step = stepDist(rng);

#elif MAXDOF_TEXTURE_PALETTE_MODE == 3
        // Вариант 3 (по умолчанию): Комбинированный ограниченный аналоговый HSV
        std::uniform_int_distribution<int32_t> hueDist(0, 359);
        std::uniform_int_distribution<int32_t> stepDist(-35, 35);

        cfg.base_hue = hueDist(rng);
        cfg.hue_step = stepDist(rng);
#endif

        cfg.Print();
        return cfg;
    }
}
