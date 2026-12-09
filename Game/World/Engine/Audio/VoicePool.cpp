// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "VoicePool.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace MaxDoF::Game::World::Engine::Audio
{
    void VoicePool::Prewarm(const SourceFactory& factory)
    {
        auto allocBatch = [this, &factory](Sounds type, int count, bool withReflections)
        {
            for (int i = 0; i < count; ++i)
            {
                SourceId id = factory(type, withReflections);
                if (id != cInvalidSourceId)
                    mSlots.push_back({id, type, 0.0f, 0.0f, {}});
            }
        };

        allocBatch(Sounds::cLaunch,    32, false);
        allocBatch(Sounds::cExplosion, 16, true);
        allocBatch(Sounds::cBarrel,    12, true);
    }

    float VoicePool::CalculateDurationByDistance(float baseDuration, float distSq)
    {
        const float dist = std::max(1.0f, std::sqrt(distSq));
        float ratio = 1.0f - (std::log(dist) / std::log(cMaxAudibleDist));
        ratio = std::clamp(ratio, 0.0f, 2.5f);
        return std::max(cMaxReflectionDuration, baseDuration * ratio);
    }

    VoicePool::Slot* VoicePool::AcquireSlot(Sounds sound)
    {
        Slot* chosen = nullptr;
        float minTimeLeft = std::numeric_limits<float>::max();

        for (auto& slot : mSlots)
        {
            if (slot.type != sound)
                continue;

            if (slot.timeLeft <= 0.0f && slot.tailTimeLeft <= 0.0f)
                return &slot;

            if (slot.timeLeft < minTimeLeft)
            {
                minTimeLeft = slot.timeLeft;
                chosen = &slot;
            }
        }
        return chosen;
    }

    void VoicePool::AdvanceTimers(float dt, SourcesMap& sources, bool& outSimulatorDirty)
    {
        for (auto& slot : mSlots)
        {
            auto it = sources.find(slot.id);
            if (it == sources.end())
                continue;

            if (slot.timeLeft > 0.0f)
            {
                slot.timeLeft -= dt;
                if (slot.timeLeft <= 0.0f)
                {
                    slot.timeLeft = 0.0f;
                    // Выключаем только Faust-синтез, но оставляем источник в Steam Audio (SetActive остаётся true!),
                    // чтобы reflectionParams.ir оставался валидным на время tailTimeLeft!
                    it->second->SetEmitting(false);

                    if (slot.tailTimeLeft <= 0.0f)
                    {
                        it->second->SetTailActive(false);
                        if (it->second->IsActive())
                        {
                            it->second->SetActive(false);
                            outSimulatorDirty = true;
                        }
                    }
                }
            }
            else if (slot.tailTimeLeft > 0.0f)
            {
                slot.tailTimeLeft -= dt;
                if (slot.tailTimeLeft <= 0.0f)
                {
                    slot.tailTimeLeft = 0.0f;
                    it->second->SetTailActive(false);
                    // Хвост эха полностью затух — теперь можно удалить источник из симулятора
                    if (it->second->IsActive())
                    {
                        it->second->SetActive(false);
                        outSimulatorDirty = true;
                    }
                }
            }
        }
    }

    void VoicePool::UpdateRelativePositions(const AudioVec3& listenerWorldPos, const IPLCoordinateSpace3& listener, SourcesMap& sources)
    {
        constexpr float cMuzzleForwardOffset = 0.7f;

        for (const auto& slot : mSlots)
        {
            if (slot.timeLeft <= 0.0f)
                continue;

            auto it = sources.find(slot.id);
            if (it == sources.end())
                continue;

            if (slot.shipAttached)
            {
                // Звук на борту корабля: всегда впереди головы пилота по вектору listener.ahead
                it->second->SetPosition({
                    listener.ahead.x * cMuzzleForwardOffset,
                    listener.ahead.y * cMuzzleForwardOffset,
                    listener.ahead.z * cMuzzleForwardOffset
                });
            }
            else
            {
                // Звук в мире (взрыв, столкновение): сдвигаем относительно текущей позиции корабля
                it->second->SetPosition({
                    static_cast<float>(slot.worldPos.x - listenerWorldPos.x),
                    static_cast<float>(slot.worldPos.y - listenerWorldPos.y),
                    static_cast<float>(slot.worldPos.z - listenerWorldPos.z)
                });
            }
        }
    }

    bool VoicePool::TriggerEvent(
        Sounds sound,
        const AudioVec3& worldPos,
        const AudioVec3& listenerWorldPos,
        const IPLCoordinateSpace3& listener,
        SourcesMap& sources,
        bool& outSimulatorDirty)
    {
        const bool isShipAttached = (sound == Sounds::cLaunch);
        constexpr float cMuzzleForwardOffset = 0.7f;

        IPLVector3 relPos{};
        float distSq = 0.0f;

        if (isShipAttached)
        {
            relPos = {
                listener.ahead.x * cMuzzleForwardOffset,
                listener.ahead.y * cMuzzleForwardOffset,
                listener.ahead.z * cMuzzleForwardOffset
            };
            distSq = cMuzzleForwardOffset * cMuzzleForwardOffset;
        }
        else
        {
            relPos = {
                static_cast<float>(worldPos.x - listenerWorldPos.x),
                static_cast<float>(worldPos.y - listenerWorldPos.y),
                static_cast<float>(worldPos.z - listenerWorldPos.z)
            };
            distSq = relPos.x * relPos.x + relPos.y * relPos.y + relPos.z * relPos.z;
            if (distSq > cMaxAudibleDistSq)
                return false;
        }

        float duration = 0.5f;
        std::array<std::pair<const char*, float>, 3> params{};
        size_t paramCount = 0;

        switch (sound)
        {
            case Sounds::cBarrel:
                duration = CalculateDurationByDistance(0.5f, distSq);
                params[0] = {"gain", 1.0f};
                params[1] = {"gate", 1.0f};
                paramCount = 2;
                break;
            case Sounds::cExplosion:
                duration = CalculateDurationByDistance(1.5f, distSq);
                params[0] = {"gain", 1.0f};
                params[1] = {"gate", 1.0f};
                paramCount = 2;
                break;
            case Sounds::cLaunch:
                duration = 0.15f;
                params[0] = {"pitch", 3860.0f};
                params[1] = {"gain", 0.25f};
                params[2] = {"gate", 1.0f};
                paramCount = 3;
                break;
            default:
                return false;
        }

        Slot* chosen = AcquireSlot(sound);
        if (!chosen)
            return false;

        auto it = sources.find(chosen->id);
        if (it == sources.end())
            return false;

        it->second->SetActive(false);
        it->second->ResetForReuse();
        for (size_t i = 0; i < paramCount; ++i)
            it->second->SetParam(params[i].first, params[i].second);
        it->second->SetPosition(relPos);
        it->second->SetEmitting(true);
        it->second->SetActive(true);

        chosen->worldPos = worldPos;
        chosen->shipAttached = isShipAttached;
        chosen->timeLeft = duration;
        chosen->tailTimeLeft = (sound != Sounds::cLaunch) ? cMaxReflectionDuration : 0.0f;
        it->second->SetTailActive(chosen->tailTimeLeft > 0.0f);

        outSimulatorDirty = true;
        return true;
    }

    void VoicePool::ResetAll(SourcesMap& sources, bool& outSimulatorDirty)
    {
        for (auto& slot : mSlots)
        {
            slot.timeLeft = 0.0f;
            slot.tailTimeLeft = 0.0f;
            auto it = sources.find(slot.id);
            if (it != sources.end())
            {
            it->second->SetEmitting(false);
                it->second->SetTailActive(false);
                if (it->second->IsActive())
                {
                    it->second->SetActive(false);
                    outSimulatorDirty = true;
                }
            }
        }
    }
}
