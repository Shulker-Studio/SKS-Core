#include "sks/core/UiHubService.h"

#include "ui/UiHub.h"

namespace sks::core {

struct UiHubService::Impl {
    UiHub hub;
};

UiHubService::UiHubService() : mImpl(std::make_unique<Impl>()) {}

UiHubService::~UiHubService() = default;

void UiHubService::clearAll() {
    try {
        mImpl->hub.clearAll();
    } catch (...) {}
}

bool UiHubService::registerEntry(HubEntry entry) {
    try {
        return mImpl->hub.registerEntry(std::move(entry));
    } catch (...) {
        return false;
    }
}

void UiHubService::unregisterEntry(std::string_view entryId) {
    try {
        mImpl->hub.unregisterEntry(entryId);
    } catch (...) {}
}

bool UiHubService::invokeEntry(std::string_view entryId, std::string_view playerXuid) const {
    try {
        return mImpl->hub.invokeEntry(entryId, playerXuid);
    } catch (...) {
        return false;
    }
}

std::vector<std::string> UiHubService::getEntryIdsSorted() const {
    try {
        return mImpl->hub.getEntryIdsSorted();
    } catch (...) {
        return {};
    }
}

std::string UiHubService::getEntryLabelKey(std::string_view entryId) const {
    try {
        return mImpl->hub.getEntryLabelKey(entryId);
    } catch (...) {
        return {};
    }
}

std::string UiHubService::getEntryIconPath(std::string_view entryId) const {
    try {
        return mImpl->hub.getEntryIconPath(entryId);
    } catch (...) {
        return {};
    }
}

std::string UiHubService::getFormTitlePrefix(std::string_view formId) const {
    try {
        return mImpl->hub.getFormTitlePrefix(formId);
    } catch (...) {
        return {};
    }
}

void UiHubService::pushNav(
    std::string_view                      ownerMod,
    std::string_view                      playerXuid,
    std::function<void(std::string_view)> reopenFn
) {
    try {
        mImpl->hub.pushNav(ownerMod, playerXuid, std::move(reopenFn));
    } catch (...) {}
}

bool UiHubService::popAndOpenNav(std::string_view playerXuid) {
    try {
        return mImpl->hub.popAndOpenNav(playerXuid);
    } catch (...) {
        return false;
    }
}

void UiHubService::clearNav(std::string_view playerXuid) {
    try {
        mImpl->hub.clearNav(playerXuid);
    } catch (...) {}
}

void UiHubService::unregisterByOwner(std::string_view ownerMod) {
    try {
        mImpl->hub.unregisterByOwner(ownerMod);
    } catch (...) {}
}

} // namespace sks::core
