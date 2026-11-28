#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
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

        // Nút bấm khung ô vuông có nền tối, viền sáng và chữ X ở giữa
        auto btnBox = CCLayerColor::create({ 25, 25, 25, 240 }, 24.f, 24.f);
        btnBox->ignoreAnchorPointForPosition(false);
        btnBox->setAnchorPoint({ 0.5f, 0.5f });
        btnBox->setContentSize({ 24.f, 24.f });

        auto btnBorder = CCLayerColor::create({ 255, 255, 255, 220 }, 26.f, 26.f);
        btnBorder->ignoreAnchorPointForPosition(false);
        btnBorder->setAnchorPoint({ 0.5f, 0.5f });
        btnBorder->setPosition({ 12.f, 12.f });
        btnBox->addChild(btnBorder, -1);

        auto xLabel = CCLabelBMFont::create("X", "bigFont.fnt");
        xLabel->setScale(0.55f);
        xLabel->setPosition({ 12.f, 12.f });
        btnBox->addChild(xLabel, 2);

        auto closeBtn = CCMenuItemSpriteExtra::create(
            btnBox,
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
