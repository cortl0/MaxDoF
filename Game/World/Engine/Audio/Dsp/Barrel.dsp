// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

gate     = button("gate");
gain     = hslider("gain", 0.8, 0.0, 2.0, 0.01) : si.smoo;
size     = hslider("size", 1.0, 0.4, 2.0, 0.01) : si.smoo;
velocity = hslider("velocity", 0.8, 0.1, 1.0, 0.01) : si.smoo;

// Базовая частота (зависит от размера объекта)
f0 = 135.0 / size;

// 1. Импульс удара (сверхкороткий контакт — 6 мс)
// Дает Steam Audio четкий старт для первых отражений от ближайших стен
impEnv  = en.ar(0.0003, 0.006, gate);
impulse = (no.noise : fi.bandpass(2, 500.0, 4000.0 * velocity + 600.0)) * impEnv * 2.2;

// 2. Пустой внутренний объем бочки (90 мс)
// Короткий пневматический "бум" внутри самой емкости
bodyEnv = en.ar(0.001, 0.09 * size, gate);
body    = os.osc(f0 * (1.0 + 0.18 * bodyEnv)) * bodyEnv * 0.95;

// 3. Негармонические моды металла
// Оставляем только собственный звон стенок бочки (от 120 до 450 мс)
decay = (0.12 + velocity * 0.16) * size;

// Уменьшили Q с (45..80) до (28..50), чтобы фильтр не гудел дольше огибающей
mode(ratio, amp, dScale) = impulse : fi.resonbp(f0 * ratio, 28.0 + velocity * 22.0, amp) * en.ar(0.001, decay * dScale, gate);

metalRing = mode(1.58, 0.75, 1.0)
          + mode(2.14, 0.65, 0.80)
          + mode(2.76, 0.55, 0.65)
          + mode(3.41, 0.45, 0.50)
          + mode(4.18, 0.35, 0.35)
          + mode(5.32, 0.25, 0.20);

// 4. Сборка и плотная сатурация (компенсирует потерянную длительность за счет панча)
mix     = (impulse * 0.9 + body + metalRing * (0.7 + velocity * 0.6)) * velocity * 1.25;
process = mix : ma.tanh * gain;
