#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <cmath>
#include <optional>
#include <string>

using namespace geode::prelude;

static std::optional<asp::fs::Path> getZapMacrosDir() {
    auto dir = Mod::get()->getSaveDir() / "zapmacros";
    auto res = file::createDirectoryAll(dir);
    if (!res) {
        log::error("Cannot create zapmacros folder: {}", res.unwrapErr());
        return std::nullopt;
    }
    return dir;
}

static bool saveMacroFile(const std::string& fileName, const std::string& data) {
    auto folderOpt = getZapMacrosDir();
    if (!folderOpt.has_value()) {
        return false;
    }

    auto filePath = *folderOpt / fileName;
    auto res = utils::file::writeString(filePath, data);
    if (!res) {
        log::error("Failed to write macro {}: {}", filePath.c_str(), res.unwrapErr());
        return false;
    }
    return true;
}

class ZapbotTestPopup : public geode::Popup {
protected:
    float m_popupWidth = 460.f;
    float m_popupHeight = 260.f;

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

        auto closeMenu = CCMenu::create();
        closeMenu->setID("zapbot-close-menu"_spr);
        closeMenu->setPosition({ 0.f, 0.f });

        // Nút bấm hình tròn có nền tối, viền sáng và dấu X ở giữa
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
        drawNode->drawSegment(
            { -xHalf, -xHalf },
            { xHalf, xHalf },
            1.4f,
            { 1.f, 1.f, 1.f, 1.f }
        );
        drawNode->drawSegment(
            { -xHalf, xHalf },
            { xHalf, -xHalf },
            1.4f,
            { 1.f, 1.f, 1.f, 1.f }
        );

        circleContainer->addChild(drawNode);

        auto closeBtn = CCMenuItemSpriteExtra::create(
            circleContainer,
            this,
            menu_selector(ZapbotTestPopup::onCloseBtn)
        );
        closeBtn->setID("zapbot-close-btn"_spr);
        closeBtn->setPosition({
            center.x + (m_popupWidth * 0.5f) - 12.f,
            center.y + (m_popupHeight * 0.5f) - 12.f
        });

        closeMenu->addChild(closeBtn);
        this->addChild(closeMenu, 20);

        getZapMacrosDir();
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
