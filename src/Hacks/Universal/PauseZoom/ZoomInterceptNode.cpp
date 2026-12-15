#include "ZoomInterceptNode.hpp"
#include "ZoomPause.hpp"
#include "FreeCam.hpp"

ZoomInterceptNode* ZoomInterceptNode::create(CCLayer* layer)
{
    auto pRet = new ZoomInterceptNode();
    pRet->layer = layer;
    if (pRet && pRet->init())
    {
        pRet->autorelease();
        return pRet;
    }
    CC_SAFE_DELETE(pRet);
    return nullptr;
}

ZoomInterceptNode* ZoomInterceptNode::get()
{
    return instance;
}

bool ZoomInterceptNode::init()
{
    if (!CCLayer::init())
        return false;

    instance = this;

    this->setTouchEnabled(true);
    this->setMouseEnabled(true);
    this->scheduleUpdate();

    Loader::get()->queueInMainThread([this]
    {
        control = qolmod::ZoomControl::create();
        CCScene::get()->addChild(control, CCScene::get()->getHighestChildZ() + 1);
    });

    setPreviewPos(getContentSize() / 2);
    return true;
}

bool ZoomInterceptNode::usesFreeCam()
{
    if (qolmod::freecam::isFlashback())
        return true;

    return ZoomPauseMenu::get()->getRealEnabled() && ZoomFreecam::get()->getRealEnabled();
}

void ZoomInterceptNode::update(float dt)
{
    if (usesFreeCam() || qolmod::freecam::active())
    {
        // drop any normal zoom so the two don't stack
        zoom = 0;

        if (layer)
        {
            layer->setScale(1);
            layer->setPosition(ccp(0, 0));
        }

        return;
    }

    if (layer)
    {
        layer->setScale(1.0f + zoom);
        layer->setPosition(zoomedPos - getContentSize() / 2);

        if (!isZooming())
        {
            layer->setScale(1);
            layer->setPosition(ccp(0, 0));
        }
    }
}

ZoomInterceptNode::~ZoomInterceptNode()
{
    if (layer)
    {
        layer->setScale(1);
        layer->setPosition(ccp(0, 0));
    }

    if (instance == this)
        instance = nullptr;
}

void ZoomInterceptNode::onExit()
{
    CCLayer::onExit();
    CCTouchDispatcher::get()->removeDelegate(this);
}

bool ZoomInterceptNode::scrollWheel(float y, float x)
{
    if (!ZoomWithScroll::get()->getRealEnabled())
        return false;

    if (usesFreeCam())
    {
        qolmod::freecam::start();
        qolmod::freecam::zoomAt(getMousePos(), std::max<float>(1 - y * 0.03f, 0.5f), NoZoomLimit::get()->getRealEnabled());
        return true;
    }

    float oldZoom = zoom;
    float oldScale = 1.0f + oldZoom;

    setZoom(zoom + (y * -0.03f));

    if (zoom == oldZoom)
        return false;

    float newScale = 1.0f + zoom;

    CCPoint mouse = getMousePos();
    CCPoint oldPos = zoomedPos;

    if (oldScale == 0)
        return false;

    float scaleRatio = newScale / oldScale;

    CCPoint newPos;
    newPos.x = mouse.x - (mouse.x - oldPos.x) * scaleRatio;
    newPos.y = mouse.y - (mouse.y - oldPos.y) * scaleRatio;

    setPreviewPos(newPos);
    return true;
}

void ZoomInterceptNode::registerWithTouchDispatcher()
{
    CCTouchDispatcher::get()->addTargetedDelegate(this, -503, false);
}

bool ZoomInterceptNode::ccTouchBegan(CCTouch *pTouch, CCEvent *pEvent)
{
    if (touch1 && touch2)
        return false;

    // a new gesture
    if (!touch1 && !touch2)
        pinched = false;

    if (!touch1)
    {
        if (isZooming() || qolmod::freecam::active())
            isPanning = true;

        touch1 = pTouch;
    }
    else if (!touch2)
    {
        if (pTouch == touch1)
            return false;

        touch2 = pTouch;

        lastPinchDis = ccpDistance(touch1->getLocation(), touch2->getLocation());
        pinched = true;
    }

    return true;
}

void ZoomInterceptNode::ccTouchMoved(CCTouch *pTouch, CCEvent *pEvent)
{
    if (touch1 && touch2 && ZoomWithTouch::get()->getRealEnabled())
    {
        CCPoint p1 = touch1->getLocation();
        CCPoint p2 = touch2->getLocation();

        float newDistance = ccpDistance(p1, p2);
        float delta = newDistance - lastPinchDis;

        if (lastPinchDis == 0)
        {
            lastPinchDis = newDistance;
            return;
        }

        float ratio = newDistance / lastPinchDis;

        lastPinchDis = newDistance;

        if (usesFreeCam())
        {
            qolmod::freecam::start();
            qolmod::freecam::zoomAt(ccpMidpoint(p1, p2), ratio, NoZoomLimit::get()->getRealEnabled());
            isPanning = true;

            // two fingers also drag the view
            qolmod::freecam::pan(pTouch->getDelta() / 2);
            return;
        }

        float oldZoom = zoom;
        float oldScale = 1.0f + oldZoom;

        float newScale2 = oldScale * ratio;

        setZoom(newScale2 - 1.0f);

        if (zoom == oldZoom)
            return;

        float newScale = 1.0f + zoom;

        CCPoint center = ccpMidpoint(p1, p2);
        CCPoint oldPos = zoomedPos;

        if (oldScale == 0)
            return;

        float scaleRatio = newScale / oldScale;

        CCPoint newPos;
        newPos.x = center.x - (center.x - oldPos.x) * scaleRatio;
        newPos.y = center.y - (center.y - oldPos.y) * scaleRatio;

        setPreviewPos(newPos);
    }

    if (isPanning && ZoomPanning::get()->getRealEnabled())
    {
        if (usesFreeCam())
        {
            qolmod::freecam::pan(pTouch->getDelta());
            return;
        }

        setPreviewPos(zoomedPos + pTouch->getDelta());
    }
}

void ZoomInterceptNode::ccTouchEnded(CCTouch *pTouch, CCEvent *pEvent)
{
    if (pTouch == touch1)
        touch1 = nullptr;

    if (pTouch == touch2)
        touch2 = nullptr;

    // measure again when the next pair of fingers touches
    if (!touch1 || !touch2)
        lastPinchDis = 0;

    lastRelease = std::chrono::steady_clock::now();
}

void ZoomInterceptNode::ccTouchCancelled(CCTouch *pTouch, CCEvent *pEvent)
{
    ccTouchEnded(pTouch, pEvent);
}

bool ZoomInterceptNode::isFromPinch()
{
    if (!usesFreeCam() || !pinched)
        return false;

    return touch1 || touch2 || std::chrono::steady_clock::now() - lastRelease < std::chrono::milliseconds(200);
}

void ZoomInterceptNode::setPreviewPos(CCPoint pos)
{
    this->zoomedPos = pos;

    updatePositions();
}

void ZoomInterceptNode::setZoom(float zool)
{
    // the zoom buttons
    if (usesFreeCam())
    {
        float current = qolmod::freecam::getZoom();
        float target = current + (zool - getZoom());

        if (target <= 0)
            target = current / 2;

        qolmod::freecam::start();
        qolmod::freecam::zoomAt(CCDirector::get()->getWinSize() / 2, target / current, NoZoomLimit::get()->getRealEnabled());
        return;
    }

    zoom = std::clamp<float>(zool, 0, NoZoomLimit::get()->getRealEnabled() ? zool : 9);

    if (zoom == 0)
        setPreviewPos(getContentSize() / 2);

    updatePositions();
}

void ZoomInterceptNode::updatePositions()
{
    if (!layer)
        return;

    auto win = CCDirector::sharedDirector()->getWinSize();
    auto size = layer->getContentSize();
    auto scale = 1 + zoom;

    auto half = ccp(size.width * scale / 2.f, size.height * scale / 2.f);

    // boy love
    auto bl = zoomedPos - half;
    auto tr = zoomedPos + half;

    if (bl.x > 0.f)
        zoomedPos.x -= bl.x;

    if (bl.y > 0.f)
        zoomedPos.y -= bl.y;

    if (tr.x < win.width)
        zoomedPos.x += win.width - tr.x;

    if (tr.y < win.height)
        zoomedPos.y += win.height - tr.y;
}

bool ZoomInterceptNode::isZooming()
{
    if (!ZoomPauseMenu::get()->getRealEnabled())
        return false;

    return zoom != 0;
}

float ZoomInterceptNode::getZoom()
{
    if (usesFreeCam())
        return qolmod::freecam::getZoom() - 1;

    return zoom;
}

CCPoint ZoomInterceptNode::getPreviewPos()
{
    return zoomedPos;
}