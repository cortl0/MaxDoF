// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/Core/Utils/MeshProcedures.h"

#include <cmath>

#include <Jolt/Jolt.h>
#include <Jolt/Math/Vec3.h>

#include <OgreManualObject2.h>
#include <OgreMesh2.h>
#include <OgreMeshManager.h>
#include <OgreMeshManager2.h>
#include <OgreSceneManager.h>
#include <OgreMath.h>

#include "Common/Types/MeshData.h"

namespace MaxDoF::Game::Core::Utils
{
    bool testName(const Ogre::String &meshName)
    {
        Ogre::MeshManager *meshManager = Ogre::MeshManager::getSingletonPtr();
        return meshManager->getByName(meshName).operator bool();
    }

    void createProceduralCone
    (
        Ogre::SceneManager* sceneManager,
        const Ogre::String& meshName,
        float radius,
        float length,
        unsigned int segments = 32
    )
    {
        if (testName(meshName))
            return;

        Ogre::ManualObject* manual = sceneManager->createManualObject();

        unsigned int numVertices = (segments + 1) * 2 + (segments + 2);
        unsigned int numIndices = segments * 6;

        manual->estimateVertexCount(numVertices);
        manual->estimateIndexCount(numIndices);
        manual->begin("CubeMaterial", Ogre::OperationType::OT_TRIANGLE_LIST);

        // Коэффициенты для точного расчета нормалей боковой поверхности
        float slantLength = std::sqrt(radius * radius + length * length);
        float radialScale = length / slantLength; // Компонент нормали в плоскости XZ
        float yScale = radius / slantLength;      // Компонент нормали вдоль оси +Y

        // --- 1. БОКОВАЯ ПОВЕРХНОСТЬ ---
        // Вершина в (0, length, 0), основание в плоскости y = 0
        for (unsigned int i = 0; i <= segments; ++i)
        {
            float u = static_cast<float>(i) / static_cast<float>(segments);
            float angle = u * Ogre::Math::TWO_PI;
            float cosA = std::cos(angle);
            float sinA = std::sin(angle);

            // Нормаль смотрит наружу (cosA, sinA в XZ) и слегка вверх (+Y)
            Ogre::Vector3 normal(cosA * radialScale, yScale, sinA * radialScale);
            normal.normalise();

            // Вершина конуса в +Y
            manual->position(0.0f, length, 0.0f);
            manual->normal(normal);
            manual->textureCoord(u, 0.0f);

            // Точка на окружности основания в y = 0
            manual->position(radius * cosA, 0.0f, radius * sinA);
            manual->normal(normal);
            manual->textureCoord(u, 1.0f);
        }

        // Индексы боковых треугольников (обход против часовой стрелки снаружи)
        for (unsigned int i = 0; i < segments; ++i)
        {
            unsigned int tipIdx = i * 2;
            unsigned int baseCurr = i * 2 + 1;
            unsigned int baseNext = (i + 1) * 2 + 1;

            // В правосторонней системе XYZ при взгляде на +Y сбоку: tip -> baseNext -> baseCurr
            manual->triangle(tipIdx, baseNext, baseCurr);
        }

        // --- 2. ОСНОВАНИЕ (КРЫШКА) ---
        // Находится строго в y = 0, нормаль смотрит вниз (-Y)
        unsigned int baseCenterIdx = (segments + 1) * 2;
        manual->position(0.0f, 0.0f, 0.0f);
        manual->normal(0.0f, -1.0f, 0.0f);
        manual->textureCoord(0.5f, 0.5f);

        for (unsigned int i = 0; i <= segments; ++i)
        {
            float angle = (static_cast<float>(i) / static_cast<float>(segments)) * Ogre::Math::TWO_PI;
            float cosA = std::cos(angle);
            float sinA = std::sin(angle);

            manual->position(radius * cosA, 0.0f, radius * sinA);
            manual->normal(0.0f, -1.0f, 0.0f);
            manual->textureCoord(0.5f + 0.5f * cosA, 0.5f + 0.5f * sinA);
        }

        // Индексы треугольников основания (обход против часовой стрелки при взгляде снизу со стороны -Y)
        for (unsigned int i = 0; i < segments; ++i)
        {
            unsigned int curr = baseCenterIdx + 1 + i;
            unsigned int next = baseCenterIdx + 1 + i + 1;

            manual->triangle(baseCenterIdx, curr, next);
        }

        manual->end();

        Ogre::MeshPtr mesh = manual->convertToMesh(meshName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
        sceneManager->destroyManualObject(manual);
    }

    void createProceduralCubeV2( Ogre::SceneManager *sceneManager, const Ogre::String &meshName, float hX, float hY, float hZ )
    {
        if (testName(meshName))
            return;

        Ogre::ManualObject* manual = sceneManager->createManualObject();
        unsigned int numVertices = 24;
        unsigned int numIndices = 36;
        manual->estimateVertexCount(numVertices);
        manual->estimateIndexCount(numIndices);
        manual->begin("CubeMaterial", Ogre::OT_TRIANGLE_LIST);

        // --- 1. ПЕРЕДНЯЯ ГРАНЬ ---
        manual->position(-hX, -hY,  hZ); manual->normal(0, 0, 1); manual->textureCoord(0.0f, 1.0f);
        manual->position( hX, -hY,  hZ); manual->normal(0, 0, 1); manual->textureCoord(1.0f, 1.0f);
        manual->position( hX,  hY,  hZ); manual->normal(0, 0, 1); manual->textureCoord(1.0f, 0.0f);
        manual->position(-hX,  hY,  hZ); manual->normal(0, 0, 1); manual->textureCoord(0.0f, 0.0f);
        manual->quad(0, 1, 2, 3);

        // --- 2. ЗАДНЯЯ ГРАНЬ ---
        manual->position( hX, -hY, -hZ); manual->normal(0, 0, -1); manual->textureCoord(0.0f, 1.0f);
        manual->position(-hX, -hY, -hZ); manual->normal(0, 0, -1); manual->textureCoord(1.0f, 1.0f);
        manual->position(-hX,  hY, -hZ); manual->normal(0, 0, -1); manual->textureCoord(1.0f, 0.0f);
        manual->position( hX,  hY, -hZ); manual->normal(0, 0, -1); manual->textureCoord(0.0f, 0.0f);
        manual->quad(4, 5, 6, 7);

        // --- 3. ЛЕВАЯ ГРАНЬ ---
        manual->position(-hX, -hY, -hZ); manual->normal(-1, 0, 0); manual->textureCoord(0.0f, 1.0f);
        manual->position(-hX, -hY,  hZ); manual->normal(-1, 0, 0); manual->textureCoord(1.0f, 1.0f);
        manual->position(-hX,  hY,  hZ); manual->normal(-1, 0, 0); manual->textureCoord(1.0f, 0.0f);
        manual->position(-hX,  hY, -hZ); manual->normal(-1, 0, 0); manual->textureCoord(0.0f, 0.0f);
        manual->quad(8, 9, 10, 11);

        // --- 4. ПРАВАЯ ГРАНЬ ---
        manual->position( hX, -hY,  hZ); manual->normal(1, 0, 0); manual->textureCoord(0.0f, 1.0f);
        manual->position( hX, -hY, -hZ); manual->normal(1, 0, 0); manual->textureCoord(1.0f, 1.0f);
        manual->position( hX,  hY, -hZ); manual->normal(1, 0, 0); manual->textureCoord(1.0f, 0.0f);
        manual->position( hX,  hY,  hZ); manual->normal(1, 0, 0); manual->textureCoord(0.0f, 0.0f);
        manual->quad(12, 13, 14, 15);

        // --- 5. ВЕРХНЯЯ ГРАНЬ ---
        manual->position(-hX,  hY,  hZ); manual->normal(0, 1, 0); manual->textureCoord(0.0f, 1.0f);
        manual->position( hX,  hY,  hZ); manual->normal(0, 1, 0); manual->textureCoord(1.0f, 1.0f);
        manual->position( hX,  hY, -hZ); manual->normal(0, 1, 0); manual->textureCoord(1.0f, 0.0f);
        manual->position(-hX,  hY, -hZ); manual->normal(0, 1, 0); manual->textureCoord(0.0f, 0.0f);
        manual->quad(16, 17, 18, 19);

        // --- 6. НИЖНЯЯ ГРАНЬ ---
        manual->position(-hX, -hY, -hZ); manual->normal(0, -1, 0); manual->textureCoord(0.0f, 1.0f);
        manual->position( hX, -hY, -hZ); manual->normal(0, -1, 0); manual->textureCoord(1.0f, 1.0f);
        manual->position( hX, -hY,  hZ); manual->normal(0, -1, 0); manual->textureCoord(1.0f, 0.0f);
        manual->position(-hX, -hY,  hZ); manual->normal(0, -1, 0); manual->textureCoord(0.0f, 0.0f);
        manual->quad(20, 21, 22, 23);

        manual->end();

        Ogre::MeshPtr mesh = manual->convertToMesh(meshName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
        mesh->load();
        sceneManager->destroyManualObject(manual);
    }

    void createProceduralCylinder
    (
        Ogre::SceneManager* sceneManager,
        const Ogre::String& meshName,
        float radius,
        float length,
        unsigned int segments = 32
    )
    {
        if (testName(meshName))
            return;

        Ogre::ManualObject* manual = sceneManager->createManualObject();

        // Вершины: 2 ряда для боковой стенки + (центр + окружность) для низа + (центр + окружность) для верха
        unsigned int numVertices = (segments + 1) * 2 + (segments + 2) * 2;
        // Индексы: 2 треугольника на сегмент сбоку + 1 снизу + 1 сверху = 4 треугольника (12 индексов) на сегмент
        unsigned int numIndices = segments * 12;

        manual->estimateVertexCount(numVertices);
        manual->estimateIndexCount(numIndices);
        manual->begin("CubeMaterial", Ogre::OperationType::OT_TRIANGLE_LIST);

        // --- 1. БОКОВАЯ ПОВЕРХНОСТЬ ---
        // От y = 0 (низ) до y = length (верх)
        for (unsigned int i = 0; i <= segments; ++i)
        {
            float u = static_cast<float>(i) / static_cast<float>(segments);
            float angle = u * Ogre::Math::TWO_PI;
            float cosA = std::cos(angle);
            float sinA = std::sin(angle);

            // Нормаль боковой поверхности строго горизонтальна (в плоскости XZ)
            Ogre::Vector3 normal(cosA, 0.0f, sinA);

            // Верхняя точка (y = length)
            manual->position(radius * cosA, length, radius * sinA);
            manual->normal(normal);
            manual->textureCoord(u, 0.0f);

            // Нижняя точка (y = 0)
            manual->position(radius * cosA, 0.0f, radius * sinA);
            manual->normal(normal);
            manual->textureCoord(u, 1.0f);
        }

        // Индексы боковых квадов (по 2 треугольника на сегмент, обход против часовой стрелки снаружи)
        for (unsigned int i = 0; i < segments; ++i)
        {
            unsigned int topCurr = i * 2;
            unsigned int botCurr = i * 2 + 1;
            unsigned int topNext = (i + 1) * 2;
            unsigned int botNext = (i + 1) * 2 + 1;

            manual->triangle(topCurr, topNext, botCurr);
            manual->triangle(topNext, botNext, botCurr);
        }

        // --- 2. НИЖНЯЯ КРЫШКА (ОСНОВАНИЕ) ---
        // Находится строго в y = 0, нормаль смотрит вниз (-Y)
        unsigned int botCenterIdx = (segments + 1) * 2;
        manual->position(0.0f, 0.0f, 0.0f);
        manual->normal(0.0f, -1.0f, 0.0f);
        manual->textureCoord(0.5f, 0.5f);

        for (unsigned int i = 0; i <= segments; ++i)
        {
            float angle = (static_cast<float>(i) / static_cast<float>(segments)) * Ogre::Math::TWO_PI;
            float cosA = std::cos(angle);
            float sinA = std::sin(angle);

            manual->position(radius * cosA, 0.0f, radius * sinA);
            manual->normal(0.0f, -1.0f, 0.0f);
            manual->textureCoord(0.5f + 0.5f * cosA, 0.5f + 0.5f * sinA);
        }

        // Индексы нижней крышки (обход против часовой стрелки при взгляде снизу со стороны -Y)
        for (unsigned int i = 0; i < segments; ++i)
        {
            unsigned int curr = botCenterIdx + 1 + i;
            unsigned int next = botCenterIdx + 1 + i + 1;

            manual->triangle(botCenterIdx, curr, next);
        }

        // --- 3. ВЕРХНЯЯ КРЫШКА ---
        // Находится в y = length, нормаль смотрит вверх (+Y)
        unsigned int topCenterIdx = botCenterIdx + (segments + 2);
        manual->position(0.0f, length, 0.0f);
        manual->normal(0.0f, 1.0f, 0.0f);
        manual->textureCoord(0.5f, 0.5f);

        for (unsigned int i = 0; i <= segments; ++i)
        {
            float angle = (static_cast<float>(i) / static_cast<float>(segments)) * Ogre::Math::TWO_PI;
            float cosA = std::cos(angle);
            float sinA = std::sin(angle);

            manual->position(radius * cosA, length, radius * sinA);
            manual->normal(0.0f, 1.0f, 0.0f);
            manual->textureCoord(0.5f + 0.5f * cosA, 0.5f + 0.5f * sinA);
        }

        // Индексы верхней крышки (обратный порядок обхода по сравнению с нижней, т.к. смотрим со стороны +Y)
        for (unsigned int i = 0; i < segments; ++i)
        {
            unsigned int curr = topCenterIdx + 1 + i;
            unsigned int next = topCenterIdx + 1 + i + 1;

            manual->triangle(topCenterIdx, next, curr);
        }

        manual->end();

        Ogre::MeshPtr mesh = manual->convertToMesh(meshName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
        sceneManager->destroyManualObject(manual);
    }

    void createProceduralSphereV2(Ogre::SceneManager* sceneManager, const Ogre::String& meshName, float radius, unsigned int rings, unsigned int segments)
    {
        if (testName(meshName))
            return;

        auto* manual = sceneManager->createManualObject();
        unsigned int numVertices = (rings + 1) * (segments + 1);
        unsigned int numIndices = rings * segments * 6;
        manual->estimateVertexCount(numVertices);
        manual->estimateIndexCount(numIndices);
        manual->begin("CubeMaterial", Ogre::OT_TRIANGLE_LIST);

        float fDeltaRingAngle = (Ogre::Math::PI / rings);
        float fDeltaSeqAngle = (Ogre::Math::TWO_PI / segments);

        // Генерируем вершины (ГЕОМЕТРИЯ)
        for (unsigned int ring = 0; ring <= rings; ++ring)
        {
            float r0 = radius * Ogre::Math::Sin(ring * fDeltaRingAngle);
            float y0 = radius * Ogre::Math::Cos(ring * fDeltaRingAngle);

            for (unsigned int seg = 0; seg <= segments; ++seg)
            {
                float x0 = r0 * Ogre::Math::Sin(seg * fDeltaSeqAngle);
                float z0 = r0 * Ogre::Math::Cos(seg * fDeltaSeqAngle);

                manual->position(x0, y0, z0);

                Ogre::Vector3 normal(x0, y0, z0);
                normal.normalise();
                manual->normal(normal);
                manual->textureCoord((float)seg / (float)segments, (float)ring / (float)rings);
            }
        }

        // 2. Строим индексный буфер (ТОПОЛОГИЯ)
        // В ManualObject2 вместо ->triangle() мы последовательно пушим индексы вершин
        for (unsigned int ring = 0; ring < rings; ++ring)
        {
            for (unsigned int seg = 0; seg < segments; ++seg)
                {
                unsigned int w = segments + 1;

                unsigned int v0 = ring * w + seg;
                unsigned int v1 = ring * w + (seg + 1);
                unsigned int v2 = (ring + 1) * w + seg;
                unsigned int v3 = (ring + 1) * w + (seg + 1);

                // Первый треугольник полигона (v0 -> v2 -> v1)
                manual->index(v0);
                manual->index(v2);
                manual->index(v1);

                // Второй треугольник полигона (v1 -> v2 -> v3)
                manual->index(v1);
                manual->index(v2);
                manual->index(v3);
            }
        }

        manual->end();
        Ogre::MeshPtr mesh = manual->convertToMesh(meshName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
        mesh->load();
        sceneManager->destroyManualObject(manual);
    }

    void createMeshFromMeshData(Ogre::SceneManager* sceneManager, const Ogre::String& meshName, const Common::Types::MeshData& meshData)
    {
        if (Ogre::MeshManager::getSingleton().resourceExists(meshName))
            return;

        Ogre::ManualObject* manual = sceneManager->createManualObject();

        // По нашему Flat-алгоритму количество вершин в ManualObject станет
        // строго равно количеству индексов, так как каждый треугольник получает свои уникальные вершины!
        manual->estimateVertexCount(meshData.vertexKeys.size());
        manual->estimateIndexCount(meshData.vertexKeys.size());
        manual->begin("CubeMaterial", Ogre::OT_TRIANGLE_LIST);

        // Счетчик добавленных графических вершин
        Common::Types::MeshData::VertexKey vertexCounter = 0;

        // Идем строго тройками индексов (обрабатываем каждый треугольник отдельно)
        for (size_t i = 0; i < meshData.vertexKeys.size(); i += 3)
        {
            // 1. Извлекаем исходные данные вершин треугольника из MeshData
            const auto& v0 = meshData.vertices[meshData.vertexKeys[i]];
            const auto& v1 = meshData.vertices[meshData.vertexKeys[i + 1]];
            const auto& v2 = meshData.vertices[meshData.vertexKeys[i + 2]];

            // 2. Строим Jolt-векторы позиций
            JPH::Vec3 p0(v0.x, v0.y, v0.z);
            JPH::Vec3 p1(v1.x, v1.y, v1.z);
            JPH::Vec3 p2(v2.x, v2.y, v2.z);

            // 3. МАТЕМАТИЧЕСКИЙ РАСЧЕТ ЧЕСТНОЙ FLAT-НОРМАЛИ ТРЕУГОЛЬНИКА (КАК В ФИЗИКЕ)
            JPH::Vec3 edge1 = p1 - p0;
            JPH::Vec3 edge2 = p2 - p0;
            JPH::Vec3 flatNormal = edge1.Cross(edge2).Normalized();

            // 4. ЗАПИСЫВАЕМ ВЕРШИНУ 0
            manual->position(v0.x, v0.y, v0.z);
            manual->normal(flatNormal.GetX(), flatNormal.GetY(), flatNormal.GetZ()); // Роботизированная нормаль
            manual->textureCoord(v0.u, v0.v);
            manual->index(vertexCounter++);

            // 5. ЗАПИСЫВАЕМ ВЕРШИНУ 1
            manual->position(v1.x, v1.y, v1.z);
            manual->normal(flatNormal.GetX(), flatNormal.GetY(), flatNormal.GetZ());
            manual->textureCoord(v1.u, v1.v);
            manual->index(vertexCounter++);

            // 6. ЗАПИСЫВАЕМ ВЕРШИНУ 2
            manual->position(v2.x, v2.y, v2.z);
            manual->normal(flatNormal.GetX(), flatNormal.GetY(), flatNormal.GetZ());
            manual->textureCoord(v2.u, v2.v);
            manual->index(vertexCounter++);
        }

        manual->end();
        Ogre::MeshPtr mesh = manual->convertToMesh(meshName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
        mesh->load();
        sceneManager->destroyManualObject(manual);
    }

    void removeMesh(const Ogre::String& meshName)
    {
        Ogre::MeshManager& meshManager = Ogre::MeshManager::getSingleton();

        if (meshManager.resourceExists(meshName))
        {
            Ogre::ResourcePtr meshResource = meshManager.getByName(
                meshName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME
            );

            if (meshResource.operator bool())
            {
                meshResource->unload();
                meshManager.remove(meshResource);
            }
        }
    }

}
