// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Engine/DisappearEffect.h"

#include <array>
#include <cmath>
#include <string>
#include <vector>

#include <OgreFrameListener.h>
#include <OgreHlmsManager.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreItem.h>
#include <OgreLight.h>
#include <OgreRoot.h>
#include <OgreSceneManager.h>

#include "Common/World/Engine/Manager.h"
#include "Game/World/Engine/Graphics.h"

namespace MaxDoF::Game::World::Engine
{
    namespace
    {
        constexpr float cBlue = 12.0f;
        constexpr float cDecay = -41.5888f;
        constexpr float cInitialLightPower = 25.0f;
        constexpr float cLightRadius = 20.0f;
        constexpr float cExplosionMoveFactor = 0.25f;
        constexpr std::size_t cMaxBlastLights = 6;

        struct Blast
        {
            Ogre::SceneNode* node{ nullptr };
            Ogre::HlmsUnlitDatablock* db{ nullptr };
            Ogre::Light* light{ nullptr };
            JPH::RVec3 pos;
            JPH::Vec3 normal{ JPH::Vec3::sAxisY() };
            float growSpeed{ 0.0f };
            float lightPower{ 0.0f };
        };

        auto* unlit()
        {
            return static_cast<Ogre::HlmsUnlit*>(Ogre::Root::getSingleton().getHlmsManager()->getHlms(Ogre::HLMS_UNLIT));
        }

        struct Updater final : Ogre::FrameListener
        {
            Common::World::Engine::Manager* mgr{ nullptr };
            std::vector<Blast> blasts;
            std::array<Ogre::Light*, cMaxBlastLights> lightPool{};
            uint32_t nextId{ 0 };

            void detachLightFromBlast(Blast& b)
            {
                if (!b.light)
                    return;

                if (b.light->getParentSceneNode())
                    b.light->getParentSceneNode()->detachObject(b.light);
                b.light->setPowerScale(0.0f);
                b.light->setVisible(false);
                b.light = nullptr;
            }

            Ogre::Light* acquireLight()
            {
                if (!mgr)
                    return nullptr;

                auto* gfxSys = mgr->getGraphics().getGraphicsSystem();
                auto* sceneMgr = gfxSys ? gfxSys->getSceneManager() : nullptr;
                if (!sceneMgr)
                    return nullptr;

                for (Ogre::Light*& slot : lightPool)
                {
                    if (!slot)
                    {
                        slot = sceneMgr->createLight();
                        slot->setType(Ogre::Light::LT_POINT);
                        slot->setCastShadows(false);
                        slot->setDiffuseColour(0.2f, 0.6f, 1.0f);
                        slot->setSpecularColour(0.2f, 0.6f, 1.0f);
                        slot->setAttenuation(cLightRadius, 1.0f, 0.2f, 0.05f);
                        slot->setVisible(false);
                    }

                    if (!slot->getParentSceneNode())
                        return slot;
                }

                // Все источники пула заняты: забираем свет у самой тусклой активной вспышки
                Blast* dimmest = nullptr;
                for (auto& b : blasts)
                {
                    if (b.light && (!dimmest || b.lightPower < dimmest->lightPower))
                        dimmest = &b;
                }

                if (dimmest)
                {
                    Ogre::Light* reused = dimmest->light;
                    detachLightFromBlast(*dimmest);
                    return reused;
                }

                return nullptr;
            }
            void clearAll()
            {
                if (!mgr)
                {
                    blasts.clear();
                    lightPool.fill(nullptr);
                    return;
                }

                auto* hlms = unlit();
                for (auto& b : blasts)
                {
                    detachLightFromBlast(b);
                    if (b.node)
                        mgr->getGraphics().destroyNodeRecursively(b.node);
                    if (b.db && hlms)
                        hlms->destroyDatablock(b.db->getName());
                }
                blasts.clear();

                auto* gfxSys = mgr->getGraphics().getGraphicsSystem();
                auto* sceneMgr = gfxSys ? gfxSys->getSceneManager() : nullptr;
                for (Ogre::Light*& slot : lightPool)
                {
                    if (slot)
                    {
                        if (slot->getParentSceneNode())
                            slot->getParentSceneNode()->detachObject(slot);
                        if (sceneMgr)
                            sceneMgr->destroyLight(slot);
                        slot = nullptr;
                    }
                }
            }

            bool frameRenderingQueued(const Ogre::FrameEvent& evt) override
            {
                if (blasts.empty() || !mgr)
                    return true;

                const JPH::BodyID shipId = mgr->getShipBodyId();
                auto* bodyInterface = mgr->getBodyInterface();
                if (shipId.IsInvalid() || !bodyInterface || !bodyInterface->IsAdded(shipId))
                {
                    clearAll();
                    return true;
                }

                const JPH::RVec3 ship = bodyInterface->GetPosition(shipId);
                const float dt = evt.timeSinceLastFrame;
                const float decay = std::exp(cDecay * dt);

                for (size_t i = 0; i < blasts.size(); )
                {
                    auto& b = blasts[i];
                    auto c = b.db->getColour();
                    const float alfa = 1.0f - (cBlue - c.b) / cBlue;
                    c = Ogre::ColourValue(c.r * decay, c.g * decay, c.b * decay, alfa);

                    if (c.a <= -1.0f)
                    {
                        detachLightFromBlast(b);
                        mgr->getGraphics().destroyNodeRecursively(b.node);
                        unlit()->destroyDatablock(b.db->getName());
                        blasts[i] = blasts.back();
                        blasts.pop_back();
                        continue;
                    }

                    b.db->setColour(c);
                    if (b.light)
                    {
                        b.lightPower *= decay;
                        b.light->setPowerScale(b.lightPower);
                    }

                    const float currentRadius = b.node->getScale().x + b.growSpeed * dt;
                    b.node->setScale(Ogre::Vector3(currentRadius));

                    const JPH::RVec3 centerWorld = b.pos + JPH::RVec3(b.normal) * static_cast<double>(currentRadius) * cExplosionMoveFactor;
                    const JPH::Vec3 local(centerWorld - ship);
                    b.node->setPosition(local.GetX(), local.GetY(), local.GetZ());
                    ++i;
                }
                return true;
            }
        } gUpdater;
    }

    void DisappearEffect::spawn(
        Common::World::Engine::Manager& manager,
        const JPH::RVec3& worldPos,
        const JPH::Vec3& normal,
        float maxRadius)
    {
        if (!gUpdater.mgr)
        {
            gUpdater.mgr = &manager;
            Ogre::Root::getSingleton().addFrameListener(&gUpdater);
        }

        const JPH::Vec3 unitNormal = (normal.LengthSq() > 1e-6f) ? normal.Normalized() : JPH::Vec3::sAxisY();
        constexpr float cInitialRadius = 0.04f;

        Ogre::HlmsMacroblock macro;
        macro.mDepthWrite = false;
        macro.mCullMode = Ogre::CULL_NONE;

        Ogre::HlmsBlendblock blend;
        blend.setBlendType(Ogre::SBT_TRANSPARENT_ALPHA);

        const auto name = "Blast_" + std::to_string(++gUpdater.nextId);
        auto* db = static_cast<Ogre::HlmsUnlitDatablock*>(unlit()->createDatablock(name, name, macro, blend, {}));
        db->setUseColour(true);
        db->setColour(Ogre::ColourValue(2.4f, 7.2f, cBlue, 1.0f));

        const JPH::RVec3 startCenter = worldPos + JPH::RVec3(unitNormal) * static_cast<double>(cInitialRadius) * cExplosionMoveFactor;
        const JPH::Vec3 local(startCenter - manager.getBodyInterface()->GetPosition(manager.getShipBodyId()));
        auto* node = manager.getGraphics().createSphere({ { local.GetX(), local.GetY(), local.GetZ() }, Ogre::Quaternion::IDENTITY }, 1.0f);
        node->setScale(Ogre::Vector3(cInitialRadius));

        auto* item = static_cast<Ogre::Item*>(node->getAttachedObject(0));
        item->setDatablock(db);
        item->setCastShadows(false);

        Ogre::Light* light = gUpdater.acquireLight();
        if (light)
        {
            node->attachObject(light);
            light->setPowerScale(cInitialLightPower);
            light->setVisible(true);
        }

        gUpdater.blasts.push_back({ node, db, light, worldPos, unitNormal, maxRadius, cInitialLightPower });
    }

    void DisappearEffect::clear()
    {
        gUpdater.clearAll();
        if (gUpdater.mgr)
        {
            if (auto* root = Ogre::Root::getSingletonPtr())
                root->removeFrameListener(&gUpdater);
            gUpdater.mgr = nullptr;
        }
    }
}
