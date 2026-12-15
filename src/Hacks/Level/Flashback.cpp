#include <Geode/Geode.hpp>
#include "../../Client/ButtonModule.hpp"
#include "../Universal/PauseZoom/FreeCam.hpp"

using namespace geode::prelude;

class Flashback : public ButtonModule
{
    public:
        MODULE_SETUP(Flashback)
        {
            setID("flashback");
            setName("Flashback");
            setDescription("Shows where you last died in this level. Press again to go back. Red is your player, yellow is what you hit.");
            setCategory("Level");

            setPriority(1);
        }

        virtual void onClick()
        {
            qolmod::freecam::toggleFlashback();
        }
};

SUBMIT_HACK(Flashback);
