// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Game/UI/EventChatLog.h"

#include <algorithm>

#include <OgreOverlayContainer.h>
#include <OgreOverlayManager.h>

#include "Game/UI/UiScale.h"

namespace MaxDoF::Game::UI
{
    void EventChatLog::Create(Ogre::v1::Overlay* parentOverlay)
    {
        if (!parentOverlay)
            return;

        auto& overlayManager = Ogre::v1::OverlayManager::getSingleton();

        auto* chatRoot = static_cast<Ogre::v1::OverlayContainer*>(
            overlayManager.createOverlayElement("Panel", "EventChatRootPanel")
        );
        chatRoot->setMetricsMode(Ogre::v1::GMM_PIXELS);
        chatRoot->setDimensions(0.0f, 0.0f);
        chatRoot->setHorizontalAlignment(Ogre::v1::GHA_LEFT);
        chatRoot->setVerticalAlignment(Ogre::v1::GVA_BOTTOM);
        chatRoot->setLeft(0.0f);
        chatRoot->setTop(0.0f);

        for (std::size_t i = 0; i < cMaxVisibleLines; ++i)
        {
            const Ogre::String shadowName = "EventChatShadow_" + std::to_string(i);
            auto* shadow = static_cast<Ogre::v1::TextAreaOverlayElement*>(
                overlayManager.createOverlayElement("TextArea", shadowName)
            );
            shadow->setMetricsMode(Ogre::v1::GMM_PIXELS);
            shadow->setFontName("HudCyrillicFont");
            shadow->setAlignment(Ogre::v1::TextAreaOverlayElement::Left);
            shadow->setColour(Ogre::ColourValue::Black);
            shadow->hide();

            const Ogre::String textName = "EventChatText_" + std::to_string(i);
            auto* text = static_cast<Ogre::v1::TextAreaOverlayElement*>(
                overlayManager.createOverlayElement("TextArea", textName)
            );
            text->setMetricsMode(Ogre::v1::GMM_PIXELS);
            text->setFontName("HudCyrillicFont");
            text->setAlignment(Ogre::v1::TextAreaOverlayElement::Left);
            text->hide();

            chatRoot->addChild(shadow);
            chatRoot->addChild(text);

            mLineShadows[i] = shadow;
            mLineTexts[i] = text;
        }

        parentOverlay->add2D(chatRoot);
        UpdateLayout(UiScale::cReferenceHeight);
    }

    void EventChatLog::UpdateLayout(float screenHeightPx)
    {
        const float scale = UiScale::GetScale(screenHeightPx);
        const float fontHeight = UiScale::GetHudFontSize(screenHeightPx) * 0.85f;
        const float lineStep = fontHeight + 6.0f * scale;
        const float leftMargin = 24.0f * scale;
        const float bottomMargin = 28.0f * scale;
        const float shadowOffset = std::max(1.0f, 2.0f * scale);

        // Индекс 0 — самая нижняя (свежая) строка, выше идут более старые сообщения
        for (std::size_t i = 0; i < cMaxVisibleLines; ++i)
        {
            const float yPos = -(bottomMargin + static_cast<float>(i + 1) * lineStep);
            if (mLineTexts[i])
            {
                mLineTexts[i]->setCharHeight(fontHeight);
                mLineTexts[i]->setPosition(leftMargin, yPos);
            }
            if (mLineShadows[i])
            {
                mLineShadows[i]->setCharHeight(fontHeight);
                mLineShadows[i]->setPosition(leftMargin + shadowOffset, yPos + shadowOffset);
            }
        }
    }

    void EventChatLog::PushMessage(const std::string& text, const Ogre::ColourValue& colour, float lifetimeSec)
    {
        if (text.empty())
            return;

        mEntries.push_front(ChatEntry{
            .text = text,
            .colour = colour,
            .timeLeft = lifetimeSec
        });

        while (mEntries.size() > cMaxVisibleLines)
            mEntries.pop_back();

        mDirty = true;
    }

    void EventChatLog::Clear()
    {
        mEntries.clear();
        mDirty = true;
        RefreshOverlayElements();
    }

    void EventChatLog::Update(float deltaTime)
    {
        if (!mEntries.empty())
        {
            for (auto& entry : mEntries)
                entry.timeLeft -= deltaTime;

            while (!mEntries.empty() && mEntries.back().timeLeft <= 0.0f)
            {
                mEntries.pop_back();
                mDirty = true;
            }
        }

        if (mDirty)
        {
            mDirty = false;
            RefreshOverlayElements();
        }
    }

    void EventChatLog::RefreshOverlayElements()
    {
        for (std::size_t i = 0; i < cMaxVisibleLines; ++i)
        {
            if (i < mEntries.size())
            {
                const auto& entry = mEntries[i];
                if (mLineTexts[i])
                {
                    mLineTexts[i]->setCaption(Ogre::v1::DisplayString(entry.text.c_str()));
                    mLineTexts[i]->setColour(entry.colour);
                    mLineTexts[i]->show();
                }
                if (mLineShadows[i])
                {
                    mLineShadows[i]->setCaption(Ogre::v1::DisplayString(entry.text.c_str()));
                    mLineShadows[i]->show();
                }
            }
            else
            {
                if (mLineTexts[i])   mLineTexts[i]->hide();
                if (mLineShadows[i]) mLineShadows[i]->hide();
            }
        }
    }
}
