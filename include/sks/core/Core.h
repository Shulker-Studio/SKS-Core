#pragma once

#include "sks/core/Macro.h"

namespace sks::core {

class DbService;
class IdentityService;
class UiHubService;

SKS_CORE_NDAPI DbService&       db();
SKS_CORE_NDAPI IdentityService& identity();
SKS_CORE_NDAPI UiHubService&    uiHub();

} // namespace sks::core
