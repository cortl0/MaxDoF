// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

gate        = button("engage");
gain        = hslider("gain", 0.35, 0.0, 2.0, 0.01) : si.smoo;
tilt        = hslider("tilt", 0.0, -1.0, 1.0, 0.01) : si.smoo;
softness    = hslider("softness", 0.15, 0.0, 1.0, 0.01) : si.smoo;
pulseRate   = hslider("pulse_rate", 2.5, 0.0, 8.0, 0.05) : si.smoo;
pulseDepth  = hslider("pulse_depth", 0.35, 0.0, 1.0, 0.01) : si.smoo;

// Опциональный параметрический корректор для экстремальных особенностей наушников/слуха
eqFreq      = hslider("eq_freq", 3500.0, 40.0, 18000.0, 1.0) : si.smoo;
eqGain      = hslider("eq_gain", 0.0, -24.0, 24.0, 0.1) : si.smoo;
eqQ         = hslider("eq_q", 2.0, 0.3, 12.0, 0.1) : si.smoo;

// Перцептивный наклон (качели вокруг 1000 Гц)
lowShelfDb  = -tilt * 6.0;
highShelfDb = tilt * 6.0;

// Мягкость: прибирает утомительную зону 4.2 кГц и ограничивает ультраверх
harshCutDb  = -softness * 7.5;
topCutoffHz = 18500.0 - softness * 8500.0;

// Плавная амплитудная пульсация против слуховой адаптации
lfoPhase    = os.osc(pulseRate) * 0.5 + 0.5;
modulation  = (1.0 - pulseDepth) + pulseDepth * (lfoPhase * lfoPhase);

// Сборка сигнального тракта
pinkSource  = no.pink_noise;
tilted      = pinkSource
            : fi.low_shelf(lowShelfDb, 350.0)
            : fi.high_shelf(highShelfDb, 2800.0);
smoothed    = tilted
            : fi.peak_eq(harshCutDb, 4200.0, 1.2)
            : fi.lowpass(2, topCutoffHz);
equalized   = smoothed : fi.peak_eq(eqGain, eqFreq, eqQ);

env         = gate : en.asr(0.02, 1.0, 0.03);
process     = (equalized * modulation * env : ma.tanh) * gain;
