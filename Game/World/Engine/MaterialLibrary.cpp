// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Engine/MaterialLibrary.h"

#include <OgreHlmsManager.h>
#include <OgreHlmsPbs.h>
#include <OgreHlmsPbsDatablock.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreItem.h>
#include <OgreRoot.h>
#include <OgreTextureGpuManager.h>

#include "Game/Core/Graphics/PlatformPaths.h"
#include "Game/Core/Textures/ConfigFactory.h"
#include "Game/Core/Textures/Generator.h"

namespace MaxDoF::Game::World::Engine
{
    void MaterialLibrary::initialize()
    {
        if (mInitialized)
            return;

        mSamplerBlock.mU = Ogre::TAM_WRAP;
        mSamplerBlock.mV = Ogre::TAM_WRAP;
        mSamplerBlock.mW = Ogre::TAM_WRAP;

        auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();
        auto* hlmsPbs = static_cast<Ogre::HlmsPbs*>(hlmsManager->getHlms(Ogre::HLMS_PBS));

        for (std::size_t i = 0; i < cSlotCount; ++i)
        {
            const Ogre::String matName = "MaxDoF_SlotMaterial_" + std::to_string(i);
            mSlotMaterialNames[i] = matName;

            if (!hlmsPbs->getDatablock(matName))
            {
                auto* datablock = static_cast<Ogre::HlmsPbsDatablock*>(
                    hlmsPbs->createDatablock(
                        matName, matName,
                        Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec()
                    )
                );
                datablock->setRoughness(0.5f);
                datablock->setSpecular(Ogre::Vector3(0.1f));
            }
        }

        mInitialized = true;
        regenerateSceneTextures();
    }

    void MaterialLibrary::generateTextureFilesOnDisk() const
    {
        Core::Textures::Generator generator;
        const Ogre::String dataPath = Core::Graphics::PlatformPaths::getDataPath();

        for (std::size_t i = 0; i < cSlotCount; ++i)
        {
            const auto cfg = Core::Textures::ConfigFactory::CreateRandom(8);
            generator.SaveToPng(cfg, dataPath + "Textures/texture_" + std::to_string(i) + ".png");
        }
    }

    void MaterialLibrary::regenerateSceneTextures()
    {
        if (!mInitialized)
            return;

        generateTextureFilesOnDisk();

        Ogre::Root& root = Ogre::Root::getSingleton();
        auto* hlmsPbs = static_cast<Ogre::HlmsPbs*>(root.getHlmsManager()->getHlms(Ogre::HLMS_PBS));
        auto* textureGpuManager = root.getRenderSystem()->getTextureGpuManager();

        for (std::size_t i = 0; i < cSlotCount; ++i)
        {
            const Ogre::String texFileName = "texture_" + std::to_string(i) + ".png";

            if (Ogre::TextureGpu* oldTex = textureGpuManager->findTextureNoThrow(texFileName))
            {
                textureGpuManager->destroyTexture(oldTex);
            }

            Ogre::TextureGpu* texture = textureGpuManager->createOrRetrieveTexture(
                texFileName,
                Ogre::GpuPageOutStrategy::Discard,
                Ogre::TextureFlags::AutomaticBatching,
                Ogre::TextureTypes::Type2D,
                Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME
            );
            texture->scheduleTransitionTo(Ogre::GpuResidency::Resident);

            if (auto* datablock = static_cast<Ogre::HlmsPbsDatablock*>(hlmsPbs->getDatablock(mSlotMaterialNames[i])))
            {
                datablock->setTexture(Ogre::PBSM_DIFFUSE, texture, &mSamplerBlock);
            }
        }

        textureGpuManager->waitForStreamingCompletion();
    }

    const Ogre::String& MaterialLibrary::getSlotMaterialName(TextureSlot slot) const noexcept
    {
        const std::size_t idx = static_cast<std::size_t>(slot);
        return mSlotMaterialNames[(idx < cSlotCount) ? idx : 0];
    }

    Ogre::String MaterialLibrary::getBlackArtifactMaterialName() const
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
        return matName;
    }

    Ogre::String MaterialLibrary::ensureUnlitColorMaterial(
        const Ogre::String& matName,
        const Ogre::ColourValue& colour,
        bool depthCheck) const
    {
        auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();
        auto* hlmsUnlit = static_cast<Ogre::HlmsUnlit*>(hlmsManager->getHlms(Ogre::HLMS_UNLIT));
        if (!hlmsUnlit->getDatablock(matName))
        {
            auto* unlitDatablock = static_cast<Ogre::HlmsUnlitDatablock*>(
                hlmsUnlit->createDatablock(matName, matName, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec())
            );
            unlitDatablock->setUseColour(true);
            unlitDatablock->setColour(colour);

            if (!depthCheck)
            {
                Ogre::HlmsMacroblock macro = *unlitDatablock->getMacroblock();
                macro.mDepthCheck = false;
                macro.mDepthWrite = false;
                unlitDatablock->setMacroblock(macro);
            }
        }
        return matName;
    }

    Ogre::String MaterialLibrary::getWhiteMedkitMaterialName() const
    {
        return ensureUnlitColorMaterial("MedkitMaterial_White", Ogre::ColourValue(1.0f, 1.0f, 1.0f, 1.0f));
    }

    Ogre::String MaterialLibrary::getBuoyMaterialName(Common::Types::BuoyColor color) const
    {
        using Common::Types::BuoyColor;
        switch (color)
        {
            case BuoyColor::Red:    return ensureUnlitColorMaterial("BuoyMaterial_Red",    Ogre::ColourValue(1.0f, 0.15f, 0.15f, 1.0f));
            case BuoyColor::Blue:   return ensureUnlitColorMaterial("BuoyMaterial_Blue",   Ogre::ColourValue(0.15f, 0.55f, 1.0f, 1.0f));
            case BuoyColor::Green:  return ensureUnlitColorMaterial("BuoyMaterial_Green",  Ogre::ColourValue(0.15f, 1.0f, 0.25f, 1.0f));
            case BuoyColor::Yellow: return ensureUnlitColorMaterial("BuoyMaterial_Yellow", Ogre::ColourValue(1.0f, 0.9f, 0.15f, 1.0f));
            case BuoyColor::Cyan:   return ensureUnlitColorMaterial("BuoyMaterial_Cyan",   Ogre::ColourValue(0.15f, 1.0f, 0.95f, 1.0f));
        }
        return ensureUnlitColorMaterial("BuoyMaterial_Blue", Ogre::ColourValue(0.15f, 0.55f, 1.0f, 1.0f));
    }

    Ogre::String MaterialLibrary::getTranslucentHeadMaterialName() const
    {
        const Ogre::String matName = "CalibrationHeadMaterial_Translucent";
        auto* hlmsManager = Ogre::Root::getSingleton().getHlmsManager();
        auto* hlmsUnlit = static_cast<Ogre::HlmsUnlit*>(hlmsManager->getHlms(Ogre::HLMS_UNLIT));
        if (!hlmsUnlit->getDatablock(matName))
        {
            Ogre::HlmsMacroblock macro;
            macro.mDepthWrite = false;
            macro.mCullMode = Ogre::CULL_NONE;

            Ogre::HlmsBlendblock blend;
            blend.setBlendType(Ogre::SBT_TRANSPARENT_ALPHA);

            auto* unlitDatablock = static_cast<Ogre::HlmsUnlitDatablock*>(
                hlmsUnlit->createDatablock(matName, matName, macro, blend, Ogre::HlmsParamVec())
            );
            unlitDatablock->setUseColour(true);
            unlitDatablock->setColour(Ogre::ColourValue(0.18f, 0.92f, 1.0f, 0.30f));
        }
        return matName;
    }

    void MaterialLibrary::applyTextureToItem(Ogre::Item* item, const Ogre::String& textureFileName) const
    {
        if (!item)
            return;

        Ogre::HlmsDatablock* baseDatablock = item->getSubItem(0)->getDatablock();
        if (baseDatablock->getCreator()->getType() == Ogre::HLMS_PBS)
        {
            auto* pbsDatablock = static_cast<Ogre::HlmsPbsDatablock*>(baseDatablock);
            auto* textureGpuManager = Ogre::Root::getSingleton().getRenderSystem()->getTextureGpuManager();

            Ogre::TextureGpu* newTexture = textureGpuManager->createOrRetrieveTexture(
                textureFileName,
                Ogre::GpuPageOutStrategy::Discard,
                Ogre::TextureFlags::AutomaticBatching,
                Ogre::TextureTypes::Type2D,
                Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME
            );
            newTexture->scheduleTransitionTo(Ogre::GpuResidency::Resident);
            pbsDatablock->setTexture(Ogre::PBSM_DIFFUSE, newTexture, &mSamplerBlock);
        }
    }

    void MaterialLibrary::applyUniqueTextureToItem(
        Ogre::Item* item,
        const Ogre::String& textureFileName,
        const Ogre::String& uniqueMaterialName) const
    {
        if (!item)
            return;

        Ogre::Root& root = Ogre::Root::getSingleton();
        auto* hlmsPbs = static_cast<Ogre::HlmsPbs*>(root.getHlmsManager()->getHlms(Ogre::HLMS_PBS));
        auto* textureGpuManager = root.getRenderSystem()->getTextureGpuManager();

        auto* uniqueDatablock = static_cast<Ogre::HlmsPbsDatablock*>(hlmsPbs->getDatablock(uniqueMaterialName));
        if (!uniqueDatablock)
        {
            uniqueDatablock = static_cast<Ogre::HlmsPbsDatablock*>(
                hlmsPbs->createDatablock(
                    uniqueMaterialName, uniqueMaterialName,
                    Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec()
                )
            );
            uniqueDatablock->setRoughness(0.5f);
            uniqueDatablock->setSpecular(Ogre::Vector3(0.1f));
        }

        Ogre::TextureGpu* texture = textureGpuManager->createOrRetrieveTexture(
            textureFileName,
            Ogre::GpuPageOutStrategy::Discard,
            Ogre::TextureFlags::AutomaticBatching,
            Ogre::TextureTypes::Type2D,
            Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME
        );
        texture->scheduleTransitionTo(Ogre::GpuResidency::Resident);
        uniqueDatablock->setTexture(Ogre::PBSM_DIFFUSE, texture, &mSamplerBlock);
        item->setDatablock(uniqueDatablock);
    }
}
