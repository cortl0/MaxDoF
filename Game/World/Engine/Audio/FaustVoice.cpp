// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "FaustVoice.h"

#include <algorithm>
#include <faust/dsp/dsp.h>
#include <faust/gui/meta.h>

namespace MaxDoF::Game::World::Engine::Audio
{
    namespace
    {
        struct DurationMeta final : public Meta
        {
            float duration = 0.0f;

            void declare(const char* key, const char* value) override
            {
                if (key && value && std::string(key) == "duration")
                {
                    try
                    {
                        duration = std::max(0.0f, std::stof(value));
                    }
                    catch (...)
                    {
                        duration = 0.0f;
                    }
                }
            }
        };
    }

    FaustVoice::~FaustVoice() = default;

    void FaustVoice::Init(std::unique_ptr<dsp> faustDsp, int sampleRate)
    {
        mDsp = std::move(faustDsp);
        if (!mDsp)
            return;

        DurationMeta meta;
        mDsp->metadata(&meta);
        mDurationSeconds = meta.duration;

        mDsp->init(sampleRate);
        mDsp->buildUserInterface(&mMapUI);

        mNumParams = std::min(mMapUI.getParamsCount(), cMaxSourceParams);
        for (int i = 0; i < mNumParams; ++i)
        {
            mParamNames[i] = mMapUI.getParamAddress(i);
            mCachedParams[i] = { i, mMapUI.getParamValue(mParamNames[i]) };
        }
    }

    void FaustVoice::SetParam(const std::string& path, float value)
    {
        for (int i = 0; i < mNumParams; ++i)
        {
            const std::string& addr = mParamNames[i];
            if (addr == path || (addr.size() > path.size() &&
                addr.compare(addr.size() - path.size(), path.size(), path) == 0 &&
                addr.at(addr.size() - path.size() - 1) == '/'))
            {
                mCachedParams[i].value = value;
            }
        }
    }

    void FaustVoice::FillRenderParams(std::array<DspParamEntry, cMaxSourceParams>& outParams, int& outNumParams) const
    {
        outParams = mCachedParams;
        outNumParams = mNumParams;
    }

    void FaustVoice::RenderBlock(
        const std::array<DspParamEntry, cMaxSourceParams>& params,
        int numParams,
        uint32_t generation,
        int frameSize,
        float* outBuffer)
    {
        if (!mDsp)
            return;

        for (int i = 0; i < numParams; ++i)
        {
            const auto& p = params[i];
            if (p.paramIndex >= 0 && p.paramIndex < mNumParams)
                mMapUI.setParamValue(mParamNames[p.paramIndex], p.value);
        }

        if (generation != mLastRenderedGen)
        {
            mDsp->instanceClear();
            for (int i = 0; i < numParams; ++i)
            {
                if (mParamNames[i].size() >= 4 &&
                    mParamNames[i].compare(mParamNames[i].size() - 4, 4, "gate") == 0)
                {
                    mMapUI.setParamValue(mParamNames[i], 0.0f);
                }
            }
            float dummy = 0.0f;
            float* dummyPtr = &dummy;
            mDsp->compute(1, nullptr, &dummyPtr);

            for (int i = 0; i < numParams; ++i)
            {
                const auto& p = params[i];
                if (p.paramIndex >= 0 && p.paramIndex < mNumParams)
                    mMapUI.setParamValue(mParamNames[p.paramIndex], p.value);
            }
            mLastRenderedGen = generation;
        }

        mDsp->compute(frameSize, nullptr, &outBuffer);
    }
}
