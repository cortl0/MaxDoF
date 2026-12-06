// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "AcousticWorld.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    AcousticWorld::AcousticWorld()
        : AcousticWorld(std::filesystem::path{})
    {
    }

    AcousticWorld::AcousticWorld(const std::filesystem::path& sofaPath)
    {
        IPLContextSettings ctxSettings{};
        ctxSettings.version = STEAMAUDIO_VERSION;
        iplContextCreate(&ctxSettings, &mIPLContext);

        // Инициализируем Embree (с автоматическим откатом на DEFAULT, если что-то пойдет не так)
        IPLEmbreeDeviceSettings embreeSettings{};
        if (iplEmbreeDeviceCreate(mIPLContext, &embreeSettings, &mIPLEmbreeDevice) == IPL_STATUS_SUCCESS)
        {
            mActiveSceneType = IPL_SCENETYPE_EMBREE;
        }

        audioSettings = IPLAudioSettings{cAudioSampleRate, cAudioFrameSize};
        LoadSofaFile(sofaPath);
        IPLSceneSettings sceneSettings{};
        sceneSettings.type = mActiveSceneType;
        sceneSettings.embreeDevice = mIPLEmbreeDevice;
        iplSceneCreate(mIPLContext, &sceneSettings, &mIPLScene);

        IPLSimulationSettings simSettings{};
        simSettings.flags = static_cast<IPLSimulationFlags>(
            IPL_SIMULATIONFLAGS_DIRECT |
            IPL_SIMULATIONFLAGS_REFLECTIONS
        );
        simSettings.reflectionType = IPL_REFLECTIONEFFECTTYPE_CONVOLUTION;
        // simSettings.reflectionType = IPL_REFLECTIONEFFECTTYPE_HYBRID;
        simSettings.sceneType = mActiveSceneType;
        simSettings.maxNumOcclusionSamples = 16;
        simSettings.maxNumRays = cMaxNumRays;
        simSettings.numDiffuseSamples = 32;
        simSettings.maxDuration = cMaxReflectionDuration;
        simSettings.maxOrder = cAmbisonicsOrder;
        simSettings.maxNumSources = 96;
        simSettings.numThreads = 4;
        simSettings.samplingRate = cAudioSampleRate;
        simSettings.frameSize = cAudioFrameSize;
        iplSimulatorCreate(mIPLContext, &simSettings, &mIPLSimulator);
        iplSimulatorSetScene(mIPLSimulator, mIPLScene);
    }

    AcousticWorld::~AcousticWorld()
    {
        ReleaseAllMeshes();
        if (mIPLSimulator) iplSimulatorRelease(&mIPLSimulator);
        if (mIPLScene) iplSceneRelease(&mIPLScene);
        if (mIPLEmbreeDevice) iplEmbreeDeviceRelease(&mIPLEmbreeDevice);
        if (mIPLHRTF) iplHRTFRelease(&mIPLHRTF);
        if (mIPLContext) iplContextRelease(&mIPLContext);
    }

    int AcousticWorld::AddDynamicMesh(const Vertices& vertices,
                                    const Triangles& triangles,
                                    const IPLMaterial& material,
                                    const IPLMatrix4x4& initialTransform)
    {
        DynamicMesh dyn{};

        // 1. Создаем отдельную локальную сцену для этого объекта
        IPLSceneSettings subSceneSettings{};
        subSceneSettings.type = mActiveSceneType;
        subSceneSettings.embreeDevice = mIPLEmbreeDevice;
        iplSceneCreate(mIPLContext, &subSceneSettings, &dyn.subScene);

        // 2. Кладем меш в локальную сцену
        IPLStaticMeshSettings meshSettings{};
        meshSettings.numVertices = static_cast<IPLint32>(vertices.size());
        meshSettings.numTriangles = static_cast<IPLint32>(triangles.size());
        meshSettings.numMaterials = 1;
        meshSettings.vertices = const_cast<IPLVector3*>(vertices.data());
        meshSettings.triangles = const_cast<IPLTriangle*>(triangles.data());
        std::vector<IPLint32> matIndices(triangles.size(), 0);
        meshSettings.materialIndices = matIndices.data();
        meshSettings.materials = const_cast<IPLMaterial*>(&material);

        iplStaticMeshCreate(dyn.subScene, &meshSettings, &dyn.staticMesh);
        iplStaticMeshAdd(dyn.staticMesh, dyn.subScene);
        iplSceneCommit(dyn.subScene);

        // 3. Создаем инстанс в основной сцене с матрицей трансформации
        IPLInstancedMeshSettings instSettings{};
        instSettings.subScene = dyn.subScene;
        instSettings.transform = initialTransform;

        iplInstancedMeshCreate(mIPLScene, &instSettings, &dyn.instancedMesh);
        iplInstancedMeshAdd(dyn.instancedMesh, mIPLScene);

        mDynamicMeshes.push_back(dyn);
        return static_cast<int>(mDynamicMeshes.size() - 1);
    }

    void AcousticWorld::AddStaticMesh(
        const Vertices& vertices,
        const Triangles& triangles,
        const IPLMaterial& material
    )
    {
        IPLStaticMeshSettings meshSettings{};
        meshSettings.numVertices = static_cast<IPLint32>(vertices.size());
        meshSettings.numTriangles = static_cast<IPLint32>(triangles.size());
        meshSettings.numMaterials = 1;
        meshSettings.vertices = const_cast<IPLVector3*>(vertices.data());
        meshSettings.triangles = const_cast<IPLTriangle*>(triangles.data());

        std::vector<IPLint32> matIndices(triangles.size(), 0);
        meshSettings.materialIndices = matIndices.data();
        meshSettings.materials = const_cast<IPLMaterial*>(&material);

        IPLStaticMesh mesh = nullptr;
        if (iplStaticMeshCreate(mIPLScene, &meshSettings, &mesh) == IPL_STATUS_SUCCESS)
        {
            iplStaticMeshAdd(mesh, mIPLScene);
            mIPLStaticMeshes.push_back(mesh);
        }
    }

    bool AcousticWorld::LoadSofaFile(const std::optional<std::filesystem::path>& sofaPath)
    {
        if (mIPLHRTF)
        {
            iplHRTFRelease(&mIPLHRTF);
            mIPLHRTF = nullptr;
        }

        if (sofaPath.has_value() && !sofaPath->empty())
        {
            auto pathStr = sofaPath->u8string();
            IPLHRTFSettings hrtfSettings{};
            hrtfSettings.type = IPL_HRTFTYPE_SOFA;
            hrtfSettings.sofaFileName = reinterpret_cast<const char*>(pathStr.c_str());
            hrtfSettings.volume = 1.0f;
            hrtfSettings.normType = IPL_HRTFNORMTYPE_RMS;
            IPLerror status = iplHRTFCreate(mIPLContext, &audioSettings, &hrtfSettings, &mIPLHRTF);

            if (status == IPL_STATUS_SUCCESS)
                return true;
        }

        // Стандартный KEMAR HRTF (используется по умолчанию или как откат при ошибке SOFA)
        IPLHRTFSettings defaultSettings{};
        defaultSettings.type = IPL_HRTFTYPE_DEFAULT;
        defaultSettings.volume = 1.0f;
        defaultSettings.normType = IPL_HRTFNORMTYPE_NONE;

        IPLerror status = iplHRTFCreate(mIPLContext, &audioSettings, &defaultSettings, &mIPLHRTF);
        return (status == IPL_STATUS_SUCCESS);
    }

    IPLMatrix4x4 AcousticWorld::MakeIPLTransform(
        float px, float py, float pz,
        float qx, float qy, float qz, float qw,
        float sx, float sy, float sz
    ) const
    {
        // Предварительные произведения компонент кватерниона
        float xx = qx * qx;
        float yy = qy * qy;
        float zz = qz * qz;
        float xy = qx * qy;
        float xz = qx * qz;
        float yz = qy * qz;
        float wx = qw * qx;
        float wy = qw * qy;
        float wz = qw * qz;

        IPLMatrix4x4 m{};
        float* e = &m.elements[0][0]; // Плоский указатель на 16 элементов (Row-Major)

        // Строка 0 (ось X с учетом масштаба sx)
        *(e + 0)  = (1.0f - 2.0f * (yy + zz)) * sx;
        *(e + 1)  = (2.0f * (xy - wz))        * sy;
        *(e + 2)  = (2.0f * (xz + wy))        * sz;
        *(e + 3)  = px; // Перенос по X

        // Строка 1 (ось Y с учетом масштаба sy)
        *(e + 4)  = (2.0f * (xy + wz))        * sx;
        *(e + 5)  = (1.0f - 2.0f * (xx + zz)) * sy;
        *(e + 6)  = (2.0f * (yz - wx))        * sz;
        *(e + 7)  = py; // Перенос по Y

        // Строка 2 (ось Z с учетом масштаба sz)
        *(e + 8)  = (2.0f * (xz - wy))        * sx;
        *(e + 9)  = (2.0f * (yz + wx))        * sy;
        *(e + 10) = (1.0f - 2.0f * (xx + yy)) * sz;
        *(e + 11) = pz; // Перенос по Z

        // Строка 3 (однородные координаты)
        *(e + 12) = 0.0f;
        *(e + 13) = 0.0f;
        *(e + 14) = 0.0f;
        *(e + 15) = 1.0f;

        return m;
    }

    void AcousticWorld::ReleaseAllMeshes()
    {
        for (auto& mesh : mIPLStaticMeshes)
            if (mesh)
            {
                iplStaticMeshRemove(mesh, mIPLScene);
                iplStaticMeshRelease(&mesh);
            }

        mIPLStaticMeshes.clear();

        for (auto& dyn : mDynamicMeshes)
        {
            if (dyn.instancedMesh)
            {
                iplInstancedMeshRemove(dyn.instancedMesh, mIPLScene);
                iplInstancedMeshRelease(&dyn.instancedMesh);
            }

            if (dyn.staticMesh)
            {
                if (dyn.subScene)
                    iplStaticMeshRemove(dyn.staticMesh, dyn.subScene);

                iplStaticMeshRelease(&dyn.staticMesh);
            }

            if (dyn.subScene)
                iplSceneRelease(&dyn.subScene);
        }
        mDynamicMeshes.clear();

        // Пересоздаем mIPLScene, чтобы изменился указатель IPLScene,
        // иначе iplSimulatorSetScene внутри Steam Audio игнорирует повторную привязку той же сцены!
        if (mIPLScene)
        {
            iplSceneRelease(&mIPLScene);
            mIPLScene = nullptr;
        }

        if (mIPLContext)
        {
            IPLSceneSettings sceneSettings{};
            sceneSettings.type = mActiveSceneType;
            sceneSettings.embreeDevice = mIPLEmbreeDevice;
            iplSceneCreate(mIPLContext, &sceneSettings, &mIPLScene);

            if (mIPLSimulator)
                iplSimulatorSetScene(mIPLSimulator, mIPLScene);
        }
    }

    void AcousticWorld::RunDirectSimulation(const IPLCoordinateSpace3& listener, bool needCommit)
    {
        if (mIPLScene)
            iplSceneCommit(mIPLScene);

        if(needCommit)
        {
            if (mIPLSimulator)
            {
                iplSimulatorSetScene(mIPLSimulator, mIPLScene);
                iplSimulatorCommit(mIPLSimulator);
            }
        }

        IPLSimulationSharedInputs sharedInputs{};
        sharedInputs.listener = listener;
        sharedInputs.numRays = cMaxNumRays;
        sharedInputs.numBounces = 6;
        sharedInputs.duration = cMaxReflectionDuration;
        sharedInputs.order = cAmbisonicsOrder;
        sharedInputs.irradianceMinDistance = 0.0f;

        auto flags = static_cast<IPLSimulationFlags>(
            IPL_SIMULATIONFLAGS_DIRECT |
            IPL_SIMULATIONFLAGS_REFLECTIONS
        );

        iplSimulatorSetSharedInputs(mIPLSimulator, flags, &sharedInputs);
        iplSimulatorRunDirect(mIPLSimulator);
    }

    void AcousticWorld::UpdateDynamicMeshTransform(int meshId, const IPLMatrix4x4& transform)
    {
        if (meshId < 0 || meshId >= static_cast<int>(mDynamicMeshes.size())) return;
        iplInstancedMeshUpdateTransform(mDynamicMeshes.at(meshId).instancedMesh, mIPLScene, transform);
    }
}
