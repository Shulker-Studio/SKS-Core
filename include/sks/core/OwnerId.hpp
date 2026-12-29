#pragma once

#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

namespace sks::core {

enum class OwnerKind : uint8_t {
    Invalid = 0,
    Player,
    Team,
    Server,
    Public,
};

struct OwnerIdView {
    OwnerKind        kind = OwnerKind::Invalid;
    std::string_view raw;     // e.g. "p:2535412345678901" / "t:1a2b3c4d" / "s:spawn"
    std::string_view payload; // e.g. "2535412345678901"（Public 时为空）
};

namespace OwnerId {

[[nodiscard]] inline bool isValidPayload(std::string_view p, bool serverSlug) noexcept {
    if (p.empty()) return false;
    for (char ch : p) {
        const auto uc = static_cast<unsigned char>(ch);
        if (ch == ':' || std::isspace(uc) != 0 || std::iscntrl(uc) != 0) return false;
        if (serverSlug) {
            const bool ok = (uc >= 'a' && uc <= 'z') || (uc >= '0' && uc <= '9') || ch == '_' || ch == '-';
            if (!ok) return false;
        }
    }
    return true;
}

// 零堆分配解析：
// - "public"       -> {Public, "public", ""}
// - "p:<payload>"  -> {Player, sv, payload}（禁空、禁 ':'、禁空白/控制符）
// - "t:<payload>"  -> {Team,   sv, payload}（禁空、禁 ':'、禁空白/控制符）
// - "s:<slug>"     -> {Server, sv, payload}（对齐 SKS-Teams normalizeServerSlug：小写 [a-z0-9_-]）
// - 其余一律 -> {Invalid, sv, ""}
[[nodiscard]] inline OwnerIdView parse(std::string_view sv) noexcept {
    if (sv == "public") return {OwnerKind::Public, sv, {}};
    if (sv.size() >= 3 && sv[1] == ':') {
        const auto payload = sv.substr(2);
        if (sv[0] == 'p' && isValidPayload(payload, false)) return {OwnerKind::Player, sv, payload};
        if (sv[0] == 't' && isValidPayload(payload, false)) return {OwnerKind::Team, sv, payload};
        if (sv[0] == 's' && isValidPayload(payload, true)) return {OwnerKind::Server, sv, payload};
    }
    return {OwnerKind::Invalid, sv, {}};
}

[[nodiscard]] inline std::string player(std::string_view xuid) { return std::string("p:") += xuid; }
[[nodiscard]] inline std::string team(std::string_view id) { return std::string("t:") += id; }
[[nodiscard]] inline std::string server(std::string_view slug) { return std::string("s:") += slug; }

// 零堆分配热路径比对：严禁拼接临时 std::string；空 playerXuid 永不匹配！
[[nodiscard]] inline bool matchesPlayer(std::string_view ownerId, std::string_view playerXuid) noexcept {
    if (playerXuid.empty()) return false;
    return ownerId.size() == playerXuid.size() + 2
        && ownerId[0] == 'p'
        && ownerId[1] == ':'
        && ownerId.substr(2) == playerXuid;
}

} // namespace OwnerId
} // namespace sks::core
