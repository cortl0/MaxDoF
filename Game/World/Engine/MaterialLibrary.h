// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <OgreColourValue.h>
#include <OgreHlmsSamplerblock.h>
#include <OgrePrerequisites.h>
#include <OgreString.h>

#include "Common/Types/Interactable.h"

namespace MaxDoF::Game::World::Engine
{
    class MaterialLibrary
    {
    public:
        enum class TextureSlot : std::size_t
        {
            LevelMesh   = 0, // texture_0.png
            Turret      = 1, // texture_1.png
            Receiver    = 2, // texture_2.png
            Bullet      = 3, // texture_3.png
            OtherCube   = 4, // texture_4.png
            OtherSphere = 5, // texture_5.png
            PropShape   = 6, // texture_6.png (конусы и цилиндры)
            Count       = 7
        };

        void initialize();
        void regenerateSceneTextures();

        const Ogre::String& getSlotMaterialName(TextureSlot slot) const noexcept;
        Ogre::String getBlackArtifactMaterialName() const;
        Ogre::String getWhiteMedkitMaterialName() const;
        Ogre::String getBuoyMaterialName(Common::Types::BuoyColor color) const;
        Ogre::String getTranslucentHeadMaterialName() const;

        void applyTextureToItem(Ogre::Item* item, const Ogre::String& textureFileName) const;
        void applyUniqueTextureToItem(
            Ogre::Item* item,
            const Ogre::String& textureFileName,
            const Ogre::String& uniqueMaterialName
        ) const;

    private:
        static constexpr std::size_t cSlotCount = static_cast<std::size_t>(TextureSlot::Count);

        void generateTextureFilesOnDisk() const;
        Ogre::String ensureUnlitColorMaterial(
            const Ogre::String& matName,
            const Ogre::ColourValue& colour,
            bool depthCheck = true
        ) const;

        Ogre::HlmsSamplerblock mSamplerBlock{};
        std::array<Ogre::String, cSlotCount> mSlotMaterialNames{};
        bool mInitialized{ false };
    };
}
