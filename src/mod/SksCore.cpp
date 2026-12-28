#include "mod/SksCore.h"

#include "command/CoreCommand.h"
#include "event/EventRegistration.h"
#include "sks/core/Core.h"
#include "sks/core/CoreReloadEvent.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/player/PlayerDisconnectEvent.h"
#include "ll/api/event/player/PlayerJoinEvent.h"
#include "ll/api/event/service/ServiceEvents.h"
#include "ll/api/mod/RegisterHelper.h"

#include <exception>
#include <filesystem>
#include <string>
#include <string_view>

namespace sks::core {

namespace {

std::filesystem::path utf8ToPath(std::string_view utf8) {
    std::u8string u8;
    u8.reserve(utf8.size());
    for (char const c : utf8) {
        u8.push_back(static_cast<char8_t>(c));
    }
    return std::filesystem::path{u8};
}

std::string pathToUtf8(std::filesystem::path const& path) {
    auto const u8 = path.u8string();
    return std::string{reinterpret_cast<char const*>(u8.data()), u8.size()};
}

} // namespace

SksCore& SksCore::getInstance() {
    static SksCore instance;
    return instance;
}

SksCore::SksCore() : mSelf(*ll::mod::NativeMod::current()) {}

SksCore::~SksCore() = default;

bool SksCore::load() {
    auto& logger = getSelf().getLogger();
    logger.debug("Loading...");

    auto const configPath = getSelf().getConfigDir() / "config.json";
    if (!mConfig.load(configPath, logger)) {
        logger.error("Failed to initialize SKS-Core configuration.");
        return false;
    }

    auto const langDir = getSelf().getLangDir();
    static_cast<void>(mConfig.loadLang(langDir, logger));

    auto const cfg        = mConfig.get();
    auto       dbFilePath = utf8ToPath(cfg.dbPath);
    if (dbFilePath.is_relative()) {
        dbFilePath = getSelf().getDataDir() / dbFilePath;
    }

    if (auto res = mDb.open(pathToUtf8(dbFilePath)); !res) {
        logger.error("Failed to open SQLite database '{}': {}", dbFilePath.string(), res.error().message());
        return false;
    }

    mIdentity.bindDb(&mDb);
    registerCoreReloadEventEmitter();
    return true;
}

bool SksCore::enable() {
    auto& logger = getSelf().getLogger();
    logger.debug("Enabling...");

    std::string preloadError;
    if (!mIdentity.preload(preloadError)) {
        logger.error("Failed to preload IdentityCache: {}", preloadError);
        return false;
    }

    mPlaceholder.registerBuiltins();

    auto& bus           = ll::event::EventBus::getInstance();
    mPlayerJoinListener = bus.emplaceListener<ll::event::PlayerJoinEvent>(
        [this](ll::event::PlayerJoinEvent& ev) {
            auto& player = ev.self();
            if (player.isSimulated()) {
                return;
            }
            auto const xuid = player.getXuid();
            if (xuid.empty()) {
                return;
            }
            auto const uuid = player.getUuid().asString();
            auto const name = player.getRealName();
            mIdentity.upsertPlayer(xuid, uuid, name);
        },
        ll::event::EventPriority::Highest
    );

    mPlayerDisconnectListener =
        bus.emplaceListener<ll::event::PlayerDisconnectEvent>([this](ll::event::PlayerDisconnectEvent& ev) {
            auto& player = ev.self();
            if (player.isSimulated()) {
                return;
            }
            auto const xuid = player.getXuid();
            if (!xuid.empty()) {
                mUiHub.clearNav(xuid);
            }
        });

    mServiceRegisterListener = bus.emplaceListener<ll::event::server::ServiceRegisterEvent>(
        [this](ll::event::server::ServiceRegisterEvent& ev) {
            auto const& service = ev.service();
            if (!service) {
                return;
            }
            auto const id = service->getServiceId();
            if (id.name.empty()) {
                return;
            }
            std::lock_guard lock{mServicesMutex};
            mTrackedServiceNames.insert(id.name);
        }
    );

    registerCoreCommands();
    return true;
}

bool SksCore::disable() {
    getSelf().getLogger().debug("Disabling...");
    auto& bus = ll::event::EventBus::getInstance();
    if (mPlayerJoinListener) {
        bus.removeListener(mPlayerJoinListener);
        mPlayerJoinListener.reset();
    }
    if (mPlayerDisconnectListener) {
        bus.removeListener(mPlayerDisconnectListener);
        mPlayerDisconnectListener.reset();
    }
    if (mServiceRegisterListener) {
        bus.removeListener(mServiceRegisterListener);
        mServiceRegisterListener.reset();
    }
    {
        std::lock_guard lock{mServicesMutex};
        mTrackedServiceNames.clear();
    }
    mPlaceholder.clearAll();
    mUiHub.clearAll();
    mIdentity.bindDb(nullptr);
    mDb.cancelByOwner("SKS-Core");
    mDb.flushAndStop();
    return true;
}

std::vector<std::string> SksCore::trackedServiceNames() const {
    std::lock_guard lock{mServicesMutex};
    return std::vector<std::string>{mTrackedServiceNames.begin(), mTrackedServiceNames.end()};
}

void SksCore::pruneTrackedServiceName(std::string_view name) {
    std::lock_guard lock{mServicesMutex};
    mTrackedServiceNames.erase(std::string{name});
}

ReloadConfigResult SksCore::reload() {
    auto& logger     = getSelf().getLogger();
    auto  configPath = getSelf().getConfigDir() / "config.json";
    auto  result     = mConfig.reload(configPath, logger);
    if (!result.ok) {
        return result;
    }

    auto const langDir = getSelf().getLangDir();
    static_cast<void>(mConfig.loadLang(langDir, logger));

    try {
        ll::event::EventBus::getInstance().publish(CoreReloadEvent{});
    } catch (std::exception const& e) {
        logger.error("Exception while publishing CoreReloadEvent: {}", e.what());
    } catch (...) {
        logger.error("Unknown exception while publishing CoreReloadEvent.");
    }

    return result;
}

DbService& db() {
    try {
        return SksCore::getInstance().db();
    } catch (...) {
        std::terminate();
    }
}

IdentityService& identity() {
    try {
        return SksCore::getInstance().identity();
    } catch (...) {
        std::terminate();
    }
}

UiHubService& uiHub() {
    try {
        return SksCore::getInstance().uiHub();
    } catch (...) {
        std::terminate();
    }
}

PlaceholderService& placeholder() {
    try {
        return SksCore::getInstance().placeholder();
    } catch (...) {
        std::terminate();
    }
}

} // namespace sks::core

LL_REGISTER_MOD(sks::core::SksCore, sks::core::SksCore::getInstance());
