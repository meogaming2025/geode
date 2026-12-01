#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>

using namespace geode::prelude;

struct AssistState {
    bool spamEnabled = false;
    bool straightFlyEnabled = false;
    int spamDelayMs = 25;
    float spamTimer = 0.f;
    bool spamHolding = false;
    bool flyHolding = false;
};

static AssistState& getAssistState() {
    static AssistState state;
    return state;
}

class ZapSpamPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_delayLabel = nullptr;

    void updateDelayText() {
        if (m_delayLabel) {
            m_delayLabel->setString(fmt::format("{} ms", getAssistState().spamDelayMs).c_str());
        }
    }

    void onToggleSpam(CCObject*) {
        auto& st = getAssistState();
        st.spamEnabled = !st.spamEnabled;
        st.spamTimer = 0.f;
        st.spamHolding = false;
        if (st.spamEnabled) {
            st.straightFlyEnabled = false;
        }
    }

    void onToggleStraightFly(CCObject*) {
        auto& st = getAssistState();
        st.straightFlyEnabled = !st.straightFlyEnabled;
        st.flyHolding = false;
        if (st.straightFlyEnabled) {
            st.spamEnabled = false;
        }
    }

    void onDecreaseDelay(CCObject*) {
        auto& st = getAssistState();
        st.spamDelayMs = std::max(5, st.spamDelayMs - 5);
        updateDelayText();
    }

    void onIncreaseDelay(CCObject*) {
        auto& st = getAssistState();
        st.spamDelayMs = std::min(500, st.spamDelayMs + 5);
        updateDelayText();
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) return false;

        this->setTitle("ZAP spam");

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };
        auto& st = getAssistState();

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        // Hàng 1: Auto Spam (Wave đều)
        auto spamToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapSpamPopup::onToggleSpam),
            0.7f
        );
        spamToggle->toggle(st.spamEnabled);
        spamToggle->setPosition({ center.x - 75.f, center.y + 22.f });
        menu->addChild(spamToggle);

        auto spamText = CCLabelBMFont::create("Auto Spam (Wave)", "bigFont.fnt");
        spamText->setScale(0.36f);
        spamText->setAnchorPoint({ 0.f, 0.5f });
        spamText->setPosition({ center.x - 52.f, center.y + 22.f });
        this->addChild(spamText, 10);

        // Hàng 2: Chỉnh Delay (ms)
        auto delayTitle = CCLabelBMFont::create("Delay:", "bigFont.fnt");
        delayTitle->setScale(0.34f);
        delayTitle->setAnchorPoint({ 0.f, 0.5f });
        delayTitle->setPosition({ center.x - 86.f, center.y - 6.f });
        this->addChild(delayTitle, 10);

        auto minusSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        minusSpr->setScale(0.8f);
        auto minusBtn = CCMenuItemSpriteExtra::create(
            minusSpr,
            this,
            menu_selector(ZapSpamPopup::onDecreaseDelay)
        );
        minusBtn->setPosition({ center.x - 10.f, center.y - 6.f });
        menu->addChild(minusBtn);

        m_delayLabel = CCLabelBMFont::create("", "goldFont.fnt");
        m_delayLabel->setScale(0.45f);
        m_delayLabel->setPosition({ center.x + 32.f, center.y - 6.f });
        this->addChild(m_delayLabel, 10);
        updateDelayText();

        auto plusSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        plusSpr->setScale(0.8f);
        auto plusBtn = CCMenuItemSpriteExtra::create(
            plusSpr,
            this,
            menu_selector(ZapSpamPopup::onIncreaseDelay)
        );
        plusBtn->setPosition({ center.x + 74.f, center.y - 6.f });
        menu->addChild(plusBtn);

        // Hàng 3: Straight Fly (Ship bay thẳng)
        auto flyToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapSpamPopup::onToggleStraightFly),
            0.7f
        );
        flyToggle->toggle(st.straightFlyEnabled);
        flyToggle->setPosition({ center.x - 75.f, center.y - 34.f });
        menu->addChild(flyToggle);

        auto flyText = CCLabelBMFont::create("Straight Fly (Ship)", "bigFont.fnt");
        flyText->setScale(0.36f);
        flyText->setAnchorPoint({ 0.f, 0.5f });
        flyText->setPosition({ center.x - 52.f, center.y - 34.f });
        this->addChild(flyText, 10);

        this->addChild(menu, 20);
        return true;
    }

public:
    static ZapSpamPopup* create() {
        auto ret = new ZapSpamPopup();
        if (ret && ret->init(230.f, 145.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(ZapSpamGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        GJBaseGameLayer::update(dt);
        auto& st = getAssistState();

        // 1. Auto Spam Wave đều theo chu kỳ delay (ms)
        if (st.spamEnabled) {
            float intervalSec = static_cast<float>(st.spamDelayMs) / 1000.f;
            st.spamTimer += dt;
            if (st.spamTimer >= intervalSec) {
                st.spamTimer = 0.f;
                st.spamHolding = !st.spamHolding;
                this->handleButton(st.spamHolding, 1, true);
            }
        } else if (st.spamHolding) {
            st.spamHolding = false;
            this->handleButton(false, 1, true);
        }

        // 2. Straight Fly giữ ship cân bằng theo vận tốc dọc
        if (st.straightFlyEnabled && m_player1) {
            double vy = m_player1->m_yVelocity;
            bool isUpsideDown = m_player1->m_isUpsideDown;
            bool shouldHold = isUpsideDown ? (vy > 0.15) : (vy < -0.15);

            if (shouldHold != st.flyHolding) {
                st.flyHolding = shouldHold;
                this->handleButton(st.flyHolding, 1, true);
            }
        } else if (st.flyHolding) {
            st.flyHolding = false;
            this->handleButton(false, 1, true);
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
            menu_selector(ZapSpamPauseLayer::onOpenAssist)
        );
        btn->setID("zapspam-assist-btn"_spr);
        btn->setPosition({ winSize.width - 34.f, winSize.height * 0.43f });

        auto menu = CCMenu::create();
        menu->setID("zapspam-toggle-menu"_spr);
        menu->setPosition({ 0.f, 0.f });
        menu->addChild(btn);
        this->addChild(menu, 20);
    }

    void onOpenAssist(CCObject*) {
        if (auto popup = ZapSpamPopup::create()) {
            popup->show();
        }
    }
};
