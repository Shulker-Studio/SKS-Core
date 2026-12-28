#include "identity/IdentityCache.h"

#include "sks/core/DbService.h"
#include "sks/core/Types.h"

#include <cctype>
#include <chrono>
#include <mutex>
#include <utility>
#include <variant>
#include <vector>

namespace sks::core {

namespace {

constexpr std::string_view kPreloadSql =
    "SELECT xuid, uuid, name, last_seen FROM sks_core_players ORDER BY last_seen ASC;";
constexpr std::string_view kUpsertSql =
    "INSERT INTO sks_core_players (xuid, uuid, name, last_seen) VALUES (?1, ?2, ?3, ?4) "
    "ON CONFLICT(xuid) DO UPDATE SET uuid = excluded.uuid, name = excluded.name, last_seen = excluded.last_seen;";

std::string toLowerAscii(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char const c : sv) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

int64_t currentUnixSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

} // namespace

void IdentityCache::bindDb(DbService* db) { mDb.store(db, std::memory_order_release); }

void IdentityCache::applyInMemoryLocked(std::string xuid, std::string uuid, std::string name, int64_t lastSeen) {
    if (xuid.empty()) {
        return;
    }

    std::string lowerName = toLowerAscii(name);
    std::string lowerUuid = toLowerAscii(uuid);

    if (auto existingIt = mByXuid.find(xuid); existingIt != mByXuid.end()) {
        auto const& old = existingIt->second;
        if (!old.lowerName.empty() && old.lowerName != lowerName) {
            if (auto nameIt = mXuidByLowerName.find(old.lowerName);
                nameIt != mXuidByLowerName.end() && nameIt->second == xuid) {
                mXuidByLowerName.erase(nameIt);
            }
        }
        if (!old.lowerUuid.empty() && old.lowerUuid != lowerUuid) {
            if (auto uuidIt = mXuidByUuid.find(old.lowerUuid); uuidIt != mXuidByUuid.end() && uuidIt->second == xuid) {
                mXuidByUuid.erase(uuidIt);
            }
        }
    }

    if (!lowerName.empty()) {
        mXuidByLowerName[lowerName] = xuid;
    }
    if (!lowerUuid.empty()) {
        mXuidByUuid[lowerUuid] = xuid;
    }

    PlayerRecord record{};
    record.xuid              = xuid;
    record.uuid              = std::move(uuid);
    record.name              = std::move(name);
    record.lowerName         = std::move(lowerName);
    record.lowerUuid         = std::move(lowerUuid);
    record.lastSeen          = lastSeen;
    mByXuid[std::move(xuid)] = std::move(record);
}

bool IdentityCache::preload(std::string& outError) {
    auto* db = mDb.load(std::memory_order_acquire);
    if (db == nullptr) {
        outError = "DbService is not bound";
        return false;
    }

    auto res = db->query(kPreloadSql);
    if (!res) {
        outError = res.error().message();
        return false;
    }

    std::unique_lock lock{mMutex};
    mByXuid.clear();
    mXuidByLowerName.clear();
    mXuidByUuid.clear();

    for (auto const& row : res.value()) {
        if (row.size() < 4) {
            continue;
        }
        auto const* xuidPtr = std::get_if<std::string>(&row[0]);
        auto const* uuidPtr = std::get_if<std::string>(&row[1]);
        auto const* namePtr = std::get_if<std::string>(&row[2]);
        auto const* seenPtr = std::get_if<int64_t>(&row[3]);
        if (xuidPtr == nullptr || xuidPtr->empty()) {
            continue;
        }
        applyInMemoryLocked(
            *xuidPtr,
            uuidPtr != nullptr ? *uuidPtr : std::string{},
            namePtr != nullptr ? *namePtr : std::string{},
            seenPtr != nullptr ? *seenPtr : 0
        );
    }

    return true;
}

std::optional<std::string> IdentityCache::resolveXuidByName(std::string_view name) const {
    if (name.empty()) {
        return std::nullopt;
    }
    auto const       key = toLowerAscii(name);
    std::shared_lock lock{mMutex};
    if (auto const it = mXuidByLowerName.find(key); it != mXuidByLowerName.end()) {
        return it->second;
    }
    return std::nullopt;
}

std::optional<std::string> IdentityCache::resolveNameByXuid(std::string_view xuid) const {
    if (xuid.empty()) {
        return std::nullopt;
    }
    std::shared_lock lock{mMutex};
    if (auto const it = mByXuid.find(std::string{xuid}); it != mByXuid.end() && !it->second.name.empty()) {
        return it->second.name;
    }
    return std::nullopt;
}

std::optional<std::string> IdentityCache::resolveUuidByXuid(std::string_view xuid) const {
    if (xuid.empty()) {
        return std::nullopt;
    }
    std::shared_lock lock{mMutex};
    if (auto const it = mByXuid.find(std::string{xuid}); it != mByXuid.end() && !it->second.uuid.empty()) {
        return it->second.uuid;
    }
    return std::nullopt;
}

void IdentityCache::upsertPlayer(std::string_view xuid, std::string_view uuid, std::string_view name) {
    if (xuid.empty()) {
        return;
    }

    int64_t const now = currentUnixSeconds();
    {
        std::unique_lock lock{mMutex};
        applyInMemoryLocked(std::string{xuid}, std::string{uuid}, std::string{name}, now);
    }

    if (auto* db = mDb.load(std::memory_order_acquire); db != nullptr) {
        std::vector<DbValue> params;
        params.reserve(4);
        params.emplace_back(std::string{xuid});
        params.emplace_back(std::string{uuid});
        params.emplace_back(std::string{name});
        params.emplace_back(now);
        db->executeAsync("SKS-Core", std::string{kUpsertSql}, std::move(params), {});
    }
}

} // namespace sks::core
