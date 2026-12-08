// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "ConfigFactory.h"

#include <array>
#include <algorithm>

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
        // Нарушение теоретического минимума (2^1 = 2) или переполнение uint32_t
        if (sizePower < 1u || sizePower >= 31u)
            MaxDoF_LOG_AND_ABORT("bad data")

        std::mt19937 rng;
        if(seed == 0)
            rng = make_seeded_rng();
        else
            rng = std::mt19937(seed);

        // Показатель степени двойки: 8 -> 2^8 = 256. Диапазон: [1 .. 30]
        std::uniform_int_distribution<uint32_t> sizePowerDist(1u, sizePower);

        // 4 формулы: [0 .. 3]
        std::uniform_int_distribution<uint32_t> formulaDist(0u, 3u);

        // Смещение от 0 до 2^(sizePower - 1)
        const uint32_t maxOffset = 1u << (sizePower - 1u);
        std::uniform_int_distribution<uint32_t> offsetDist(0u, maxOffset);

        const uint32_t minShift = 0u;
        const uint32_t maxShift = sizePower - 1u;
        std::uniform_int_distribution<uint32_t> shiftDist(minShift, maxShift);

        std::uniform_int_distribution<int32_t> hueDist(0, 359);
        std::uniform_int_distribution<int32_t> stepDist(-180, 180);

        // Full random
        Config cfg;
        cfg.size_power  = sizePowerDist(rng);
        cfg.formula     = static_cast<FormulaType>(formulaDist(rng));
        cfg.offset_a    = offsetDist(rng);
        cfg.offset_b    = offsetDist(rng);
        cfg.quant_shift = shiftDist(rng);
        cfg.base_hue    = hueDist(rng);
        cfg.hue_step    = stepDist(rng);

        // My choice
        cfg.size_power  = sizePower;
        // cfg.formula    = FormulaType::XOR_CRYSTAL;
        cfg.quant_shift = 6;
        cfg.base_hue    = 0;
        cfg.hue_step    = 25;

        cfg.Print();

        return cfg;
    }
}

// {
//   size_power  : 8 (256x256)
//   formula     : DIAGONAL_SLICE (3)
//   offset_a    : 63
//   offset_b    : 63
//   quant_shift : 6
//   base_hue    : 0
//   hue_step    : 25
// }