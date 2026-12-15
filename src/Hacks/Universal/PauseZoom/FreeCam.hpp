#pragma once

#include <Geode/Geode.hpp>

// Moves the gameplay camera around while the level is paused.
// Only the view changes, the camera is put back exactly where it was afterwards.
namespace qolmod::freecam
{
    // true while the camera has been taken over
    bool active();
    // true while Flashback is showing the last death
    bool isFlashback();

    // true when pinching and dragging should move the camera instead of zooming the screen
    bool freecamMode();
    void setFreecam(bool enabled);
    // true when hitboxes are being forced on by the Flashback button
    bool hitboxesForced();
    void setHitboxes(bool enabled);

    void start();
    // puts the camera back, Flashback keeps going
    void resetCamera();
    // ends everything: camera, Flashback, buttons
    void stop();

    // current zoom compared to the zoom the level had when the camera was taken over
    float getZoom();
    void zoomAt(cocos2d::CCPoint screenPoint, float factor, bool unlimited);
    void pan(cocos2d::CCPoint screenDelta);

    // the buttons at the top of the screen while paused
    void onPauseOpened();
    void syncOverlay();
    void removeOverlay();

    void toggleFlashback();
    // the Exit button
    void exit();
}
