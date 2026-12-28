#include "sks/core/UiHubService.h"

namespace sks::core {

struct UiHubService::Impl {};

UiHubService::UiHubService() : mImpl(std::make_unique<Impl>()) {}

UiHubService::~UiHubService() = default;

bool UiHubService::registerEntry(HubEntry entry) {
    try {
        static_cast<void>(entry);
        return false;
    } catch (...) {
        return false;
    }
}

void UiHubService::unregisterEntry(std::string_view entryId) {
    try {
        static_cast<void>(entryId);
    } catch (...) {}
}

bool UiHubService::invokeEntry(std::string_view entryId, std::string_view playerXuid) const {
    try {
        static_cast<void>(entryId);
        static_cast<void>(playerXuid);
        return false;
    } catch (...) {
        return false;
    }
}

std::vector<std::string> UiHubService::getEntryIdsSorted() const {
    try {
        return {};
    } catch (...) {
        return {};
    }
}

std::string UiHubService::getEntryLabelKey(std::string_view entryId) const {
    try {
        static_cast<void>(entryId);
        return {};
    } catch (...) {
        return {};
    }
}

std::string UiHubService::getEntryIconPath(std::string_view entryId) const {
    try {
        static_cast<void>(entryId);
        return {};
    } catch (...) {
        return {};
    }
}

std::string UiHubService::getFormTitlePrefix(std::string_view formId) const {
    try {
        static_cast<void>(formId);
        return {};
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
        static_cast<void>(ownerMod);
        static_cast<void>(playerXuid);
        static_cast<void>(reopenFn);
    } catch (...) {}
}

bool UiHubService::popAndOpenNav(std::string_view playerXuid) {
    try {
        static_cast<void>(playerXuid);
        return false;
    } catch (...) {
        return false;
    }
}

void UiHubService::clearNav(std::string_view playerXuid) {
    try {
        static_cast<void>(playerXuid);
    } catch (...) {}
}

void UiHubService::unregisterByOwner(std::string_view ownerMod) {
    try {
        static_cast<void>(ownerMod);
    } catch (...) {}
}

} // namespace sks::core
