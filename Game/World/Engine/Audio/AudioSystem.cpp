// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "AudioSystem.h"

#include <cmath>
#include <mutex>
#include <vector>

#include "AudioEngine.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    AudioSystem::AudioSystem() = default;

    AudioSystem::~AudioSystem()
    {
        Shutdown();
    }

    void AudioSystem::Initialize(const std::filesystem::path& sofaPath)
    {
        mEngine = std::make_unique<AudioEngine>(sofaPath);
        mEngine->PrewarmPools();
        mEngine->UpdateWorldFrame(0.0f, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f});
        mEngine->Start();
        mEngine->InitPlayerEngine();
    }

    void AudioSystem::Shutdown()
    {
        if (mEngine)
        {
            mEngine->Stop();
            mEngine.reset();
        }
    }

    void AudioSystem::ClearWorld()
    {
        if (!mEngine)
            return;

        mEngine->ResetWorldState();
    }

    void AudioSystem::AddWorldMesh(const Common::Types::MeshData& meshData)
    {
        if (!mEngine)
            return;

        AcousticWorld::Vertices wallVerts;
        wallVerts.reserve(meshData.vertices.size());
        for (const auto& v : meshData.vertices)
        {
            wallVerts.push_back(IPLVector3{
                static_cast<float>(v.x),
                static_cast<float>(v.y),
                static_cast<float>(v.z)
            });
        }

        AcousticWorld::Triangles wallTris;
        wallTris.reserve(meshData.vertexKeys.size() / 3);
        for (std::size_t i = 0; i < meshData.vertexKeys.size(); i += 3)
        {
            IPLTriangle tri{};
            tri.indices[0] = static_cast<IPLint32>(meshData.vertexKeys[i]);
            tri.indices[1] = static_cast<IPLint32>(meshData.vertexKeys[i + 1]);
            tri.indices[2] = static_cast<IPLint32>(meshData.vertexKeys[i + 2]);
            wallTris.push_back(tri);
        }

        mEngine->AddWorldMesh(wallVerts, wallTris);
    }

    void AudioSystem::Update(float dt, const AudioVec3& listenerPos, const AudioQuat& listenerRot)
    {
        if (!mEngine)
            return;

        // Вычисляем векторы forward (-Z) и up (+Y) из кватерниона слушателя
        const float xx = listenerRot.x * listenerRot.x;
        const float yy = listenerRot.y * listenerRot.y;
        const float zz = listenerRot.z * listenerRot.z;
        const float xy = listenerRot.x * listenerRot.y;
        const float xz = listenerRot.x * listenerRot.z;
        const float yz = listenerRot.y * listenerRot.z;
        const float wx = listenerRot.w * listenerRot.x;
        const float wy = listenerRot.w * listenerRot.y;
        const float wz = listenerRot.w * listenerRot.z;

        // Forward = rot * (0, 0, -1)
        const IPLVector3 ahead{
            -2.0f * (xz + wy),
            -2.0f * (yz - wx),
            -(1.0f - 2.0f * (xx + yy))
        };

        // Up = rot * (0, 1, 0)
        const IPLVector3 up{
            2.0f * (xy - wz),
            1.0f - 2.0f * (xx + zz),
            2.0f * (yz + wx)
        };

        mEngine->UpdateWorldFrame(dt, listenerPos, ahead, up);
    }

    void AudioSystem::PlayEvent(Sounds sound, const AudioVec3& worldPos)
    {
        if (!mEngine)
            return;

        mEngine->PlayWorldEvent(sound, worldPos);
    }

    void AudioSystem::SetEngineState(const AudioVec3& localThrustDir, float thrustPower, bool active)
    {
        if (!mEngine)
            return;

        mEngine->SetPlayerEngineState(
            {static_cast<float>(localThrustDir.x), static_cast<float>(localThrustDir.y), static_cast<float>(localThrustDir.z)},
            thrustPower,
            active
        );
    }
}
