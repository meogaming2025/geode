#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>
#include <cmath>
#include <deque>

using namespace geode::prelude;

struct PendingClick {
    float triggerTime;
    bool down;
    int button;
    bool isPlayer1;
};

struct ZapState {
    bool spamAssistEnabled = false;
    bool expandFramesEnabled = true;
    bool beforeFrameEnabled = true;
    bool betweenFrameEnabled = true;
    bool afterflowEnabled = true;

    int beatIntervalMs = 20;
    int maxFrameWindowMs = 96;
    int beforeFrameMs = 18;
    int afterflowMs = 16;

    float runClock = 0.f;
    float lastEdgeTime = -999.f;
    float lastReleaseTime = -999.f;
    float afterflowUntil = -999.f;
    float lastPlayerX = 0.f;
    float playerSpeedX = 0.f;

    bool lastInputState = false;
    bool gameHoldState = false;
    bool bypassHook = false;

    std::deque<PendingClick> queue;
};

static ZapState& getZapState() {
    static ZapState state;
    return state;
}

class ZapSpamPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_beatLabel = nullptr;
    CCLabelBMFont* m_frameLabel = nullptr;
    CCLabelBMFont* m_beforeLabel = nullptr;
    CCLabelBMFont* m_afterLabel = nullptr;

    void updateLabels() {
        auto& st = getZapState();
        if (m_beatLabel) m_beatLabel->setString(fmt::format("{}ms", st.beatIntervalMs).c_str());
        if (m_frameLabel) m_frameLabel->setString(fmt::format("{}ms", st.maxFrameWindowMs).c_str());
        if (m_beforeLabel) m_beforeLabel->setString(fmt::format("{}ms", st.beforeFrameMs).c_str());
        if (m_afterLabel) m_afterLabel->setString(fmt::format("{}ms", st.afterflowMs).c_str());
    }

    void onToggleSpam(CCObject*) {
        auto& st = getZapState();
        st.spamAssistEnabled = !st.spamAssistEnabled;
        st.lastInputState = false;
        st.queue.clear();
    }

    void onToggleFrame(CCObject*) {
        getZapState().expandFramesEnabled = !getZapState().expandFramesEnabled;
    }

    void onToggleBefore(CCObject*) {
        getZapState().beforeFrameEnabled = !getZapState().beforeFrameEnabled;
    }

    void onToggleBetween(CCObject*) {
        getZapState().betweenFrameEnabled = !getZapState().betweenFrameEnabled;
    }

    void onToggleAfterflow(CCObject*) {
        auto& st = getZapState();
        st.afterflowEnabled = !st.afterflowEnabled;
        if (!st.afterflowEnabled) st.afterflowUntil = -999.f;
    }

    void onDecBeat(CCObject*) {
        auto& st = getZapState();
        st.beatIntervalMs = std::max(5, st.beatIntervalMs - 5);
        updateLabels();
    }

    void onIncBeat(CCObject*) {
        auto& st = getZapState();
        st.beatIntervalMs = std::min(200, st.beatIntervalMs + 5);
        updateLabels();
    }

    void onDecFrame(CCObject*) {
        auto& st = getZapState();
        st.maxFrameWindowMs = std::max(16, st.maxFrameWindowMs - 8);
        updateLabels();
    }

    void onIncFrame(CCObject*) {
        auto& st = getZapState();
        st.maxFrameWindowMs = std::min(240, st.maxFrameWindowMs + 8);
        updateLabels();
    }

    void onDecBefore(CCObject*) {
        auto& st = getZapState();
        st.beforeFrameMs = std::max(0, st.beforeFrameMs - 4);
        updateLabels();
    }

    void onIncBefore(CCObject*) {
        auto& st = getZapState();
        st.beforeFrameMs = std::min(80, st.beforeFrameMs + 4);
        updateLabels();
    }

    void onDecAfter(CCObject*) {
        auto& st = getZapState();
        st.afterflowMs = std::max(0, st.afterflowMs - 4);
        updateLabels();
    }

    void onIncAfter(CCObject*) {
        auto& st = getZapState();
        st.afterflowMs = std::min(80, st.afterflowMs + 4);
        updateLabels();
    }

    void addRow(
        CCMenu* menu,
        float y,
        const char* title,
        bool initState,
        SEL_MenuHandler toggleSel,
        SEL_MenuHandler decSel,
        SEL_MenuHandler incSel,
        CCLabelBMFont** outLabel
    ) {
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        float cx = winSize.width * 0.5f;

        auto toggle = CCMenuItemToggler::createWithStandardSprites(this, toggleSel, 0.58f);
        toggle->toggle(initState);
        toggle->setPosition({ cx - 122.f, y });
        menu->addChild(toggle);

        auto lbl = CCLabelBMFont::create(title, "bigFont.fnt");
        lbl->setScale(0.28f);
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setPosition({ cx - 102.f, y });
        this->addChild(lbl, 10);

        auto decSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        decSpr->setScale(0.65f);
        auto decBtn = CCMenuItemSpriteExtra::create(decSpr, this, decSel);
        decBtn->setPosition({ cx + 28.f, y });
        menu->addChild(decBtn);

        auto valLbl = CCLabelBMFont::create("", "goldFont.fnt");
        valLbl->setScale(0.32f);
        valLbl->setPosition({ cx + 66.f, y });
        this->addChild(valLbl, 10);
        *outLabel = valLbl;

        auto incSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        incSpr->setScale(0.65f);
        auto incBtn = CCMenuItemSpriteExtra::create(incSpr, this, incSel);
        incBtn->setPosition({ cx + 104.f, y });
        menu->addChild(incBtn);
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) return false;
        this->setTitle("ZAP spam");

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        float cy = winSize.height * 0.5f;
        auto& st = getZapState();

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        addRow(menu, cy + 56.f, "Alt Spam Fix", st.spamAssistEnabled,
            menu_selector(ZapSpamPopup::onToggleSpam),
            menu_selector(ZapSpamPopup::onDecBeat),
            menu_selector(ZapSpamPopup::onIncBeat), &m_beatLabel);

        addRow(menu, cy + 26.f, "Expand Frame", st.expandFramesEnabled,
            menu_selector(ZapSpamPopup::onToggleFrame),
            menu_selector(ZapSpamPopup::onDecFrame),
            menu_selector(ZapSpamPopup::onIncFrame), &m_frameLabel);

        addRow(menu, cy - 4.f, "Before Frame", st.beforeFrameEnabled,
            menu_selector(ZapSpamPopup::onToggleBefore),
            menu_selector(ZapSpamPopup::onDecBefore),
            menu_selector(ZapSpamPopup::onIncBefore), &m_beforeLabel);

        addRow(menu, cy - 34.f, "Afterflow", st.afterflowEnabled,
            menu_selector(ZapSpamPopup::onToggleAfterflow),
            menu_selector(ZapSpamPopup::onDecAfter),
            menu_selector(ZapSpamPopup::onIncAfter), &m_afterLabel);

        auto betweenToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(ZapSpamPopup::onToggleBetween), 0.58f
        );
        betweenToggle->toggle(st.betweenFrameEnabled);
        betweenToggle->setPosition({ winSize.width * 0.5f - 122.f, cy - 64.f });
        menu->addChild(betweenToggle);

        auto betweenLbl = CCLabelBMFont::create("Click Between Frame", "bigFont.fnt");
        betweenLbl->setScale(0.28f);
        betweenLbl->setAnchorPoint({ 0.f, 0.5f });
        betweenLbl->setPosition({ winSize.width * 0.5f - 102.f, cy - 64.f });
        this->addChild(betweenLbl, 10);

        updateLabels();
        this->addChild(menu, 20);
        return true;
    }

public:
    static ZapSpamPopup* create() {
        auto ret = new ZapSpamPopup();
        if (ret && ret->init(295.f, 215.f)) {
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
        st.runClock = 0.f;
        st.lastEdgeTime = -999.f;
        st.lastReleaseTime = -999.f;
        st.afterflowUntil = -999.f;
        st.lastInputState = false;
        st.gameHoldState = false;
        st.lastPlayerX = 0.f;
        st.playerSpeedX = 0.f;
        st.queue.clear();
    }
};

class $modify(ZapSpamGameLayer, GJBaseGameLayer) {
    void dispatchEdge(bool down, int button, bool isPlayer1) {
        auto& st = getZapState();
        st.gameHoldState = down;
        st.lastEdgeTime = st.runClock;
        if (!down) {
            st.lastReleaseTime = st.runClock;
            if (st.afterflowEnabled && st.afterflowMs > 0) {
                st.afterflowUntil = st.runClock + (static_cast<float>(st.afterflowMs) / 1000.f);
            }
        }
        st.bypassHook = true;
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        st.bypassHook = false;
    }

    bool isNearHazardEdge() const {
        if (!m_player1) return false;
        float vy = static_cast<float>(m_player1->m_yVelocity);
        bool upside = m_player1->m_isUpsideDown;
        float posY = m_player1->getPositionY();
        if (posY < 115.f || posY > 285.f) return true;
        if (std::abs(vy) > 14.f && ((upside && vy < 0.f) || (!upside && vy > 0.f))) {
            return true;
        }
        return false;
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto& st = getZapState();

        if (st.bypassHook || !st.spamAssistEnabled || !isPlayer1) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }

        if (down == st.lastInputState) {
            return;
        }
        st.lastInputState = down;

        float beatSec = static_cast<float>(st.beatIntervalMs) / 1000.f;
        float beforeSec = static_cast<float>(st.beforeFrameMs) / 1000.f;

        // Bấm quá sớm gần mép nguy hiểm -> lùi/đặt lịch click before frame
        if (down && st.beforeFrameEnabled && beforeSec > 0.f && isNearHazardEdge()) {
            st.queue.push_back({ st.runClock + beforeSec, true, button, isPlayer1 });
            return;
        }

        // Bấm quá muộn sau khi vừa nhả -> tận dụng afterflow nếu còn trong cửa sổ
        if (down && st.afterflowEnabled && st.runClock <= st.afterflowUntil && !st.gameHoldState) {
            st.afterflowUntil = -999.f;
        }

        // Click between frame: nếu khoảng cách từ lần đổi chiều trước quá dài, chèn 1 nhịp giữa frame
        if (st.betweenFrameEnabled && beatSec > 0.f) {
            float gap = st.runClock - st.lastEdgeTime;
            if (gap > beatSec * 1.85f && gap < beatSec * 4.5f) {
                float midTime = st.runClock + std::min(beforeSec, beatSec * 0.5f);
                st.queue.push_back({ midTime, !down, button, isPlayer1 });
                st.queue.push_back({ midTime + beatSec * 0.5f, down, button, isPlayer1 });
                return;
            }
        }

        dispatchEdge(down, button, isPlayer1);
    }

    void update(float dt) {
        auto& st = getZapState();

        float clampedDt = dt;
        if (st.expandFramesEnabled) {
            float maxStep = static_cast<float>(st.maxFrameWindowMs) / 1000.f;
            clampedDt = std::min(dt, maxStep);
        }

        st.runClock += clampedDt;

        if (m_player1) {
            float px = m_player1->getPositionX();
            if (clampedDt > 0.f && st.lastPlayerX > 0.f) {
                st.playerSpeedX = (px - st.lastPlayerX) / clampedDt;
            }
            st.lastPlayerX = px;
        }

        GJBaseGameLayer::update(clampedDt);

        // Xử lý hàng đợi click before / between frame
        while (!st.queue.empty() && st.queue.front().triggerTime <= st.runClock) {
            auto item = st.queue.front();
            st.queue.pop_front();
            if (st.spamAssistEnabled) {
                dispatchEdge(item.down, item.button, item.isPlayer1);
            }
        }

        // Duy trì afterflow khi người chơi vừa nhả muộn
        if (st.spamAssistEnabled && st.afterflowEnabled && !st.gameHoldState && st.lastInputState) {
            if (st.runClock <= st.afterflowUntil) {
                dispatchEdge(true, 1, true);
            }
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
