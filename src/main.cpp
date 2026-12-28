#include <Geode/Geode.hpp>
#include <Geode/binding/UILayer.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

static bool noclipOn() {
    return Mod::get()->getSettingValue<bool>("noclip");
}

static void toggleNoclip() {
    Mod::get()->setSettingValue<bool>("noclip", !noclipOn());
}

static bool indicatorVisible() {
    return noclipOn() && Mod::get()->getSettingValue<bool>("show-label");
}

static void updateIndicator() {
    auto playLayer = PlayLayer::get();
    if (!playLayer || !playLayer->m_uiLayer) return;

    if (auto label = playLayer->m_uiLayer->getChildByID("indicator"_spr)) {
        label->setVisible(indicatorVisible());
    }
}

class $modify(NoclipPlayLayer, PlayLayer) {
    struct Fields {
        // noclip хотя бы раз спас от смерти в этой попытке
        bool m_usedNoclip = false;
    };

    bool blockProgress() {
        return m_fields->m_usedNoclip && Mod::get()->getSettingValue<bool>("safe-mode");
    }

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto winSize = CCDirector::get()->getWinSize();
        auto label = CCLabelBMFont::create("Noclip", "bigFont.fnt");
        label->setID("indicator"_spr);
        label->setAnchorPoint({0.f, 1.f});
        label->setPosition({5.f, winSize.height - 5.f});
        label->setScale(0.35f);
        label->setOpacity(160);
        label->setVisible(indicatorVisible());
        m_uiLayer->addChild(label, 100);

        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // служебный шип игры (античит) всегда пропускаем
        if (object && object == m_anticheatSpike) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }

        if (noclipOn()) {
            m_fields->m_usedNoclip = true;
            return; // не вызываем оригинал: игрок не умирает
        }

        bool testMode = m_isTestMode;
        if (this->blockProgress()) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = testMode;
    }

    void levelComplete() {
        bool testMode = m_isTestMode;
        if (this->blockProgress()) m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = testMode;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        // в практике и платформере возврат на чекпоинт, флаг остаётся
        if (!m_isPracticeMode && !m_isPlatformer) m_fields->m_usedNoclip = false;
    }

    void resetLevelFromStart() {
        m_fields->m_usedNoclip = false;
        PlayLayer::resetLevelFromStart();
    }
};

class $modify(NoclipPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();

        auto menu = CCMenu::create();
        menu->setID("noclip-menu"_spr);
        menu->setPosition({0.f, 0.f});

        auto toggler = CCMenuItemExt::createTogglerWithStandardSprites(
            0.7f,
            [](CCMenuItemToggler*) {
                toggleNoclip();
            }
        );
        toggler->setPosition({25.f, winSize.height - 25.f});
        toggler->toggle(noclipOn());
        menu->addChild(toggler);

        auto text = CCLabelBMFont::create("Noclip", "bigFont.fnt");
        text->setAnchorPoint({0.f, 0.5f});
        text->setPosition({42.f, winSize.height - 25.f});
        text->setScale(0.45f);
        this->addChild(text, 10);
        this->addChild(menu, 10);

        handleTouchPriority(this);
    }
};

$on_mod(Loaded) {
    listenForSettingChanges<bool>("noclip", [](bool) {
        updateIndicator();
    });
    listenForSettingChanges<bool>("show-label", [](bool) {
        updateIndicator();
    });

    listenForKeybindSettingPresses("toggle-key", [](Keybind const&, bool down, bool repeat, double) {
        auto playLayer = PlayLayer::get();
        if (down && !repeat && playLayer && !playLayer->m_isPaused) {
            toggleNoclip();
        }
    });
}
