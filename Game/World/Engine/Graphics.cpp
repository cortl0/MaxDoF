// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Engine/Graphics.h"

#include <iostream>

#include <OgreHlmsManager.h>
#include <OgreHlmsPbs.h>
#include <OgreHlmsUnlit.h>
#include <OgreItem.h>
#include <OgreSceneManager.h>

#include "Game/Core/Utils/MeshProcedures.h"

namespace MaxDoF::Game::World::Engine
{
    namespace
    {
        MaterialLibrary::TextureSlot ResolveEntitySlot(Common::Types::Entity::Type type, bool isCube) noexcept
        {
            using Common::Types::Entity;
            switch (type)
            {
                case Entity::Type::cTurret:      return MaterialLibrary::TextureSlot::Turret;
                case Entity::Type::cReceiver:    return MaterialLibrary::TextureSlot::Receiver;
                case Entity::Type::cBullet:      return MaterialLibrary::TextureSlot::Bullet;
                case Entity::Type::cOtherObject: return isCube ? MaterialLibrary::TextureSlot::OtherCube
                                                               : MaterialLibrary::TextureSlot::OtherSphere;
                default:                         return MaterialLibrary::TextureSlot::LevelMesh;
            }
        }
    }

    Graphics::Graphics()
        : mTextOverlayManager()
    {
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
        mMaterialLibrary.applyTextureToItem(cubeItem, newTextureFileName);
    }

    void Graphics::changeUniqueTexture(Ogre::Item* cubeItem, const Ogre::String& newTextureFileName, const Ogre::String& uniqueMaterialName)
    {
        mMaterialLibrary.applyUniqueTextureToItem(cubeItem, newTextureFileName, uniqueMaterialName);
    }

    Ogre::SceneNode* Graphics::createArtifactSphere
    (
        const Common::Types::GraphPose& pose,
        float radius,
        Ogre::SceneNode* parent
    )
    {
        auto* node = createSphere(pose, radius, parent);
        if (node && node->numAttachedObjects() > 0)
        {
            if (auto* item = dynamic_cast<Ogre::Item*>(node->getAttachedObject(0)))
            {
                item->setDatablock(mMaterialLibrary.getBlackArtifactMaterialName());
                item->setCastShadows(false);
            }
        }
        return node;
    }

    Ogre::SceneNode* Graphics::createCone(const Common::Types::GraphPose& pose, Ogre::SceneNode* parent)
    {
        return createShape(cOrtConeMeshName, pose, parent, MaterialLibrary::TextureSlot::PropShape);
    }

    Ogre::SceneNode* Graphics::createCylinder(const Common::Types::GraphPose& pose, Ogre::SceneNode* parent)
    {
        return createShape(cOrtCylinderMeshName, pose, parent, MaterialLibrary::TextureSlot::PropShape);
    }

    Ogre::SceneNode* Graphics::createMedkitSphere
    (
        const Common::Types::GraphPose& pose,
        float radius,
        Ogre::SceneNode* parent
    )
    {
        auto* node = createSphere(pose, radius, parent);
        if (node && node->numAttachedObjects() > 0)
        {
            if (auto* item = dynamic_cast<Ogre::Item*>(node->getAttachedObject(0)))
            {
                item->setDatablock(mMaterialLibrary.getWhiteMedkitMaterialName());
                item->setCastShadows(false);
            }
        }
        return node;
    }

    void Graphics::destroyAllObjects(Ogre::SceneNode* node)
    {
        auto* sceneMgr = mGraphicsSystem->getSceneManager();

        while (node->numAttachedObjects() > 0)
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

        while (node->numChildren() > 0)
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
        mMaterialLibrary.initialize();

        auto* sceneManager = mGraphicsSystem->getSceneManager();
        Core::Utils::createProceduralCone(sceneManager, cOrtConeMeshName, 0.5f, 1.0f, 3);
        Core::Utils::createProceduralCubeV2(sceneManager, cOrtCubeMeshName, 0.5f, 0.5f, 0.5f);
        Core::Utils::createProceduralCylinder(sceneManager, cOrtCylinderMeshName, 0.5f, 1.0f, 3);
        Core::Utils::createProceduralSphereV2(sceneManager, cOrtSphereMeshName, 0.5f, 16, 16);
        printAllMaterials();

        globalStaticNode = sceneManager->getRootSceneNode(Ogre::SCENE_DYNAMIC)
            ->createChildSceneNode(Ogre::SceneMemoryMgrTypes::SCENE_DYNAMIC);
    }

    Ogre::SceneNode* Graphics::createCube(
        const Common::Types::GraphPose& pose,
        const Ogre::Vector3& halfSize,
        Ogre::SceneNode* parent,
        Common::Types::Entity::Type entityType)
    {
        auto* node = createShape(cOrtCubeMeshName, pose, parent, ResolveEntitySlot(entityType, true));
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
        }, nullptr, MaterialLibrary::TextureSlot::LevelMesh);
    }

#ifdef MAXDOF_CLIENT_BUILD
    Ogre::SceneNode* Graphics::createPointLight(Ogre::Vector3 position)
    {
        auto* sceneManager = mGraphicsSystem->getSceneManager();
        auto* node = globalStaticNode->createChildSceneNode(Ogre::SceneMemoryMgrTypes::SCENE_DYNAMIC, position);
        auto* light = sceneManager->createLight();
        node->attachObject(light);
        light->setType(Ogre::Light::LT_POINT);
        light->setCastShadows(true);
        light->setAttenuation(200.0f, 1.0f, 0.0f, 0.01f);
        light->setShadowFarDistance(200.0f);
        return node;
    }
#endif

    Ogre::SceneNode* Graphics::createShape(
        const Ogre::String& meshName,
        const Common::Types::GraphPose& pose,
        Ogre::SceneNode* parent,
        MaterialLibrary::TextureSlot slot)
    {
        auto* sceneManager = mGraphicsSystem->getSceneManager();
        Ogre::SceneNode* node = (parent == nullptr)
            ? sceneManager->getRootSceneNode(Ogre::SCENE_DYNAMIC)->createChildSceneNode(Ogre::SCENE_DYNAMIC)
            : parent->createChildSceneNode(Ogre::SCENE_DYNAMIC);

        Ogre::Item* item = sceneManager->createItem(
            meshName,
            Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME,
            Ogre::SCENE_DYNAMIC
        );
        item->setDatablock(mMaterialLibrary.getSlotMaterialName(slot));
        node->setPosition(pose.position);
        node->setOrientation(pose.orientation);
        node->attachObject(item);
        item->setCastShadows(true);
        return node;
    }

    Ogre::SceneNode* Graphics::createSphere(
        const Common::Types::GraphPose& pose,
        float radius,
        Ogre::SceneNode* parent,
        Common::Types::Entity::Type entityType)
    {
        auto* node = createShape(cOrtSphereMeshName, pose, parent, ResolveEntitySlot(entityType, false));
        node->setScale(Ogre::Vector3::UNIT_SCALE * radius * 2.0f);
        return node;
    }

    Ogre::SceneNode*
    Graphics::createTranslucentHeadSphere
    (
        const Common::Types::GraphPose& pose,
        float radius,
        Ogre::SceneNode* parent
    )
    {
        auto* node = createSphere(pose, radius, parent);
        if (node && node->numAttachedObjects() > 0)
        {
            if (auto* item = dynamic_cast<Ogre::Item*>(node->getAttachedObject(0)))
            {
                item->setDatablock(mMaterialLibrary.getTranslucentHeadMaterialName());
                item->setCastShadows(false);
            }
        }
        return node;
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
                item->setDatablock(mMaterialLibrary.getBuoyMaterialName(color));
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
            if (Ogre::HlmsDatablock* datablock = entry.datablock)
            {
                std::cout << "  Material Name: " << datablock->getName().getFriendlyText() << std::endl;
            }
        }
    }
    std::cout << "=================================================" << std::endl;
}
}