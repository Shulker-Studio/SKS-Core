#pragma once

#include "sks/core/Macro.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sks::core {

class SksCore;

// 返回 std::nullopt 表示该玩家当前无此占位符值（触发 %a|b% 回退链）；
// 返回 std::string{""} 表示明确解析为空串（终止回退链）。
using PlaceholderFn = std::function<std::optional<std::string>(std::string_view playerXuid, std::string_view arg)>;

class PlaceholderService {
    struct Impl;
    std::unique_ptr<Impl> mImpl;

    PlaceholderService();
    ~PlaceholderService();
    friend class SksCore;

    void registerBuiltins();
    void clearAll();

public:
    SKS_DISABLE_COPY_AND_MOVE(PlaceholderService);

    // key 规范化为小写 ASCII [a-z0-9_.-]+；ownerMod 与 fn 必须非空；重复注册同一 key 覆盖旧值
    SKS_CORE_API bool registerPlaceholder(std::string_view ownerMod, std::string_view key, PlaceholderFn fn);
    SKS_CORE_API void unregisterPlaceholder(std::string_view key);
    SKS_CORE_API void unregisterByOwner(std::string_view ownerMod);

    SKS_CORE_NDAPI bool                     hasPlaceholder(std::string_view key) const;
    SKS_CORE_NDAPI std::vector<std::string> getRegisteredKeys() const;
    SKS_CORE_NDAPI std::string              getPlaceholderOwner(std::string_view key) const;

    SKS_CORE_NDAPI std::optional<std::string>
                   evaluate(std::string_view key, std::string_view playerXuid, std::string_view arg = {}) const;

    // 严格单遍解析：支持 %% 字面量、%key%、%key:arg% 及回退链 %key1|key2:arg|key3%；
    // 绝不二次展开替换结果；全部候选返回 nullopt（含未注册 key）时输出空串 ""。
    SKS_CORE_NDAPI std::string resolve(std::string_view tmpl, std::string_view playerXuid) const;
};

} // namespace sks::core
