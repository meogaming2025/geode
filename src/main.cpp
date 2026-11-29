#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace geode::prelude;

struct MacroFrameEvent {
    int frame;
    bool down;
    bool rightSide;
};

struct ZapbotState {
    bool recording = false;
    bool playing = false;
    int currentFrame = 0;
    size_t replayIndex = 0;
    std::string macroName = "default.zmacro";
    std::vector<MacroFrameEvent> events;
};

static ZapbotState& getZapbotState() {
    static ZapbotState state;
    return state;
}

static std::optional<asp::fs::Path> getZapMacrosDir() {
    auto dir = Mod::get()->getSaveDir() / "zapmacros";
    auto res = file::createDirectoryAll(dir);
    if (!res) {
        log::error("Cannot create zapmacros folder: {}", res.unwrapErr());
        return std::nullopt;
    }
    return dir;
}

static std::string serializeMacro(const std::vector<MacroFrameEvent>& events) {
    std::ostringstream oss;
    for (const auto& ev : events) {
        oss << ev.frame << "," << (ev.down ? 1 : 0) << "," << (ev.rightSide ? 1 : 0) << "\n";
    }
    return oss.str();
}

static std::vector<MacroFrameEvent> parseMacro(const std::string& raw) {
    std::vector<MacroFrameEvent> out;
    std::istringstream iss(raw);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        int f = 0, d = 0, r = 0;
        char c1 = 0, c2 = 0;
        std::istringstream ls(line);
        if (ls >> f >> c1 >> d >> c2 >> r) {
            out.push_back({ f, d != 0, r != 0 });
        }
    }
    return out;
}

static bool saveCurrentMacro() {
    auto folderOpt = getZapMacrosDir();
    if (!folderOpt.has_value()) {
        return false;
    }
    auto& st = getZapbotState();
    auto filePath = *folderOpt / st.macroName;
    auto res = utils::file::writeString(filePath, serializeMacro(st.events));
    if (!res) {
        log::error("Failed to save macro: {}", res.unwrapErr());
        return false;
    }
    return true;
}

static bool loadCurrentMacro() {
    auto folderOpt = getZapMacrosDir();
    if (!folderOpt.has_value()) {
        return false;
    }
    auto& st = getZapbotState();
    auto filePath = *folderOpt / st.macroName;
    auto res = utils::file::readString(filePath);
    if (!res) {
        return false;
    }
    st.events = parseMacro(res.unwrap());
    st.replayIndex = 0;
    return true;
}

static CCMenuItemSpriteExtra* makeStyledBtn(
    const char* text,
    CCObject* target,
    SEL_MenuHandler selector,
    float w,
    float h,
    ccColor4B bgColor = { 30, 30, 30, 240 }
) {
    auto box = CCLayerColor::create(bgColor, w, h);
    box->ignoreAnchorPointForPosition(false);
    box->setAnchorPoint({ 0.5f, 0.5f });
    box->setContentSize({ w, h });

    auto border = CCLayerColor::create({ 255, 255, 255, 220 }, w + 2.f, h + 2.f);
    border->ignoreAnchorPointForPosition(false);
    border->setAnchorPoint({ 0.5f, 0.5f });
    border->setPosition({ w * 0.5f, h * 0.5f });
    box->addChild(border, -1);

    auto label = CCLabelBMFont::create(text, "bigFont.fnt");
    label->setScale(0.45f);
    label->setPosition({ w * 0.5f, h * 0.5f });
    box->addChild(label, 2);

    return CCMenuItemSpriteExtra::create(box, target, selector);
}

class ZapbotEditPopup : public geode::Popup {
protected:
    geode::TextInput* m_input = nullptr;

    void onSaveEdited(CCObject*) {
        auto& st = getZapbotState();
        if (m_input) {
            st.events = parseMacro(m_input->getString());
            st.replayIndex = 0;
            saveCurrentMacro();
            FLAlertLayer::create("ZAPbot", "Da luu noi dung macro vao zapmacros.", "OK")->show();
        }
    }

    void onClearMacro(CCObject*) {
        auto& st = getZapbotState();
        st.events.clear();
        st.replayIndex = 0;
        if (m_input) {
            m_input->setString("");
        }
        saveCurrentMacro();
        FLAlertLayer::create("ZAPbot", "Da xoa toan bo event macro.", "OK")->show();
    }

    void onCloseEdit(CCObject*) {
        this->onClose(nullptr);
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) {
            return false;
        }

        if (m_closeBtn) {
            m_closeBtn->setVisible(false);
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        auto title = CCLabelBMFont::create("EDIT MACRO (frame,down,right)", "bigFont.fnt");
        title->setScale(0.42f);
        title->setPosition({ center.x, center.y + height * 0.5f - 22.f });
        this->addChild(title, 10);

        m_input = geode::TextInput::create(width - 40.f, "frame,down,right");
        m_input->setPosition({ center.x, center.y + 8.f });
        m_input->setString(serializeMacro(getZapbotState().events));
        this->addChild(m_input, 10);

        auto saveBtn = makeStyledBtn("APPLY & SAVE", this, menu_selector(ZapbotEditPopup::onSaveEdited), 115.f, 28.f);
        saveBtn->setPosition({ center.x - 110.f, center.y - height * 0.5f + 26.f });
        menu->addChild(saveBtn);

        auto clearBtn = makeStyledBtn("CLEAR", this, menu_selector(ZapbotEditPopup::onClearMacro), 80.f, 28.f);
        clearBtn->setPosition({ center.x + 10.f, center.y - height * 0.5f + 26.f });
        menu->addChild(clearBtn);

        auto closeBtn = makeStyledBtn("X", this, menu_selector(ZapbotEditPopup::onCloseEdit), 26.f, 26.f);
        closeBtn->setPosition({ center.x + width * 0.5f - 14.f, center.y + height * 0.5f - 14.f });
        menu->addChild(closeBtn);

        this->addChild(menu, 20);
        return true;
    }

public:
    static ZapbotEditPopup* create() {
        auto ret = new ZapbotEditPopup();
        if (ret && ret->init(440.f, 230.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class ZapbotTestPopup : public geode::Popup {
protected:
    float m_popupWidth = 460.f;
    float m_popupHeight = 260.f;
    CCLabelBMFont* m_recLabel = nullptr;
    CCLabelBMFont* m_playLabel = nullptr;
    CCLabelBMFont* m_infoLabel = nullptr;

    void refreshLabels() {
        auto& st = getZapbotState();
        if (m_recLabel) {
            m_recLabel->setString(st.recording ? "REC: ON" : "REC: OFF");
        }
        if (m_playLabel) {
            m_playLabel->setString(st.playing ? "PLAY: ON" : "PLAY: OFF");
        }
        if (m_infoLabel) {
            auto info = fmt::format("Events: {} | File: {}", st.events.size(), st.macroName);
            m_infoLabel->setString(info.c_str());
        }
    }

    void onToggleRecord(CCObject*) {
        auto& st = getZapbotState();
        st.recording = !st.recording;
        if (st.recording) {
            st.playing = false;
            st.events.clear();
            st.currentFrame = 0;
        }
        refreshLabels();
    }

    void onTogglePlay(CCObject*) {
        auto& st = getZapbotState();
        st.playing = !st.playing;
        if (st.playing) {
            st.recording = false;
            st.currentFrame = 0;
            st.replayIndex = 0;
        }
        refreshLabels();
    }

    void onSaveBtn(CCObject*) {
        if (saveCurrentMacro()) {
            FLAlertLayer::create("ZAPbot", "Da luu macro thanh cong.", "OK")->show();
        } else {
            FLAlertLayer::create("ZAPbot", "Khong the luu macro.", "OK")->show();
        }
        refreshLabels();
    }

    void onLoadBtn(CCObject*) {
        if (loadCurrentMacro()) {
            FLAlertLayer::create("ZAPbot", "Da tai macro thanh cong.", "OK")->show();
        } else {
            FLAlertLayer::create("ZAPbot", "Chua co file macro de tai.", "OK")->show();
        }
        refreshLabels();
    }

    void onEditBtn(CCObject*) {
        if (auto editPopup = ZapbotEditPopup::create()) {
            editPopup->show();
        }
    }

    void onCloseBtn(CCObject*) {
        this->onClose(nullptr);
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) {
            return false;
        }

        m_popupWidth = width;
        m_popupHeight = height;

        if (m_closeBtn) {
            m_closeBtn->setVisible(false);
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };
        auto topY = center.y + m_popupHeight * 0.5f;
        auto leftX = center.x - m_popupWidth * 0.5f;
        auto rightX = center.x + m_popupWidth * 0.5f;

        auto menu = CCMenu::create();
        menu->setID("zapbot-main-menu"_spr);
        menu->setPosition({ 0.f, 0.f });

        // Hang 1: Toggle Record va Toggle Play
        auto recBtn = makeStyledBtn("TOGGLE RECORD", this, menu_selector(ZapbotTestPopup::onToggleRecord), 140.f, 34.f);
        recBtn->setPosition({ leftX + 95.f, topY - 52.f });
        menu->addChild(recBtn);

        m_recLabel = CCLabelBMFont::create("REC: OFF", "bigFont.fnt");
        m_recLabel->setScale(0.45f);
        m_recLabel->setAnchorPoint({ 0.f, 0.5f });
        m_recLabel->setPosition({ leftX + 174.f, topY - 52.f });
        this->addChild(m_recLabel, 10);

        auto playBtn = makeStyledBtn("TOGGLE PLAY", this, menu_selector(ZapbotTestPopup::onTogglePlay), 125.f, 34.f);
        playBtn->setPosition({ leftX + 332.f, topY - 52.f });
        menu->addChild(playBtn);

        m_playLabel = CCLabelBMFont::create("PLAY: OFF", "bigFont.fnt");
        m_playLabel->setScale(0.45f);
        m_playLabel->setAnchorPoint({ 0.f, 0.5f });
        m_playLabel->setPosition({ leftX + 402.f, topY - 52.f });
        this->addChild(m_playLabel, 10);

        // Hang 2: Nut Save, Load va Edit
        auto saveBtn = makeStyledBtn("SAVE", this, menu_selector(ZapbotTestPopup::onSaveBtn), 110.f, 34.f);
        saveBtn->setPosition({ leftX + 80.f, topY - 102.f });
        menu->addChild(saveBtn);

        auto loadBtn = makeStyledBtn("LOAD", this, menu_selector(ZapbotTestPopup::onLoadBtn), 110.f, 34.f);
        loadBtn->setPosition({ leftX + 205.f, topY - 102.f });
        menu->addChild(loadBtn);

        auto editBtn = makeStyledBtn("EDIT", this, menu_selector(ZapbotTestPopup::onEditBtn), 110.f, 34.f);
        editBtn->setPosition({ leftX + 330.f, topY - 102.f });
        menu->addChild(editBtn);

        m_infoLabel = CCLabelBMFont::create("", "bigFont.fnt");
        m_infoLabel->setScale(0.42f);
        m_infoLabel->setAnchorPoint({ 0.f, 0.5f });
        m_infoLabel->setPosition({ leftX + 24.f, topY - 150.f });
        this->addChild(m_infoLabel, 10);

        // Nut tron co dau X o goc tren ben phai
        constexpr float radius = 12.f;
        constexpr float diameter = radius * 2.f;

        auto circleContainer = CCNode::create();
        circleContainer->setContentSize({ diameter, diameter });
        circleContainer->setAnchorPoint({ 0.5f, 0.5f });

        auto drawNode = CCDrawNode::create();
        drawNode->setPosition({ radius, radius });
        drawNode->drawCircle(
            { 0.f, 0.f },
            radius,
            { 0.1f, 0.1f, 0.1f, 0.95f },
            1.5f,
            { 1.f, 1.f, 1.f, 0.95f },
            32
        );

        constexpr float xHalf = 4.5f;
        drawNode->drawSegment({ -xHalf, -xHalf }, { xHalf, xHalf }, 1.4f, { 1.f, 1.f, 1.f, 1.f });
        drawNode->drawSegment({ -xHalf, xHalf }, { xHalf, -xHalf }, 1.4f, { 1.f, 1.f, 1.f, 1.f });
        circleContainer->addChild(drawNode);

        auto closeBtn = CCMenuItemSpriteExtra::create(
            circleContainer,
            this,
            menu_selector(ZapbotTestPopup::onCloseBtn)
        );
        closeBtn->setID("zapbot-close-btn"_spr);
        closeBtn->setPosition({ rightX - 12.f, topY - 12.f });
        menu->addChild(closeBtn);

        this->addChild(menu, 20);
        getZapMacrosDir();
        refreshLabels();
        return true;
    }

public:
    static ZapbotTestPopup* create() {
        auto ret = new ZapbotTestPopup();
        if (ret && ret->init(460.f, 260.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(ZapbotGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        GJBaseGameLayer::update(dt);
        auto& st = getZapbotState();

        if (st.recording) {
            st.currentFrame++;
        }

        if (st.playing && !st.events.empty()) {
            while (st.replayIndex < st.events.size() && st.events[st.replayIndex].frame <= st.currentFrame) {
                const auto& ev = st.events[st.replayIndex];
                this->handleButton(ev.down, 1, ev.rightSide);
                st.replayIndex++;
            }
            st.currentFrame++;
        }
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto& st = getZapbotState();
        if (st.recording && !st.playing) {
            st.events.push_back({ st.currentFrame, down, !isPlayer1 });
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

class $modify(ZapbotPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        getZapMacrosDir();

        auto blackBox = CCLayerColor::create({ 0, 0, 0, 255 }, 36.f, 36.f);
        blackBox->ignoreAnchorPointForPosition(false);
        blackBox->setAnchorPoint({ 0.5f, 0.5f });
        blackBox->setContentSize({ 36.f, 36.f });

        auto border = CCLayerColor::create({ 255, 255, 255, 220 }, 38.f, 38.f);
        border->ignoreAnchorPointForPosition(false);
        border->setAnchorPoint({ 0.5f, 0.5f });
        border->setPosition({ 18.f, 18.f });
        blackBox->addChild(border, -1);

        auto btn = CCMenuItemSpriteExtra::create(
            blackBox,
            this,
            menu_selector(ZapbotPauseLayer::onOpenZapbotUI)
        );
        btn->setID("replay-test-btn"_spr);

        if (auto rightMenu = this->getChildByID("right-button-menu")) {
            rightMenu->addChild(btn);
            rightMenu->updateLayout();
        } else {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto fallbackMenu = CCMenu::create();
            fallbackMenu->setID("zapbot-fallback-menu"_spr);
            fallbackMenu->setPosition({ 0.f, 0.f });
            btn->setPosition({ winSize.width - 34.f, winSize.height * 0.62f });
            fallbackMenu->addChild(btn);
            this->addChild(fallbackMenu, 10);
        }
    }

    void onOpenZapbotUI(CCObject*) {
        if (auto popup = ZapbotTestPopup::create()) {
            popup->show();
        }
    }
};
