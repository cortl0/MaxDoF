// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

gate   = button("engage");
thrust = hslider("thrust", 0.5, 0.0, 1.0, 0.01);
gain   = hslider("gain", 0.7, 0.0, 2.0, 0.01);

// Темп 124 BPM: 16-я нота и четверть в сэмплах
bpm        = 124.0;
step16     = int(ma.SR * 60.0 / bpm / 4.0);
beat4      = step16 * 4;
pulse16    = ba.pulse(step16);
pulse4     = ba.pulse(beat4);

// Счётчик шагов (16 шагов = 1 такт)
stepIdx    = ba.countup(16, pulse16);
barIdx     = ba.countup(4, pulse4) : ba.countup(4, _ == 0);

// 1. БОЧКА (KICK) — плотный удар на каждую четверть
kickEnv    = pulse4 : en.ar(0.002, 0.22);
kickPitch  = 46.0 + 110.0 * (pulse4 : en.ar(0.001, 0.045));
kick       = os.osc(kickPitch) * kickEnv * 1.1;

// 2. ХАЙ-ХЭТ И ПЕРКУССИЯ — острые ВЧ-транзиенты (для 3D HRTF верх/низ/зад)
hatGate    = (stepIdx % 2 == 1) & pulse16;
openHat    = (stepIdx % 4 == 2) & pulse16;
hatEnv     = (hatGate : en.ar(0.001, 0.035)) + (openHat : en.ar(0.002, 0.11)) * 0.7;
hihat      = (no.noise : fi.highpass(3, 6500.0) : fi.high_shelf(8.0, 9000.0)) * hatEnv * 0.65;

// 3. БАСОВЫЙ АРПЕДЖИАТОР (16-е ноты, фиксированный срез фильтра без LFO)
rootNote   = ba.selectn(4, barIdx, 45, 41, 48, 43);
arpOffset  = ba.selectn(16, stepIdx, 0, 12, 7, 12, 0, 12, 10, 12, 0, 12, 7, 12, 3, 7, 10, 12);
bassFreq   = ba.midikey2hz(rootNote + arpOffset);
bassEnv    = pulse16 : en.ar(0.003, 0.11);
bass       = (os.sawtooth(bassFreq) * 0.6 + os.square(bassFreq * 0.5) * 0.4)
           : fi.resonlp(1400.0, 2.2, 1.0) * bassEnv * 0.75;

// 4. АТМОСФЕРНЫЙ ПЭД (мгновенная смена аккорда без скольжения si.smoo)
padRoot    = ba.midikey2hz(rootNote + 12);
padFifth   = padRoot * 1.498;
padMinor3  = padRoot * 1.189;
pad        = (os.sawtooth(padRoot) + os.sawtooth(padRoot * 1.004)
            + os.sawtooth(padFifth) + os.sawtooth(padMinor3 * 0.997)) * 0.12
           : fi.lowpass(2, 1600.0);

// Мастер-сборка с плотной сатурацией
track      = (kick + hihat + bass + pad) * 0.85 : ma.tanh;

env        = gate : en.asr(0.01, 1.0, 0.05);
process    = track * env * gain * (0.5 + 0.5 * thrust);
