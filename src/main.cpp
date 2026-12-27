#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <asp/fs/std.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <optional>
#include <system_error>

using namespace geode::prelude;

namespace {
    using Clock = std::chrono::steady_clock;

    void ensureModFolders() {
        auto base = Mod::get()->getSaveDir().toStdPath();
        if (base.isErr()) {
            log::warn("Unable to resolve the save directory");
            return;
        }

        std::filesystem::path const root = std::move(base).unwrap();
        for (auto const* name : { "Custom Explosion", "Saved Slots" }) {
            std::error_code ec;
            std::filesystem::create_directories(root / name, ec);
            if (ec) log::warn("Unable to create '{}': {}", name, ec.message());
        }
    }

    class MusicDuck : public CCNode {
        static constexpr float Level = 0.7f;
        static constexpr float FadeSeconds = 0.8f;
        static constexpr float Tolerance = 0.005f;

        std::optional<float> m_original;
        float m_written = 0.f;
        float m_from = 0.f;
        float m_to = 0.f;
        float m_elapsed = 0.f;
        bool m_releasing = false;
        bool m_overridden = false;

        bool changedExternally() {
            return std::abs(FMODAudioEngine::sharedEngine()->getBackgroundMusicVolume() - m_written) > Tolerance;
        }

        void stop() {
            CCDirector::get()->getScheduler()->unscheduleSelector(schedule_selector(MusicDuck::step), this);
        }

        void fadeTo(float target) {
            m_from = m_written;
            m_to = target;
            m_elapsed = 0.f;
            CCDirector::get()->getScheduler()->scheduleSelector(
                schedule_selector(MusicDuck::step), this, 0.f, false
            );
        }

        void abandon() {
            stop();
            m_original.reset();
            m_releasing = false;
        }

        void step(float dt) {
            if (changedExternally()) {
                m_overridden = true;
                abandon();
                return;
            }

            m_elapsed += dt;
            float const t = std::clamp(m_elapsed / FadeSeconds, 0.f, 1.f);
            auto engine = FMODAudioEngine::sharedEngine();
            engine->setBackgroundMusicVolume(m_from + (m_to - m_from) * t);
            m_written = engine->getBackgroundMusicVolume();

            if (t < 1.f) return;
            stop();
            if (m_releasing) {
                m_original.reset();
                m_releasing = false;
            }
        }

    public:
        static MusicDuck* get() {
            static MusicDuck* instance = [] {
                auto node = new MusicDuck();
                node->init();
                return node;
            }();
            return instance;
        }

        void duck() {
            if (m_overridden || (m_original && !m_releasing)) return;

            if (!m_original) {
                float const current = FMODAudioEngine::sharedEngine()->getBackgroundMusicVolume();
                if (current <= 0.f) return;
                m_original = current;
                m_written = current;
            }

            m_releasing = false;
            fadeTo(*m_original * Level);
        }

        void restore() {
            if (!m_original || m_releasing) return;
            if (changedExternally()) {
                abandon();
                return;
            }
            m_releasing = true;
            fadeTo(*m_original);
        }

        void clearOverride() {
            m_overridden = false;
        }

        template <class Callback>
        void withOriginalVolume(Callback&& callback) {
            if (!m_original || changedExternally()) {
                callback();
                return;
            }
            auto engine = FMODAudioEngine::sharedEngine();
            engine->setBackgroundMusicVolume(*m_original);
            callback();
            engine->setBackgroundMusicVolume(m_written);
        }
    };

    struct Session {
        int chokes = 0;
        std::optional<Clock::time_point> cooldownEnd;
    };

    Session s_session;
    bool s_quitting = false;

    void resetSession() {
        s_session = {};
        MusicDuck::get()->restore();
        MusicDuck::get()->clearOverride();
    }

    void refreshSession() {
        auto mod = Mod::get();
        bool const expired = s_session.cooldownEnd && Clock::now() >= *s_session.cooldownEnd;

        if (!mod->getSettingValue<bool>("enabled") || expired) {
            resetSession();
            return;
        }

        if (s_session.cooldownEnd && mod->getSettingValue<bool>("calm-audio")
            && PlayLayer::get() && !s_quitting) {
            MusicDuck::get()->duck();
        }
        else {
            MusicDuck::get()->restore();
        }
    }

    int64_t cooldownSecondsLeft() {
        if (!s_session.cooldownEnd) return 0;
        auto const left = std::chrono::ceil<std::chrono::seconds>(*s_session.cooldownEnd - Clock::now());
        return std::max<int64_t>(left.count(), 0);
    }

    bool isIgnoredRun(PlayLayer* layer) {
        return Mod::get()->getSettingValue<bool>("ignore-practice")
            && (layer->m_isPracticeMode || layer->m_isTestMode);
    }

    void recordDeath(int percent) {
        auto mod = Mod::get();
        refreshSession();
        if (s_session.cooldownEnd) return;

        if (percent < mod->getSettingValue<int64_t>("choke-threshold")) {
            s_session.chokes = 0;
            return;
        }

        if (++s_session.chokes < mod->getSettingValue<int64_t>("max-chokes")) return;

        s_session.cooldownEnd = Clock::now()
            + std::chrono::seconds(mod->getSettingValue<int64_t>("cooldown-seconds"));

        Notification::create(
            mod->getSettingValue<std::string>("alert-text"), NotificationIcon::Info, 3.0f
        )->show();

        refreshSession();
    }
}

$on_mod(Loaded) {
    ensureModFolders();
}

class $modify(ChokeGuardPlayLayer, PlayLayer) {
    struct Fields {
        bool m_recorded = false;
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        s_quitting = false;
        this->schedule(schedule_selector(ChokeGuardPlayLayer::tickChokeGuard), 1.0f);
        refreshSession();
    }

    void tickChokeGuard(float) {
        refreshSession();
    }

    void resetLevel() {
        m_fields->m_recorded = false;
        PlayLayer::resetLevel();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);

        if (object == m_anticheatSpike || !player || !player->m_isDead) return;
        if (m_fields->m_recorded) return;
        m_fields->m_recorded = true;

        if (!Mod::get()->getSettingValue<bool>("enabled") || isIgnoredRun(this)) return;
        if (m_level && m_level->isPlatformer()) return;

        recordDeath(this->getCurrentPercentInt());
    }

    void levelComplete() {
        bool const ignored = isIgnoredRun(this);
        PlayLayer::levelComplete();
        if (!ignored) resetSession();
    }

    void onQuit() {
        s_quitting = true;
        MusicDuck::get()->restore();
        MusicDuck::get()->clearOverride();
        PlayLayer::onQuit();
    }
};

class $modify(ChokeGuardPauseLayer, PauseLayer) {
    struct Fields {
        CCLabelBMFont* m_status = nullptr;
    };

    void customSetup() {
        PauseLayer::customSetup();

        this->addSettingsButton();
        this->addStatusLine();
        this->schedule(schedule_selector(ChokeGuardPauseLayer::tickStatus), 1.0f);
    }

    void addSettingsButton() {
        auto menu = this->getChildByID("right-button-menu");
        if (!menu) return;

        auto sprite = CCSprite::createWithSpriteFrameName("GJ_optionsBtn02_001.png");
        if (!sprite) sprite = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
        if (!sprite) return;
        sprite->setScale(0.6f);

        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(ChokeGuardPauseLayer::onChokeGuardSettings)
        );
        button->setID("chokeguard-settings-btn"_spr);
        menu->addChild(button);
        menu->updateLayout();
    }

    void addStatusLine() {
        auto const winSize = CCDirector::get()->getWinSize();

        auto label = CCLabelBMFont::create("", "chatFont.fnt");
        label->setScale(0.55f);
        label->setOpacity(180);
        label->setPosition({ winSize.width / 2.f, 18.f });
        label->setID("chokeguard-status"_spr);
        this->addChild(label, 10);

        m_fields->m_status = label;
        this->updateStatusLine();
    }

    void updateStatusLine() {
        refreshSession();

        auto label = m_fields->m_status;
        if (!label) return;

        auto mod = Mod::get();
        label->setVisible(mod->getSettingValue<bool>("enabled"));

        auto playLayer = PlayLayer::get();
        if (playLayer && playLayer->m_level && playLayer->m_level->isPlatformer()) {
            label->setString("ChokeGuard: inactive in platformer levels");
            return;
        }

        if (s_session.cooldownEnd) {
            label->setString(
                fmt::format("ChokeGuard: cooldown {}s remaining", cooldownSecondsLeft()).c_str()
            );
            return;
        }

        label->setString(fmt::format(
            "ChokeGuard: {}/{} chokes ({}%+)",
            s_session.chokes,
            mod->getSettingValue<int64_t>("max-chokes"),
            mod->getSettingValue<int64_t>("choke-threshold")
        ).c_str());
    }

    void tickStatus(float) {
        this->updateStatusLine();
    }

    void onChokeGuardSettings(CCObject*) {
        geode::openSettingsPopup(Mod::get(), false);
    }
};

class $modify(ChokeGuardGameManager, GameManager) {
    void encodeDataTo(DS_Dictionary* dict) {
        MusicDuck::get()->withOriginalVolume([&] {
            GameManager::encodeDataTo(dict);
        });
    }
};
