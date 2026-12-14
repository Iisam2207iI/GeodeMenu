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
            setDescription("Pauses the game, press again to resume. Assign a keybind to use it without touching the screen.");
            setCategory("Level");

            setPriority(1);
        }

        virtual void onClick()
        {
            auto pl = PlayLayer::get();

            if (!pl)
                return;

            // already paused: press again to resume
            if (auto pauseLayer = CCScene::get()->getChildByType<PauseLayer>(0))
            {
                pauseLayer->onResume(nullptr);
                return;
            }

            // don't pause during the level complete animation
            if (pl->m_levelEndAnimationStarted)
                return;

            pl->pauseGame(false);
        }
};

SUBMIT_HACK(PauseGame);
