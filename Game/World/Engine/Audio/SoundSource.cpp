// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "SoundSource.h"

#include <cmath>

#include <faust/dsp/dsp.h>
#include <faust/gui/MapUI.h>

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
        mMapUI = std::make_unique<MapUI>();
        mIPLContext = ctx;
        mIPLHRTF = hrtf;
        mIPLSimulator = simulator;
        mDsp = std::move(faustDsp);

        mDsp->init(cAudioSampleRate);
        mDsp->buildUserInterface(mMapUI.get());

        // Сохраняем дефолтные значения всех параметров
        numCachedParams = std::min(mMapUI->getParamsCount(), cMaxSourceParams);
        for (int i = 0; i < numCachedParams; ++i)
            m_cachedParams.at(i) = { i, mMapUI->getParamValue(mMapUI->getParamAddress(i)) };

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
        state.tailActive = mTailActive;
        state.params = m_cachedParams;
        state.numParams = numCachedParams;
        state.generation = mGeneration;

        if (isActive || mTailActive)
        {
            auto flags = CalculateFlags(mReflectionsEnabled);
            IPLSimulationOutputs outputs{};
            iplSourceGetOutputs(mIPLSource, flags, &outputs);
            state.directParams = outputs.direct;
            state.reflectionParams = outputs.reflections;
            state.directParams.transmissionType = IPL_TRANSMISSIONTYPE_FREQDEPENDENT;
            state.directParams.flags = static_cast<IPLDirectEffectFlags>
            (
                IPL_DIRECTEFFECTFLAGS_APPLYDISTANCEATTENUATION |
                IPL_DIRECTEFFECTFLAGS_APPLYOCCLUSION |
                IPL_DIRECTEFFECTFLAGS_APPLYTRANSMISSION |
                IPL_DIRECTEFFECTFLAGS_APPLYAIRABSORPTION
            );

            // Считаем расстояние от слушателя до источника
            float dx = position.x - listener.origin.x;
            float dy = position.y - listener.origin.y;
            float dz = position.z - listener.origin.z;
            float dist = std::sqrt(dx * dx + dy * dy + dz * dz);

            if (state.directParams.distanceAttenuation <= 0.0f)
                 state.directParams.distanceAttenuation = 1.0f / std::max(1.0f, dist);


            // Если дистанция почти нулевая, оставляем безопасный вектор направления, чтобы не делить на 0
            if (dist > 1e-4f)
            {
                state.direction = iplCalculateRelativeDirection(
                    mIPLContext, position, listener.origin, listener.ahead, listener.up
                );
            } else {
                state.direction = {0.0f, 0.0f, -1.0f};
            }
        }

        stateBuffer.Write(state);
    }

    void SoundSource::RenderAndMix(IPLAudioBuffer& stereoMixOut, IPLAudioBuffer& ambisonicsMixOut)
    {
        const SourceRenderState& state = stateBuffer.Read();
        if ((!state.active && !state.tailActive) || !mDsp)
                {
            hasSmoothedInit = false;
            return;
        }

        // Если сам звук уже выключен (active == false), но доигрывает хвост эха (tailActive == true):
        // подаём в свёртку тишину (нули), чтобы выгнать остаток реверберации из буфера!
        if (!state.active && state.tailActive)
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

        // Применяем параметры Faust
        for (int i = 0; i < state.numParams; ++i)
        {
            const auto& p = state.params.at(i);
            if (p.paramIndex >= 0)
                mMapUI->setParamValue(mMapUI->getParamAddress(p.paramIndex), p.value);
        }

        if (state.generation != mLastRenderedGen)
        {
            mDsp->instanceClear();
            for (int i = 0; i < state.numParams; ++i)
            {
                std::string addr = mMapUI->getParamAddress(i);
                if (addr.size() >= 4 && addr.compare(addr.size() - 4, 4, "gate") == 0)
                {
                    float targetGate = mMapUI->getParamValue(addr);
                    mMapUI->setParamValue(addr, 0.0f);
                    float dummySample = 0.0f;
                    float* dummyPtr = &dummySample;
                    mDsp->compute(1, nullptr, &dummyPtr);
                    mMapUI->setParamValue(addr, targetGate);
                }
            }
            mLastRenderedGen = state.generation;
        }

        // Синтез Faust
        mDsp->compute(cAudioFrameSize, nullptr, &inPtr);

        // Копируем параметры отражений, полученные из симулятора через TripleBuffer
        if (state.reflectionParams.ir != nullptr)
        {
            IPLReflectionEffectParams reflParams = state.reflectionParams;
            reflParams.type = IPL_REFLECTIONEFFECTTYPE_CONVOLUTION;
            reflParams.numChannels = cAmbisonicsChannels;
            reflParams.irSize = cReflectionIRSize;

            // Сворачиваем моно-звук источника в 9-канальное Ambisonics-поле
            iplReflectionEffectApply(mIPLReflectionEffect, &reflParams, &inBuf, &reflBuf, nullptr);

            // Прибавляем (микшируем) 9 каналов этого источника в общий 9-канальный буфер AudioEngine
            for (int ch = 0; ch < cAmbisonicsChannels; ++ch)
                for (int i = 0; i < cAudioFrameSize; ++i)
                    ambisonicsMixOut.data[ch][i] += reflPtrs[ch][i];
        }

#if(false)
        for (int i = 0; i < cAudioFrameSize; ++i)
            if (!std::isfinite(inPtr[i]))
                inPtr[i] = 0.0f;
#endif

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

        // Смешиваем левый [0] и правый [1] каналы
        for (int i = 0; i < cAudioFrameSize; ++i)
        {
            stereoMixOut.data[0][i] += stereoPtrs[0][i];
            stereoMixOut.data[1][i] += stereoPtrs[1][i];
        }
    }

    void SoundSource::ResetForReuse()
    {
        ++mGeneration;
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

    void SoundSource::SetParam(const std::string& path, float value)
    {
        for (int i = 0; i < numCachedParams; ++i)
        {
            std::string addr = mMapUI->getParamAddress(i);
            if (addr == path || (addr.size() > path.size() &&
                addr.compare(addr.size() - path.size(), path.size(), path) == 0 &&
                addr.at(addr.size() - path.size() - 1) == '/'))
            {
                m_cachedParams.at(i).value = value;
            }
        }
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
        inputs.occlusionRadius = 0.08f;
        inputs.numOcclusionSamples = 8;
        inputs.numTransmissionRays = 2;
        inputs.airAbsorptionModel.type = IPL_AIRABSORPTIONTYPE_DEFAULT;
        iplSourceSetInputs(mIPLSource, inputs.flags, &inputs);
    }
}
