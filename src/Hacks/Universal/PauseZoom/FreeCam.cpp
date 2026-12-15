#include "FreeCam.hpp"
#include <Geode/modify/PlayLayer.hpp>
#include <Button.hpp>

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

    class ExitMenu : public CCMenu
    {
        public:
            CREATE_FUNC(ExitMenu)

            void onBack(CCObject*)
            {
                // removing the button from inside its own press is not safe
                Loader::get()->queueInMainThread([] { qolmod::freecam::exit(); });
            }
    };

    bool flashback = false;

    Ref<CCMenu> exitMenu = nullptr;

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

            // the ground only covers the screen's width, so it only follows up and down
            if (f.ground)
            {
                f.node->setPosition(ccp(f.pos.x, moved.y));
                continue;
            }

            f.node->setPosition(moved);
            f.node->setScaleX(f.scaleX * zoomFactor);
            f.node->setScaleY(f.scaleY * zoomFactor);
        }
    }

    // tell the game where we are looking, so it loads the objects there
    void refresh()
    {
        auto pl = camOwner;
        auto win = CCDirector::get()->getWinSize();

        applyTransform();
        auto center = pl->m_objectLayer->convertToNodeSpace(win / 2);

        float zoom = savedCameraZoom * zoomFactor;
        pl->m_gameState.m_cameraZoom = zoom;
        pl->m_gameState.m_cameraPosition = center - ccp(win.width, win.height) / (2 * zoom);
        pl->updateVisibility(0);

        applyTransform();
        redrawAll();
    }

    void showExitButton()
    {
        auto win = CCDirector::get()->getWinSize();
        auto scene = CCScene::get();

        auto menu = ExitMenu::create();
        auto button = qolmod::Button::create(ButtonSprite::create("Exit"), menu, menu_selector(ExitMenu::onBack));
        exitMenu = menu;
        exitMenu->setPosition(ccp(win.width / 2, win.height - 25));
        exitMenu->addChild(button);
        scene->addChild(exitMenu, scene->getHighestChildZ() + 1);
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
        return active() && flashback;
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
        findFollowers(pl, pl, 3);
        follow(pl->m_objectLayer, false);

        if (pl->m_debugDrawNode)
        {
            auto debugLayer = pl->m_debugDrawNode->getParent();

            if (debugLayer && !isInside(pl->m_objectLayer, debugLayer))
                follow(debugLayer, false);
        }

        showExitButton();
    }

    void stop()
    {
        if (exitMenu)
        {
            exitMenu->removeFromParent();
            exitMenu = nullptr;
        }

        if (active())
        {
            zoomFactor = 1;
            offset = ccp(0, 0);

            camOwner->m_gameState.m_cameraPosition = savedCameraPos;
            camOwner->m_gameState.m_cameraZoom = savedCameraZoom;
            camOwner->updateVisibility(0);
            applyTransform();
            redrawAll();
        }

        followers.clear();
        camOwner = nullptr;
        flashback = false;
    }

    float getZoom()
    {
        return active() ? zoomFactor : 1;
    }

    void zoomAt(CCPoint screenPoint, float factor, bool unlimited)
    {
        if (!active() || factor <= 0)
            return;

        // zooming out very far loads a huge amount of objects
        float zoom = std::max<float>(zoomFactor * factor, unlimited ? 0.05f : 0.25f);

        if (!unlimited)
            zoom = std::min<float>(zoom, 10);

        offset = screenPoint - (screenPoint - offset) * (zoom / zoomFactor);
        zoomFactor = zoom;

        refresh();
    }

    void pan(CCPoint screenDelta)
    {
        if (!active())
            return;

        offset = offset + screenDelta;
        refresh();
    }

    void toggleFlashback()
    {
        auto pl = PlayLayer::get();

        if (!pl)
            return;

        if (isFlashback())
            return qolmod::freecam::exit();

        // nothing to show until the player has died in this level
        if (lastDeath.owner != pl || !lastDeath.checkpoint || pl->m_levelEndAnimationStarted)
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

        start();
        flashback = true;
        redrawAll();
    }

    void exit()
    {
        // leaving Flashback resumes, and resume() below restarts the attempt
        if (isFlashback())
        {
            if (auto pauseLayer = CCScene::get()->getChildByType<PauseLayer>(0))
                return pauseLayer->onResume(nullptr);
        }

        stop();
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
        flashback = false;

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
