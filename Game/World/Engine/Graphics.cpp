// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Engine/Graphics.h"

#include <iostream>
#include <OgreHlmsPbs.h>
#include <OgreHlmsPbsDatablock.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreItem.h>
#include <OgreSceneManager.h>
#include <OgreTextureGpuManager.h>

#include "Game/Core/Graphics/PlatformPaths.h"
#include "Game/Core/Textures/Generator.h"
#include "Game/Core/Textures/ConfigFactory.h"
#include "Game/Core/Utils/MeshProcedures.h"

namespace MaxDoF::Game::World::Engine
{
    const std::string myStoneMaterial{"MyStoneMaterial"};
    const Ogre::String meshName{"asteroid_0.png"};
    Ogre::HlmsSamplerblock samplerblock;

    Graphics::Graphics( const Ogre::String &helpDescription ) :
        mTextOverlayManager(helpDescription),
        mGraphicsSystem( 0 )
    {
        samplerblock.mU = Ogre::TAM_WRAP;
        samplerblock.mV = Ogre::TAM_WRAP;
        samplerblock.mW = Ogre::TAM_WRAP;
    }

    Graphics::~Graphics()
    {
    }

    void Graphics::_notifyGraphicsSystem(Core::Graphics::MaxDoFGraphicsSystem* graphicsSystem)
    {
        mGraphicsSystem = graphicsSystem;
    }

    void Graphics::changeTexture(Ogre::Item* cubeItem, const Ogre::String& newTextureFileName)
    {
        // 1. Получаем текущий материал (datablock) куба
        Ogre::HlmsDatablock* baseDatablock = cubeItem->getSubItem(0)->getDatablock();

        // 2. Приводим его к типу PBS (так как встроенный куб использует реалистичный PBS-материал)
        if (baseDatablock->getCreator()->getType() == Ogre::HLMS_PBS)
        {
            Ogre::HlmsPbsDatablock* pbsDatablock = static_cast<Ogre::HlmsPbsDatablock*>(baseDatablock);

            // 3. Загружаем новую текстуру через менеджер текстур Ogre-Next 4.0
            Ogre::TextureGpuManager* textureGpuManager =
                Ogre::Root::getSingleton().getRenderSystem()->getTextureGpuManager();

            Ogre::TextureGpu* newTexture = textureGpuManager->createOrRetrieveTexture(
                newTextureFileName,
                Ogre::GpuPageOutStrategy::Discard,
                Ogre::TextureFlags::AutomaticBatching, // Флаг для обычных статических картинок
                Ogre::TextureTypes::Type2D,
                Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME
            );

            // Переводим текстуру в активное состояние (загружаем в видеопамять)
            newTexture->scheduleTransitionTo(Ogre::GpuResidency::Resident);

            // 4. Меняем диффузную карту (основной цвет/рисунок) на новую текстуру
            pbsDatablock->setTexture(Ogre::PBSM_DIFFUSE, newTexture, &samplerblock);
        }
    }

    void Graphics::changeUniqueTexture(Ogre::Item* cubeItem, const Ogre::String& newTextureFileName, const Ogre::String& uniqueMaterialName)
    {
        Ogre::Root &root = Ogre::Root::getSingleton();
        Ogre::HlmsManager *hlmsManager = root.getHlmsManager();
        Ogre::TextureGpuManager *textureGpuManager = root.getRenderSystem()->getTextureGpuManager();

        // 1. Получаем менеджер материалов HLMS PBS
        Ogre::HlmsPbs *hlmsPbs = static_cast<Ogre::HlmsPbs*>(hlmsManager->getHlms(Ogre::HLMS_PBS));

        // 2. Проверяем, не создавали ли мы этот уникальный материал ранее (чтобы избежать дублирования)
        Ogre::HlmsPbsDatablock* uniqueDatablock = static_cast<Ogre::HlmsPbsDatablock*>(
            hlmsPbs->getDatablock(uniqueMaterialName)
        );

        if (!uniqueDatablock)
        {
            // Создаем новый пустой PBS материал с вашим уникальным именем
            uniqueDatablock = static_cast<Ogre::HlmsPbsDatablock*>(
                hlmsPbs->createDatablock(
                    uniqueMaterialName, uniqueMaterialName,
                    Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec()
                )
            );

            // Опционально: настраиваем базовые свойства PBS (чтобы куб красиво отражал свет)
            uniqueDatablock->setRoughness(0.5f);                 // Гладкость/Блеск
            uniqueDatablock->setSpecular(Ogre::Vector3(0.1f));    // Интенсивность бликов
        }

        // 3. Загружаем вашу новую текстуру из папки ресурсов (например, ../Data)
        Ogre::TextureGpu *texture = textureGpuManager->createOrRetrieveTexture(
            newTextureFileName,
            Ogre::GpuPageOutStrategy::Discard,
            Ogre::TextureFlags::AutomaticBatching,
            Ogre::TextureTypes::Type2D,
            Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME
        );
        texture->scheduleTransitionTo(Ogre::GpuResidency::Resident);

        // 4. Привязываем текстуру к новому материалу
        uniqueDatablock->setTexture(Ogre::PBSM_DIFFUSE, texture, &samplerblock);

        // 5. Применяем этот новый уникальный материал ТОЛЬКО к этому конкретному кубу
        cubeItem->setDatablock(uniqueDatablock);
    }

    Ogre::SceneNode*
    Graphics::createArtifactSphere
    (
        const Common::Types::GraphPose& pose,
        float radius,
        Ogre::SceneNode* parent
    )
    {
        const Ogre::String matName = "ArtifactMaterial_Black";
        auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();
        auto* hlmsPbs = static_cast<Ogre::HlmsPbs*>(hlmsManager->getHlms(Ogre::HLMS_PBS));
        if (!hlmsPbs->getDatablock(matName))
        {
            auto* pbsDatablock = static_cast<Ogre::HlmsPbsDatablock*>(
                hlmsPbs->createDatablock(matName, matName, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec())
            );
            pbsDatablock->setDiffuse(Ogre::Vector3::ZERO);
            pbsDatablock->setSpecular(Ogre::Vector3::ZERO);
            pbsDatablock->setRoughness(1.0f);
        }

        auto* node = createSphere(pose, radius, parent);
        if (node && node->numAttachedObjects() > 0)
        {
            if (auto* item = dynamic_cast<Ogre::Item*>(node->getAttachedObject(0)))
            {
                item->setDatablock(matName);
                item->setCastShadows(false);
            }
        }
        return node;
    }

    Ogre::SceneNode* Graphics::createCone(const Common::Types::GraphPose& pose, Ogre::SceneNode* parent)
    {
        return createShape(cOrtConeMeshName, pose, parent);
    }

    Ogre::SceneNode* Graphics::createCylinder(const Common::Types::GraphPose& pose, Ogre::SceneNode* parent)
    {
        return createShape(cOrtCylinderMeshName, pose, parent);
    }

    Ogre::SceneNode* Graphics::createMedkitSphere
    (
        const Common::Types::GraphPose& pose,
        float radius,
        Ogre::SceneNode* parent
    )
    {
        const Ogre::String matName = "MedkitMaterial_White";
        auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();
        auto* hlmsUnlit = static_cast<Ogre::HlmsUnlit*>(hlmsManager->getHlms(Ogre::HLMS_UNLIT));
        if (!hlmsUnlit->getDatablock(matName))
        {
            auto* unlitDatablock = static_cast<Ogre::HlmsUnlitDatablock*>(
                hlmsUnlit->createDatablock(matName, matName, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec())
            );
            unlitDatablock->setUseColour(true);
            unlitDatablock->setColour(Ogre::ColourValue(1.0f, 1.0f, 1.0f, 1.0f));
        }

        auto* node = createSphere(pose, radius, parent);
        if (node && node->numAttachedObjects() > 0)
        {
            if (auto* item = dynamic_cast<Ogre::Item*>(node->getAttachedObject(0)))
            {
                item->setDatablock(matName);
                item->setCastShadows(false);
            }
        }
        return node;
    }

    void createMaterials()
    {
        Ogre::Root* root = Ogre::Root::getSingletonPtr();
        Ogre::HlmsManager* hlmsManager = root->getHlmsManager();
        Ogre::HlmsPbs* hlmsPbs = static_cast<Ogre::HlmsPbs*>(hlmsManager->getHlms(Ogre::HLMS_PBS));

        Ogre::String materialName = "CubeMaterial";
        Ogre::HlmsPbsDatablock* datablock = static_cast<Ogre::HlmsPbsDatablock*>(
            hlmsPbs->createDatablock(materialName, materialName, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec())
        );

        // 1. Получаем TextureGpuManager из RenderSystem
        Ogre::RenderSystem* renderSystem = root->getRenderSystem();
        Ogre::TextureGpuManager* textureGpuManager = renderSystem->getTextureGpuManager();

        // 2. Запрашиваем создание/получение текстуры по имени файла
        Ogre::TextureGpu* texture = textureGpuManager->createOrRetrieveTexture(
            meshName,
            Ogre::GpuPageOutStrategy::Discard,
            Ogre::TextureFlags::AutomaticBatching, // Оставляем только этот флаг для обычной текстуры
            Ogre::TextureTypes::Type2D,
            Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME
        );

        // 3. Передаем указатель на TextureGpu в датаблок
        // Обратите внимание: первый аргумент приводится к uint8 (так как тип в перечислении Ogre::PbsTextureTypes)
        datablock->setTexture(static_cast<Ogre::uint8>(Ogre::PBSM_DIFFUSE), texture, &samplerblock);
    }

     void Graphics::destroyAllObjects(Ogre::SceneNode* node)
    {
        auto* sceneMgr = mGraphicsSystem->getSceneManager();

        while(node->numAttachedObjects() > 0)
        {
            Ogre::MovableObject* a = node->getAttachedObject(node->numAttachedObjects() - 1);
            a->detachFromParent();
            sceneMgr->destroyMovableObject(a);
        }
    }

    void Graphics::destroyNodeRecursively(Ogre::SceneNode* node)
    {
        if (!node)
            return;

        auto* sceneMgr = mGraphicsSystem->getSceneManager();

        while(node->numChildren() > 0)
        {
            Ogre::Node* genericChild = node->getChild(node->numChildren() - 1);

            if (auto* childSceneNode = dynamic_cast<Ogre::SceneNode*>(genericChild))
                destroyNodeRecursively(childSceneNode);
            else
                node->removeChild(genericChild);
        }

        destroyAllObjects(node);
        sceneMgr->destroySceneNode(node);
    }

    void Graphics::initialize()
    {
        GenerateBatch();
        auto* sceneManager = mGraphicsSystem->getSceneManager();
        createMaterials();
        Core::Utils::createProceduralCone(sceneManager, cOrtConeMeshName, 0.5f, 1.0f, 3);
        Core::Utils::createProceduralCubeV2(sceneManager, cOrtCubeMeshName, 0.5f, 0.5f, 0.5f);
        Core::Utils::createProceduralCylinder(sceneManager, cOrtCylinderMeshName, 0.5f, 1.0f, 3);
        Core::Utils::createProceduralSphereV2(sceneManager, cOrtSphereMeshName, 0.5f, 16, 16);
        printAllMaterials();

        Ogre::Root &root = Ogre::Root::getSingleton();
        auto *hlmsPbs = static_cast<Ogre::HlmsPbs *>( root.getHlmsManager()->getHlms( Ogre::HLMS_PBS ) );
        auto *textureGpuManager = root.getRenderSystem()->getTextureGpuManager();

        auto *stoneDatablock = static_cast<Ogre::HlmsPbsDatablock *>(
            hlmsPbs->createDatablock(
                myStoneMaterial, myStoneMaterial,
                Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec()
            )
        );
        stoneDatablock->setRoughness( 0.5f );
        stoneDatablock->setSpecular( Ogre::Vector3( 0.1f ) );

        Ogre::TextureGpu *texture = textureGpuManager->createOrRetrieveTexture(
            meshName,
            Ogre::GpuPageOutStrategy::Discard,
            Ogre::TextureFlags::AutomaticBatching,
            Ogre::TextureTypes::Type2D,
            Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME
        );
        texture->scheduleTransitionTo( Ogre::GpuResidency::Resident );
        stoneDatablock->setTexture( Ogre::PBSM_DIFFUSE, texture, &samplerblock );
        globalStaticNode = sceneManager->getRootSceneNode( Ogre::SCENE_DYNAMIC )->createChildSceneNode(Ogre::SceneMemoryMgrTypes::SCENE_DYNAMIC);
    }

    Ogre::SceneNode* Graphics::createCube(const Common::Types::GraphPose& pose, const Ogre::Vector3& halfSize, Ogre::SceneNode* parent)
    {
        auto* node = createShape(cOrtCubeMeshName, pose, parent);
        node->setScale(halfSize * 2.0f);
        return node;
    }

    Ogre::SceneNode* Graphics::createMesh(const Common::Types::MeshData& meshData)
    {
        auto* sceneManager = mGraphicsSystem->getSceneManager();
        Core::Utils::createMeshFromMeshData(sceneManager, cAsteroidMeshName, meshData);

        return createShape(cAsteroidMeshName, Common::Types::GraphPose{
            .position = Ogre::Vector3::ZERO,
            .orientation = Ogre::Quaternion::IDENTITY
        });
    }

#ifdef MAXDOF_CLIENT_BUILD
    Ogre::SceneNode* Graphics::createPointLight(Ogre::Vector3 position)
    {
        auto* sceneManager = mGraphicsSystem->getSceneManager();
        auto* node = globalStaticNode->createChildSceneNode(Ogre::SceneMemoryMgrTypes::SCENE_DYNAMIC, position);
        auto* light = sceneManager->createLight();
        node->attachObject( light );
        light->setType( Ogre::Light::LT_POINT );
        light->setCastShadows(true);
        light->setAttenuation(200.0f, 1.0f, 0.0f, 0.01f);
        // light->setPowerScale(2.0f);
        light->setShadowFarDistance(200.0f);
        return node;
    }
#endif

    Ogre::SceneNode* Graphics::createShape(const Ogre::String& meshName, const Common::Types::GraphPose& pose, Ogre::SceneNode* parent)
    {
        auto* sceneManager = mGraphicsSystem->getSceneManager();
        Ogre::SceneNode* node;

        if(parent == nullptr)
            node = sceneManager->getRootSceneNode( Ogre::SCENE_DYNAMIC )->createChildSceneNode( Ogre::SCENE_DYNAMIC );
        else
            node = parent->createChildSceneNode( Ogre::SCENE_DYNAMIC );

        Ogre::Item *item = sceneManager->createItem(
            meshName,
            Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME,
            Ogre::SCENE_DYNAMIC
        );
        item->setDatablock(myStoneMaterial);
        node->setPosition( pose.position );
        node->setOrientation( pose.orientation );
        node->attachObject( item );
        item->setCastShadows(true);
        return node;
    }

    Ogre::SceneNode* Graphics::createSphere(const Common::Types::GraphPose& pose, float radius, Ogre::SceneNode* parent)
    {
        auto* node = createShape(cOrtSphereMeshName, pose, parent);
        node->setScale(Ogre::Vector3::UNIT_SCALE * radius * 2.0f);
        return node;
    }

    void Graphics::GenerateBatch()
    {
        Game::Core::Textures::Generator generator;
        const Ogre::String dataPath = Core::Graphics::PlatformPaths::getDataPath();

        for (uint32_t i = 0; i < 10; ++i)
        {
            auto cfg = Game::Core::Textures::ConfigFactory::CreateRandom(8);
            generator.SaveToPng(cfg, dataPath + "Textures/asteroid_" + std::to_string(i) + ".png");
        }
    }

    Ogre::String Graphics::getBuoyMaterialName(Common::Types::BuoyColor color) const
    {
        using Common::Types::BuoyColor;
        Ogre::String matName = "BuoyMaterial_Blue";
        Ogre::ColourValue col(0.15f, 0.55f, 1.0f, 1.0f);

        switch (color)
        {
            case BuoyColor::Red:
                matName = "BuoyMaterial_Red";
                col = Ogre::ColourValue(1.0f, 0.15f, 0.15f, 1.0f);
                break;
            case BuoyColor::Blue:
                matName = "BuoyMaterial_Blue";
                col = Ogre::ColourValue(0.15f, 0.55f, 1.0f, 1.0f);
                break;
            case BuoyColor::Green:
                matName = "BuoyMaterial_Green";
                col = Ogre::ColourValue(0.15f, 1.0f, 0.25f, 1.0f);
                break;
            case BuoyColor::Yellow:
                matName = "BuoyMaterial_Yellow";
                col = Ogre::ColourValue(1.0f, 0.9f, 0.15f, 1.0f);
                break;
            case BuoyColor::Cyan:
                matName = "BuoyMaterial_Cyan";
                col = Ogre::ColourValue(0.15f, 1.0f, 0.95f, 1.0f);
                break;
        }

        auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();
        auto* hlmsUnlit = static_cast<Ogre::HlmsUnlit*>(hlmsManager->getHlms(Ogre::HLMS_UNLIT));
        if (!hlmsUnlit->getDatablock(matName))
        {
            auto* unlitDatablock = static_cast<Ogre::HlmsUnlitDatablock*>(
                hlmsUnlit->createDatablock(matName, matName, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec())
            );
            unlitDatablock->setUseColour(true);
            unlitDatablock->setColour(col);
        }

        return matName;
    }

    Ogre::SceneNode* Graphics::createBuoySphere(
        const Common::Types::GraphPose& pose,
        float radius,
        Common::Types::BuoyColor color,
        Ogre::SceneNode* parent
    )
    {
        auto* node = createSphere(pose, radius, parent);
        if (node && node->numAttachedObjects() > 0)
        {
            if (auto* item = dynamic_cast<Ogre::Item*>(node->getAttachedObject(0)))
            {
                item->setDatablock(getBuoyMaterialName(color));
                item->setCastShadows(false);
            }
        }
        return node;
    }

    void Graphics::setPositionOfGlobalStaticNode(const Ogre::Vector3& pos)
    {
        if (globalStaticNode)
            globalStaticNode->setPosition(pos);
    }

void Graphics::printAllMaterials()
{
    auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();

    std::cout << "=== Список зарегистрированных материалов (HLMS) ===" << std::endl;
    for (size_t i = 0; i < Ogre::HLMS_MAX; ++i)
    {
        Ogre::Hlms* hlms = hlmsManager->getHlms(static_cast<Ogre::HlmsTypes>(i));
        if (!hlms)
            continue;

        std::string typeName = (i == Ogre::HLMS_PBS) ? "PBS" :
                            (i == Ogre::HLMS_UNLIT) ? "Unlit" : "Other";

        std::cout << "--- Тип HLMS: " << typeName << " ---" << std::endl;

        const Ogre::Hlms::HlmsDatablockMap& datablocks = hlms->getDatablockMap();

        for (auto const& [id, entry] : datablocks)
        {
            // Извлекаем указатель на датаблок из структуры DatablockEntry
            Ogre::HlmsDatablock* datablock = entry.datablock;

            if (datablock)
            {
                // Получаем читаемое имя материала
                Ogre::String nameStr = datablock->getName().getFriendlyText();
                std::cout << "  Material Name: " << nameStr << std::endl;
            }
        }
    }
    std::cout << "=================================================" << std::endl;
}
}
