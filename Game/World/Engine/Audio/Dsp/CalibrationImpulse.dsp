// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

gate      = button("engage");
gain      = hslider("gain", 0.55, 0.0, 2.0, 0.01) : si.smoo;
pulseRate = hslider("pulse_rate", 2.0, 0.5, 8.0, 0.05) : si.smoo;
softness  = hslider("softness", 0.10, 0.0, 1.0, 0.01) : si.smoo;

periodSamples = max(128, int(ma.SR / max(0.25, pulseRate)));
trigger       = ba.pulse(periodSamples) * (gate > 0.5);

// Короткий широкополосный транзиент (2.5 мс) для точной оценки ITD и первых отражений
clickEnv      = trigger : en.ar(0.0002, 0.0025);
topCutoffHz   = 19000.0 - softness * 11000.0;

rawClick      = no.noise : fi.highpass(2, 180.0) : fi.lowpass(2, topCutoffHz);
env           = gate : en.asr(0.005, 1.0, 0.01);

process       = (rawClick * clickEnv * env : ma.tanh) * gain;
