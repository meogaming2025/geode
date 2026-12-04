#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

struct ControlState {
    bool altSpamEnabled = false;
    bool straightShipEnabled = false;
    bool expandFramesEnabled = true;

    int spamIntervalMs = 20;
    float spamAccumulator = 0.f;
    bool spamDown = false;

    int maxFrameWindowMs = 60;
    bool shipDown = false;
};

static ControlState& getControlState() {
    static ControlState state;
    return state;
}

class ZapControlPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_spamLabel = nullptr;
    CCLabelBMFont* m_frameLabel = nullptr;

    void updateSpamText() {
        if (m_spamLabel) {
            m_spamLabel->setString(fmt::format("{} ms", getControlState().spamIntervalMs).c_str());
        }
    }

    void updateFrameText() {
        if (m_frameLabel) {
            m_frameLabel->setString(fmt::format("{} ms", getControlState().maxFrameWindowMs).c_str());
        }
    }

    void onToggleAltSpam(CCObject*) {
        auto& st = getControlState();
        st.altSpamEnabled = !st.altSpamEnabled;
        st.spamAccumulator = 0.f;
        st.spamDown = false;
        if (st.altSpamEnabled) {
            st.straightShipEnabled = false;
        }
    }

    void onToggleStraightShip(CCObject*) {
        auto& st = getControlState();
        st.straightShipEnabled = !st.straightShipEnabled;
        st.shipDown = false;
        if (st.straightShipEnabled) {
            st.altSpamEnabled = false;
        }
    }

    void onToggleExpandFrames(CCObject*) {
        auto& st = getControlState();
        st.expandFramesEnabled = !st.expandFramesEnabled;
    }

    void onDecSpam(CCObject*) {
        auto& st = getControlState();
        st.spamIntervalMs = std::max(5, st.spamIntervalMs - 5);
        updateSpamText();
    }

    void onIncSpam(CCObject*) {
        auto& st = getControlState();
        st.spamIntervalMs = std::min(250, st.spamIntervalMs + 5);
        updateSpamText();
    }

    void onDecFrame(CCObject*) {
        auto& st = getControlState();
        st.maxFrameWindowMs = std::max(16, st.maxFrameWindowMs - 4);
        updateFrameText();
    }

    void onIncFrame(CCObject*) {
        auto& st = getControlState();
        st.maxFrameWindowMs = std::min(120, st.maxFrameWindowMs + 4);
        updateFrameText();
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) return false;

        this->setTitle("ZAP Control");

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };
        auto& st = getControlState();

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        // 1. Alt Spam (Wave đều hơn)
        auto spamToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapControlPopup::onToggleAltSpam),
            0.68f
        );
        spamToggle->toggle(st.altSpamEnabled);
        spamToggle->setPosition({ center.x - 95.f, center.y + 42.f });
        menu->addChild(spamToggle);

        auto spamTitle = CCLabelBMFont::create("Alt Spam Wave", "bigFont.fnt");
        spamTitle->setScale(0.32f);
        spamTitle->setAnchorPoint({ 0.f, 0.5f });
        spamTitle->setPosition({ center.x - 74.f, center.y + 42.f });
        this->addChild(spamTitle, 10);

        auto sMinusSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        sMinusSpr->setScale(0.75f);
        auto sMinusBtn = CCMenuItemSpriteExtra::create(
            sMinusSpr, this, menu_selector(ZapControlPopup::onDecSpam)
        );
        sMinusBtn->setPosition({ center.x + 28.f, center.y + 42.f });
        menu->addChild(sMinusBtn);

        m_spamLabel = CCLabelBMFont::create("", "goldFont.fnt");
        m_spamLabel->setScale(0.38f);
        m_spamLabel->setPosition({ center.x + 62.f, center.y + 42.f });
        this->addChild(m_spamLabel, 10);
        updateSpamText();

        auto sPlusSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        sPlusSpr->setScale(0.75f);
        auto sPlusBtn = CCMenuItemSpriteExtra::create(
            sPlusSpr, this, menu_selector(ZapControlPopup::onIncSpam)
        );
        sPlusBtn->setPosition({ center.x + 96.f, center.y + 42.f });
        menu->addChild(sPlusBtn);

        // 2. Mở rộng frame
        auto frameToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapControlPopup::onToggleExpandFrames),
            0.68f
        );
        frameToggle->toggle(st.expandFramesEnabled);
        frameToggle->setPosition({ center.x - 95.f, center.y + 6.f });
        menu->addChild(frameToggle);

        auto frameTitle = CCLabelBMFont::create("Expand Frame", "bigFont.fnt");
        frameTitle->setScale(0.32f);
        frameTitle->setAnchorPoint({ 0.f, 0.5f });
        frameTitle->setPosition({ center.x - 74.f, center.y + 6.f });
        this->addChild(frameTitle, 10);

        auto fMinusSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        fMinusSpr->setScale(0.75f);
        auto fMinusBtn = CCMenuItemSpriteExtra::create(
            fMinusSpr, this, menu_selector(ZapControlPopup::onDecFrame)
        );
        fMinusBtn->setPosition({ center.x + 28.f, center.y + 6.f });
        menu->addChild(fMinusBtn);

        m_frameLabel = CCLabelBMFont::create("", "goldFont.fnt");
        m_frameLabel->setScale(0.38f);
        m_frameLabel->setPosition({ center.x + 62.f, center.y + 6.f });
        this->addChild(m_frameLabel, 10);
        updateFrameText();

        auto fPlusSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        fPlusSpr->setScale(0.75f);
        auto fPlusBtn = CCMenuItemSpriteExtra::create(
            fPlusSpr, this, menu_selector(ZapControlPopup::onIncFrame)
        );
        fPlusBtn->setPosition({ center.x + 96.f, center.y + 6.f });
        menu->addChild(fPlusBtn);

        // 3. Điều khiển ship thẳng hơn
        auto shipToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapControlPopup::onToggleStraightShip),
            0.68f
        );
        shipToggle->toggle(st.straightShipEnabled);
        shipToggle->setPosition({ center.x - 95.f, center.y - 30.f });
        menu->addChild(shipToggle);

        auto shipTitle = CCLabelBMFont::create("Straight Ship", "bigFont.fnt");
        shipTitle->setScale(0.32f);
        shipTitle->setAnchorPoint({ 0.f, 0.5f });
        shipTitle->setPosition({ center.x - 74.f, center.y - 30.f });
        this->addChild(shipTitle, 10);

        this->addChild(menu, 20);
        return true;
    }

public:
    static ZapControlPopup* create() {
        auto ret = new ZapControlPopup();
        if (ret && ret->init(255.f, 165.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(ZapControlGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        auto& st = getControlState();
        float clampedDt = dt;
        if (st.expandFramesEnabled) {
            float maxStep = static_cast<float>(st.maxFrameWindowMs) / 1000.f;
            clampedDt = std::min(dt, maxStep);
        }

        GJBaseGameLayer::update(clampedDt);

        // Alt Spam wave đều theo bộ tích lũy thời gian
        if (st.altSpamEnabled) {
            float stepSec = static_cast<float>(st.spamIntervalMs) / 1000.f;
            st.spamAccumulator += clampedDt;
            bool toggled = false;
            while (st.spamAccumulator >= stepSec) {
                st.spamAccumulator -= stepSec;
                st.spamDown = !st.spamDown;
                toggled = true;
            }
            if (toggled) {
                this->handleButton(st.spamDown, 1, true);
            }
        } else if (st.spamDown) {
            st.spamDown = false;
            this->handleButton(false, 1, true);
        }

        // Điều khiển ship thẳng hơn bằng dải vận tốc dọc nhỏ quanh 0
        if (st.straightShipEnabled && m_player1) {
            double vy = m_player1->m_yVelocity;
            bool upsideDown = m_player1->m_isUpsideDown;
            bool nextHold = st.shipDown;

            if (std::abs(vy) > 0.08) {
                nextHold = upsideDown ? (vy > 0.08) : (vy < -0.08);
            }

            if (nextHold != st.shipDown) {
                st.shipDown = nextHold;
                this->handleButton(st.shipDown, 1, true);
            }
        } else if (st.shipDown) {
            st.shipDown = false;
            this->handleButton(false, 1, true);
        }
    }
};

class $modify(ZapControlPauseLayer, PauseLayer) {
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
            menu_selector(ZapControlPauseLayer::onOpenControl)
        );
        btn->setID("zapcontrol-menu-btn"_spr);
        btn->setPosition({ winSize.width - 34.f, winSize.height * 0.43f });

        auto menu = CCMenu::create();
        menu->setID("zapcontrol-menu"_spr);
        menu->setPosition({ 0.f, 0.f });
        menu->addChild(btn);
        this->addChild(menu, 20);
    }

    void onOpenControl(CCObject*) {
        if (auto popup = ZapControlPopup::create()) {
            popup->show();
        }
    }
};
