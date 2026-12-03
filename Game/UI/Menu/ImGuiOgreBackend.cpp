// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/Menu/ImGuiOgreBackend.h"

#include <filesystem>
#include <vector>
#include <OgreImguiPrerequisites.h>
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <OgreImguiManager.h>
#include <OgreSceneManager.h>

#include "Game/Core/Graphics/PlatformPaths.h"
#include "Common/Utils/SystemUtils.h"

namespace MaxDoF::Game::UI::Menu
{
    ImGuiOgreBackend::~ImGuiOgreBackend()
    {
        shutdown();
    }

    std::string ImGuiOgreBackend::findSystemFontPath() const
    {
        std::vector<std::string> candidates = {
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
            "C:/Windows/Fonts/arial.ttf",
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/tahoma.ttf",
            "C:/Windows/Fonts/LiberationSans-Regular.ttf",
            "C:/Windows/Fonts/DejaVuSans.ttf",
#else
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
            "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
            "/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf",
            "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
            "/usr/share/fonts/noto/NotoSans-Regular.ttf",
            "/usr/share/fonts/truetype/freefont/FreeSans.ttf",
#endif
            Core::Graphics::PlatformPaths::getDataPath() + "Fonts/DejaVuSans.ttf"
        };

        for( const auto &path : candidates )
        {
            std::error_code ec;
            if( std::filesystem::exists( path, ec ) )
                return path;
        }

        MaxDoF_LOG_AND_ABORT( "No suitable TTF font with Cyrillic support found!" )
    }

    void ImGuiOgreBackend::initialize(
        SDL_Window *sdlWindow,
        Ogre::SceneManager *sceneManager,
        Ogre::ImguiManager *imguiManager )
    {
        if( mInitialized )
            return;

        mSdlWindow = sdlWindow;
        mSceneManager = sceneManager;
        mImguiManager = imguiManager;

        IMGUI_CHECKVERSION();
        if( !ImGui::GetCurrentContext() )
            ImGui::CreateContext();

        ImGuiIO &io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.IniFilename = nullptr;

        ImGui::StyleColorsDark();
        ImGuiStyle &style = ImGui::GetStyle();
        style.WindowRounding = 6.0f;
        style.FrameRounding = 4.0f;

        const std::string fontPath = findSystemFontPath();
        ImFont *font = io.Fonts->AddFontFromFileTTF(
            fontPath.c_str(),
            28.0f,
            nullptr,
            io.Fonts->GetGlyphRangesCyrillic()
        );
        if( !font )
            MaxDoF_LOG_AND_ABORT( "Failed to load font: " + fontPath )

        mImguiManager->setupFont( io.Fonts, false );
        ImGui_ImplSDL2_InitForOther( mSdlWindow );

        mInitialized = true;
    }

    void ImGuiOgreBackend::shutdown()
    {
        if( !mInitialized )
            return;

        ImGui_ImplSDL2_Shutdown();

        mImguiManager = nullptr;
        mSceneManager = nullptr;
        mSdlWindow = nullptr;
        mInitialized = false;
    }

    void ImGuiOgreBackend::processEvent( const SDL_Event &evt )
    {
        if( mInitialized && mRenderEnabled )
            ImGui_ImplSDL2_ProcessEvent( &evt );
    }

    void ImGuiOgreBackend::newFrame( float deltaTime )
    {
        if( !mInitialized || !mRenderEnabled || mFrameStarted )
            return;

        ImGuiIO &io = ImGui::GetIO();
        io.DeltaTime = ( deltaTime > 0.0f ) ? deltaTime : ( 1.0f / 60.0f );

        ImGui_ImplSDL2_NewFrame();
        int winW = 0, winH = 0;

        SDL_GetWindowSize( mSdlWindow, &winW, &winH );
        int fbW = 0, fbH = 0;
        SDL_GL_GetDrawableSize( mSdlWindow, &fbW, &fbH );
        if( fbW <= 0 || fbH <= 0 )
        {
            fbW = winW;
            fbH = winH;
        }

        io.DisplaySize = ImVec2( static_cast<float>( winW ), static_cast<float>( winH ) );
        if( winW > 0 && winH > 0 )
        io.DisplayFramebufferScale = ImVec2( static_cast<float>( fbW ) / winW, static_cast<float>( fbH ) / winH );

        ImGui::NewFrame();
        mFrameStarted = true;
    }

    void ImGuiOgreBackend::endFrame()
    {
        if( !mInitialized || !mFrameStarted )
            return;

        mFrameStarted = false;
        mImguiManager->prepareForRender( mSceneManager );
    }

    void ImGuiOgreBackend::setRenderEnabled( bool enabled ) noexcept
    {
        if( mRenderEnabled == enabled )
            return;

        mRenderEnabled = enabled;
        if( !mRenderEnabled )
            mNeedsClear = true;
    }

    void ImGuiOgreBackend::renderEmptyFrameIfNeeded()
    {
        if( !mNeedsClear || !mInitialized || mFrameStarted || !mImguiManager || !mSceneManager )
            return;

        mNeedsClear = false;
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        mImguiManager->prepareForRender( mSceneManager );
    }
}
