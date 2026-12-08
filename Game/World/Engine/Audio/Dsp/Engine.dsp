// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

import("stdfaust.lib");

gate   = button("engage");
thrust = hslider("thrust", 0.5, 0.0, 1.0, 0.01) : si.smoo;
gain   = hslider("gain", 0.7, 0.0, 2.0, 0.01) : si.smoo;

// 1. Ультрабыстрая огибающая клапана:
// 2 мс на открытие (мгновенный старт струи)
// 12 мс на закрытие (резкая отсечка потока — остальное доиграет эхо уровня)
valveState = gate : en.asr(0.002, 1.0, 0.012);

// 2. Механический щелчок соленоида и удар первой порции газа (длительность ~5 мс)
// Дает Steam Audio четкий транзиент для расчета расстояния и первых отражений
clickEnv   = gate : en.ar(0.0003, 0.005);
valveClick = (no.noise : fi.bandpass(2, 1500.0, 5000.0)) * clickEnv * 1.4;

// Короткий скачок давления в магистрали при открытии (сжат с 15 мс до 6 мс)
burst      = gate : ba.impulsify : si.smooth(ba.tau2pole(0.006)) * 2.8;
power      = (valveState + burst * 0.35) * (0.25 + thrust * 0.75);

// 3. Плотный пневматический удар / давление в магистрали (60-110 Гц)
subFreq     = 60.0 + power * 50.0;
subPressure = no.pink_noise : fi.resonlp(subFreq, 2.0, 1.0) : fi.lowpass(2, 140.0) * 1.8;

// 4. Основной поток сжатого газа (низко-средний гул сопла)
lowFlow     = no.pink_noise : fi.lowpass(3, 250.0 + power * 450.0) * 1.5;

// 5. Высокочастотный свист истечения газа
whistleFreq = 1200.0 + power * 1800.0;
airWhistle  = no.noise : fi.resonbp(whistleFreq, 6.0, 0.25);

// 6. Яркое шипение газовой струи (поднята верхняя граница ВЧ, чтобы Steam Audio мог честно резать их с расстоянием)
hissLow     = 2000.0 + power * 1000.0;
hissHigh    = 8000.0 + power * 6000.0; // Было 6500 + 4500
jetHiss     = no.noise : fi.bandpass(2, hissLow, hissHigh) * (0.5 + power * 0.8);

// Сборка: добавляем сухой щелчок клапана поверх потока
lowEnd      = (subPressure + lowFlow) : ma.tanh;
engineMix   = (lowEnd * 0.9 + airWhistle + jetHiss * 1.35) * valveState + valveClick * (0.4 + thrust * 0.6);

process     = engineMix : ma.tanh * gain;
