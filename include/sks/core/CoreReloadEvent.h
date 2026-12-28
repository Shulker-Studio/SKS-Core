#pragma once

#include "sks/core/Macro.h"

#include "ll/api/event/Event.h"

namespace sks::core {

class SKS_CORE_API CoreReloadEvent final : public ll::event::Event {
public:
    CoreReloadEvent() = default;
};

} // namespace sks::core
