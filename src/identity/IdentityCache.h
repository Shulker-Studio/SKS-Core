#pragma once

#include "sks/core/Macro.h"

#include <atomic>
#include <cstdint>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>

namespace sks::core {

class DbService;

class IdentityCache {
public:
    IdentityCache() = default;
    SKS_DISABLE_COPY_AND_MOVE(IdentityCache);

    void bindDb(DbService* db);
    bool preload(std::string& outError);

    [[nodiscard]] std::optional<std::string> resolveXuidByName(std::string_view name) const;
    [[nodiscard]] std::optional<std::string> resolveNameByXuid(std::string_view xuid) const;
    [[nodiscard]] std::optional<std::string> resolveUuidByXuid(std::string_view xuid) const;
    void upsertPlayer(std::string_view xuid, std::string_view uuid, std::string_view name);

private:
    struct PlayerRecord {
        std::string xuid;
        std::string uuid;
        std::string name;
        std::string lowerName;
        std::string lowerUuid;
        int64_t     lastSeen = 0;
    };

    void applyInMemoryLocked(std::string xuid, std::string uuid, std::string name, int64_t lastSeen);

    mutable std::shared_mutex                     mMutex;
    std::unordered_map<std::string, PlayerRecord> mByXuid;
    std::unordered_map<std::string, std::string>  mXuidByLowerName;
    std::unordered_map<std::string, std::string>  mXuidByUuid;
    std::atomic<DbService*>                       mDb{nullptr};
};

} // namespace sks::core
