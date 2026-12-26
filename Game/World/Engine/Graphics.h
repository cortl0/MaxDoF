// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Common/Types/Entity.h"
#include "Common/Types/Interactable.h"
#include "Common/Types/MeshData.h"
#include "Common/Types/Poses.h"
#include "Game/Core/Graphics/MaxDoFGraphicsSystem.h"
#include "Game/UI/TextOverlayManager.h"
#include "Game/World/Engine/MaterialLibrary.h"

namespace MaxDoF::Game::World::Engine
{
    class Graphics
    {
    protected:
        UI::TextOverlayManager mTextOverlayManager;
        MaterialLibrary mMaterialLibrary;
        Core::Graphics::MaxDoFGraphicsSystem* mGraphicsSystem{ nullptr };
        Ogre::SceneNode* globalStaticNode{ nullptr };

    public:
        const Ogre::String cAsteroidMeshName{"MyV2Asteroid"};
        const Ogre::String cOrtConeMeshName{"MyV2Cone"};
        const Ogre::String cOrtCubeMeshName{"MyV2Cube"};
        const Ogre::String cOrtCylinderMeshName{"MyV2Cylinder"};
        const Ogre::String cOrtSphereMeshName{"MyV2Sphere"};

        explicit Graphics();
        ~Graphics();

        Core::Graphics::MaxDoFGraphicsSystem* getGraphicsSystem() noexcept { return mGraphicsSystem; }
        void _notifyGraphicsSystem(Core::Graphics::MaxDoFGraphicsSystem*);
        void destroyAllObjects(Ogre::SceneNode*);
        void destroyNodeRecursively(Ogre::SceneNode*);
        void initialize();
        void regenerateSceneTextures() { mMaterialLibrary.regenerateSceneTextures(); }

        void changeTexture(Ogre::Item*, const Ogre::String& newTextureFileName);
        void changeUniqueTexture(Ogre::Item*, const Ogre::String& newTextureFileName, const Ogre::String& uniqueMaterialName);

        Ogre::SceneNode* createArtifactSphere
        (
            const Common::Types::GraphPose& pose,
            float radius,
            Ogre::SceneNode* parent = nullptr
        );

        Ogre::SceneNode* createBuoySphere
        (
            const Common::Types::GraphPose&,
            float radius,
            Common::Types::BuoyColor color,
            Ogre::SceneNode* parent = nullptr
        );

        Ogre::SceneNode* createCone
        (
            const Common::Types::GraphPose& pose,
            Ogre::SceneNode* parent = nullptr
        );

        Ogre::SceneNode* createCube
        (
            const Common::Types::GraphPose&,
            const Ogre::Vector3& halfSize,
            Ogre::SceneNode* parent = nullptr,
            Common::Types::Entity::Type entityType = Common::Types::Entity::Type::cOtherObject
        );

        Ogre::SceneNode* createCylinder
        (
            const Common::Types::GraphPose& pose,
            Ogre::SceneNode* parent = nullptr
        );

        Ogre::SceneNode* createMedkitSphere
        (
            const Common::Types::GraphPose& pose,
            float radius,
            Ogre::SceneNode* parent = nullptr
        );

        Ogre::SceneNode* createMesh(const Common::Types::MeshData& meshData);
        Ogre::SceneNode* createPointLight(Ogre::Vector3 position);

        Ogre::SceneNode* createShape(
            const Ogre::String& meshName,
            const Common::Types::GraphPose&,
            Ogre::SceneNode* parent = nullptr,
            MaterialLibrary::TextureSlot slot = MaterialLibrary::TextureSlot::LevelMesh
        );

        Ogre::SceneNode* createSphere(
            const Common::Types::GraphPose&,
            float radius,
            Ogre::SceneNode* parent = nullptr,
            Common::Types::Entity::Type entityType = Common::Types::Entity::Type::cOtherObject
        );

        Ogre::SceneNode* createTranslucentHeadSphere
        (
            const Common::Types::GraphPose& pose,
            float radius,
            Ogre::SceneNode* parent = nullptr
        );

        UI::TextOverlayManager& getTextOverlayManager() noexcept { return mTextOverlayManager; }
        void setPositionOfGlobalStaticNode(const Ogre::Vector3&);
        void printAllMaterials();
    };
}
