// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

// Элементы управления
gate   = button("engage"); // Открытие/закрытие клапана (1.0 - открыт, 0.0 - закрыт)
thrust = hslider("thrust", 0.5, 0.0, 1.0, 0.01) : si.smoo; // Давление/тяга
gain   = hslider("gain", 0.7, 0.0, 2.0, 0.01) : si.smoo;

// Быстрая огибающая газового клапана:
// 0.008 сек (8 мс) на открытие — мгновенный старт без щелчка
// 0.04 сек (40 мс) на закрытие — короткий "пшик" остаточного газа
valveState = gate : en.asr(0.008, 1.0, 0.04);

// Небольшой начальный импульс давления в момент открытия клапана (пневмоудар)
burst      = gate : ba.impulsify : si.smooth(ba.tau2pole(0.015)) * 2.5;
power      = (valveState + burst * 0.3) * (0.25 + thrust * 0.75);

// 1. Плотный пневматический удар / давление в магистрали (60-110 Гц)
subFreq     = 60.0 + power * 50.0;
subPressure = no.pink_noise : fi.resonlp(subFreq, 2.0, 1.0) : fi.lowpass(2, 140.0) * 1.8;

// 2. Основной поток сжатого газа (низко-средний гул сопла)
lowFlow     = no.pink_noise : fi.lowpass(3, 250.0 + power * 450.0) * 1.5;

// 3. Высокочастотный свист истечения газа под высоким давлением
whistleFreq = 1200.0 + power * 1800.0;
airWhistle  = no.noise : fi.resonbp(whistleFreq, 6.0, 0.25);

// 4. Яркое шипение газовой струи (основной характер маневрового двигателя)
hissLow     = 2000.0 + power * 1000.0;
hissHigh    = 6500.0 + power * 4500.0;
jetHiss     = no.noise : fi.bandpass(2, hissLow, hissHigh) * (0.5 + power * 0.8);

// Сборка: сатурация плотного потока + акцентированное шипение газа
lowEnd      = (subPressure + lowFlow) : ma.tanh;
engineMix   = (lowEnd * 0.9 + airWhistle + jetHiss * 1.35) * valveState;

process     = engineMix : ma.tanh * gain;
