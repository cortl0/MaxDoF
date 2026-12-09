// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <filesystem>
#include <optional>
#include <vector>

#include "AudioExport.h"
#include "AudioTypes.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    struct DynamicMesh
    {
        IPLScene subScene = nullptr;
        IPLStaticMesh staticMesh = nullptr;
        IPLInstancedMesh instancedMesh = nullptr;
    };

    class MAXDOF_AUDIO_API AcousticWorld
    {
        IPLint32 cMaxNumRays = 256;
    public:
        using Vertices = std::vector<IPLVector3>;
        using Triangles = std::vector<IPLTriangle>;

        AcousticWorld();
        AcousticWorld(const std::filesystem::path &sofaPath);
        ~AcousticWorld();

        AcousticWorld(const AcousticWorld&) = delete;
        AcousticWorld& operator=(const AcousticWorld&) = delete;

        int AddDynamicMesh(
            const Vertices&,
            const Triangles&,
            const IPLMaterial& material,
            const IPLMatrix4x4& initialTransform
        );

        void AddStaticMesh(
            const Vertices&,
            const Triangles&,
            const IPLMaterial& material
        );

        IPLContext GetContext() const { return mIPLContext; }
        IPLHRTF& GetHRTF() { return mIPLHRTF; }
        IPLSimulator GetSimulator() const { return mIPLSimulator; }

        // Также можно разрешить менять HRTF на лету после создания:
        bool LoadSofaFile(const std::optional<std::filesystem::path>& sofaPath = std::nullopt);

        IPLMatrix4x4 MakeIPLTransform(
            float px, float py, float pz,
            float qx, float qy, float qz, float qw,
            float sx = 1.0f, float sy = 1.0f, float sz = 1.0f
        ) const;

        void ReleaseAllMeshes();
        void RunDirectSimulation(const IPLCoordinateSpace3& listener, bool needCommit);
        void UpdateDynamicMeshTransform(int meshId, const IPLMatrix4x4& transform);

    private:
        using IPLStaticMeshes = std::vector<IPLStaticMesh>;
        using DynamicMeshes = std::vector<DynamicMesh>;

        IPLContext mIPLContext = nullptr;
        IPLHRTF mIPLHRTF = nullptr;

        IPLEmbreeDevice mIPLEmbreeDevice = nullptr;
        IPLSceneType mActiveSceneType = IPL_SCENETYPE_DEFAULT;

    public:
    // TODO
        IPLScene mIPLScene = nullptr;
        IPLSimulator mIPLSimulator = nullptr;
        IPLStaticMeshes mIPLStaticMeshes;
        DynamicMeshes mDynamicMeshes;
        IPLAudioSettings audioSettings;
    };
}