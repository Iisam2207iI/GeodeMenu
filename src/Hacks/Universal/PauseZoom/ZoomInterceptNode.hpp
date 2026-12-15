#pragma once

#include "../../Client/Module.hpp"
#include "ZoomControl.hpp"

using namespace geode::prelude;

class ZoomInterceptNode : public CCLayer
{
    protected:
        float zoom = 0;
        CCPoint zoomedPos = ccp(0, 0);
        bool isPanning = false;
        CCLayer* layer = nullptr;
        CCTouch* touch1 = nullptr;
        CCTouch* touch2 = nullptr;
        float lastPinchDis = 0;
        qolmod::ZoomControl* control = nullptr;
        bool pinched = false;
        std::chrono::steady_clock::time_point lastRelease;
        static inline ZoomInterceptNode* instance = nullptr;

        virtual bool ccTouchBegan(CCTouch *pTouch, CCEvent *pEvent);
        virtual void ccTouchMoved(CCTouch *pTouch, CCEvent *pEvent);
        virtual void ccTouchEnded(CCTouch *pTouch, CCEvent *pEvent);
        virtual void ccTouchCancelled(CCTouch *pTouch, CCEvent *pEvent);

        virtual bool scrollWheel(float y, float x);
        virtual void registerWithTouchDispatcher();
        virtual void onExit();
        ~ZoomInterceptNode();

        // true when gestures should move the level camera rather than scale the screen
        bool usesFreeCam();

    public:
        // true when a button press is really a finger from a pinch
        bool isFromPinch();
        // back to the normal, unzoomed screen
        void resetView();

        static ZoomInterceptNode* create(CCLayer* layer);
        static ZoomInterceptNode* get();

        void setPreviewPos(CCPoint pos);
        void setZoom(float zool);
        void updatePositions();
        bool isZooming();

        CCPoint getPreviewPos();
        float getZoom();
        
        virtual void update(float dt);
        virtual bool init();
};