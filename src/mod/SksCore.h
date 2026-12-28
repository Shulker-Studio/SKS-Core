#pragma once

#include "sks/core/DbService.h"
#include "sks/core/IdentityService.h"
#include "sks/core/Macro.h"
#include "sks/core/UiHubService.h"

#include "ll/api/mod/NativeMod.h"

namespace sks::core {

class SksCore {
public:
    static SksCore& getInstance();

    SKS_DISABLE_COPY_AND_MOVE(SksCore);

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    [[nodiscard]] DbService&       db() noexcept { return mDb; }
    [[nodiscard]] IdentityService& identity() noexcept { return mIdentity; }
    [[nodiscard]] UiHubService&    uiHub() noexcept { return mUiHub; }

    /// @return True if the mod is loaded successfully.
    bool load();

    /// @return True if the mod is enabled successfully.
    bool enable();

    /// @return True if the mod is disabled successfully.
    bool disable();

private:
    SksCore();
    ~SksCore();

    ll::mod::NativeMod& mSelf;
    DbService           mDb;
    IdentityService     mIdentity;
    UiHubService        mUiHub;
};

} // namespace sks::core
