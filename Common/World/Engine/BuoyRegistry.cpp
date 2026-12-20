// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Common/World/Engine/BuoyRegistry.h"

namespace MaxDoF::Common::World::Engine
{
    void BuoyRegistry::Clear() noexcept
    {
        mRecords.clear();
        mPlayBearingEnabled = true;
        mActiveBearingBuoyNumber.reset();
    }

    uint32_t BuoyRegistry::RegisterBuoy
    (
        const std::string& name,
        Types::BuoyColor color,
        Types::BuoyState initialState,
        float radius,
        float mass
    )
    {
        const uint32_t assignedNumber = static_cast<uint32_t>(mRecords.size() + 1);
        mRecords.push_back(BuoyRecord{
            .number = assignedNumber,
            .name   = name,
            .color  = color,
            .state  = initialState,
            .radius = radius,
            .mass   = mass
        });

        if (assignedNumber == 1 && initialState == Types::BuoyState::Deployed)
            mActiveBearingBuoyNumber = assignedNumber;

        return assignedNumber;
    }

    BuoyRecord* BuoyRegistry::FindByNumber(uint32_t number) noexcept
    {
        if (number == 0 || number > mRecords.size())
            return nullptr;
        return &mRecords[number - 1];
    }

    const BuoyRecord* BuoyRegistry::FindByNumber(uint32_t number) const noexcept
    {
        if (number == 0 || number > mRecords.size())
            return nullptr;
        return &mRecords[number - 1];
    }

    std::optional<uint32_t> BuoyRegistry::FindFirstInHoldNumber() const noexcept
    {
        for (const auto& rec : mRecords)
        {
            if (rec.state == Types::BuoyState::InHold)
                return rec.number;
        }
        return std::nullopt;
    }

    std::optional<uint32_t> BuoyRegistry::GetArmedBuoyNumber() const noexcept
    {
        for (const auto& rec : mRecords)
        {
            if (rec.state == Types::BuoyState::Armed)
                return rec.number;
        }
        return std::nullopt;
    }

    std::size_t BuoyRegistry::CountInHold() const noexcept
    {
        std::size_t count = 0;
        for (const auto& rec : mRecords)
        {
            if (rec.state == Types::BuoyState::InHold)
                ++count;
        }
        return count;
    }

    std::size_t BuoyRegistry::CountDeployed() const noexcept
    {
        std::size_t count = 0;
        for (const auto& rec : mRecords)
        {
            if (rec.state == Types::BuoyState::Deployed)
                ++count;
        }
        return count;
    }

    bool BuoyRegistry::ArmBuoy(uint32_t number) noexcept
    {
        auto* target = FindByNumber(number);
        if (!target || target->state == Types::BuoyState::Deployed)
            return false;

        DisarmToHold();
        target->state = Types::BuoyState::Armed;
        return true;
    }

    void BuoyRegistry::DisarmToHold() noexcept
    {
        for (auto& rec : mRecords)
        {
            if (rec.state == Types::BuoyState::Armed)
                rec.state = Types::BuoyState::InHold;
        }
    }

    void BuoyRegistry::CycleArmedColor() noexcept
    {
        if (const auto armedNum = GetArmedBuoyNumber(); armedNum.has_value())
            CycleColor(armedNum.value());
    }

    void BuoyRegistry::CycleColor(uint32_t number) noexcept
    {
        auto* rec = FindByNumber(number);
        if (!rec || rec->state == Types::BuoyState::Deployed)
            return;
        rec->color = NextColor(rec->color);
    }

    void BuoyRegistry::MarkDeployed(uint32_t number) noexcept
    {
        auto* rec = FindByNumber(number);
        if (!rec)
            return;

        const bool wasEmptyWorld = (CountDeployed() == 0);
        rec->state = Types::BuoyState::Deployed;

        if (wasEmptyWorld)
            mActiveBearingBuoyNumber = number;
    }

    void BuoyRegistry::MarkReturnedToHold(uint32_t number) noexcept
    {
        auto* rec = FindByNumber(number);
        if (!rec)
            return;

        rec->state = Types::BuoyState::InHold;

        if (mActiveBearingBuoyNumber.has_value() && mActiveBearingBuoyNumber.value() == number)
            mActiveBearingBuoyNumber = FindNextDeployedAfter(number);
    }

    void BuoyRegistry::SelectForBearing(uint32_t number) noexcept
    {
        const auto* rec = FindByNumber(number);
        if (rec && rec->state == Types::BuoyState::Deployed)
            mActiveBearingBuoyNumber = number;
    }

    std::optional<uint32_t> BuoyRegistry::FindNextDeployedAfter(uint32_t currentNumber) const noexcept
    {
        const std::size_t total = mRecords.size();
        if (total == 0)
            return std::nullopt;

        for (std::size_t step = 1; step <= total; ++step)
        {
            const std::size_t idx = (static_cast<std::size_t>(currentNumber - 1) + step) % total;
            if (mRecords[idx].state == Types::BuoyState::Deployed)
                return mRecords[idx].number;
        }
        return std::nullopt;
    }

    Types::BuoyColor BuoyRegistry::NextColor(Types::BuoyColor current) noexcept
    {
        using Types::BuoyColor;
        switch (current)
        {
            case BuoyColor::Red:    return BuoyColor::Blue;
            case BuoyColor::Blue:   return BuoyColor::Green;
            case BuoyColor::Green:  return BuoyColor::Yellow;
            case BuoyColor::Yellow: return BuoyColor::Cyan;
            case BuoyColor::Cyan:   return BuoyColor::Red;
        }
        return BuoyColor::Blue;
    }

    const char* BuoyRegistry::ColorToString(Types::BuoyColor color) noexcept
    {
        using Types::BuoyColor;
        switch (color)
        {
            case BuoyColor::Red:    return "Red";
            case BuoyColor::Blue:   return "Blue";
            case BuoyColor::Green:  return "Green";
            case BuoyColor::Yellow: return "Yellow";
            case BuoyColor::Cyan:   return "Cyan";
        }
        return "Blue";
    }
}
