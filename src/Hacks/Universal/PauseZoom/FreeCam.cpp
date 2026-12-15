#include "FreeCam.hpp"
#include "ZoomInterceptNode.hpp"
#include "ZoomPause.hpp"
#include <Geode/modify/PlayLayer.hpp>
#include <Button.hpp>
#include <chrono>

using namespace geode::prelude;

// from UI/BaseDrawNode.cpp, redraws the hitboxes and other overlays
void redrawAll();

namespace
{
    // a gameplay layer that has to follow the camera, with where it was before
    struct Follower
    {
        Ref<CCNode> node;
        CCPoint pos;
        float scaleX;
        float scaleY;
        bool ground;
    };

    struct Death
    {
        PlayLayer* owner = nullptr;
        Ref<CheckpointObject> checkpoint = nullptr;
    };

    PlayLayer* camOwner = nullptr;
    std::vector<Follower> followers;
    CCPoint savedCameraPos;
    float savedCameraZoom = 1;
    // screen space: where a point went = original point * zoomFactor + offset
    float zoomFactor = 1;
    CCPoint offset;

    Death lastDeath;
    bool teleporting = false;
    PlayLayer* flashbackOwner = nullptr;
    std::chrono::steady_clock::time_point lastToggle;

    bool freecamOn = false;
    bool forceHitboxes = false;

    Ref<CCMenu> overlay = nullptr;
    bool overlayHasHitboxes = false;

    class OverlayMenu : public CCMenu
    {
        public:
            CREATE_FUNC(OverlayMenu)

            // changing the buttons from inside their own press is not safe
            void onFreecam(CCObject*)
            {
                Loader::get()->queueInMainThread([] { qolmod::freecam::setFreecam(!qolmod::freecam::freecamMode()); });
            }

            void onHitboxes(CCObject*)
            {
                Loader::get()->queueInMainThread([] { qolmod::freecam::setHitboxes(!qolmod::freecam::hitboxesForced()); });
            }

            void onBack(CCObject*)
            {
                Loader::get()->queueInMainThread([] { qolmod::freecam::exit(); });
            }
    };

    bool isInside(CCNode* node, CCNode* parent)
    {
        for (; node; node = node->getParent())
            if (node == parent)
                return true;

        return false;
    }

    void follow(CCNode* node, bool ground)
    {
        for (auto const& f : followers)
            if (isInside(node, f.node) || isInside(f.node, node))
                return;

        followers.push_back({ node, node->getPosition(), node->getScaleX(), node->getScaleY(), ground });
    }

    // the game moves several layers together with the camera (objects, above shader objects,
    // hitboxes), so take every layer that currently sits exactly where the object layer does
    void findFollowers(PlayLayer* pl, CCNode* node, int depth)
    {
        auto objects = pl->m_objectLayer;
        auto pos = objects->getPosition();
        auto children = node->getChildren();

        for (unsigned int i = 0; children && i < children->count(); i++)
        {
            auto child = static_cast<CCNode*>(children->objectAtIndex(i));

            if (child == static_cast<CCNode*>(pl->m_uiLayer))
                continue;

            if (typeinfo_cast<GJGroundLayer*>(child))
            {
                follow(child, true);
                continue;
            }

            bool synced = std::abs(pos.x) + std::abs(pos.y) > 5
                && ccpDistance(child->getPosition(), pos) < 0.5f
                && std::abs(child->getScaleX() - objects->getScaleX()) < 0.001f;

            if (child == objects || synced)
                follow(child, false);
            else if (depth > 0)
                findFollowers(pl, child, depth - 1);
        }
    }

    void applyTransform()
    {
        for (auto const& f : followers)
        {
            auto parent = f.node->getParent();

            if (!parent)
                continue;

            auto moved = parent->convertToNodeSpace(parent->convertToWorldSpace(f.pos) * zoomFactor + offset);

            // the ground is as wide as the screen, so it only follows up and down
            if (f.ground)
            {
                f.node->setPosition(ccp(f.pos.x, moved.y));
                f.node->setScaleY(f.scaleY * zoomFactor);
                continue;
            }

            f.node->setPosition(moved);
            f.node->setScaleX(f.scaleX * zoomFactor);
            f.node->setScaleY(f.scaleY * zoomFactor);
        }
    }

    // The game only keeps the objects near the camera loaded. While the camera is ours,
    // pretend the screen covers the whole level so everything is loaded once (like the editor)
    void loadEverything(PlayLayer* pl)
    {
        pl->m_gameState.m_cameraZoom = 0.001f;
        pl->m_gameState.m_cameraPosition = ccp(-100000, -100000);
        pl->updateVisibility(0);

        applyTransform();
        redrawAll();
    }

    void buildOverlay()
    {
        if (overlay)
        {
            overlay->removeFromParent();
            overlay = nullptr;
        }

        auto scene = CCScene::get();
        auto win = CCDirector::get()->getWinSize();
        auto menu = OverlayMenu::create();

        auto add = [&](char const* text, SEL_MenuHandler selector)
        {
            menu->addChild(qolmod::Button::create(ButtonSprite::create(text), menu, selector));
        };

        add(freecamOn ? "Freecam: On" : "Freecam: Off", menu_selector(OverlayMenu::onFreecam));

        overlayHasHitboxes = qolmod::freecam::isFlashback();

        if (overlayHasHitboxes)
            add(forceHitboxes ? "Hitboxes: On" : "Hitboxes: Off", menu_selector(OverlayMenu::onHitboxes));

        add("Exit", menu_selector(OverlayMenu::onBack));

        menu->alignItemsHorizontallyWithPadding(10);
        menu->setScale(0.6f);
        menu->setPosition(ccp(win.width / 2, win.height - 22));

        overlay = menu;
        scene->addChild(menu, scene->getHighestChildZ() + 1);
    }
}

namespace qolmod::freecam
{
    bool active()
    {
        return camOwner && camOwner == PlayLayer::get();
    }

    bool isFlashback()
    {
        return flashbackOwner && flashbackOwner == PlayLayer::get();
    }

    bool freecamMode()
    {
        return freecamOn;
    }

    void setFreecam(bool enabled)
    {
        freecamOn = enabled;

        if (!enabled)
            resetCamera();

        if (overlay)
            buildOverlay();
    }

    bool hitboxesForced()
    {
        return forceHitboxes && isFlashback();
    }

    void setHitboxes(bool enabled)
    {
        forceHitboxes = enabled;

        if (overlay)
            buildOverlay();

        redrawAll();
    }

    void start()
    {
        auto pl = PlayLayer::get();

        if (!pl || active())
            return;

        camOwner = pl;
        savedCameraPos = pl->m_gameState.m_cameraPosition;
        savedCameraZoom = pl->m_gameState.m_cameraZoom;
        zoomFactor = 1;
        offset = ccp(0, 0);

        followers.clear();
        findFollowers(pl, pl, 8);
        follow(pl->m_objectLayer, false);

        if (pl->m_debugDrawNode)
        {
            auto debugLayer = pl->m_debugDrawNode->getParent();

            if (debugLayer && !isInside(pl->m_objectLayer, debugLayer))
                follow(debugLayer, false);
        }

        loadEverything(pl);
    }

    void resetCamera()
    {
        if (active())
        {
            zoomFactor = 1;
            offset = ccp(0, 0);

            camOwner->m_gameState.m_cameraPosition = savedCameraPos;
            camOwner->m_gameState.m_cameraZoom = savedCameraZoom;
            // back to loading only what is on screen
            camOwner->updateVisibility(0);
            applyTransform();
            redrawAll();
        }

        followers.clear();
        camOwner = nullptr;
    }

    void stop()
    {
        resetCamera();
        qolmod::freecam::removeOverlay();

        flashbackOwner = nullptr;
        forceHitboxes = false;
    }

    float getZoom()
    {
        return active() ? zoomFactor : 1;
    }

    void zoomAt(CCPoint screenPoint, float factor, bool unlimited)
    {
        if (!active() || factor <= 0)
            return;

        float zoom = std::max<float>(zoomFactor * factor, unlimited ? 0.02f : 0.1f);

        if (!unlimited)
            zoom = std::min<float>(zoom, 10);

        offset = screenPoint - (screenPoint - offset) * (zoom / zoomFactor);
        zoomFactor = zoom;

        applyTransform();
    }

    void pan(CCPoint screenDelta)
    {
        if (!active())
            return;

        offset = offset + screenDelta;
        applyTransform();
    }

    void onPauseOpened()
    {
        // each pause starts with whatever the Freecam option says
        freecamOn = ZoomFreecam::get()->getRealEnabled();
    }

    void syncOverlay()
    {
        bool wanted = ZoomPauseMenu::get()->getRealEnabled() || isFlashback();

        if (!wanted)
            return removeOverlay();

        // the Flashback buttons differ from the normal ones
        if (!overlay || overlayHasHitboxes != isFlashback())
            buildOverlay();
    }

    void removeOverlay()
    {
        if (overlay)
        {
            overlay->removeFromParent();
            overlay = nullptr;
        }
    }

    void toggleFlashback()
    {
        auto pl = PlayLayer::get();

        if (!pl)
            return;

        // a key bind can fire more than once for a single press
        auto now = std::chrono::steady_clock::now();

        if (now - lastToggle < std::chrono::milliseconds(500))
            return;

        lastToggle = now;

        if (isFlashback())
            return qolmod::freecam::exit();

        // nothing to show until the player has died in this level
        if (lastDeath.owner != pl || !lastDeath.checkpoint || pl->m_levelEndAnimationStarted)
            return;

        // while dead it waits for the next attempt
        if ((pl->m_player1 && pl->m_player1->m_isDead) || (pl->m_player2 && pl->m_player2->m_isDead))
            return;

        if (auto pauseLayer = CCScene::get()->getChildByType<PauseLayer>(0))
            pauseLayer->onResume(nullptr);

        stop();

        // load the moment of death the same way practice mode loads a checkpoint
        Ref<CheckpointObject> checkpoint = lastDeath.checkpoint;
        teleporting = true;
        pl->storeCheckpoint(checkpoint);
        pl->resetLevel();
        pl->removeCheckpoint(false);
        teleporting = false;

        if (pl->m_player1)
            pl->m_player1->setVisible(true);

        if (pl->m_player2 && pl->m_gameState.m_isDualMode)
            pl->m_player2->setVisible(true);

        pl->pauseGame(false);

        // without a pause the player would carry on from the death position
        if (!CCScene::get()->getChildByType<PauseLayer>(0))
            return pl->resetLevel();

        flashbackOwner = pl;
        redrawAll();
    }

    void exit()
    {
        // leaving Flashback resumes, and resume() below restarts the attempt
        if (isFlashback())
        {
            if (auto pauseLayer = CCScene::get()->getChildByType<PauseLayer>(0))
                return pauseLayer->onResume(nullptr);

            return stop();
        }

        resetCamera();

        if (auto node = ZoomInterceptNode::get())
            node->resetView();
    }
}

class $modify (PlayLayer)
{
    bool init(GJGameLevel* level, bool dontCreateObjects)
    {
        // a new level must not see the last level's death
        lastDeath = {};
        followers.clear();
        camOwner = nullptr;
        flashbackOwner = nullptr;
        forceHitboxes = false;
        qolmod::freecam::removeOverlay();

        return PlayLayer::init(level, dontCreateObjects);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object)
    {
        bool wasDead = player && player->m_isDead;

        PlayLayer::destroyPlayer(player, object);

        // only real deaths: noclip and the anticheat spike leave the player alive
        if (teleporting || !player || wasDead || !player->m_isDead || (player != m_player1 && player != m_player2))
            return;

        lastDeath.owner = this;
        lastDeath.checkpoint = this->createCheckpoint();
    }

    void resume()
    {
        bool wasFlashback = qolmod::freecam::isFlashback();

        qolmod::freecam::stop();
        PlayLayer::resume();

        // never let the player carry on from where the flashback put them
        if (wasFlashback)
            this->resetLevel();
    }

    void resetLevel()
    {
        qolmod::freecam::stop();
        PlayLayer::resetLevel();
    }

    void onQuit()
    {
        qolmod::freecam::stop();
        lastDeath = {};
        PlayLayer::onQuit();
    }
};
