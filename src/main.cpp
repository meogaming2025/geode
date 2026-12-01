#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <vector>

using namespace geode::prelude;

struct MacroFrame {
    float time;
    bool down;
};

struct MacroState {
    bool recording = false;
    bool playing = false;
    float elapsed = 0.f;
    size_t playIndex = 0;
    std::vector<MacroFrame> frames;
};

static MacroState& getMacroState() {
    static MacroState state;
    return state;
}

class ZapbotMacroPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_statusLabel = nullptr;

    void refreshStatus() {
        if (!m_statusLabel) return;
        auto& st = getMacroState();
        if (st.recording) {
            m_statusLabel->setString(fmt::format("REC ({})", st.frames.size()).c_str());
        } else if (st.playing) {
            m_statusLabel->setString(fmt::format("PLAY ({})", st.frames.size()).c_str());
        } else {
            m_statusLabel->setString(fmt::format("FRAMES: {}", st.frames.size()).c_str());
        }
    }

    void onToggleRecord(CCObject*) {
        auto& st = getMacroState();
        st.recording = !st.recording;
        if (st.recording) {
            st.playing = false;
            st.elapsed = 0.f;
            st.playIndex = 0;
            st.frames.clear();
        }
        refreshStatus();
    }

    void onTogglePlay(CCObject*) {
        auto& st = getMacroState();
        if (st.frames.empty()) {
            st.playing = false;
            refreshStatus();
            return;
        }
        st.playing = !st.playing;
        if (st.playing) {
            st.recording = false;
            st.elapsed = 0.f;
            st.playIndex = 0;
        }
        refreshStatus();
    }

    bool init(float width, float height) {
        if (!Popup::init(width, height)) return false;

        this->setTitle("ZAPbot");

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto center = CCPoint{ winSize.width * 0.5f, winSize.height * 0.5f };
        auto& st = getMacroState();

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });

        auto recToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapbotMacroPopup::onToggleRecord),
            0.7f
        );
        recToggle->toggle(st.recording);
        recToggle->setPosition({ center.x - 75.f, center.y + 20.f });
        menu->addChild(recToggle);

        auto recLabel = CCLabelBMFont::create("RECORD", "bigFont.fnt");
        recLabel->setScale(0.36f);
        recLabel->setAnchorPoint({ 0.f, 0.5f });
        recLabel->setPosition({ center.x - 52.f, center.y + 20.f });
        this->addChild(recLabel, 10);

        auto playToggle = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(ZapbotMacroPopup::onTogglePlay),
            0.7f
        );
        playToggle->toggle(st.playing);
        playToggle->setPosition({ center.x - 75.f, center.y - 12.f });
        menu->addChild(playToggle);

        auto playLabel = CCLabelBMFont::create("PLAY", "bigFont.fnt");
        playLabel->setScale(0.36f);
        playLabel->setAnchorPoint({ 0.f, 0.5f });
        playLabel->setPosition({ center.x - 52.f, center.y - 12.f });
        this->addChild(playLabel, 10);

        m_statusLabel = CCLabelBMFont::create("", "goldFont.fnt");
        m_statusLabel->setScale(0.36f);
        m_statusLabel->setPosition({ center.x, center.y - 42.f });
        this->addChild(m_statusLabel, 10);
        refreshStatus();

        this->addChild(menu, 20);
        return true;
    }

public:
    static ZapbotMacroPopup* create() {
        auto ret = new ZapbotMacroPopup();
        if (ret && ret->init(220.f, 145.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(ZapbotMacroPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        auto& st = getMacroState();
        st.elapsed = 0.f;
        st.playIndex = 0;
        if (st.recording) {
            st.frames.clear();
        }
    }
};

class $modify(ZapbotMacroGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        auto& st = getMacroState();
        if (st.recording && !st.playing && isPlayer1) {
            st.frames.push_back({ st.elapsed, down });
        }
    }

    void update(float dt) {
        GJBaseGameLayer::update(dt);
        auto& st = getMacroState();

        if (st.recording || st.playing) {
            st.elapsed += dt;
        }

        if (st.playing && !st.frames.empty()) {
            while (st.playIndex < st.frames.size() && st.frames[st.playIndex].time <= st.elapsed) {
                this->handleButton(st.frames[st.playIndex].down, 1, true);
                ++st.playIndex;
            }
            if (st.playIndex >= st.frames.size()) {
                st.playing = false;
                st.playIndex = 0;
                this->handleButton(false, 1, true);
            }
        }
    }
};

class $modify(ZapbotMacroPauseLayer, PauseLayer) {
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
            menu_selector(ZapbotMacroPauseLayer::onOpenMacro)
        );
        btn->setID("zapbot-macro-btn"_spr);
        btn->setPosition({ winSize.width - 34.f, winSize.height * 0.43f });

        auto menu = CCMenu::create();
        menu->setID("zapbot-macro-menu"_spr);
        menu->setPosition({ 0.f, 0.f });
        menu->addChild(btn);
        this->addChild(menu, 20);
    }

    void onOpenMacro(CCObject*) {
        if (auto popup = ZapbotMacroPopup::create()) {
            popup->show();
        }
    }
};
