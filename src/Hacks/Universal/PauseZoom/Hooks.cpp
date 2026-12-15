#include "HidePause.hpp"
#include "ZoomInterceptNode.hpp"
#include "FreeCam.hpp"
#include <Geode/modify/PauseLayer.hpp>

class $modify (ZoomPauseLayer, PauseLayer)
{
    struct Fields
    {
        ZoomInterceptNode* node = nullptr;

        ~Fields()
        {
            qolmod::freecam::removeOverlay();
        }
    };

    bool shouldHidePause()
    {
        if (HidePauseMenu::get()->getRealEnabled())
            return true;

        // Flashback shows the level, not the menu
        if (qolmod::freecam::isFlashback() || qolmod::freecam::active() || m_fields->node->isZooming())
            return true;

        return false;
    }

    void updateVisibility(float dt)
    {
        qolmod::freecam::syncOverlay();
        this->setVisible(!shouldHidePause());
    }

    // a finger resting on a button during a pinch must not press it
    bool isPinchPress(CCObject* sender)
    {
        return sender && m_fields->node && m_fields->node->isFromPinch();
    }

    void onResume(CCObject* sender)
    {
        if (!isPinchPress(sender))
            PauseLayer::onResume(sender);
    }

    void onRestart(CCObject* sender)
    {
        if (!isPinchPress(sender))
            PauseLayer::onRestart(sender);
    }

    void onQuit(CCObject* sender)
    {
        if (!isPinchPress(sender))
            PauseLayer::onQuit(sender);
    }

    virtual void customSetup()
    {
        PauseLayer::customSetup();

        qolmod::freecam::onPauseOpened();

        m_fields->node = ZoomInterceptNode::create(PlayLayer::get());

        this->addChild(m_fields->node);
        this->schedule(schedule_selector(ZoomPauseLayer::updateVisibility));
        updateVisibility(0);
    }
};