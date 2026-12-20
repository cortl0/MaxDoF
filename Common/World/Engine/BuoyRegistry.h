// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Common/Types/Interactable.h"

namespace MaxDoF::Common::World::Engine
{
    struct BuoyRecord
    {
        uint32_t number = 0;
        std::string name{};
        Types::BuoyColor color = Types::BuoyColor::Blue;
        Types::BuoyState state = Types::BuoyState::InHold;
        float radius = 0.25f;
        float mass = 5.0f;
    };

    class BuoyRegistry
    {
    public:
        void Clear() noexcept;

        uint32_t RegisterBuoy
        (
            const std::string& name,
            Types::BuoyColor color,
            Types::BuoyState initialState,
            float radius = 0.25f,
            float mass = 5.0f
        );

        std::size_t GetTotalCount() const noexcept { return mRecords.size(); }
        BuoyRecord* FindByNumber(uint32_t number) noexcept;
        const BuoyRecord* FindByNumber(uint32_t number) const noexcept;

        std::optional<uint32_t> FindFirstInHoldNumber() const noexcept;
        std::optional<uint32_t> GetArmedBuoyNumber() const noexcept;
        std::size_t CountInHold() const noexcept;
        std::size_t CountDeployed() const noexcept;

        bool ArmBuoy(uint32_t number) noexcept;
        void DisarmToHold() noexcept;
        void CycleArmedColor() noexcept;
        void CycleColor(uint32_t number) noexcept;

        void MarkDeployed(uint32_t number) noexcept;
        void MarkReturnedToHold(uint32_t number) noexcept;

        bool IsPlayBearingEnabled() const noexcept { return mPlayBearingEnabled; }
        void SetPlayBearingEnabled(bool enabled) noexcept { mPlayBearingEnabled = enabled; }

        std::optional<uint32_t> GetActiveBearingBuoyNumber() const noexcept { return mActiveBearingBuoyNumber; }
        void SelectForBearing(uint32_t number) noexcept;

        static Types::BuoyColor NextColor(Types::BuoyColor current) noexcept;
        static const char* ColorToString(Types::BuoyColor color) noexcept;

    private:
        std::optional<uint32_t> FindNextDeployedAfter(uint32_t currentNumber) const noexcept;

        std::vector<BuoyRecord> mRecords;
        bool mPlayBearingEnabled{ true };
        std::optional<uint32_t> mActiveBearingBuoyNumber{};
    };
}
