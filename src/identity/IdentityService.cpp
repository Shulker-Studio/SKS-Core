#include "sks/core/IdentityService.h"

namespace sks::core {

struct IdentityService::Impl {};

IdentityService::IdentityService() : mImpl(std::make_unique<Impl>()) {}

IdentityService::~IdentityService() = default;

std::optional<std::string> IdentityService::resolveXuidByName(std::string_view name) const {
    try {
        static_cast<void>(name);
        return std::nullopt;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> IdentityService::resolveNameByXuid(std::string_view xuid) const {
    try {
        static_cast<void>(xuid);
        return std::nullopt;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> IdentityService::resolveUuidByXuid(std::string_view xuid) const {
    try {
        static_cast<void>(xuid);
        return std::nullopt;
    } catch (...) {
        return std::nullopt;
    }
}

void IdentityService::upsertPlayer(std::string_view xuid, std::string_view uuid, std::string_view name) {
    try {
        static_cast<void>(xuid);
        static_cast<void>(uuid);
        static_cast<void>(name);
    } catch (...) {}
}

} // namespace sks::core
