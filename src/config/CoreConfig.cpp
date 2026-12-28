#include "config/CoreConfig.h"

#include "ll/api/Config.h"
#include "ll/api/i18n/I18n.h"
#include "ll/api/io/FileUtils.h"

#include "nlohmann/json.hpp"

#include <exception>
#include <mutex>
#include <utility>

namespace sks::core {

namespace {

constexpr std::string_view kDefaultDbPath = "data/sks.db";

bool validateJsonFile(std::filesystem::path const& path, std::string& outError) {
    auto content = ll::file_utils::readFile(path);
    if (!content) {
        outError = "failed to read file";
        return false;
    }
    if (content->empty()) {
        outError = "file is empty";
        return false;
    }

    try {
        auto parsed = nlohmann::ordered_json::parse(*content, nullptr, true, true);
        if (!parsed.is_object()) {
            outError = "root JSON value must be an object";
            return false;
        }
        return true;
    } catch (std::exception const& e) {
        outError = e.what();
        return false;
    } catch (...) {
        outError = "unknown JSON parse error";
        return false;
    }
}

} // namespace

CoreConfigManager::CoreConfigManager() : mI18n(std::make_unique<ll::i18n::I18n>()) {}

CoreConfigManager::~CoreConfigManager() = default;

bool CoreConfigManager::load(std::filesystem::path const& configPath, ll::io::Logger& logger) {
    try {
        std::error_code ec;
        if (configPath.has_parent_path()) {
            std::filesystem::create_directories(configPath.parent_path(), ec);
            if (ec) {
                logger.warn(
                    "Failed to create config directory '{}': {}",
                    configPath.parent_path().string(),
                    ec.message()
                );
            }
        }

        if (std::filesystem::exists(configPath)) {
            std::string parseErr;
            if (!validateJsonFile(configPath, parseErr)) {
                logger.error(
                    "Invalid JSON in config '{}' ({}); leaving file untouched and aborting load.",
                    configPath.string(),
                    parseErr
                );
                return false;
            }
        }

        CoreConfig loaded{};
        bool const upToDate = ll::config::loadConfig(loaded, configPath);
        if (!upToDate) {
            if (!ll::config::saveConfig(loaded, configPath)) {
                logger.warn("Failed to save migrated config to '{}'", configPath.string());
            }
        }

        if (loaded.dbPath.empty()) {
            loaded.dbPath = std::string{kDefaultDbPath};
        }

        std::unique_lock lock{mMutex};
        mInitialDbPath = loaded.dbPath;
        mConfig        = std::move(loaded);
        return true;
    } catch (std::exception const& e) {
        logger.error("Failed to load config '{}': {}", configPath.string(), e.what());
        return false;
    } catch (...) {
        logger.error("Failed to load config '{}': unknown error", configPath.string());
        return false;
    }
}

ReloadConfigResult CoreConfigManager::reload(std::filesystem::path const& configPath, ll::io::Logger& logger) {
    ReloadConfigResult result{};
    try {
        std::error_code ec;
        if (configPath.has_parent_path()) {
            std::filesystem::create_directories(configPath.parent_path(), ec);
            if (ec) {
                logger.warn(
                    "Failed to create config directory '{}': {}",
                    configPath.parent_path().string(),
                    ec.message()
                );
            }
        }

        if (std::filesystem::exists(configPath)) {
            std::string parseErr;
            if (!validateJsonFile(configPath, parseErr)) {
                result.ok    = false;
                result.error = "invalid JSON: " + parseErr;
                logger.error(
                    "Failed to reload config '{}' ({}); keeping existing config and leaving file untouched.",
                    configPath.string(),
                    parseErr
                );
                return result;
            }
        }

        CoreConfig next{};
        bool const upToDate = ll::config::loadConfig(next, configPath);
        if (!upToDate) {
            if (!ll::config::saveConfig(next, configPath)) {
                logger.warn("Failed to save migrated config to '{}'", configPath.string());
            }
        }

        std::unique_lock lock{mMutex};
        if (next.dbPath != mInitialDbPath) {
            result.dbPathChangeIgnored = true;
            logger.warn(
                "Config dbPath change ('{}' -> '{}') ignored during hot reload; restart required.",
                mInitialDbPath,
                next.dbPath
            );
            next.dbPath = mInitialDbPath;
        }
        mConfig   = std::move(next);
        result.ok = true;
        return result;
    } catch (std::exception const& e) {
        result.error = e.what();
        logger.error("Failed to reload config '{}': {}", configPath.string(), e.what());
        return result;
    } catch (...) {
        result.error = "unknown error";
        logger.error("Failed to reload config '{}': unknown error", configPath.string());
        return result;
    }
}

bool CoreConfigManager::loadLang(std::filesystem::path const& langDir, ll::io::Logger& logger) {
    try {
        if (!std::filesystem::exists(langDir)) {
            return true;
        }
        auto next = std::make_unique<ll::i18n::I18n>();
        if (auto res = next->load(langDir); !res) {
            logger.warn("Failed to load i18n directory '{}': {}", langDir.string(), res.error().message());
            return false;
        }
        std::unique_lock lock{mMutex};
        mI18n = std::move(next);
        return true;
    } catch (std::exception const& e) {
        logger.warn("Exception while loading i18n directory '{}': {}", langDir.string(), e.what());
        return false;
    } catch (...) {
        logger.warn("Unknown exception while loading i18n directory '{}'", langDir.string());
        return false;
    }
}

CoreConfig CoreConfigManager::get() const {
    std::shared_lock lock{mMutex};
    return mConfig;
}

std::string CoreConfigManager::initialDbPath() const {
    std::shared_lock lock{mMutex};
    return mInitialDbPath;
}

std::string CoreConfigManager::translate(std::string_view key, std::string_view localeHint) const {
    std::shared_lock lock{mMutex};
    std::string_view effectiveLocale;
    if (!mConfig.language.empty() && mConfig.language != "auto") {
        effectiveLocale = mConfig.language;
    } else if (!localeHint.empty()) {
        effectiveLocale = localeHint;
    } else {
        effectiveLocale = ll::i18n::getDefaultLocaleCode();
    }

    if (!mI18n) {
        return std::string{key};
    }
    auto value = mI18n->get(key, effectiveLocale);
    if (value.empty()) {
        return std::string{key};
    }
    return std::string{value};
}

} // namespace sks::core
