// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include "Game/UI/Menu/IMenuRenderer.h"
#include "Game/UI/Menu/ImGuiOgreBackend.h"

namespace MaxDoF::Game::UI::Menu
{
    class ImGuiMenuRenderer final : public IMenuRenderer
    {
        ImGuiOgreBackend mBackend;
        float mUiScale{ 1.0f };

    public:
        void initialize( SDL_Window *sdlWindow, Ogre::SceneManager *sceneManager, Ogre::ImguiManager *imguiManager );
        void shutdown();

        void processEvent( const SDL_Event &evt );
        void setActive( bool active );

        void beginFrame( float deltaTime ) override;
        void endFrame() override;

        bool beginCenteredPanel( const std::string &id, float width, float height ) override;
        void endCenteredPanel() override;

        void titleText( const std::string &text ) override;
        void spacing( float pixels = 8.0f ) override;
        bool button( const std::string &label, float width = -1.0f, float height = 40.0f ) override;
        bool checkbox( const std::string &label, bool &value ) override;
        bool combo( const std::string &label, const std::vector<std::string> &items, int &selectedIndex ) override;
        bool inputInt( const std::string &label, int &value, int minVal, int maxVal ) override;
        void renderEmptyFrameIfNeeded() { mBackend.renderEmptyFrameIfNeeded(); }
        bool sliderFloat( const std::string &label, float &value, float minVal, float maxVal ) override;
    };
}
