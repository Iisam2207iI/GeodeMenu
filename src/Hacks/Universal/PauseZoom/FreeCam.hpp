#pragma once

#include <Geode/Geode.hpp>

// Moves the gameplay camera around while the level is paused.
// Only the view changes, stop() puts the camera back exactly where it was.
namespace qolmod::freecam
{
    // true while the camera has been taken over
    bool active();
    // true while the view was opened by Flashback
    bool isFlashback();

    void start();
    void stop();

    // current zoom compared to the zoom the level had when the camera was taken over
    float getZoom();
    void zoomAt(cocos2d::CCPoint screenPoint, float factor, bool unlimited);
    void pan(cocos2d::CCPoint screenDelta);

    // used by Flashback
    void toggleFlashback();
    // closes whatever view is open (the Exit button)
    void exit();
}
