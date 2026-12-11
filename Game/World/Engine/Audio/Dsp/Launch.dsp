// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

declare duration "0.032";

gate  = button("gate");
gain = hslider("gain", 0.8, 0.0, 2.0, 0.01);
pitch = hslider("pitch", 2200.0, 400.0, 5000.0, 10.0) : si.smoo;

// 1. Огибающие (укорочены с 15/35 мс до 9/20 мс)
pitchEnv = en.ar(0.0005, 0.009, gate);
bodyEnv  = en.ar(0.0005, 0.020, gate);

// 2. Механический удар затвора / реле
tickBody = os.osc(pitch * (0.45 + 0.55 * pitchEnv)) * bodyEnv * 0.85;

// 3. Четкий щелчок пружины/искры (укорочен с 20 мс до 12 мс)
noiseEnv  = en.ar(0.0005, 0.012, gate);
tickNoise = no.noise : fi.resonbp(pitch * 1.2, 3.0, 1.0) * noiseEnv * 0.75;

// Насыщение и защита от выхода за пределы [-1, 1]
process = (tickBody + tickNoise) : ma.tanh * gain;

