// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "AudioExport.h"
#include "AudioTypes.h"
#include "FaustVoice.h"

class dsp;

namespace MaxDoF::Game::World::Engine::Audio
{
    class MAXDOF_AUDIO_API SoundSource
    {
    public:
        SoundSource() = default;
        ~SoundSource();

        SoundSource(const SoundSource&) = delete;
        SoundSource& operator=(const SoundSource&) = delete;

        bool GetTailActive() const { return mTailActive; }
        IPLVector3 GetPosition() const { return position; }
        void Init
        (
            IPLContext ctx,
            IPLHRTF hrtf,
            IPLSimulator simulator,
            std::unique_ptr<dsp> faustDsp,
            bool enableReflections = true
        );
        bool IsActive() const { return isActive; }
        void ReadSimulationOutputs(const IPLCoordinateSpace3& listener);
        void RenderAndMix(IPLAudioBuffer& stereoMixOut, IPLAudioBuffer& ambisonicsMixOut);
        void ResetForReuse();
        void SetActive(bool active);
        void SetEmitting(bool emitting) { mEmitting = emitting; }
        void SetTailActive(bool tailActive) { mTailActive = tailActive; }
        void SetParam(const std::string& path, float value) { mVoice.SetParam(path, value); }
        void SetPosition(IPLVector3 pos) { position = pos; }
        void SetSimulationInputs();

    private:
        FaustVoice mVoice;

        bool mAddedToSimulator = false;
        bool mHasValidSimulation = false;
        float smoothedBlend = 1.0f;
        bool mReflectionsEnabled = true;
        IPLVector3 smoothedDir{0.0f, 0.0f, -1.0f};
        float smoothedAtten = 1.0f;
        float smoothedOcc = 1.0f;
        float smoothedTrans[3]{0.0f, 0.0f, 0.0f};
        bool hasSmoothedInit = false;
        uint32_t mGeneration = 0;
        IPLContext mIPLContext = nullptr;
        IPLHRTF mIPLHRTF = nullptr;
        IPLSimulator mIPLSimulator = nullptr;
        IPLSource mIPLSource = nullptr;
        IPLDirectEffect mIPLDirectEffect = nullptr;
        IPLBinauralEffect mIPLBinauralEffect = nullptr;

        IPLVector3 position{0.0f, 0.0f, 0.0f};
        bool isActive = false;
        bool mEmitting = false;
        bool mTailActive = false;
        TripleBuffer<SourceRenderState> stateBuffer;

        std::vector<float> faustMem;
        std::vector<float> directMem;
        std::vector<float> stereoMem;

        float* inPtr = nullptr;
        float* directPtr = nullptr;
        float* stereoPtrs[2]{nullptr, nullptr};

        IPLAudioBuffer inBuf{};
        IPLAudioBuffer directBuf{};
        IPLAudioBuffer stereoBuf{};

        IPLReflectionEffect mIPLReflectionEffect = nullptr;
        std::vector<float> reflMem;
        float* reflPtrs[cAmbisonicsChannels]{};
        IPLAudioBuffer reflBuf{};
        float smoothedAir[3]{1.0f, 1.0f, 1.0f};
    };
}
