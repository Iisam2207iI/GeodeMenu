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
            setDescription("Teleports you to where you last died in this level and pauses. Press again to restart the attempt.");
            setCategory("Level");

            setPriority(1);
        }

        virtual void onClick()
        {
            qolmod::freecam::toggleFlashback();
        }
};

SUBMIT_HACK(Flashback);
