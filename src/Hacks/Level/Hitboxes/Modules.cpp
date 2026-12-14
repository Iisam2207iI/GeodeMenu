#include "HitboxColours.hpp"
#include "ShowHitboxes.hpp"
#include "../HitboxUtils.hpp"
#include "Hooks.hpp"

SUBMIT_HACK(ShowHitboxes);
SUBMIT_HACK(ShowHitboxesOnDeath);
SUBMIT_HACK(HitboxTrail);

SUBMIT_OPTION(ShowHitboxes, HitboxSolid);
SUBMIT_OPTION(ShowHitboxes, HitboxHazard);
SUBMIT_OPTION(ShowHitboxes, HitboxPassable);
SUBMIT_OPTION(ShowHitboxes, HitboxInteractable);
SUBMIT_OPTION(ShowHitboxes, HitboxPlayer);
SUBMIT_OPTION(ShowHitboxes, HitboxPlayerRot);

SUBMIT_OPTION(ShowHitboxes, HitboxThickOutline);
SUBMIT_OPTION(ShowHitboxes, HitboxFill);
SUBMIT_OPTION(ShowHitboxes, HitboxFillOpacity);
SUBMIT_OPTION(ShowHitboxes, HitboxGlobalOpacity);
SUBMIT_OPTION(ShowHitboxes, HitboxPlayerCircle);

SUBMIT_OPTION(HitboxTrail, HitboxTrailMaxPositions);
SUBMIT_OPTION(HitboxTrail, HitboxTrailNoLimit);
SUBMIT_OPTION(HitboxTrail, HitboxTrailResetOnDeath);
SUBMIT_OPTION(HitboxTrail, HitboxTrailDarkenByAge);
SUBMIT_OPTION(HitboxTrail, HitboxTrailDoClickColours);
SUBMIT_OPTION(HitboxTrail, HitboxTrailStartClickCol);
SUBMIT_OPTION(HitboxTrail, HitboxTrailEndClickCol);
SUBMIT_OPTION(HitboxTrail, HitboxTrailHoldClickColours);
SUBMIT_OPTION(HitboxTrail, HitboxTrailMidClickCol);
SUBMIT_OPTION(HitboxTrail, HitboxTrailOpacity);

SUBMIT_OPTION(ShowHitboxesOnDeath, ShowHitboxesOnDeathDeathObjOnly);
SUBMIT_OPTION(ShowHitboxesOnDeath, ShowHitboxesOnDeathTrail);
SUBMIT_OPTION(ShowHitboxesOnDeath, ShowHitboxesOnDeathNoclip);

// The hitbox node normally only redraws from GJBaseGameLayer::update, which does not
// run while the game is paused. Redraw right away so toggling in the pause menu
// shows (or hides) the hitboxes immediately.
static void redrawHitboxesNow()
{
    if (auto gjbgl = GJBaseGameLayer::get())
    {
        if (auto node = base_cast<HitboxBaseGameLayer*>(gjbgl)->m_fields->node)
        {
            static_cast<qolmod::BaseDrawNode*>(node)->redraw();
        }
    }
}

void ShowHitboxes::onToggle()
{
    redrawHitboxesNow();
}

void HitboxTrail::onToggle()
{
    redrawHitboxesNow();
}
