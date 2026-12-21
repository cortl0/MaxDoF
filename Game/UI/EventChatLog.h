// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <cstddef>
#include <deque>
#include <string>

#include <OgreColourValue.h>
#include <OgreOverlay.h>
#include <OgreTextAreaOverlayElement.h>

namespace MaxDoF::Game::UI
{
    class EventChatLog
    {
    public:
        static constexpr std::size_t cMaxVisibleLines = 6;

        void Create(Ogre::v1::Overlay* parentOverlay);
        void UpdateLayout(float screenHeightPx);
        void Update(float deltaTime);

        void PushMessage
        (
            const std::string& text,
            const Ogre::ColourValue& colour = Ogre::ColourValue(0.85f, 0.95f, 1.0f, 1.0f),
            float lifetimeSec = 10.0f
        );

        void Clear();

    private:
        struct ChatEntry
        {
            std::string text;
            Ogre::ColourValue colour;
            float timeLeft = 10.0f;
        };

        void RefreshOverlayElements();

        std::deque<ChatEntry> mEntries;
        std::array<Ogre::v1::TextAreaOverlayElement*, cMaxVisibleLines> mLineTexts{};
        std::array<Ogre::v1::TextAreaOverlayElement*, cMaxVisibleLines> mLineShadows{};
        bool mDirty{ false };
    };
}
