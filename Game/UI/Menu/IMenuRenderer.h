// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <string>
#include <vector>

namespace MaxDoF::Game::UI::Menu
{
    /// Абстрактный интерфейс рендеринга UI-виджетов.
    /// Позволяет в будущем заменить ImGui на нативный Ogre-Next UI (Overlay / ColibriGUI)
    /// без изменения логики экранов меню.
    class IMenuRenderer
    {
    public:
        virtual ~IMenuRenderer() = default;

        virtual void beginFrame( float deltaTime ) = 0;
        virtual void endFrame() = 0;

        /// Подложка-контейнер по центру экрана
        virtual bool beginCenteredPanel( const std::string &id, float width, float height ) = 0;
        virtual void endCenteredPanel() = 0;

        virtual void titleText( const std::string &text ) = 0;
        virtual void spacing( float pixels = 8.0f ) = 0;
        virtual bool button( const std::string &label, float width = -1.0f, float height = 40.0f ) = 0;
        virtual bool checkbox( const std::string &label, bool &value ) = 0;
        virtual bool combo( const std::string &label, const std::vector<std::string> &items, int &selectedIndex ) = 0;
        virtual bool inputInt( const std::string &label, int &value, int minVal, int maxVal ) = 0;
        virtual bool sliderFloat( const std::string &label, float &value, float minVal, float maxVal ) = 0;
    };
}
