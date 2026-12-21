// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/Menu/ImGuiMenuRenderer.h"

#include <cmath>

#include <OgreImguiPrerequisites.h>
#include <imgui.h>

#include "Game/UI/UiScale.h"

namespace MaxDoF::Game::UI::Menu
{
    void ImGuiMenuRenderer::initialize( SDL_Window *sdlWindow, Ogre::SceneManager *sceneManager, Ogre::ImguiManager *imguiManager )
    {
        mBackend.initialize( sdlWindow, sceneManager, imguiManager );
    }

    void ImGuiMenuRenderer::shutdown()
    {
        mBackend.shutdown();
    }

    void ImGuiMenuRenderer::processEvent( const SDL_Event &evt )
    {
        mBackend.processEvent( evt );
    }

    void ImGuiMenuRenderer::setActive( bool active )
    {
        mBackend.setRenderEnabled( active );
    }

    void ImGuiMenuRenderer::titleText( const std::string &text )
    {
        const float winWidth = ImGui::GetWindowSize().x;
        const float textWidth = ImGui::CalcTextSize( text.c_str() ).x;
        ImGui::SetCursorPosX( ( winWidth - textWidth ) * 0.5f );
        ImGui::TextUnformatted( text.c_str() );
    }

    bool ImGuiMenuRenderer::combo( const std::string &label, const std::vector<std::string> &items, int &selectedIndex )
    {
        if( items.empty() )
            return false;

        if( selectedIndex < 0 || selectedIndex >= static_cast<int>( items.size() ) )
            selectedIndex = 0;

        bool changed = false;
        ImGui::SetNextItemWidth( ImGui::GetContentRegionAvail().x );
        const std::string hiddenLabel = "##" + label;
        if( ImGui::BeginCombo( hiddenLabel.c_str(), items[selectedIndex].c_str() ) )
        {
            for( int i = 0; i < static_cast<int>( items.size() ); ++i )
            {
                const bool isSelected = ( selectedIndex == i );
                if( ImGui::Selectable( items[i].c_str(), isSelected ) )
                {
                    selectedIndex = i;
                    changed = true;
                }
                if( isSelected )
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        return changed;
    }

    bool ImGuiMenuRenderer::inputInt( const std::string &label, int &value, int minVal, int maxVal )
    {
        ImGui::TextUnformatted( label.c_str() );
        ImGui::SetNextItemWidth( ImGui::GetContentRegionAvail().x );
        const std::string hiddenLabel = "##" + label;
        if( ImGui::InputInt( hiddenLabel.c_str(), &value, 1, 10 ) )
        {
            value = std::clamp( value, minVal, maxVal );
            return true;
        }
        return false;
    }

    void ImGuiMenuRenderer::beginFrame( float deltaTime )
    {
        mBackend.newFrame( deltaTime );

        const ImGuiViewport *viewport = ImGui::GetMainViewport();
        const float screenHeight = viewport ? viewport->Size.y : UiScale::cReferenceHeight;
        mUiScale = UiScale::GetScale( screenHeight );

        // Базовый шрифт загружен размером 28.0f в ImGuiOgreBackend, масштабируем к целевому cBaseMenuFontPx
        ImGui::GetIO().FontGlobalScale = UiScale::GetMenuFontSize( screenHeight ) / 28.0f;
    }

    void ImGuiMenuRenderer::endFrame()
    {
        mBackend.endFrame();
    }

    bool ImGuiMenuRenderer::beginCenteredPanel( const std::string &id, float width, float height )
    {
        const ImGuiViewport *viewport = ImGui::GetMainViewport();
        ImVec2 center = viewport->GetCenter();
        ImGui::SetNextWindowPos( center, ImGuiCond_Always, ImVec2( 0.5f, 0.5f ) );

        const float scaledHeight = ( height > 0.0f ) ? ( height * mUiScale ) : 0.0f;
        ImGui::SetNextWindowSize( ImVec2( width * mUiScale, scaledHeight ), ImGuiCond_Always );

        ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 16.0f * mUiScale, 16.0f * mUiScale ) );
        ImGui::PushStyleVar( ImGuiStyleVar_ItemSpacing, ImVec2( 8.0f * mUiScale, 8.0f * mUiScale ) );

        ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoTitleBar;

        if( height <= 0.0f )
            flags |= ImGuiWindowFlags_AlwaysAutoResize;

        return ImGui::Begin( id.c_str(), nullptr, flags );
    }

    void ImGuiMenuRenderer::endCenteredPanel()
    {
        ImGui::End();
        ImGui::PopStyleVar( 2 );
    }

    void ImGuiMenuRenderer::spacing( float pixels )
    {
        ImGui::Dummy( ImVec2( 0.0f, pixels * mUiScale ) );
    }

    bool ImGuiMenuRenderer::button( const std::string &label, float width, float height )
    {
        const float actualWidth = ( width < 0.0f ) ? ImGui::GetContentRegionAvail().x : ( width * mUiScale );
        return ImGui::Button( label.c_str(), ImVec2( actualWidth, height * mUiScale ) );
    }

    bool ImGuiMenuRenderer::checkbox( const std::string &label, bool &value )
    {
        return ImGui::Checkbox( label.c_str(), &value );
    }

    bool ImGuiMenuRenderer::sliderFloat( const std::string &label, float &value, float minVal, float maxVal )
    {
        ImGui::TextUnformatted( label.c_str() );
        ImGui::SetNextItemWidth( ImGui::GetContentRegionAvail().x );
        const std::string hiddenLabel = "##" + label;
        return ImGui::SliderFloat( hiddenLabel.c_str(), &value, minVal, maxVal, "%.2f" );
    }

}
