#include "sks/core/IdentityService.h"

#include "identity/IdentityCache.h"

#include <exception>

namespace sks::core {

struct IdentityService::Impl {
    IdentityCache cache;
};

IdentityService::IdentityService() : mImpl(std::make_unique<Impl>()) {}

IdentityService::~IdentityService() = default;

void IdentityService::bindDb(DbService* db) {
    try {
        mImpl->cache.bindDb(db);
    } catch (...) {}
}

bool IdentityService::preload(std::string& outError) {
    try {
        return mImpl->cache.preload(outError);
    } catch (std::exception const& e) {
        outError = e.what();
        return false;
    } catch (...) {
        outError = "unknown error";
        return false;
    }
}

std::optional<std::string> IdentityService::resolveXuidByName(std::string_view name) const {
    try {
        return mImpl->cache.resolveXuidByName(name);
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> IdentityService::resolveNameByXuid(std::string_view xuid) const {
    try {
        return mImpl->cache.resolveNameByXuid(xuid);
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> IdentityService::resolveUuidByXuid(std::string_view xuid) const {
    try {
        return mImpl->cache.resolveUuidByXuid(xuid);
    } catch (...) {
        return std::nullopt;
    }
}

void IdentityService::upsertPlayer(std::string_view xuid, std::string_view uuid, std::string_view name) {
    try {
        mImpl->cache.upsertPlayer(xuid, uuid, name);
    } catch (...) {}
}

} // namespace sks::core
