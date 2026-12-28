#include "ui/UiHub.h"

#include "mod/SksCore.h"
#include "sks/core/Core.h"
#include "sks/ui/FormHelper.hpp"

#include "ll/api/form/SimpleForm.h"
#include "ll/api/service/Bedrock.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace sks::core {

namespace {

constexpr size_t           kHubPageSize = 10;
constexpr std::string_view kHubFormId   = "sks.hub.main";
constexpr std::string_view kCoreModName = "SKS-Core";

} // namespace

bool UiHub::registerEntry(HubEntry entry) {
    if (entry.id.empty() || entry.ownerMod.empty() || !entry.onClick) {
        return false;
    }

    HubEntry         oldEntry{};
    bool             replaced = false;
    std::unique_lock lock{mMutex};
    if (auto it = mEntries.find(entry.id); it != mEntries.end()) {
        oldEntry   = std::move(it->second);
        it->second = std::move(entry);
        replaced   = true;
    } else {
        auto id = entry.id;
        mEntries.emplace(std::move(id), std::move(entry));
    }
    lock.unlock();
    static_cast<void>(replaced);
    static_cast<void>(oldEntry);
    return true;
}

void UiHub::unregisterEntry(std::string_view entryId) {
    if (entryId.empty()) {
        return;
    }
    HubEntry         removed{};
    std::unique_lock lock{mMutex};
    if (auto it = mEntries.find(std::string{entryId}); it != mEntries.end()) {
        removed = std::move(it->second);
        mEntries.erase(it);
    }
    lock.unlock();
    static_cast<void>(removed);
}

bool UiHub::invokeEntry(std::string_view entryId, std::string_view playerXuid) const {
    if (entryId.empty()) {
        return false;
    }

    std::function<void(std::string_view)> callback;
    {
        std::shared_lock lock{mMutex};
        auto const       it = mEntries.find(std::string{entryId});
        if (it == mEntries.end() || !it->second.onClick) {
            return false;
        }
        callback = it->second.onClick;
    }

    try {
        callback(playerXuid);
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<std::string> UiHub::getEntryIdsSorted() const {
    std::vector<std::pair<int32_t, std::string>> items;
    {
        std::shared_lock lock{mMutex};
        items.reserve(mEntries.size());
        for (auto const& [id, entry] : mEntries) {
            items.emplace_back(entry.order, id);
        }
    }

    std::ranges::sort(items, [](auto const& lhs, auto const& rhs) {
        if (lhs.first != rhs.first) {
            return lhs.first < rhs.first;
        }
        return lhs.second < rhs.second;
    });

    std::vector<std::string> ids;
    ids.reserve(items.size());
    for (auto& [order, id] : items) {
        static_cast<void>(order);
        ids.push_back(std::move(id));
    }
    return ids;
}

std::string UiHub::getEntryLabelKey(std::string_view entryId) const {
    if (entryId.empty()) {
        return {};
    }
    std::shared_lock lock{mMutex};
    if (auto const it = mEntries.find(std::string{entryId}); it != mEntries.end()) {
        return it->second.labelKey;
    }
    return {};
}

std::string UiHub::getEntryIconPath(std::string_view entryId) const {
    if (entryId.empty()) {
        return {};
    }
    std::shared_lock lock{mMutex};
    if (auto const it = mEntries.find(std::string{entryId}); it != mEntries.end()) {
        return it->second.iconPath;
    }
    return {};
}

std::string UiHub::getFormTitlePrefix(std::string_view formId) const {
    auto const cfg = SksCore::getInstance().config();
    if (!cfg.ui.enableJsonUiPrefix) {
        return {};
    }
    if (auto const it = cfg.ui.titlePrefixMap.find(std::string{formId}); it != cfg.ui.titlePrefixMap.end()) {
        return it->second;
    }
    return {};
}

void UiHub::pushNav(
    std::string_view                      ownerMod,
    std::string_view                      playerXuid,
    std::function<void(std::string_view)> reopenFn
) {
    if (ownerMod.empty() || playerXuid.empty() || !reopenFn) {
        return;
    }

    NavFrame         evicted{};
    std::unique_lock lock{mMutex};
    auto&            stack = mNavStacks[std::string{playerXuid}];
    stack.push_back(
        NavFrame{
            .ownerMod = std::string{ownerMod},
            .reopenFn = std::move(reopenFn),
        }
    );
    if (stack.size() > kMaxNavDepth) {
        evicted = std::move(stack.front());
        stack.erase(stack.begin());
    }
    lock.unlock();
    static_cast<void>(evicted);
}

bool UiHub::popAndOpenNav(std::string_view playerXuid) {
    if (playerXuid.empty()) {
        return false;
    }

    NavFrame frame{};
    {
        std::unique_lock lock{mMutex};
        auto const       it = mNavStacks.find(std::string{playerXuid});
        if (it == mNavStacks.end() || it->second.empty()) {
            return false;
        }
        frame = std::move(it->second.back());
        it->second.pop_back();
        if (it->second.empty()) {
            mNavStacks.erase(it);
        }
    }

    if (!frame.reopenFn) {
        return false;
    }

    try {
        frame.reopenFn(playerXuid);
        return true;
    } catch (...) {
        return false;
    }
}

void UiHub::clearNav(std::string_view playerXuid) {
    if (playerXuid.empty()) {
        return;
    }

    std::vector<NavFrame> removed;
    {
        std::unique_lock lock{mMutex};
        if (auto it = mNavStacks.find(std::string{playerXuid}); it != mNavStacks.end()) {
            removed = std::move(it->second);
            mNavStacks.erase(it);
        }
    }
    // Destroy extracted frames outside lock.
    removed.clear();
}

void UiHub::unregisterByOwner(std::string_view ownerMod) {
    if (ownerMod.empty()) {
        return;
    }

    std::vector<HubEntry> removedEntries;
    std::vector<NavFrame> removedFrames;

    {
        std::unique_lock lock{mMutex};

        for (auto it = mEntries.begin(); it != mEntries.end();) {
            if (it->second.ownerMod == ownerMod) {
                removedEntries.push_back(std::move(it->second));
                it = mEntries.erase(it);
                continue;
            }
            ++it;
        }

        for (auto stackIt = mNavStacks.begin(); stackIt != mNavStacks.end();) {
            auto& stack = stackIt->second;
            for (auto frameIt = stack.begin(); frameIt != stack.end();) {
                if (frameIt->ownerMod == ownerMod) {
                    removedFrames.push_back(std::move(*frameIt));
                    frameIt = stack.erase(frameIt);
                    continue;
                }
                ++frameIt;
            }
            if (stack.empty()) {
                stackIt = mNavStacks.erase(stackIt);
                continue;
            }
            ++stackIt;
        }
    }

    // Destroy foreign std::function objects synchronously outside the lock while the DLL is still loaded.
    removedEntries.clear();
    removedFrames.clear();
}

void UiHub::clearAll() {
    std::unordered_map<std::string, HubEntry>              entries;
    std::unordered_map<std::string, std::vector<NavFrame>> navStacks;
    {
        std::unique_lock lock{mMutex};
        entries.swap(mEntries);
        navStacks.swap(mNavStacks);
    }
    entries.clear();
    navStacks.clear();
}

void openHubMainMenu(Player& player, size_t page) {
    auto&      core   = SksCore::getInstance();
    auto const locale = player.getLocaleCode();
    auto const allIds = uiHub().getEntryIdsSorted();

    size_t const totalPages = std::max<size_t>(1, (allIds.size() + kHubPageSize - 1) / kHubPageSize);
    if (page >= totalPages) {
        page = totalPages - 1;
    }

    std::string rawTitle = core.translate("sks.ui.hub.title", locale);
    if (totalPages > 1) {
        rawTitle += " (" + std::to_string(page + 1) + "/" + std::to_string(totalPages) + ")";
    }

    std::string const    content = allIds.empty() ? core.translate("sks.ui.hub.empty", locale) : std::string{};
    ll::form::SimpleForm form{sks::ui::formatTitle(kHubFormId, rawTitle), content};

    size_t const startIdx = page * kHubPageSize;
    size_t const endIdx   = std::min<size_t>(startIdx + kHubPageSize, allIds.size());

    // Only capture entry ID strings (never HubEntry or foreign std::function) for hot-unload safety.
    std::vector<std::string> pageEntryIds;
    pageEntryIds.reserve(endIdx - startIdx);

    for (size_t i = startIdx; i < endIdx; ++i) {
        auto const& entryId  = allIds[i];
        auto const  labelKey = uiHub().getEntryLabelKey(entryId);
        auto const  iconPath = uiHub().getEntryIconPath(entryId);
        auto const  label    = labelKey.empty() ? entryId : core.translate(labelKey, locale);

        if (!iconPath.empty()) {
            bool const isUrl = iconPath.starts_with("http://") || iconPath.starts_with("https://");
            form.appendButton(label, iconPath, isUrl ? "url" : "path");
        } else {
            form.appendButton(label);
        }
        pageEntryIds.push_back(entryId);
    }

    bool const hasPrev = page > 0;
    bool const hasNext = page + 1 < totalPages;
    if (hasPrev) {
        form.appendButton(core.translate("sks.ui.prev_page", locale));
    }
    if (hasNext) {
        form.appendButton(core.translate("sks.ui.next_page", locale));
    }

    form.sendTo(
        player,
        [pageEntryIds = std::move(pageEntryIds),
         page,
         hasPrev,
         hasNext](Player& p, int selected, ll::form::FormCancelReason reason) {
            if (reason.has_value() || selected < 0) {
                return;
            }

            auto const idx   = static_cast<size_t>(selected);
            auto const count = pageEntryIds.size();
            if (idx < count) {
                auto const xuid = p.getXuid();
                if (xuid.empty()) {
                    return;
                }
                uiHub().pushNav(kCoreModName, xuid, [page](std::string_view targetXuid) {
                    auto level = ll::service::getLevel();
                    if (!level) {
                        return;
                    }
                    auto* online = level->findPlayer([targetXuid](Player const& candidate) {
                        return candidate.getXuid() == targetXuid;
                    });
                    if (online != nullptr) {
                        openHubMainMenu(*online, page);
                    }
                });
                if (!uiHub().invokeEntry(pageEntryIds[idx], xuid)) {
                    p.sendMessage(SksCore::getInstance().translate("sks.ui.hub.entry_unavailable", p.getLocaleCode()));
                    static_cast<void>(uiHub().popAndOpenNav(xuid));
                }
                return;
            }

            size_t cursor = count;
            if (hasPrev) {
                if (idx == cursor) {
                    openHubMainMenu(p, page - 1);
                    return;
                }
                ++cursor;
            }
            if (hasNext && idx == cursor) {
                openHubMainMenu(p, page + 1);
            }
        }
    );
}

} // namespace sks::core
