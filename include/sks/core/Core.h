#pragma once

#include "sks/core/Macro.h"

namespace sks::core {

class DbService;
class IdentityService;
class UiHubService;
class PlaceholderService;

SKS_CORE_NDAPI DbService&          db();
SKS_CORE_NDAPI IdentityService&    identity();
SKS_CORE_NDAPI UiHubService&       uiHub();
SKS_CORE_NDAPI PlaceholderService& placeholder();

} // namespace sks::core
