#pragma once

#include "sks/core/Macro.h"

#include "ll/api/io/Logger.h"

#include <filesystem>
#include <memory>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>

namespace ll::i18n {
class I18n;
}

namespace sks::core {

struct CoreConfig {
    int         version  = 1;
    std::string language = "auto";        // "auto" | "zh_CN" | "en_US"
    std::string dbPath   = "data/sks.db"; // 相对 getSelf().getDataDir()；/sks reload 禁止热修改

    struct UiConfig {
        bool                                         enableJsonUiPrefix = false;
        std::unordered_map<std::string, std::string> titlePrefixMap; // form_id -> 隐藏前缀
    } ui;

    struct HubConfig {
        bool        enableMenuItem = false; // 一期预留字段，暂不监听物品使用
        std::string menuItemType   = "minecraft:compass";
    } hub;
};

struct ReloadConfigResult {
    bool        ok                  = false;
    bool        dbPathChangeIgnored = false;
    std::string error;
};

class CoreConfigManager {
public:
    CoreConfigManager();
    ~CoreConfigManager();
    SKS_DISABLE_COPY_AND_MOVE(CoreConfigManager);

    bool               load(std::filesystem::path const& configPath, ll::io::Logger& logger);
    ReloadConfigResult reload(std::filesystem::path const& configPath, ll::io::Logger& logger);
    bool               loadLang(std::filesystem::path const& langDir, ll::io::Logger& logger);

    [[nodiscard]] CoreConfig  get() const;
    [[nodiscard]] std::string initialDbPath() const;
    [[nodiscard]] std::string translate(std::string_view key, std::string_view localeHint = {}) const;

private:
    mutable std::shared_mutex       mMutex;
    CoreConfig                      mConfig;
    std::string                     mInitialDbPath = "data/sks.db";
    std::unique_ptr<ll::i18n::I18n> mI18n;
};

} // namespace sks::core
