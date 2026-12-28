#include "sks/core/PlaceholderService.h"

#include "sks/core/Core.h"
#include "sks/core/IdentityService.h"

#include "ll/api/service/Bedrock.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sks::core {

namespace {

constexpr size_t           kMaxTokenLength = 128;
constexpr std::string_view kCoreModName    = "SKS-Core";

struct PlaceholderEntry {
    std::string   ownerMod;
    PlaceholderFn fn;
};

struct ParsedCandidate {
    std::string_view key;
    std::string_view arg;
};

bool isValidKeyChar(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.'
        || c == '-';
}

bool isDisallowedArgChar(char c) noexcept {
    auto const uc = static_cast<unsigned char>(c);
    return uc <= 0x20 || uc == 0x7F;
}

std::optional<std::string> normalizeKey(std::string_view key) {
    if (key.empty()) {
        return std::nullopt;
    }

    std::string out;
    out.reserve(key.size());
    for (char const c : key) {
        if (!isValidKeyChar(c)) {
            return std::nullopt;
        }
        if (c >= 'A' && c <= 'Z') {
            out.push_back(static_cast<char>(c - 'A' + 'a'));
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool parseTokenAt(
    std::string_view              tmpl,
    size_t                        startPct,
    size_t&                       outClosePct,
    std::vector<ParsedCandidate>& outCandidates
) {
    outCandidates.clear();

    size_t const maxEnd   = std::min(tmpl.size(), startPct + kMaxTokenLength);
    bool         inArg    = false;
    size_t       keyStart = startPct + 1;
    size_t       keyEnd   = startPct + 1;
    size_t       argStart = startPct + 1;

    for (size_t j = startPct + 1; j < maxEnd; ++j) {
        char const c = tmpl[j];
        if (c == '%' || c == '|') {
            if (!inArg) {
                keyEnd = j;
            }
            if (keyEnd == keyStart) {
                return false;
            }
            std::string_view const key = tmpl.substr(keyStart, keyEnd - keyStart);
            std::string_view const arg = inArg ? tmpl.substr(argStart, j - argStart) : std::string_view{};
            outCandidates.push_back(ParsedCandidate{.key = key, .arg = arg});

            if (c == '%') {
                outClosePct = j;
                return !outCandidates.empty();
            }

            inArg    = false;
            keyStart = j + 1;
            keyEnd   = j + 1;
            argStart = j + 1;
            continue;
        }

        if (!inArg) {
            if (c == ':') {
                if (j == keyStart) {
                    return false;
                }
                keyEnd   = j;
                inArg    = true;
                argStart = j + 1;
            } else if (!isValidKeyChar(c)) {
                return false;
            }
        } else if (isDisallowedArgChar(c)) {
            return false;
        }
    }

    return false;
}

Player* findOnlineRealPlayerByXuid(std::string_view xuid) {
    if (xuid.empty()) {
        return nullptr;
    }
    auto level = ll::service::getLevel();
    if (!level) {
        return nullptr;
    }
    return level->findPlayer([xuid](Player const& candidate) {
        return !candidate.isSimulated() && candidate.getXuid() == xuid;
    });
}

} // namespace

struct PlaceholderService::Impl {
    mutable std::shared_mutex                         mMutex;
    std::unordered_map<std::string, PlaceholderEntry> mEntries;
};

PlaceholderService::PlaceholderService() : mImpl(std::make_unique<Impl>()) {}

PlaceholderService::~PlaceholderService() { clearAll(); }

void PlaceholderService::registerBuiltins() {
    try {
        static_cast<void>(registerPlaceholder(
            kCoreModName,
            "player_name",
            [](std::string_view playerXuid, std::string_view) -> std::optional<std::string> {
                if (playerXuid.empty()) {
                    return std::nullopt;
                }
                if (auto* player = findOnlineRealPlayerByXuid(playerXuid); player != nullptr) {
                    auto name = player->getRealName();
                    if (!name.empty()) {
                        return name;
                    }
                }
                return identity().resolveNameByXuid(playerXuid);
            }
        ));

        static_cast<void>(registerPlaceholder(
            kCoreModName,
            "player_xuid",
            [](std::string_view playerXuid, std::string_view) -> std::optional<std::string> {
                if (playerXuid.empty()) {
                    return std::nullopt;
                }
                return std::string{playerXuid};
            }
        ));

        static_cast<void>(registerPlaceholder(
            kCoreModName,
            "player_dim",
            [](std::string_view playerXuid, std::string_view) -> std::optional<std::string> {
                auto* player = findOnlineRealPlayerByXuid(playerXuid);
                if (player == nullptr) {
                    return std::nullopt;
                }
                return std::to_string(static_cast<int32_t>(player->getDimensionId()));
            }
        ));

        static_cast<void>(registerPlaceholder(
            kCoreModName,
            "server_online",
            [](std::string_view, std::string_view) -> std::optional<std::string> {
                size_t count = 0;
                if (auto level = ll::service::getLevel(); level) {
                    level->forEachPlayer([&count](Player& player) {
                        if (!player.isSimulated()) {
                            ++count;
                        }
                        return true;
                    });
                }
                return std::to_string(count);
            }
        ));
    } catch (...) {}
}

void PlaceholderService::clearAll() {
    try {
        std::vector<PlaceholderFn> toDestroy;
        {
            std::unique_lock lock{mImpl->mMutex};
            toDestroy.reserve(mImpl->mEntries.size());
            for (auto& [key, entry] : mImpl->mEntries) {
                static_cast<void>(key);
                toDestroy.push_back(std::move(entry.fn));
            }
            mImpl->mEntries.clear();
        }
        toDestroy.clear();
    } catch (...) {}
}

bool PlaceholderService::registerPlaceholder(std::string_view ownerMod, std::string_view key, PlaceholderFn fn) {
    try {
        if (ownerMod.empty() || !fn) {
            return false;
        }
        auto normalized = normalizeKey(key);
        if (!normalized) {
            return false;
        }

        std::vector<PlaceholderFn> toDestroy;
        {
            std::unique_lock lock{mImpl->mMutex};
            if (auto it = mImpl->mEntries.find(*normalized); it != mImpl->mEntries.end()) {
                toDestroy.push_back(std::move(it->second.fn));
                it->second.ownerMod = std::string{ownerMod};
                it->second.fn       = std::move(fn);
            } else {
                mImpl->mEntries.emplace(
                    std::move(*normalized),
                    PlaceholderEntry{.ownerMod = std::string{ownerMod}, .fn = std::move(fn)}
                );
            }
        }
        toDestroy.clear();
        return true;
    } catch (...) {
        return false;
    }
}

void PlaceholderService::unregisterPlaceholder(std::string_view key) {
    try {
        auto normalized = normalizeKey(key);
        if (!normalized) {
            return;
        }

        std::vector<PlaceholderFn> toDestroy;
        {
            std::unique_lock lock{mImpl->mMutex};
            if (auto it = mImpl->mEntries.find(*normalized); it != mImpl->mEntries.end()) {
                toDestroy.push_back(std::move(it->second.fn));
                mImpl->mEntries.erase(it);
            }
        }
        toDestroy.clear();
    } catch (...) {}
}

void PlaceholderService::unregisterByOwner(std::string_view ownerMod) {
    try {
        if (ownerMod.empty()) {
            return;
        }

        std::vector<PlaceholderFn> toDestroy;
        {
            std::unique_lock lock{mImpl->mMutex};
            for (auto it = mImpl->mEntries.begin(); it != mImpl->mEntries.end();) {
                if (it->second.ownerMod == ownerMod) {
                    toDestroy.push_back(std::move(it->second.fn));
                    it = mImpl->mEntries.erase(it);
                    continue;
                }
                ++it;
            }
        }
        toDestroy.clear();
    } catch (...) {}
}

bool PlaceholderService::hasPlaceholder(std::string_view key) const {
    try {
        auto normalized = normalizeKey(key);
        if (!normalized) {
            return false;
        }
        std::shared_lock lock{mImpl->mMutex};
        return mImpl->mEntries.contains(*normalized);
    } catch (...) {
        return false;
    }
}

std::vector<std::string> PlaceholderService::getRegisteredKeys() const {
    try {
        std::vector<std::string> keys;
        {
            std::shared_lock lock{mImpl->mMutex};
            keys.reserve(mImpl->mEntries.size());
            for (auto const& [key, entry] : mImpl->mEntries) {
                static_cast<void>(entry);
                keys.push_back(key);
            }
        }
        std::ranges::sort(keys);
        return keys;
    } catch (...) {
        return {};
    }
}

std::string PlaceholderService::getPlaceholderOwner(std::string_view key) const {
    try {
        auto normalized = normalizeKey(key);
        if (!normalized) {
            return {};
        }
        std::shared_lock lock{mImpl->mMutex};
        if (auto const it = mImpl->mEntries.find(*normalized); it != mImpl->mEntries.end()) {
            return it->second.ownerMod;
        }
        return {};
    } catch (...) {
        return {};
    }
}

std::optional<std::string>
PlaceholderService::evaluate(std::string_view key, std::string_view playerXuid, std::string_view arg) const {
    try {
        auto normalized = normalizeKey(key);
        if (!normalized) {
            return std::nullopt;
        }

        PlaceholderFn fn;
        {
            std::shared_lock lock{mImpl->mMutex};
            auto const       it = mImpl->mEntries.find(*normalized);
            if (it == mImpl->mEntries.end() || !it->second.fn) {
                return std::nullopt;
            }
            fn = it->second.fn;
        }

        return fn(playerXuid, arg);
    } catch (...) {
        return std::nullopt;
    }
}

std::string PlaceholderService::resolve(std::string_view tmpl, std::string_view playerXuid) const {
    try {
        std::string out;
        out.reserve(tmpl.size());

        std::vector<ParsedCandidate> candidates;
        size_t                       i = 0;

        while (i < tmpl.size()) {
            if (tmpl[i] != '%') {
                auto const nextPct = tmpl.find('%', i);
                if (nextPct == std::string_view::npos) {
                    out.append(tmpl.substr(i));
                    break;
                }
                out.append(tmpl.substr(i, nextPct - i));
                i = nextPct;
                continue;
            }

            if (i + 1 >= tmpl.size()) {
                out.push_back('%');
                break;
            }

            if (tmpl[i + 1] == '%') {
                out.push_back('%');
                i += 2;
                continue;
            }

            size_t closePct = 0;
            if (!parseTokenAt(tmpl, i, closePct, candidates)) {
                out.push_back('%');
                ++i;
                continue;
            }

            for (auto const& cand : candidates) {
                if (auto value = evaluate(cand.key, playerXuid, cand.arg); value.has_value()) {
                    out.append(*value);
                    break;
                }
            }

            i = closePct + 1;
        }

        return out;
    } catch (...) {
        return {};
    }
}

} // namespace sks::core
