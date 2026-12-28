#pragma once

#include "sks/core/Macro.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace sks::core {

class SksCore;

class IdentityService {
    struct Impl;
    std::unique_ptr<Impl> mImpl;

    IdentityService();
    ~IdentityService();
    friend class SksCore;

public:
    SKS_DISABLE_COPY_AND_MOVE(IdentityService);

    SKS_CORE_NDAPI std::optional<std::string> resolveXuidByName(std::string_view name) const;
    SKS_CORE_NDAPI std::optional<std::string> resolveNameByXuid(std::string_view xuid) const;
    SKS_CORE_NDAPI std::optional<std::string> resolveUuidByXuid(std::string_view xuid) const;
    SKS_CORE_API void upsertPlayer(std::string_view xuid, std::string_view uuid, std::string_view name);
};

} // namespace sks::core
