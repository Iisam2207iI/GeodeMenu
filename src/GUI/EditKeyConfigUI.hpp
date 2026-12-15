#pragma once

#include <Geode/Geode.hpp>
#include "BackgroundSprite.hpp"
#include "../Client/Module.hpp"
#include "../Client/ModuleNode.hpp"
#include "../Client/CategoryNode.hpp"
#include "../Keybinds/KeyConfigStruct.hpp"
#include "../Utils/AdvancedLabel/AdvLabelBMFont.hpp"
#include "PopupBase.hpp"

using namespace geode::prelude;

class EditKeyConfigUI : public PopupBase
{
    protected:
        qolmod::BackgroundSprite* bg;
        KeyConfigStruct defaultConfig;
        KeyConfigStruct startConfig;
        KeyConfigStruct currentConfig;
        AdvLabelBMFont* infoLbl = nullptr;
        CCLabelBMFont* delayLbl = nullptr;
        float shownDelay = -1.f;
        std::function<void(KeyConfigStruct)> onFinish = nullptr;
        std::unordered_map<KeybindType, std::pair<CCMenuItemToggler*, AdvLabelBMFont*>> modeBtns = {};
        // several keybinds for one option
        bool multi = false;
        std::function<void(std::vector<KeyConfigStruct>)> onFinishMulti = nullptr;
        std::vector<KeyConfigStruct> configs = {};
        std::vector<KeyConfigStruct> startConfigs = {};
        size_t configIndex = 0;
        CCLabelBMFont* bindLbl = nullptr;
        int shownBind = -1;
        static inline EditKeyConfigUI* instance = nullptr;

        ~EditKeyConfigUI();

    public:
        static EditKeyConfigUI* create(std::function<void(KeyConfigStruct)> onFinish);
        static EditKeyConfigUI* createMulti(std::function<void(std::vector<KeyConfigStruct>)> onFinish);
        static EditKeyConfigUI* get();

        void setStartConfigs(std::vector<KeyConfigStruct> configs);
        void selectBind(size_t index);
        void onBindStep(CCObject* sender);
        void onBindAdd(CCObject* sender);
        void onBindRemove(CCObject* sender);

        void setDefaultConfig(KeyConfigStruct config);
        void setStartConfig(KeyConfigStruct config);

        void onSetDefault(CCObject* sender);
        void onUndoChanged(CCObject* sender);
        void onSetKeyMode(CCObject* sender);
        void onModeInfo(CCObject* sender);
        void onClose(CCObject* sender);
        void onDelayStep(CCObject* sender);

        void createModeButton(KeybindType type, int y, CCMenu* menu);
        void updateMode(CCMenuItemToggler* except);

        virtual void keyDown(cocos2d::enumKeyCodes key, double timestamp);
        // shared by the dispatcher path (keyDown) and the Geode KeyboardInputEvent path (see Hooks.cpp)
        void captureKey(Keycode key, bool ctrl, bool alt, bool shift, bool cmd);
        virtual void update(float dt);
        virtual bool setup();
};