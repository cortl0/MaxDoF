// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstdint>
#include <string>
#include <variant>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

namespace MaxDoF::Common::Types
{
    enum class BuoyColor : uint8_t
    {
        Red    = 0,
        Blue   = 1,
        Green  = 2,
        Yellow = 3,
        Cyan   = 4
    };

    enum class BuoyState : uint8_t
    {
        InHold   = 0,
        Armed    = 1,
        Deployed = 2
    };

    struct BuoyData
    {
        uint32_t buoyNumber = 0;
        BuoyColor color = BuoyColor::Blue;
        float radius = 0.25f;
        float mass = 5.0f;
        bool attachedToWall = false;
        float pingTimer = 4.9f;
    };

    struct ArtifactData
    {
        float radius = 0.45f;
        float mass = 150.0f;
        uint32_t value = 100;
        bool attachedToWall = true;
    };

    struct MedkitData
    {
        float radius = 0.35f;
        float healPercent = 0.5f;
    };

    struct ReceiverData
    {
        float halfExtent = 1.0f;
    };

    using InteractablePayload = std::variant<BuoyData, ArtifactData, MedkitData, ReceiverData>;

    struct Interactable
    {
        JPH::BodyID physId{};
        InteractablePayload payload{};
    };
}
