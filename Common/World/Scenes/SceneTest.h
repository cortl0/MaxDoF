// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <vector>

#include "Common/World/Scenes/Scene.h"

namespace MaxDoF::Common::World::Scenes
{
    class SceneTest : public Scene
    {
        static constexpr double mapHalfSize{75.0f};

#ifdef MAXDOF_CLIENT_BUILD
        std::vector<Ogre::SceneNode*> mAudioTestSpheres;
        std::vector<JPH::RVec3> mAudioTestSpherePositions;
        void createAudioHelixSpheres();
        void createStaticLights();
#endif
        void createMapBoundaries();

    public:
        SceneTest(World::Engine::Manager&);
        ~SceneTest() override;
        void CreateScene() override;
        const char* GetObjectivesLocalizationKey() const noexcept override { return "help.scene.test"; }
        void Update(float timeSinceLast) override;
    };
}
