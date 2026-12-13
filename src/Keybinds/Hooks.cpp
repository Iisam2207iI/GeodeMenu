#include "Hooks.hpp"
#include <InputNode.hpp>
#include "Casts.hpp"
#include <AndroidUI.hpp>
#include <Modules/SearchBox.hpp>
#include <EditKeyConfigUI.hpp>

using namespace geode::prelude;

#include <Geode/utils/Keyboard.hpp>

$execute
{
    KeyboardInputEvent()
    .listen(+[](const geode::KeyboardInputData& event)
    {
        if (auto ui = AndroidUI::get())
        {
            if (SearchOnKeyPress::get()->getRealEnabled() && event.action == KeyboardInputData::Action::Press)
            {
                ui->switchTabTemp("Search");
            }
        }

        // While the key-assign popup is open, also accept key presses that arrive as Geode
        // keyboard events. Some input sources (e.g. external/mobile keybind mods) only send
        // these and never reach the popup's keyDown, so the key would never get assigned.
        if (auto keyUI = EditKeyConfigUI::get())
        {
            if (event.action == KeyboardInputData::Action::Press)
            {
                keyUI->captureKey(
                    static_cast<Keycode>(event.key),
                    event.modifiers & KeyboardModifier::Control,
                    event.modifiers & KeyboardModifier::Alt,
                    event.modifiers & KeyboardModifier::Shift,
                    event.modifiers & KeyboardModifier::Super
                );
            }

            return ListenerResult::Propagate;
        }

        if (CCIMEDispatcher::sharedDispatcher()->hasDelegate())
            return ListenerResult::Propagate;

        KeyState struc;
        struc.shiftHeld = event.modifiers & KeyboardModifier::Shift;
        struc.ctrlHeld = event.modifiers & KeyboardModifier::Control;
        struc.cmdHeld = event.modifiers & KeyboardModifier::Super;
        struc.altHeld = event.modifiers & KeyboardModifier::Alt;
        struc.code = event.key;
        struc.isDown = event.action == KeyboardInputData::Action::Press;
        struc.isRepeat = event.action == KeyboardInputData::Action::Repeat;

        if (KeybindManager::get()->processMSG(struc))
            return ListenerResult::Stop;

        return ListenerResult::Propagate;
    }).leak();

    listenForKeybindSettingPresses("open-menu-keybind", [](Keybind const& keybind, bool down, bool repeat, double timestamp)
    {
        if (down && !repeat)
        {
            if (AndroidUI::get())
            {
                // close one menu so that option displays are gone before the main popup
                CCKeyboardDispatcher::get()->dispatchKeyboardMSG(enumKeyCodes::KEY_Escape, true, false, 0);
            }            
            else
            {
                AndroidUI::addToScene();
            }
        }
    });
}