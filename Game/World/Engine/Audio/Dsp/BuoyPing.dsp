// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

// Реальная длительность импульсов: 0.11 + 0.005 + 0.095 = 0.21 с.
// +0.05 с хвоста тишины в метаданных гарантирует дочитывание буфера в ноль без щелчка.
declare duration "0.26";

gate  = button("gate");
gain  = hslider("gain", 0.5, 0.0, 2.0, 0.01);
pitch = hslider("pitch", 1850.0, 400.0, 5000.0, 10.0);

pulse1 = en.ar(0.005, 0.075, gate);
pulse2 = en.ar(0.005, 0.095, gate @ int(ma.SR * 0.11));
env    = pulse1 + pulse2 * 0.85;

harmonics = os.osc(pitch) * 0.65 + os.osc(pitch * 2.0) * 0.20 + os.osc(pitch * 3.0) * 0.10;
hfCue     = (no.noise : fi.bandpass(2, 4500.0, 11000.0)) * 0.25;

process = (harmonics + hfCue) * env * gain;
