// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

// 4 ноты с шагом 0.13 с + затухание 0.55 с + хвост тишины
declare duration "1.15";

gate = button("gate");
gain = hslider("gain", 0.5, 0.0, 2.0, 0.01);

// Задержанные триггеры для восходящего мажорного арпеджио C5 - E5 - G5 - C6
g1 = gate;
g2 = gate @ int(ma.SR * 0.13);
g3 = gate @ int(ma.SR * 0.26);
g4 = gate @ int(ma.SR * 0.39);

note(freq, trig, rel) =
    (os.osc(freq) * 0.65 + os.osc(freq * 2.0) * 0.25 + os.osc(freq * 3.0) * 0.10)
    * en.ar(0.008, rel, trig);

melody = note(523.25, g1, 0.24) * 0.85
       + note(659.25, g2, 0.24) * 0.90
       + note(783.99, g3, 0.28) * 0.95
       + note(1046.50, g4, 0.58) * 1.00;

process = (melody * 0.65 : ma.tanh) * gain;
