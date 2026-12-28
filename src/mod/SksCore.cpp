#include "mod/SksCore.h"

#include "event/EventRegistration.h"
#include "sks/core/Core.h"

#include "ll/api/mod/RegisterHelper.h"

#include <exception>

namespace sks::core {

SksCore& SksCore::getInstance() {
    static SksCore instance;
    return instance;
}

SksCore::SksCore() : mSelf(*ll::mod::NativeMod::current()) {}

SksCore::~SksCore() = default;

bool SksCore::load() {
    getSelf().getLogger().debug("Loading...");
    registerCoreReloadEventEmitter();
    return true;
}

bool SksCore::enable() {
    getSelf().getLogger().debug("Enabling...");
    return true;
}

bool SksCore::disable() {
    getSelf().getLogger().debug("Disabling...");
    return true;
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

} // namespace sks::core

LL_REGISTER_MOD(sks::core::SksCore, sks::core::SksCore::getInstance());
