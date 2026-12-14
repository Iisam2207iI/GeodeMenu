#include <Geode/Geode.hpp>
#include "../../Client/ButtonModule.hpp"

using namespace geode::prelude;

class PauseGame : public ButtonModule
{
    public:
        MODULE_SETUP(PauseGame)
        {
            setID("pause-game");
            setName("Pause");
            setDescription("Pauses the game. Assign a keybind to pause without touching the screen.");
            setCategory("Level");

            setPriority(1);
        }

        virtual void onClick()
        {
            auto pl = PlayLayer::get();

            if (!pl)
                return;

            // already paused
            if (CCScene::get()->getChildByType<PauseLayer>(0))
                return;

            // don't pause during the level complete animation
            if (pl->m_levelEndAnimationStarted)
                return;

            pl->pauseGame(false);
        }
};

SUBMIT_HACK(PauseGame);
