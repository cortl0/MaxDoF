// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <functional>
#include <unordered_map>
#include <vector>

#include "AudioSystem.h"
#include "AudioTypes.h"
#include "Sounds.h"
#include "SoundSource.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    class VoicePool
    {
    public:
        using SourcesMap = std::unordered_map<SourceId, std::unique_ptr<SoundSource>>;
        using SourceFactory = std::function<SourceId(Sounds type, bool withReflections)>;

        static constexpr float cMaxAudibleDist = 1000.0f;
        static constexpr float cMaxAudibleDistSq = cMaxAudibleDist * cMaxAudibleDist;

        void Prewarm(const SourceFactory& factory);
        void AdvanceTimers(float dt, SourcesMap& sources, bool& outSimulatorDirty);
        void UpdateRelativePositions(const AudioVec3& listenerWorldPos, const IPLCoordinateSpace3& listener, SourcesMap&);
        bool TriggerEvent(
            Sounds sound,
            const AudioVec3& worldPos,
            const AudioVec3& listenerWorldPos,
            const IPLCoordinateSpace3& listener,
            SourcesMap& sources,
            bool& outSimulatorDirty
        );
        void ResetAll(SourcesMap& sources, bool& outSimulatorDirty);

    private:
        struct Slot
        {
            SourceId id = cInvalidSourceId;
            Sounds type = Sounds::cUndefined;
            float timeLeft = 0.0f;
            float tailTimeLeft = 0.0f;
            AudioVec3 worldPos{};
            bool shipAttached = false;
        };

        static float CalculateDurationByDistance(float baseDuration, float distSq);
        Slot* AcquireSlot(Sounds sound);

        std::vector<Slot> mSlots;
    };
}
