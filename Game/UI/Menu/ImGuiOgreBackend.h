// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <string>
#include <SDL.h>
#include <OgrePrerequisites.h>

namespace Ogre
{
    class ImguiManager;
}

namespace MaxDoF::Game::UI::Menu
{
    /// Мост между SDL2, Dear ImGui и Ogre-Next 4.0 (через официальный компонент OgreNextImgui).
    class ImGuiOgreBackend final
    {
        SDL_Window *mSdlWindow{ nullptr };
        Ogre::SceneManager *mSceneManager{ nullptr };
        Ogre::ImguiManager *mImguiManager{ nullptr };
        bool mInitialized{ false };
        bool mRenderEnabled{ false };
        bool mFrameStarted{ false };
        bool mNeedsClear{ false };

        std::string findSystemFontPath() const;

    public:
        ImGuiOgreBackend() = default;
        ~ImGuiOgreBackend();

        void initialize( SDL_Window *sdlWindow, Ogre::SceneManager *sceneManager, Ogre::ImguiManager *imguiManager );
        void shutdown();

        void processEvent( const SDL_Event &evt );
        void newFrame( float deltaTime );
        void endFrame();
        void renderEmptyFrameIfNeeded();
        void setRenderEnabled( bool enabled ) noexcept;
    };
}
