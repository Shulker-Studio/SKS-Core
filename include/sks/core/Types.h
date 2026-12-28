#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace sks::core {

using DbValue = std::variant<std::monostate, int64_t, double, std::string, std::vector<uint8_t>>;
using DbRow   = std::vector<DbValue>;

struct DbStatement {
    std::string          sql;
    std::vector<DbValue> params;
};

struct HubEntry {
    std::string                           ownerMod;  // 注册方插件名，disable() 时同步移除
    std::string                           id;        // 全局唯一标识，如 "teams.main"
    std::string                           labelKey;  // i18n 键名或文本
    std::string                           iconPath;  // 可为空
    int32_t                               order = 0; // 越小越靠前
    std::function<void(std::string_view)> onClick;   // 参数为 playerXuid
};

} // namespace sks::core
