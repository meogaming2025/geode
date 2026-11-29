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
    return res.isOk();
}

static bool loadCurrentMacro() {
    auto folderOpt = getZapMacrosDir();
    if (!folderOpt.has_value()) {
        return false;
    }
    auto& st = getZapbotState();
    auto filePath = *folderOpt / st.macroName;
    auto res = utils::file::readString(filePath);
    if (!res) return false;
    st.events = parseMacro(res.unwrap());
    st.replayIndex = 0;
    return true;
}

// Tạo panel bo góc có viền nổi giống style GD
static CCNode* makeBevelBox(
    float w,
    float h,
    ccColor4B topColor,
    ccColor4B bottomColor,
    ccColor4B borderColor,
    float borderThickness = 1.2f
) {
    auto node = CCNode::create();
    node->setContentSize({ w, h });
    node->setAnchorPoint({ 0.5f, 0.5f });

    // Nửa trên sáng hơn, nửa dưới hơi tối tạo độ nổi 3D nhẹ
    auto topHalf = CCLayerColor::create(topColor, w - borderThickness * 2.f, (h - borderThickness * 2.f) * 0.5f);
    topHalf->ignoreAnchorPointForPosition(false);
    topHalf->setAnchorPoint({ 0.f, 0.f });
    topHalf->setPosition({ borderThickness, borderThickness + (h - borderThickness * 2.f) * 0.5f });
    node->addChild(topHalf, 1);

    auto botHalf = CCLayerColor::create(bottomColor, w - borderThickness * 2.f, (h - borderThickness * 2.f) * 0.5f);
    botHalf->ignoreAnchorPointForPosition(false);
    botHalf->setAnchorPoint({ 0.f, 0.f });
    botHalf->setPosition({ borderThickness, borderThickness });
    node->addChild(botHalf, 1);

    // Viền ngoài gọn sắc
    auto draw = CCDrawNode::create();
    draw->setPosition({ 0.f, 0.f });
    CCPoint pts[4] = {
        { 0.f, 0.f },
        { w, 0.f },
        { w, h },
        { 0.f, h }
    };
    ccColor4F cBorder = {
        borderColor.r / 255.f,
        borderColor.g / 255.f,
        borderColor.b / 255.f,
        borderColor.a / 255.f
    };
    draw->drawPolygon(pts, 4, { 0.f, 0.f, 0.f, 0.f }, borderThickness, cBorder);
    node->addChild(draw, 2);

    return node;
}

static CCMenuItemSpriteExtra* makeGDStyleBtn(
    const char* text,
    CCObject* target,
    SEL_MenuHandler selector,
    float w,
    float h,
    ccColor4B topCol = { 105, 195, 55, 255 },
    ccColor4B botCol = { 65, 145, 30, 255 },
    float textScale = 0.25f
) {
    auto box = makeBevelBox(w, h, topCol, botCol, { 255, 255, 255, 235 }, 1.2f);

    if (text && text[0] != '\0') {
        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(textScale);
        label->setColor({ 255, 235, 95 });
        label->setPosition({ w * 0.5f, h * 0.5f + 0.5f });
        box->addChild(label, 3);
    }

    return CCMenuItemSpriteExtra::create(box, target, selector);
}

static CCMenuItemToggler* makeSquareToggleBtn(
    CCObject* target,
    SEL_MenuHandler selector,
    float size = 24.f
) {
    auto offBox = makeBevelBox(
        size,
        size,
        { 140, 140, 140, 255 },
        { 95, 95, 95, 255 },
        { 255, 255, 255, 235 },
        1.2f
    );
    auto onBox = makeBevelBox(
        size,
        size,
        { 225, 70, 70, 255 },
        { 165, 35, 35, 255 },
        { 255, 255, 255, 255 },
        1.3f
    );
    return CCMenuItemToggler::create(offBox, onBox, target, selector);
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
            FLAlertLayer::create("ZAPbot", "Da luu noi dung macro.", "OK")->show();
        }
    }

    void onClearMacro(CCObject*) {
        auto& st = getZapbotState();
        st.events.clear();
        st.replayIndex = 0;
        if (m_input) m_input->setString("");
        saveCurrentMacro();
    }

    void onCloseEdit(CCObject*) {
        this->onClose(nullptr);
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) return false;
        if (m_closeBtn) m_closeBtn->setVisible(false);

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };

        auto title = CCLabelBMFont::create("EDIT MACRO (frame,down,right)", "bigFont.fnt");
        title->setScale(0.30f);
        title->setPosition({ center.x, center.y + height * 0.5f - 15.f });
        this->addChild(title, 10);

        m_input = geode::TextInput::create(width - 28.f, "frame,down,right");
        m_input->setPosition({ center.x, center.y + 4.f });
        m_input->setString(serializeMacro(getZapbotState().events));
        this->addChild(m_input, 10);

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        auto saveBtn = makeGDStyleBtn("APPLY", this, menu_selector(ZapbotEditPopup::onSaveEdited), 58.f, 18.f);
        saveBtn->setPosition({ center.x - 48.f, center.y - height * 0.5f + 16.f });
        menu->addChild(saveBtn);

        auto clearBtn = makeGDStyleBtn(
            "CLEAR",
            this,
            menu_selector(ZapbotEditPopup::onClearMacro),
            58.f,
            18.f,
            { 195, 70, 70, 255 },
            { 135, 35, 35, 255 }
        );
        clearBtn->setPosition({ center.x + 22.f, center.y - height * 0.5f + 16.f });
        menu->addChild(clearBtn);

        auto closeBtn = makeGDStyleBtn(
            "X",
            this,
            menu_selector(ZapbotEditPopup::onCloseEdit),
            18.f,
            18.f,
            { 55, 55, 55, 255 },
            { 30, 30, 30, 255 },
            0.28f
        );
        closeBtn->setPosition({ center.x + width * 0.5f - 10.f, center.y + height * 0.5f - 10.f });
        menu->addChild(closeBtn);

        this->addChild(menu, 20);
        return true;
    }

public:
    static ZapbotEditPopup* create() {
        auto ret = new ZapbotEditPopup();
        if (ret && ret->init(260.f, 145.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class ZapbotTestPopup : public geode::Popup {
protected:
    float m_popupWidth = 220.f;
    float m_popupHeight = 132.f;
    CCLabelBMFont* m_actionCountLabel = nullptr;
    CCMenuItemToggler* m_recToggle = nullptr;
    CCMenuItemToggler* m_playToggle = nullptr;

    void refreshUI() {
        auto& st = getZapbotState();
        if (m_actionCountLabel) {
            m_actionCountLabel->setString(fmt::format("Actions: {}", st.events.size()).c_str());
        }
        if (m_recToggle) m_recToggle->toggle(st.recording);
        if (m_playToggle) m_playToggle->toggle(st.playing);
    }

    void onToggleRecord(CCObject*) {
        auto& st = getZapbotState();
        st.recording = !st.recording;
        if (st.recording) {
            st.playing = false;
            st.events.clear();
            st.currentFrame = 0;
        }
        refreshUI();
    }

    void onTogglePlay(CCObject*) {
        auto& st = getZapbotState();
        st.playing = !st.playing;
        if (st.playing) {
            st.recording = false;
            st.currentFrame = 0;
            st.replayIndex = 0;
        }
        refreshUI();
    }

    void onSaveBtn(CCObject*) {
        if (saveCurrentMacro()) {
            FLAlertLayer::create("ZAPbot", "Da luu macro thanh cong.", "OK")->show();
        } else {
            FLAlertLayer::create("ZAPbot", "Khong the luu macro.", "OK")->show();
        }
        refreshUI();
    }

    void onLoadBtn(CCObject*) {
        if (loadCurrentMacro()) {
            FLAlertLayer::create("ZAPbot", "Da tai macro thanh cong.", "OK")->show();
        } else {
            FLAlertLayer::create("ZAPbot", "Chua co file macro de tai.", "OK")->show();
        }
        refreshUI();
    }

    void onEditBtn(CCObject*) {
        if (auto editPopup = ZapbotEditPopup::create()) {
            editPopup->show();
        }
    }

    void onInfoBtn(CCObject*) {
        FLAlertLayer::create("ZAPbot Info", "Che do Record/Play ghi lai va phat lai chuoi input.", "OK")->show();
    }

    void onCloseBtn(CCObject*) {
        this->onClose(nullptr);
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) return false;

        m_popupWidth = width;
        m_popupHeight = height;

        if (m_closeBtn) m_closeBtn->setVisible(false);

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };
        auto topY = center.y + m_popupHeight * 0.5f;
        auto leftX = center.x - m_popupWidth * 0.5f;
        auto rightX = center.x + m_popupWidth * 0.5f;

        m_actionCountLabel = CCLabelBMFont::create("Actions: 0", "goldFont.fnt");
        m_actionCountLabel->setScale(0.24f);
        m_actionCountLabel->setAnchorPoint({ 0.f, 0.5f });
        m_actionCountLabel->setPosition({ leftX + 10.f, topY - 13.f });
        this->addChild(m_actionCountLabel, 10);

        auto titleLabel = CCLabelBMFont::create("MACRO", "goldFont.fnt");
        titleLabel->setScale(0.50f);
        titleLabel->setPosition({ center.x - 4.f, topY - 13.f });
        this->addChild(titleLabel, 10);

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        auto infoSprite = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        infoSprite->setScale(0.48f);
        auto infoBtn = CCMenuItemSpriteExtra::create(infoSprite, this, menu_selector(ZapbotTestPopup::onInfoBtn));
        infoBtn->setPosition({ rightX - 28.f, topY - 13.f });
        menu->addChild(infoBtn);

        constexpr float radius = 9.f;
        auto circleContainer = CCNode::create();
        circleContainer->setContentSize({ radius * 2.f, radius * 2.f });
        circleContainer->setAnchorPoint({ 0.5f, 0.5f });

        auto drawNode = CCDrawNode::create();
        drawNode->setPosition({ radius, radius });
        drawNode->drawCircle({ 0.f, 0.f }, radius, { 0.1f, 0.1f, 0.1f, 0.95f }, 1.2f, { 1.f, 1.f, 1.f, 0.95f }, 32);
        constexpr float xHalf = 3.2f;
        drawNode->drawSegment({ -xHalf, -xHalf }, { xHalf, xHalf }, 1.1f, { 1.f, 1.f, 1.f, 1.f });
        drawNode->drawSegment({ -xHalf, xHalf }, { xHalf, -xHalf }, 1.1f, { 1.f, 1.f, 1.f, 1.f });
        circleContainer->addChild(drawNode);

        auto closeBtn = CCMenuItemSpriteExtra::create(circleContainer, this, menu_selector(ZapbotTestPopup::onCloseBtn));
        closeBtn->setPosition({ rightX - 9.f, topY - 9.f });
        menu->addChild(closeBtn);

        auto& st = getZapbotState();
        m_recToggle = makeSquareToggleBtn(this, menu_selector(ZapbotTestPopup::onToggleRecord), 24.f);
        m_recToggle->setPosition({ center.x - 54.f, center.y + 11.f });
        menu->addChild(m_recToggle);

        auto recText = CCLabelBMFont::create("RECORD", "bigFont.fnt");
        recText->setScale(0.24f);
        recText->setPosition({ center.x - 54.f, center.y - 7.f });
        this->addChild(recText, 10);

        m_playToggle = makeSquareToggleBtn(this, menu_selector(ZapbotTestPopup::onTogglePlay), 24.f);
        m_playToggle->setPosition({ center.x + 54.f, center.y + 11.f });
        menu->addChild(m_playToggle);

        auto playText = CCLabelBMFont::create("PLAY", "bigFont.fnt");
        playText->setScale(0.24f);
        playText->setPosition({ center.x + 54.f, center.y - 7.f });
        this->addChild(playText, 10);

        auto saveBtn = makeGDStyleBtn("SAVE", this, menu_selector(ZapbotTestPopup::onSaveBtn), 54.f, 17.f);
        saveBtn->setPosition({ center.x - 66.f, center.y - 42.f });
        menu->addChild(saveBtn);

        auto loadBtn = makeGDStyleBtn("LOAD", this, menu_selector(ZapbotTestPopup::onLoadBtn), 54.f, 17.f);
        loadBtn->setPosition({ center.x, center.y - 42.f });
        menu->addChild(loadBtn);

        auto editBtn = makeGDStyleBtn("EDIT", this, menu_selector(ZapbotTestPopup::onEditBtn), 54.f, 17.f);
        editBtn->setPosition({ center.x + 66.f, center.y - 42.f });
        menu->addChild(editBtn);

        this->addChild(menu, 20);
        getZapMacrosDir();
        refreshUI();
        return true;
    }

public:
    static ZapbotTestPopup* create() {
        auto ret = new ZapbotTestPopup();
        if (ret && ret->init(220.f, 132.f)) {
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
