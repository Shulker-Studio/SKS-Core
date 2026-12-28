#pragma once

#include "config/CoreConfig.h"
#include "sks/core/DbService.h"
#include "sks/core/IdentityService.h"
#include "sks/core/Macro.h"
#include "sks/core/PlaceholderService.h"
#include "sks/core/UiHubService.h"

#include "ll/api/event/ListenerBase.h"
#include "ll/api/mod/NativeMod.h"

#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace sks::core {

class SksCore {
public:
    static SksCore& getInstance();

    SKS_DISABLE_COPY_AND_MOVE(SksCore);

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    [[nodiscard]] CoreConfig  config() const { return mConfig.get(); }
    [[nodiscard]] std::string translate(std::string_view key, std::string_view localeHint = {}) const {
        return mConfig.translate(key, localeHint);
    }
    ReloadConfigResult reload();

    [[nodiscard]] std::vector<std::string> trackedServiceNames() const;
    void                                   pruneTrackedServiceName(std::string_view name);

    [[nodiscard]] DbService&          db() noexcept { return mDb; }
    [[nodiscard]] IdentityService&    identity() noexcept { return mIdentity; }
    [[nodiscard]] UiHubService&       uiHub() noexcept { return mUiHub; }
    [[nodiscard]] PlaceholderService& placeholder() noexcept { return mPlaceholder; }

    /// @return True if the mod is loaded successfully.
    bool load();

    /// @return True if the mod is enabled successfully.
    bool enable();

    /// @return True if the mod is disabled successfully.
    bool disable();

private:
    SksCore();
    ~SksCore();

    ll::mod::NativeMod&    mSelf;
    CoreConfigManager      mConfig;
    DbService              mDb;
    IdentityService        mIdentity;
    UiHubService           mUiHub;
    PlaceholderService     mPlaceholder;
    ll::event::ListenerPtr mPlayerJoinListener;
    ll::event::ListenerPtr mPlayerDisconnectListener;
    ll::event::ListenerPtr mServiceRegisterListener;
    mutable std::mutex     mServicesMutex;
    std::set<std::string>  mTrackedServiceNames;
};

} // namespace sks::core
