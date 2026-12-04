#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

using namespace geode::prelude;

struct ZapState {
    bool tpsBypassEnabled = true;
    int tpsValue = 240;

    bool spamAssistEnabled = false;
    bool straightShipEnabled = false;
    bool expandFramesEnabled = true;

    int beatIntervalMs = 20;
    bool lastInputState = false;
    bool bypassHook = false;

    int maxFrameWindowMs = 60;
    bool shipDown = false;
};

static ZapState& getZapState() {
    static ZapState state;
    return state;
}

class ZapSpamPopup : public geode::Popup, public TextInputDelegate {
protected:
    CCTextInputNode* m_tpsInput = nullptr;
    CCLabelBMFont* m_beatLabel = nullptr;
    CCLabelBMFont* m_frameLabel = nullptr;

    int clampTps(int val) {
        return std::max(30, std::min(2000, val));
    }

    void syncTpsInputText() {
        if (m_tpsInput) {
            m_tpsInput->setString(fmt::format("{}", getZapState().tpsValue).c_str());
        }
    }

    void applyTpsFromInput() {
        if (!m_tpsInput) return;
        std::string raw = m_tpsInput->getString();
        if (raw.empty()) {
            syncTpsInputText();
            return;
        }
        int parsed = std::atoi(raw.c_str());
        auto& st = getZapState();
        st.tpsValue = clampTps(parsed);
        syncTpsInputText();
    }

    void textChanged(CCTextInputNode* input) override {
        if (input != m_tpsInput) return;
        std::string current = input->getString();
        std::string digitsOnly;
        digitsOnly.reserve(current.size());
        for (char c : current) {
            if (c >= '0' && c <= '9') {
                digitsOnly.push_back(c);
            }
        }
        if (digitsOnly != current) {
            input->setString(digitsOnly.c_str());
        }
        if (!digitsOnly.empty()) {
            int parsed = std::atoi(digitsOnly.c_str());
            if (parsed >= 30 && parsed <= 2000) {
                getZapState().tpsValue = parsed;
            }
        }
    }

    void textInputClosed(CCTextInputNode* input) override {
        if (input == m_tpsInput) {
            applyTpsFromInput();
        }
    }

    void updateBeatText() {
        if (m_beatLabel) {
            m_beatLabel->setString(fmt::format("{} ms", getZapState().beatIntervalMs).c_str());
        }
    }

    void updateFrameText() {
        if (m_frameLabel) {
            m_frameLabel->setString(fmt::format("{} ms", getZapState().maxFrameWindowMs).c_str());
        }
    }

    void onToggleTps(CCObject*) {
        applyTpsFromInput();
        auto& st = getZapState();
        st.tpsBypassEnabled = !st.tpsBypassEnabled;
    }

    void onDecTps(CCObject*) {
        applyTpsFromInput();
        auto& st = getZapState();
        st.tpsValue = clampTps(st.tpsValue - 60);
        syncTpsInputText();
    }

    void onIncTps(CCObject*) {
        applyTpsFromInput();
        auto& st = getZapState();
        st.tpsValue = clampTps(st.tpsValue + 60);
        syncTpsInputText();
    }

    void onToggleSpamAssist(CCObject*) {
        applyTpsFromInput();
        auto& st = getZapState();
        st.spamAssistEnabled = !st.spamAssistEnabled;
        st.lastInputState = false;
        if (st.spamAssistEnabled) {
            st.straightShipEnabled = false;
        }
    }

    void onToggleStraightShip(CCObject*) {
        applyTpsFromInput();
        auto& st = getZapState();
        st.straightShipEnabled = !st.straightShipEnabled;
        st.shipDown = false;
        if (st.straightShipEnabled) {
            st.spamAssistEnabled = false;
        }
    }

    void onToggleExpandFrames(CCObject*) {
        applyTpsFromInput();
        auto& st = getZapState();
        st.expandFramesEnabled = !st.expandFramesEnabled;
    }

    void onDecBeat(CCObject*) {
        auto& st = getZapState();
        st.beatIntervalMs = std::max(5, st.beatIntervalMs - 5);
        updateBeatText();
    }

    void onIncBeat(CCObject*) {
        auto& st = getZapState();
        st.beatIntervalMs = std::min(250, st.beatIntervalMs + 5);
        updateBeatText();
    }

    void onDecFrame(CCObject*) {
        auto& st = getZapState();
        st.maxFrameWindowMs = std::max(16, st.maxFrameWindowMs - 4);
        updateFrameText();
    }

    void onIncFrame(CCObject*) {
        auto& st = getZapState();
        st.maxFrameWindowMs = std::min(120, st.maxFrameWindowMs + 4);
        updateFrameText();
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) return false;

        this->setTitle("ZAP spam");

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };
        auto& st = getZapState();

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        auto tpsToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapSpamPopup::onToggleTps),
            0.65f
        );
        tpsToggle->toggle(st.tpsBypassEnabled);
        tpsToggle->setPosition({ center.x - 106.f, center.y + 52.f });
        menu->addChild(tpsToggle);

        auto tpsTitle = CCLabelBMFont::create("TPS", "bigFont.fnt");
        tpsTitle->setScale(0.30f);
        tpsTitle->setAnchorPoint({ 0.f, 0.5f });
        tpsTitle->setPosition({ center.x - 86.f, center.y + 52.f });
        this->addChild(tpsTitle, 10);

        auto tMinusSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        tMinusSpr->setScale(0.70f);
        auto tMinusBtn = CCMenuItemSpriteExtra::create(
            tMinusSpr, this, menu_selector(ZapSpamPopup::onDecTps)
        );
        tMinusBtn->setPosition({ center.x - 22.f, center.y + 52.f });
        menu->addChild(tMinusBtn);

        auto inputBg = CCLayerColor::create({ 25, 25, 25, 220 }, 54.f, 20.f);
        inputBg->ignoreAnchorPointForPosition(false);
        inputBg->setAnchorPoint({ 0.5f, 0.5f });
        inputBg->setPosition({ center.x + 28.f, center.y + 52.f });
        this->addChild(inputBg, 9);

        m_tpsInput = CCTextInputNode::create(50.f, 20.f, "240", "goldFont.fnt");
        m_tpsInput->setDelegate(this);
        m_tpsInput->setMaxLabelLength(4);
        m_tpsInput->setAllowedChars("0123456789");
        m_tpsInput->setPosition({ center.x + 28.f, center.y + 52.f });
        this->addChild(m_tpsInput, 11);
        syncTpsInputText();

        auto tPlusSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        tPlusSpr->setScale(0.70f);
        auto tPlusBtn = CCMenuItemSpriteExtra::create(
            tPlusSpr, this, menu_selector(ZapSpamPopup::onIncTps)
        );
        tPlusBtn->setPosition({ center.x + 78.f, center.y + 52.f });
        menu->addChild(tPlusBtn);

        auto spamToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapSpamPopup::onToggleSpamAssist),
            0.65f
        );
        spamToggle->toggle(st.spamAssistEnabled);
        spamToggle->setPosition({ center.x - 106.f, center.y + 20.f });
        menu->addChild(spamToggle);

        auto spamTitle = CCLabelBMFont::create("Alt Spam Assist", "bigFont.fnt");
        spamTitle->setScale(0.30f);
        spamTitle->setAnchorPoint({ 0.f, 0.5f });
        spamTitle->setPosition({ center.x - 86.f, center.y + 20.f });
        this->addChild(spamTitle, 10);

        auto bMinusSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        bMinusSpr->setScale(0.70f);
        auto bMinusBtn = CCMenuItemSpriteExtra::create(
            bMinusSpr, this, menu_selector(ZapSpamPopup::onDecBeat)
        );
        bMinusBtn->setPosition({ center.x + 24.f, center.y + 20.f });
        menu->addChild(bMinusBtn);

        m_beatLabel = CCLabelBMFont::create("", "goldFont.fnt");
        m_beatLabel->setScale(0.36f);
        m_beatLabel->setPosition({ center.x + 58.f, center.y + 20.f });
        this->addChild(m_beatLabel, 10);
        updateBeatText();

        auto bPlusSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        bPlusSpr->setScale(0.70f);
        auto bPlusBtn = CCMenuItemSpriteExtra::create(
            bPlusSpr, this, menu_selector(ZapSpamPopup::onIncBeat)
        );
        bPlusBtn->setPosition({ center.x + 92.f, center.y + 20.f });
        menu->addChild(bPlusBtn);

        auto frameToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapSpamPopup::onToggleExpandFrames),
            0.65f
        );
        frameToggle->toggle(st.expandFramesEnabled);
        frameToggle->setPosition({ center.x - 106.f, center.y - 12.f });
        menu->addChild(frameToggle);

        auto frameTitle = CCLabelBMFont::create("Expand Frame", "bigFont.fnt");
        frameTitle->setScale(0.30f);
        frameTitle->setAnchorPoint({ 0.f, 0.5f });
        frameTitle->setPosition({ center.x - 86.f, center.y - 12.f });
        this->addChild(frameTitle, 10);

        auto fMinusSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        fMinusSpr->setScale(0.70f);
        auto fMinusBtn = CCMenuItemSpriteExtra::create(
            fMinusSpr, this, menu_selector(ZapSpamPopup::onDecFrame)
        );
        fMinusBtn->setPosition({ center.x + 24.f, center.y - 12.f });
        menu->addChild(fMinusBtn);

        m_frameLabel = CCLabelBMFont::create("", "goldFont.fnt");
        m_frameLabel->setScale(0.36f);
        m_frameLabel->setPosition({ center.x + 58.f, center.y - 12.f });
        this->addChild(m_frameLabel, 10);
        updateFrameText();

        auto fPlusSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        fPlusSpr->setScale(0.70f);
        auto fPlusBtn = CCMenuItemSpriteExtra::create(
            fPlusSpr, this, menu_selector(ZapSpamPopup::onIncFrame)
        );
        fPlusBtn->setPosition({ center.x + 92.f, center.y - 12.f });
        menu->addChild(fPlusBtn);

        auto shipToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapSpamPopup::onToggleStraightShip),
            0.65f
        );
        shipToggle->toggle(st.straightShipEnabled);
        shipToggle->setPosition({ center.x - 106.f, center.y - 44.f });
        menu->addChild(shipToggle);

        auto shipTitle = CCLabelBMFont::create("Straight Ship", "bigFont.fnt");
        shipTitle->setScale(0.30f);
        shipTitle->setAnchorPoint({ 0.f, 0.5f });
        shipTitle->setPosition({ center.x - 86.f, center.y - 44.f });
        this->addChild(shipTitle, 10);

        this->addChild(menu, 20);
        return true;
    }

public:
    static ZapSpamPopup* create() {
        auto ret = new ZapSpamPopup();
        if (ret && ret->init(265.f, 185.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(ZapSpamPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        auto& st = getZapState();
        st.lastInputState = false;
        st.shipDown = false;
    }
};

class $modify(ZapSpamGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        auto& st = getZapState();

        if (st.bypassHook || !st.spamAssistEnabled || !isPlayer1) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }

        // Chỉ loại bỏ tín hiệu trùng trạng thái liên tiếp, không chặn nhịp nhấn hay nhả
        if (down == st.lastInputState) {
            return;
        }

        st.lastInputState = down;
        st.bypassHook = true;
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        st.bypassHook = false;
    }

    void update(float dt) {
        auto& st = getZapState();
        float clampedDt = dt;
        if (st.expandFramesEnabled) {
            float maxStep = static_cast<float>(st.maxFrameWindowMs) / 1000.f;
            clampedDt = std::min(dt, maxStep);
        }

        if (st.tpsBypassEnabled && st.tpsValue > 0) {
            float tickSec = 1.f / static_cast<float>(st.tpsValue);
            clampedDt = std::min(clampedDt, tickSec * 2.f);
        }

        GJBaseGameLayer::update(clampedDt);

        if (st.straightShipEnabled && m_player1) {
            double vy = m_player1->m_yVelocity;
            bool upsideDown = m_player1->m_isUpsideDown;
            bool nextHold = st.shipDown;

            if (std::abs(vy) > 0.08) {
                nextHold = upsideDown ? (vy > 0.08) : (vy < -0.08);
            }

            if (nextHold != st.shipDown) {
                st.shipDown = nextHold;
                st.bypassHook = true;
                this->handleButton(st.shipDown, 1, true);
                st.bypassHook = false;
            }
        } else if (st.shipDown) {
            st.shipDown = false;
            st.bypassHook = true;
            this->handleButton(false, 1, true);
            st.bypassHook = false;
        }
    }
};

class $modify(ZapSpamPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto blackBox = CCLayerColor::create({ 0, 0, 0, 255 }, 32.f, 32.f);
        blackBox->ignoreAnchorPointForPosition(false);
        blackBox->setAnchorPoint({ 0.5f, 0.5f });
        blackBox->setContentSize({ 32.f, 32.f });

        auto border = CCLayerColor::create({ 255, 255, 255, 220 }, 34.f, 34.f);
        border->ignoreAnchorPointForPosition(false);
        border->setAnchorPoint({ 0.5f, 0.5f });
        border->setPosition({ 16.f, 16.f });
        blackBox->addChild(border, -1);

        auto label = CCLabelBMFont::create("ZAP", "bigFont.fnt");
        label->setScale(0.26f);
        label->setPosition({ 16.f, 16.f });
        blackBox->addChild(label, 2);

        auto btn = CCMenuItemSpriteExtra::create(
            blackBox,
            this,
            menu_selector(ZapSpamPauseLayer::onOpenPopup)
        );
        btn->setID("zapspam-menu-btn"_spr);
        btn->setPosition({ winSize.width - 34.f, winSize.height * 0.43f });

        auto menu = CCMenu::create();
        menu->setID("zapspam-menu"_spr);
        menu->setPosition({ 0.f, 0.f });
        menu->addChild(btn);
        this->addChild(menu, 20);
    }

    void onOpenPopup(CCObject*) {
        if (auto popup = ZapSpamPopup::create()) {
            popup->show();
        }
    }
};
