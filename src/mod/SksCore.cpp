#include "mod/SksCore.h"

#include "ll/api/mod/RegisterHelper.h"

namespace sks::core {

SksCore& SksCore::getInstance() {
    static SksCore instance;
    return instance;
}

bool SksCore::load() {
    getSelf().getLogger().debug("Loading...");
    // Code for loading the mod goes here.
    return true;
}

bool SksCore::enable() {
    getSelf().getLogger().debug("Enabling...");
    // Code for enabling the mod goes here.
    return true;
}

bool SksCore::disable() {
    getSelf().getLogger().debug("Disabling...");
    // Code for disabling the mod goes here.
    return true;
}

} // namespace sks::core

LL_REGISTER_MOD(sks::core::SksCore, sks::core::SksCore::getInstance());
