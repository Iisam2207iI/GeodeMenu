#include "FreeCam.hpp"
#include <Geode/modify/PlayLayer.hpp>
#include <Button.hpp>

using namespace geode::prelude;

namespace
{
    struct SavedCamera
    {
        CCPoint layerPos;
        float layerScale;
        CCPoint cameraPos;
        float cameraZoom;
    };

    struct Death
    {
        PlayLayer* owner = nullptr;
        CCRect playerRect;
        CCRect objectRect;
        bool hasObject = false;
        float layerScale = 1;
    };

    PlayLayer* camOwner = nullptr;
    SavedCamera saved;
    Death lastDeath;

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
    bool resumeAfterFlashback = false;

    Ref<CCMenu> exitMenu = nullptr;
    Ref<CCDrawNode> marker = nullptr;

    // a screen space point, in the coordinates the object layer is positioned in
    CCPoint toParent(CCNode* layer, CCPoint screen)
    {
        auto parent = layer->getParent();
        return parent ? parent->convertToNodeSpace(screen) : screen;
    }

    // tell the game where we are looking, so it loads the objects there
    void refresh()
    {
        auto pl = camOwner;
        auto layer = pl->m_objectLayer;
        auto win = CCDirector::get()->getWinSize();

        auto pos = layer->getPosition();
        auto scale = layer->getScale();
        auto center = layer->convertToNodeSpace(win / 2);

        float zoom = saved.cameraZoom * (scale / saved.layerScale);
        pl->m_gameState.m_cameraZoom = zoom;
        pl->m_gameState.m_cameraPosition = center - ccp(win.width, win.height) / (2 * zoom);
        pl->updateVisibility(0);

        layer->setScale(scale);
        layer->setPosition(pos);
    }

    void drawBox(CCDrawNode* node, CCRect const& rect, ccColor4F color)
    {
        CCPoint points[4] = {
            ccp(rect.getMinX(), rect.getMinY()),
            ccp(rect.getMaxX(), rect.getMinY()),
            ccp(rect.getMaxX(), rect.getMaxY()),
            ccp(rect.getMinX(), rect.getMaxY())
        };

        node->drawPolygon(points, 4, ccc4f(color.r, color.g, color.b, 0.3f), 0.6f, color);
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
        saved = {
            pl->m_objectLayer->getPosition(),
            pl->m_objectLayer->getScale(),
            pl->m_gameState.m_cameraPosition,
            pl->m_gameState.m_cameraZoom
        };

        showExitButton();
    }

    void stop()
    {
        if (exitMenu)
        {
            exitMenu->removeFromParent();
            exitMenu = nullptr;
        }

        if (marker)
        {
            marker->removeFromParent();
            marker = nullptr;
        }

        if (active())
        {
            camOwner->m_gameState.m_cameraPosition = saved.cameraPos;
            camOwner->m_gameState.m_cameraZoom = saved.cameraZoom;
            camOwner->updateVisibility(0);
            camOwner->m_objectLayer->setScale(saved.layerScale);
            camOwner->m_objectLayer->setPosition(saved.layerPos);
        }

        camOwner = nullptr;
        flashback = false;
    }

    float getZoom()
    {
        if (!active())
            return 1;

        return camOwner->m_objectLayer->getScale() / saved.layerScale;
    }

    void zoomAt(CCPoint screenPoint, float factor, bool unlimited)
    {
        if (!active() || factor <= 0)
            return;

        float zoom = getZoom() * factor;
        // zooming out very far loads a huge amount of objects
        zoom = std::max<float>(zoom, unlimited ? 0.05f : 0.25f);

        if (!unlimited)
            zoom = std::min<float>(zoom, 10);

        auto layer = camOwner->m_objectLayer;
        auto world = layer->convertToNodeSpace(screenPoint);

        layer->setScale(saved.layerScale * zoom);

        auto moved = layer->convertToWorldSpace(world);
        layer->setPosition(layer->getPosition() + toParent(layer, screenPoint) - toParent(layer, moved));

        refresh();
    }

    void pan(CCPoint screenDelta)
    {
        if (!active())
            return;

        auto layer = camOwner->m_objectLayer;
        layer->setPosition(layer->getPosition() + toParent(layer, screenDelta) - toParent(layer, ccp(0, 0)));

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
        if (lastDeath.owner != pl || pl->m_levelEndAnimationStarted)
            return;

        bool wasPaused = CCScene::get()->getChildByType<PauseLayer>(0) != nullptr;

        if (!wasPaused)
            pl->pauseGame(false);

        if (!CCScene::get()->getChildByType<PauseLayer>(0))
            return;

        stop();
        start();

        flashback = true;
        resumeAfterFlashback = !wasPaused;

        auto layer = pl->m_objectLayer;
        auto win = CCDirector::get()->getWinSize();
        CCPoint screenCenter = win / 2;
        CCPoint death = ccp(lastDeath.playerRect.getMidX(), lastDeath.playerRect.getMidY());

        layer->setScale(lastDeath.layerScale);
        layer->setPosition(layer->getPosition() + toParent(layer, screenCenter) - toParent(layer, layer->convertToWorldSpace(death)));

        refresh();

        marker = CCDrawNode::create();

        if (lastDeath.hasObject)
            drawBox(marker, lastDeath.objectRect, ccc4f(1, 1, 0, 1));

        drawBox(marker, lastDeath.playerRect, ccc4f(1, 0, 0, 1));
        layer->addChild(marker, 9999);
    }

    void exit()
    {
        bool resume = isFlashback() && resumeAfterFlashback;

        stop();

        if (resume)
        {
            if (auto pauseLayer = CCScene::get()->getChildByType<PauseLayer>(0))
                pauseLayer->onResume(nullptr);
        }
    }
}

class $modify (PlayLayer)
{
    bool init(GJGameLevel* level, bool dontCreateObjects)
    {
        // a new level must not see the last level's death
        lastDeath = {};
        camOwner = nullptr;
        flashback = false;

        return PlayLayer::init(level, dontCreateObjects);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object)
    {
        bool wasDead = player && player->m_isDead;

        PlayLayer::destroyPlayer(player, object);

        // only real deaths: noclip and the anticheat spike leave the player alive
        if (!player || wasDead || !player->m_isDead || (player != m_player1 && player != m_player2))
            return;

        lastDeath.owner = this;
        lastDeath.playerRect = player->getObjectRect();
        lastDeath.hasObject = object != nullptr;

        if (object)
            lastDeath.objectRect = object->getObjectRect();

        lastDeath.layerScale = m_objectLayer->getScale();
    }

    void resume()
    {
        qolmod::freecam::stop();
        PlayLayer::resume();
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
