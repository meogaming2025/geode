#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>

using namespace geode::prelude;
namespace fs = std::filesystem;

static std::optional<fs::path> getZapMacrosDir() {
    auto dir = Mod::get()->getSaveDir() / "zapmacros";
    std::error_code ec;

    if (!fs::exists(dir, ec)) {
        if (!fs::create_directories(dir, ec)) {
            log::error("Cannot create zapmacros folder: {}", ec.message());
            return std::nullopt;
        }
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
        log::error("Failed to write macro {}: {}", filePath.string(), res.unwrapErr());
        return false;
    }
    return true;
}

class ZapbotTestPopup : public geode::Popup<> {
protected:
    bool setup() override {
        if (m_closeBtn) {
            m_closeBtn->setPosition({ 18.f, m_size.height - 18.f });
        }
        getZapMacrosDir();
        return true;
    }

public:
    static ZapbotTestPopup* create() {
        auto ret = new ZapbotTestPopup();
        if (ret && ret->initAnchored(340.f, 220.f)) {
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

        auto blackBox = CCLayerColor::create({ 0, 0, 0, 255 }, 36.f, 36.f);
        blackBox->ignoreAnchorPointForPosition(false);
        blackBox->setAnchorPoint({ 0.5f, 0.5f });

        auto border = CCLayerColor::create({ 255, 255, 255, 180 }, 38.f, 38.f);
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
        }
    }

    void onOpenZapbotUI(CCObject*) {
        ZapbotTestPopup::create()->show();
    }
};
