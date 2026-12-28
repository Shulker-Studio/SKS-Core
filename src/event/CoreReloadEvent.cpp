#include "sks/core/CoreReloadEvent.h"

#include "event/EventRegistration.h"

#include "ll/api/event/Emitter.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/mod/NativeMod.h"

#include <memory>

namespace sks::core {

namespace {

std::unique_ptr<ll::event::EmitterBase> coreReloadEmitterFactory();

class CoreReloadEventEmitter final : public ll::event::Emitter<coreReloadEmitterFactory, CoreReloadEvent> {};

std::unique_ptr<ll::event::EmitterBase> coreReloadEmitterFactory() {
    return std::make_unique<CoreReloadEventEmitter>();
}

} // namespace

void registerCoreReloadEventEmitter() {
    try {
        auto& bus = ll::event::EventBus::getInstance();
        if (!bus.hasEvent(ll::event::getEventId<CoreReloadEvent>)) {
            bus.setEventEmitter<CoreReloadEvent>(coreReloadEmitterFactory, ll::mod::NativeMod::current());
        }
    } catch (...) {}
}

} // namespace sks::core
