// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "SoundSource.h"

#include <cmath>

#include <faust/dsp/dsp.h>

namespace MaxDoF::Game::World::Engine::Audio
{
    SoundSource::~SoundSource()
    {
        if (mIPLBinauralEffect)
            iplBinauralEffectRelease(&mIPLBinauralEffect);

        if (mIPLDirectEffect)
            iplDirectEffectRelease(&mIPLDirectEffect);

        if (mIPLSource && mIPLSimulator)
        {
            if (mAddedToSimulator)
                iplSourceRemove(mIPLSource, mIPLSimulator);
            iplSourceRelease(&mIPLSource);
        }

        if (mIPLReflectionEffect)
            iplReflectionEffectRelease(&mIPLReflectionEffect);
    }

    IPLSimulationFlags CalculateFlags(bool reflectionsEnabled)
    {
        return reflectionsEnabled
            ? static_cast<IPLSimulationFlags>(IPL_SIMULATIONFLAGS_DIRECT | IPL_SIMULATIONFLAGS_REFLECTIONS)
            : IPL_SIMULATIONFLAGS_DIRECT;
    }

    void SoundSource::Init(IPLContext ctx, IPLHRTF hrtf, IPLSimulator simulator, std::unique_ptr<dsp> faustDsp, bool enableReflections)
    {
        mIPLContext = ctx;
        mIPLHRTF = hrtf;
        mIPLSimulator = simulator;
        mVoice.Init(std::move(faustDsp), cAudioSampleRate);

        faustMem.resize(cAudioFrameSize, 0.0f);
        directMem.resize(cAudioFrameSize, 0.0f);
        stereoMem.resize(cAudioFrameSize * 2, 0.0f);

        inPtr = faustMem.data();
        inBuf = { 1, cAudioFrameSize, &inPtr };

        directPtr = directMem.data();
        directBuf = { 1, cAudioFrameSize, &directPtr };

        stereoPtrs[0] = stereoMem.data();
        stereoPtrs[1] = stereoMem.data() + cAudioFrameSize;
        stereoBuf = { 2, cAudioFrameSize, stereoPtrs };

        IPLAudioSettings audioSettings{ cAudioSampleRate, cAudioFrameSize };

        mReflectionsEnabled = enableReflections;
        if (mReflectionsEnabled)
        {
            reflMem.resize(cAudioFrameSize * cAmbisonicsChannels, 0.0f);
            for (int ch = 0; ch < cAmbisonicsChannels; ++ch)
                reflPtrs[ch] = reflMem.data() + ch * cAudioFrameSize;
            reflBuf = { cAmbisonicsChannels, cAudioFrameSize, reflPtrs };

            IPLReflectionEffectSettings reflSettings{};
            reflSettings.type = IPL_REFLECTIONEFFECTTYPE_CONVOLUTION;
            reflSettings.irSize = cReflectionIRSize;
            reflSettings.numChannels = cAmbisonicsChannels;
            iplReflectionEffectCreate(mIPLContext, &audioSettings, &reflSettings, &mIPLReflectionEffect);
        }

        IPLSourceSettings srcSettings{};
        srcSettings.flags = CalculateFlags(mReflectionsEnabled);

        IPLDirectEffectSettings directSettings{ 1 };
        iplDirectEffectCreate(mIPLContext, &audioSettings, &directSettings, &mIPLDirectEffect);

        IPLBinauralEffectSettings binauralSettings{ mIPLHRTF };
        iplBinauralEffectCreate(mIPLContext, &audioSettings, &binauralSettings, &mIPLBinauralEffect);

        iplSourceCreate(mIPLSimulator, &srcSettings, &mIPLSource);
    }

    void SoundSource::ReadSimulationOutputs(const IPLCoordinateSpace3& listener)
    {
        SourceRenderState state{};
        state.active = isActive;
        state.emitting = mEmitting;
        state.tailActive = mTailActive;
        mVoice.FillRenderParams(state.params, state.numParams);
        state.generation = mGeneration;
        if (isActive || mTailActive)
        {
            const float dx = position.x - listener.origin.x;
            const float dy = position.y - listener.origin.y;
            const float dz = position.z - listener.origin.z;
            const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);

            if (mHasValidSimulation)
            {
                auto flags = CalculateFlags(mReflectionsEnabled);
                IPLSimulationOutputs outputs{};
                iplSourceGetOutputs(mIPLSource, flags, &outputs);
                // std::cout << "===================================================================================" <<
                //     "Direct: atten=" << outputs.direct.distanceAttenuation << " occ=" << outputs.direct.occlusion << " refl_ir=" << outputs.reflections.ir << std::endl;
                state.directParams = outputs.direct;
                state.reflectionParams = outputs.reflections;
            }
            else
            {
                state.directParams.distanceAttenuation = 1.0f / std::max(1.0f, dist);
                state.directParams.occlusion = 1.0f;
                state.directParams.transmission[0] = 1.0f;
                state.directParams.transmission[1] = 1.0f;
                state.directParams.transmission[2] = 1.0f;
                state.directParams.airAbsorption[0] = 1.0f;
                state.directParams.airAbsorption[1] = 1.0f;
                state.directParams.airAbsorption[2] = 1.0f;
            }

            state.directParams.transmissionType = IPL_TRANSMISSIONTYPE_FREQDEPENDENT;
            state.directParams.flags = static_cast<IPLDirectEffectFlags>
            (
                IPL_DIRECTEFFECTFLAGS_APPLYDISTANCEATTENUATION |
                IPL_DIRECTEFFECTFLAGS_APPLYOCCLUSION |
                IPL_DIRECTEFFECTFLAGS_APPLYTRANSMISSION |
                IPL_DIRECTEFFECTFLAGS_APPLYAIRABSORPTION
            );

            if (state.directParams.distanceAttenuation <= 0.0f)
                state.directParams.distanceAttenuation = 1.0f / std::max(1.0f, dist);

            if (dist > 1e-4f)
            {
                state.direction = iplCalculateRelativeDirection(
                    mIPLContext, position, listener.origin, listener.ahead, listener.up
                );
            }
            else
            {
                state.direction = {0.0f, 0.0f, -1.0f};
            }
        }

        stateBuffer.Write(state);
    }

    void SoundSource::RenderAndMix(IPLAudioBuffer& stereoMixOut, IPLAudioBuffer& ambisonicsMixOut)
    {
        const SourceRenderState& state = stateBuffer.ReadCopy();
        if ((!state.emitting && !state.tailActive) || !mVoice.IsValid())
        {
            hasSmoothedInit = false;
            return;
        }

        if (!state.emitting && state.tailActive)
        {
            if (mIPLReflectionEffect != nullptr && state.reflectionParams.ir != nullptr)
            {
                std::fill(faustMem.begin(), faustMem.end(), 0.0f);
                IPLReflectionEffectParams reflParams = state.reflectionParams;
                reflParams.type = IPL_REFLECTIONEFFECTTYPE_CONVOLUTION;
                reflParams.numChannels = cAmbisonicsChannels;
                reflParams.irSize = cReflectionIRSize;

                iplReflectionEffectApply(mIPLReflectionEffect, &reflParams, &inBuf, &reflBuf, nullptr);

                for (int ch = 0; ch < cAmbisonicsChannels; ++ch)
                    for (int i = 0; i < cAudioFrameSize; ++i)
                        ambisonicsMixOut.data[ch][i] += reflPtrs[ch][i];
            }
            return;
        }

        if (!hasSmoothedInit)
        {
            smoothedDir = state.direction;
            smoothedAtten = state.directParams.distanceAttenuation;
            smoothedOcc = state.directParams.occlusion;

            for (int band = 0; band < 3; ++band)
            {
                smoothedTrans[band] = state.directParams.transmission[band];
                smoothedAir[band] = state.directParams.airAbsorption[band];
            }

            smoothedBlend = state.spatialBlend;
            hasSmoothedInit = true;
        }

        constexpr float alpha = 0.45f;
        smoothedDir.x += (state.direction.x - smoothedDir.x) * alpha;
        smoothedDir.y += (state.direction.y - smoothedDir.y) * alpha;
        smoothedDir.z += (state.direction.z - smoothedDir.z) * alpha;

        float len = std::sqrt
        (
            smoothedDir.x * smoothedDir.x +
            smoothedDir.y * smoothedDir.y +
            smoothedDir.z * smoothedDir.z
        );

        if (len > 1e-5f)
        {
            smoothedDir.x /= len;
            smoothedDir.y /= len;
            smoothedDir.z /= len;
        }
        else
        {
            smoothedDir = {0.0f, 0.0f, -1.0f};
        }

        smoothedAtten += (state.directParams.distanceAttenuation - smoothedAtten) * alpha;
        smoothedOcc   += (state.directParams.occlusion - smoothedOcc) * alpha;
        smoothedBlend += (state.spatialBlend - smoothedBlend) * alpha;

        IPLDirectEffectParams smoothDirect = state.directParams;
        smoothDirect.distanceAttenuation = smoothedAtten;
        smoothDirect.occlusion = smoothedOcc;

        // Синтез Faust через FaustVoice
        mVoice.RenderBlock(state.params, state.numParams, state.generation, cAudioFrameSize, inPtr);

        // Копируем параметры отражений, полученные из симулятора через TripleBuffer
        if (state.reflectionParams.ir != nullptr)
        {
            IPLReflectionEffectParams reflParams = state.reflectionParams;
            reflParams.type = IPL_REFLECTIONEFFECTTYPE_CONVOLUTION;
            reflParams.numChannels = cAmbisonicsChannels;
            reflParams.irSize = cReflectionIRSize;

            iplReflectionEffectApply(mIPLReflectionEffect, &reflParams, &inBuf, &reflBuf, nullptr);

            for (int ch = 0; ch < cAmbisonicsChannels; ++ch)
                for (int i = 0; i < cAudioFrameSize; ++i)
                    ambisonicsMixOut.data[ch][i] += reflPtrs[ch][i];
        }

        for (int band = 0; band < 3; ++band)
        {
            smoothedTrans[band] += (state.directParams.transmission[band] - smoothedTrans[band]) * alpha;
            smoothDirect.transmission[band] = smoothedTrans[band];

            smoothedAir[band] += (state.directParams.airAbsorption[band] - smoothedAir[band]) * alpha;
            smoothDirect.airAbsorption[band] = smoothedAir[band];
        }

        // Direct эффект
        iplDirectEffectApply(mIPLDirectEffect, &smoothDirect, &inBuf, &directBuf);

        IPLBinauralEffectParams binParams{};
        binParams.direction = smoothedDir;
        binParams.interpolation = IPL_HRTFINTERPOLATION_BILINEAR;
        binParams.spatialBlend = smoothedBlend;
        binParams.hrtf = mIPLHRTF;

        iplBinauralEffectApply(mIPLBinauralEffect, &binParams, &directBuf, &stereoBuf);

        for (int i = 0; i < cAudioFrameSize; ++i)
        {
            stereoMixOut.data[0][i] += stereoPtrs[0][i];
            stereoMixOut.data[1][i] += stereoPtrs[1][i];
        }
    }

    void SoundSource::ResetForReuse()
    {
        ++mGeneration;
        mHasValidSimulation = false;
        if (mIPLDirectEffect)
            iplDirectEffectReset(mIPLDirectEffect);
        if (mIPLReflectionEffect)
            iplReflectionEffectReset(mIPLReflectionEffect);
        hasSmoothedInit = false;
    }

    void SoundSource::SetActive(bool active)
    {
        if (active == isActive)
            return;

        if (active)
        {
            if (mIPLSource && mIPLSimulator && !mAddedToSimulator)
            {
                iplSourceAdd(mIPLSource, mIPLSimulator);
                mAddedToSimulator = true;
            }
        }
        else
        {
            if (mIPLSource && mIPLSimulator && mAddedToSimulator)
            {
                iplSourceRemove(mIPLSource, mIPLSimulator);
                mAddedToSimulator = false;
            }
        }

        isActive = active;
    }

    void SoundSource::SetSimulationInputs()
    {
        if (!isActive)
            return;

        IPLSimulationInputs inputs{};
        auto flags = CalculateFlags(mReflectionsEnabled);
        inputs.flags = flags;
        inputs.directFlags = static_cast<IPLDirectSimulationFlags>(
            IPL_DIRECTSIMULATIONFLAGS_DISTANCEATTENUATION |
            IPL_DIRECTSIMULATIONFLAGS_OCCLUSION |
            IPL_DIRECTSIMULATIONFLAGS_TRANSMISSION |
            IPL_DIRECTSIMULATIONFLAGS_AIRABSORPTION
        );
        inputs.source.origin = position;
        inputs.source.ahead = {0.0f, 0.0f, -1.0f};
        inputs.source.up = {0.0f, 1.0f, 0.0f};
        inputs.source.right = {1.0f, 0.0f, 0.0f};

        inputs.distanceAttenuationModel.type = IPL_DISTANCEATTENUATIONTYPE_INVERSEDISTANCE;
        inputs.distanceAttenuationModel.minDistance = 1.0f;

        inputs.occlusionType = IPL_OCCLUSIONTYPE_VOLUMETRIC;
        inputs.occlusionRadius = 0.01f;
        inputs.numOcclusionSamples = 8;
        inputs.numTransmissionRays = 2;
        inputs.airAbsorptionModel.type = IPL_AIRABSORPTIONTYPE_DEFAULT;
        iplSourceSetInputs(mIPLSource, inputs.flags, &inputs);
        mHasValidSimulation = true;
    }
}
