#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
#include <cmath>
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

static void drawRoundedRect(
    CCDrawNode* node,
    float w,
    float h,
    float r,
    ccColor4F fill,
    float borderWidth,
    ccColor4F borderCol
) {
    r = std::min({ r, w * 0.5f, h * 0.5f });
    constexpr int segs = 10;
    std::vector<CCPoint> pts;
    pts.reserve(segs * 4);

    struct Corner { float cx, cy, startAng; };
    Corner corners[4] = {
        { w - r, h - r, 0.f },
        { r,     h - r, static_cast<float>(M_PI * 0.5) },
        { r,     r,     static_cast<float>(M_PI) },
        { w - r, r,     static_cast<float>(M_PI * 1.5) }
    };

    for (const auto& c : corners) {
        for (int i = 0; i <= segs; ++i) {
            float a = c.startAng + (static_cast<float>(M_PI * 0.5) * i) / segs;
            pts.push_back({ c.cx + std::cos(a) * r, c.cy + std::sin(a) * r });
        }
    }

    node->drawPolygon(pts.data(), static_cast<unsigned int>(pts.size()), fill, borderWidth, borderCol);
}

static CCNode* makePillButtonVisual(
    const char* text,
    float w,
    float h,
    ccColor4F fill,
    ccColor4F borderCol,
    float textScale = 0.23f
) {
    auto root = CCNode::create();
    root->setContentSize({ w, h });
    root->setAnchorPoint({ 0.5f, 0.5f });

    auto shadow = CCDrawNode::create();
    shadow->setPosition({ 0.f, -1.2f });
    drawRoundedRect(shadow, w, h, 4.f, { 0.f, 0.f, 0.f, 0.45f }, 0.f, { 0.f, 0.f, 0.f, 0.f });
    root->addChild(shadow, 0);

    auto body = CCDrawNode::create();
    body->setPosition({ 0.f, 0.f });
    drawRoundedRect(body, w, h, 4.f, fill, 1.1f, borderCol);
    root->addChild(body, 1);

    if (text && text[0] != '\0') {
        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(textScale);
        label->setColor({ 255, 240, 110 });
        label->setPosition({ w * 0.5f, h * 0.5f + 0.4f });
        root->addChild(label, 2);
    }

    return root;
}

static CCMenuItemSpriteExtra* makeGreenActionBtn(
    const char* text,
    CCObject* target,
    SEL_MenuHandler selector,
    float w = 52.f,
    float h = 16.5f
) {
    auto vis = makePillButtonVisual(
        text,
        w,
        h,
        { 0.34f, 0.68f, 0.16f, 1.f },
        { 0.95f, 0.98f, 0.92f, 0.92f },
        0.23f
    );
    return CCMenuItemSpriteExtra::create(vis, target, selector);
}

static CCMenuItemToggler* makeMacroSquareToggle(
    CCObject* target,
    SEL_MenuHandler selector,
    float size = 23.f
) {
    auto offRoot = CCNode::create();
    offRoot->setContentSize({ size, size });
    offRoot->setAnchorPoint({ 0.5f, 0.5f });
    auto offDraw = CCDrawNode::create();
    drawRoundedRect(offDraw, size, size, 3.5f, { 0.52f, 0.53f, 0.56f, 1.f }, 1.2f, { 0.96f, 0.97f, 0.98f, 0.95f });
    offRoot->addChild(offDraw);

    auto onRoot = CCNode::create();
    onRoot->setContentSize({ size, size });
    onRoot->setAnchorPoint({ 0.5f, 0.5f });
    auto onDraw = CCDrawNode::create();
    drawRoundedRect(onDraw, size, size, 3.5f, { 0.85f, 0.24f, 0.24f, 1.f }, 1.3f, { 1.f, 1.f, 1.f, 1.f });
    onRoot->addChild(onDraw);

    return CCMenuItemToggler::create(offRoot, onRoot, target, selector);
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

        auto bgPanel = CCDrawNode::create();
        bgPanel->setPosition({ center.x - width * 0.5f, center.y - height * 0.5f });
        drawRoundedRect(bgPanel, width, height, 6.f, { 0.20f, 0.26f, 0.60f, 0.98f }, 1.5f, { 0.31f, 0.58f, 0.98f, 0.9f });
        this->addChild(bgPanel, 2);

        auto title = CCLabelBMFont::create("EDIT MACRO (frame,down,right)", "bigFont.fnt");
        title->setScale(0.28f);
        title->setPosition({ center.x, center.y + height * 0.5f - 14.f });
        this->addChild(title, 10);

        m_input = geode::TextInput::create(width - 28.f, "frame,down,right");
        m_input->setPosition({ center.x, center.y + 3.f });
        m_input->setString(serializeMacro(getZapbotState().events));
        this->addChild(m_input, 10);

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        auto saveBtn = makeGreenActionBtn("APPLY", this, menu_selector(ZapbotEditPopup::onSaveEdited), 56.f, 16.5f);
        saveBtn->setPosition({ center.x - 42.f, center.y - height * 0.5f + 15.f });
        menu->addChild(saveBtn);

        auto clearBtn = CCMenuItemSpriteExtra::create(
            makePillButtonVisual("CLEAR", 56.f, 16.5f, { 0.72f, 0.24f, 0.24f, 1.f }, { 0.96f, 0.96f, 0.96f, 0.92f }, 0.23f),
            this,
            menu_selector(ZapbotEditPopup::onClearMacro)
        );
        clearBtn->setPosition({ center.x + 22.f, center.y - height * 0.5f + 15.f });
        menu->addChild(clearBtn);

        auto closeBtn = CCMenuItemSpriteExtra::create(
            makePillButtonVisual("X", 17.f, 17.f, { 0.22f, 0.22f, 0.25f, 0.95f }, { 0.95f, 0.95f, 0.95f, 0.9f }, 0.26f),
            this,
            menu_selector(ZapbotEditPopup::onCloseEdit)
        );
        closeBtn->setPosition({ center.x + width * 0.5f - 9.f, center.y + height * 0.5f - 9.f });
        menu->addChild(closeBtn);

        this->addChild(menu, 20);
        return true;
    }

public:
    static ZapbotEditPopup* create() {
        auto ret = new ZapbotEditPopup();
        if (ret && ret->init(250.f, 140.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class ZapbotTestPopup : public geode::Popup {
protected:
    float m_popupWidth = 212.f;
    float m_popupHeight = 122.f;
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
        if (m_bgSprite) m_bgSprite->setVisible(false);

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };
        auto topY = center.y + m_popupHeight * 0.5f;
        auto leftX = center.x - m_popupWidth * 0.5f;
        auto rightX = center.x + m_popupWidth * 0.5f;

        // Nền #334499 + glow xanh/tím đúng bảng màu xdBot
        auto glowNode = CCDrawNode::create();
        glowNode->setPosition({ leftX, center.y - m_popupHeight * 0.5f });
        glowNode->drawDot({ m_popupWidth * 0.25f, m_popupHeight * 0.7f }, 52.f, { 0.f, 0.12f, 0.59f, 0.35f });
        glowNode->drawDot({ m_popupWidth * 0.78f, m_popupHeight * 0.3f }, 56.f, { 0.31f, 0.f, 0.61f, 0.35f });
        this->addChild(glowNode, 1);

        auto panelBg = CCDrawNode::create();
        panelBg->setPosition({ leftX, center.y - m_popupHeight * 0.5f });
        drawRoundedRect(
            panelBg,
            m_popupWidth,
            m_popupHeight,
            6.f,
            { 0.20f, 0.27f, 0.60f, 0.96f },
            1.4f,
            { 0.36f, 0.52f, 0.95f, 0.85f }
        );
        this->addChild(panelBg, 2);

        m_actionCountLabel = CCLabelBMFont::create("Actions: 0", "goldFont.fnt");
        m_actionCountLabel->setScale(0.22f);
        m_actionCountLabel->setAnchorPoint({ 0.f, 0.5f });
        m_actionCountLabel->setPosition({ leftX + 10.f, topY - 12.f });
        this->addChild(m_actionCountLabel, 10);

        auto titleLabel = CCLabelBMFont::create("MACRO", "goldFont.fnt");
        titleLabel->setScale(0.46f);
        titleLabel->setPosition({ center.x - 2.f, topY - 12.f });
        this->addChild(titleLabel, 10);

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        auto infoSprite = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        infoSprite->setScale(0.44f);
        auto infoBtn = CCMenuItemSpriteExtra::create(infoSprite, this, menu_selector(ZapbotTestPopup::onInfoBtn));
        infoBtn->setPosition({ rightX - 25.f, topY - 12.f });
        menu->addChild(infoBtn);

        constexpr float radius = 8.5f;
        auto circleContainer = CCNode::create();
        circleContainer->setContentSize({ radius * 2.f, radius * 2.f });
        circleContainer->setAnchorPoint({ 0.5f, 0.5f });

        auto drawNode = CCDrawNode::create();
        drawNode->setPosition({ radius, radius });
        drawNode->drawCircle({ 0.f, 0.f }, radius, { 0.1f, 0.1f, 0.1f, 0.95f }, 1.2f, { 1.f, 1.f, 1.f, 0.95f }, 32);
        constexpr float xHalf = 3.f;
        drawNode->drawSegment({ -xHalf, -xHalf }, { xHalf, xHalf }, 1.1f, { 1.f, 1.f, 1.f, 1.f });
        drawNode->drawSegment({ -xHalf, xHalf }, { xHalf, -xHalf }, 1.1f, { 1.f, 1.f, 1.f, 1.f });
        circleContainer->addChild(drawNode);

        auto closeBtn = CCMenuItemSpriteExtra::create(circleContainer, this, menu_selector(ZapbotTestPopup::onCloseBtn));
        closeBtn->setPosition({ rightX - 8.f, topY - 8.f });
        menu->addChild(closeBtn);

        auto& st = getZapbotState();
        m_recToggle = makeMacroSquareToggle(this, menu_selector(ZapbotTestPopup::onToggleRecord), 23.f);
        m_recToggle->setPosition({ center.x - 52.f, center.y + 11.f });
        menu->addChild(m_recToggle);

        auto recText = CCLabelBMFont::create("RECORD", "bigFont.fnt");
        recText->setScale(0.22f);
        recText->setPosition({ center.x - 52.f, center.y - 6.f });
        this->addChild(recText, 10);

        m_playToggle = makeMacroSquareToggle(this, menu_selector(ZapbotTestPopup::onTogglePlay), 23.f);
        m_playToggle->setPosition({ center.x + 52.f, center.y + 11.f });
        menu->addChild(m_playToggle);

        auto playText = CCLabelBMFont::create("PLAY", "bigFont.fnt");
        playText->setScale(0.22f);
        playText->setPosition({ center.x + 52.f, center.y - 6.f });
        this->addChild(playText, 10);

        auto saveBtn = makeGreenActionBtn("SAVE", this, menu_selector(ZapbotTestPopup::onSaveBtn), 52.f, 16.5f);
        saveBtn->setPosition({ center.x - 64.f, center.y - 38.f });
        menu->addChild(saveBtn);

        auto loadBtn = makeGreenActionBtn("LOAD", this, menu_selector(ZapbotTestPopup::onLoadBtn), 52.f, 16.5f);
        loadBtn->setPosition({ center.x, center.y - 38.f });
        menu->addChild(loadBtn);

        auto editBtn = makeGreenActionBtn("EDIT", this, menu_selector(ZapbotTestPopup::onEditBtn), 52.f, 16.5f);
        editBtn->setPosition({ center.x + 64.f, center.y - 38.f });
        menu->addChild(editBtn);

        this->addChild(menu, 20);
        getZapMacrosDir();
        refreshUI();
        return true;
    }

public:
    static ZapbotTestPopup* create() {
        auto ret = new ZapbotTestPopup();
        if (ret && ret->init(212.f, 122.f)) {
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
