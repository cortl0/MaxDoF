// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/World/Engine/DisappearEffect.h"

#include <cmath>
#include <string>
#include <vector>

#include <OgreFrameListener.h>
#include <OgreHlmsManager.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreItem.h>
#include <OgreRoot.h>

#include "Common/World/Engine/Manager.h"
#include "Game/World/Engine/Graphics.h"

namespace MaxDoF::Game::World::Engine
{
    namespace
    {
        constexpr float cBlue = 12.0f;
        constexpr float cRefFps = 60.0f;
        constexpr float cDecayPerRefFrame = 0.94f;

        struct Blast
        {
            Ogre::SceneNode* node;
            Ogre::HlmsUnlitDatablock* db;
            JPH::RVec3 pos;
            float growSpeed;
        };

        auto* unlit()
        {
            return static_cast<Ogre::HlmsUnlit*>(Ogre::Root::getSingleton().getHlmsManager()->getHlms(Ogre::HLMS_UNLIT));
        }

        struct Updater final : Ogre::FrameListener
        {
            Common::World::Engine::Manager* mgr{ nullptr };
            std::vector<Blast> blasts;
            uint32_t nextId{ 0 };

            void clearAll()
            {
                if (!mgr)
                {
                    blasts.clear();
                    return;
                }

                auto* hlms = unlit();
                for (auto& b : blasts)
                {
                    if (b.node)
                        mgr->getGraphics().destroyNodeRecursively(b.node);
                    if (b.db && hlms)
                        hlms->destroyDatablock(b.db->getName());
                }
                blasts.clear();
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
                const float decay = std::pow(cDecayPerRefFrame, dt * cRefFps);

                for (size_t i = 0; i < blasts.size(); )
                {
                    auto& b = blasts[i];
                    auto c = b.db->getColour();
                    const float alfa = 1.0f - (cBlue - c.b) / cBlue;
                    c = Ogre::ColourValue(c.r * decay, c.g * decay, c.b * decay, alfa);

                    if (c.a <= -1.0f)
                    {
                        mgr->getGraphics().destroyNodeRecursively(b.node);
                        unlit()->destroyDatablock(b.db->getName());
                        blasts[i] = blasts.back();
                        blasts.pop_back();
                        continue;
                    }

                    b.db->setColour(c);
                    const JPH::Vec3 local(b.pos - ship);
                    b.node->setPosition(local.GetX(), local.GetY(), local.GetZ());
                    b.node->setScale(b.node->getScale() + b.growSpeed * dt);
                    ++i;
                }
                return true;
            }
        } gUpdater;
    }

    void DisappearEffect::spawn(Common::World::Engine::Manager& manager, const JPH::RVec3& worldPos, float maxRadius)
    {
        if (!gUpdater.mgr)
        {
            gUpdater.mgr = &manager;
            Ogre::Root::getSingleton().addFrameListener(&gUpdater);
        }

        Ogre::HlmsMacroblock macro;
        macro.mDepthWrite = false;
        macro.mCullMode = Ogre::CULL_NONE;

        Ogre::HlmsBlendblock blend;
        blend.setBlendType(Ogre::SBT_TRANSPARENT_ALPHA);

        const auto name = "Blast_" + std::to_string(++gUpdater.nextId);
        auto* db = static_cast<Ogre::HlmsUnlitDatablock*>(unlit()->createDatablock(name, name, macro, blend, {}));
        db->setUseColour(true);
        db->setColour(Ogre::ColourValue(2.4f, 7.2f, cBlue, 1.0f));

        const JPH::Vec3 local(worldPos - manager.getBodyInterface()->GetPosition(manager.getShipBodyId()));
        auto* node = manager.getGraphics().createSphere({ { local.GetX(), local.GetY(), local.GetZ() }, Ogre::Quaternion::IDENTITY }, 1.0f);
        node->setScale(Ogre::Vector3(0.04f));

        auto* item = static_cast<Ogre::Item*>(node->getAttachedObject(0));
        item->setDatablock(db);
        item->setCastShadows(false);

        gUpdater.blasts.push_back({ node, db, worldPos, maxRadius * 5.0f / 0.7f });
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
