// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

namespace MaxDoF::Game::World::Ships
{
    struct AxisMask
    {
        bool allowMoveX = true;
        bool allowMoveY = true;
        bool allowMoveZ = true;
        bool allowYaw   = true;
        bool allowPitch = true;
        bool allowRoll  = true;

        static constexpr AxisMask StaticLocked() noexcept
        {
            return AxisMask{ false, false, false, false, false, false };
        }

        static constexpr AxisMask OnlyYaw() noexcept
        {
            return AxisMask{ false, false, false, true, false, false };
        }

        static constexpr AxisMask OnlyPitch() noexcept
        {
            return AxisMask{ false, false, false, false, true, false };
        }

        static constexpr AxisMask OnlyRoll() noexcept
        {
            return AxisMask{ false, false, false, false, false, true };
        }

        static constexpr AxisMask FullRotationOnly() noexcept
        {
            return AxisMask{ false, false, false, true, true, true };
        }

        static constexpr AxisMask OnlyMoveZ() noexcept
        {
            return AxisMask{ false, false, true, false, false, false };
        }

        static constexpr AxisMask OnlyMoveX() noexcept
        {
            return AxisMask{ true, false, false, false, false, false };
        }

        static constexpr AxisMask OnlyMoveY() noexcept
        {
            return AxisMask{ false, true, false, false, false, false };
        }

        static constexpr AxisMask FullTranslationOnly() noexcept
        {
            return AxisMask{ true, true, true, false, false, false };
        }

        static constexpr AxisMask FullSixDof() noexcept
        {
            return AxisMask{ true, true, true, true, true, true };
        }
    };
}
