// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstdint>
#include <variant>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

namespace MaxDoF::Common::Types
{
    enum class BuoyColor : uint8_t
    {
        Red    = 0, // Тупик / Опасность
        Blue   = 1, // Я здесь был
        Green  = 2, // Туда!
        Yellow = 3, // Целевой маяк: Артефакт
        Cyan   = 4  // Целевой маяк: Зона выгрузки
    };

    struct BuoyData
    {
        BuoyColor color = BuoyColor::Blue;
        float radius = 0.25f;
        float mass = 5.0f;
        bool attachedToWall = false;
        bool radioEnabled = true;
        float pingTimer = 4.9f;
    };

    struct ArtifactData
    {
        float radius = 0.45f;
        float mass = 150.0f;
        uint32_t value = 100;
        bool attachedToWall = true;
    };

    struct ReceiverData
    {
        float halfExtent = 1.0f;
    };

    using InteractablePayload = std::variant<BuoyData, ArtifactData, ReceiverData>;

    struct Interactable
    {
        JPH::BodyID physId{};
        InteractablePayload payload{};
    };
}
