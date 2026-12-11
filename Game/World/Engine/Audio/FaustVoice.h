// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>

#include <faust/gui/MapUI.h>
#include "AudioTypes.h"

class dsp;

namespace MaxDoF::Game::World::Engine::Audio
{
    class FaustVoice
    {
    public:
        FaustVoice() = default;
        ~FaustVoice();

        FaustVoice(const FaustVoice&) = delete;
        FaustVoice& operator=(const FaustVoice&) = delete;
        FaustVoice(FaustVoice&&) noexcept = default;
        FaustVoice& operator=(FaustVoice&&) noexcept = default;

        void Init(std::unique_ptr<dsp> faustDsp, int sampleRate);
        bool IsValid() const noexcept { return mDsp != nullptr; }
        float GetDurationSeconds() const noexcept { return mDurationSeconds; }

        void SetParam(const std::string& path, float value);
        void FillRenderParams(std::array<DspParamEntry, cMaxSourceParams>& outParams, int& outNumParams) const;

        void RenderBlock(
            const std::array<DspParamEntry, cMaxSourceParams>& params,
            int numParams,
            uint32_t generation,
            int frameSize,
            float* outBuffer
        );

    private:
        std::unique_ptr<dsp> mDsp;
        MapUI mMapUI;
        std::array<DspParamEntry, cMaxSourceParams> mCachedParams{};
        std::array<std::string, cMaxSourceParams> mParamNames{};
        int mNumParams = 0;
        uint32_t mLastRenderedGen = 0;
        float mDurationSeconds = 0.0f;
    };
}
