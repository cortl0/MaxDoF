// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <algorithm>

namespace MaxDoF::Game::UI
{
    struct UiScale
    {
        static constexpr float cReferenceHeight = 1080.0f;
        static constexpr float cBaseMenuFontPx  = 22.0f;
        static constexpr float cBaseHudFontPx   = 38.0f; // Визуально соответствует 22px шрифту ImGui-меню в OGRE Overlay

        static float GetScale(float screenHeightPx) noexcept
        {
            return (screenHeightPx > 0.0f) ? (screenHeightPx / cReferenceHeight) : 1.0f;
        }

        static float GetMenuFontSize(float screenHeightPx) noexcept
        {
            return GetScale(screenHeightPx) * cBaseMenuFontPx;
        }

        static float GetHudFontSize(float screenHeightPx) noexcept
        {
            return std::max(18.0f, GetScale(screenHeightPx) * cBaseHudFontPx);
        }
    };
}
