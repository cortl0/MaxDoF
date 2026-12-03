// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#if defined(_WIN32) || defined(__CYGWIN__)
    #ifdef MAXDOF_AUDIO_EXPORTS
        #define MAXDOF_AUDIO_API __declspec(dllexport)
    #else
        #define MAXDOF_AUDIO_API __declspec(dllimport)
    #endif
#else
    #define MAXDOF_AUDIO_API __attribute__((visibility("default")))
#endif
