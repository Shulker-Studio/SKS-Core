#pragma once

#include "sks/core/Macro.h"
#include "sks/core/Types.h"

#include <cstddef>
#include <functional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class Player;

namespace sks::core {

class UiHub {
public:
    static constexpr size_t kMaxNavDepth = 8;

    UiHub() = default;
    SKS_DISABLE_COPY_AND_MOVE(UiHub);

    bool                                   registerEntry(HubEntry entry);
    void                                   unregisterEntry(std::string_view entryId);
    bool                                   invokeEntry(std::string_view entryId, std::string_view playerXuid) const;
    [[nodiscard]] std::vector<std::string> getEntryIdsSorted() const;
    [[nodiscard]] std::string              getEntryLabelKey(std::string_view entryId) const;
    [[nodiscard]] std::string              getEntryIconPath(std::string_view entryId) const;
    [[nodiscard]] std::string              getFormTitlePrefix(std::string_view formId) const;

    void
    pushNav(std::string_view ownerMod, std::string_view playerXuid, std::function<void(std::string_view)> reopenFn);
    bool popAndOpenNav(std::string_view playerXuid);
    void clearNav(std::string_view playerXuid);

    void unregisterByOwner(std::string_view ownerMod);
    void clearAll();

private:
    struct NavFrame {
        std::string                           ownerMod;
        std::function<void(std::string_view)> reopenFn;
    };

    mutable std::shared_mutex                              mMutex;
    std::unordered_map<std::string, HubEntry>              mEntries;
    std::unordered_map<std::string, std::vector<NavFrame>> mNavStacks;
};

void openHubMainMenu(Player& player, size_t page = 0);

} // namespace sks::core
