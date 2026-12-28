#include "sks/core/DbService.h"

namespace sks::core {

struct DbService::Impl {};

DbService::DbService() : mImpl(std::make_unique<Impl>()) {}

DbService::~DbService() = default;

ll::Expected<> DbService::runMigration(std::string_view module, int32_t version, std::string_view sql) {
    try {
        static_cast<void>(module);
        static_cast<void>(version);
        static_cast<void>(sql);
        return ll::makeStringError("DbService is not initialized yet");
    } catch (...) {
        return ll::makeExceptionError();
    }
}

ll::Expected<> DbService::exec(std::string_view sql) {
    try {
        static_cast<void>(sql);
        return ll::makeStringError("DbService is not initialized yet");
    } catch (...) {
        return ll::makeExceptionError();
    }
}

ll::Expected<std::vector<DbRow>> DbService::query(std::string_view sql, std::vector<DbValue> const& params) {
    try {
        static_cast<void>(sql);
        static_cast<void>(params);
        return ll::makeStringError("DbService is not initialized yet");
    } catch (...) {
        return ll::makeExceptionError();
    }
}

ll::Expected<int64_t> DbService::execute(std::string_view sql, std::vector<DbValue> const& params) {
    try {
        static_cast<void>(sql);
        static_cast<void>(params);
        return ll::makeStringError("DbService is not initialized yet");
    } catch (...) {
        return ll::makeExceptionError();
    }
}

ll::Expected<int64_t> DbService::executeTransaction(std::vector<DbStatement> const& stmts) {
    try {
        static_cast<void>(stmts);
        return ll::makeStringError("DbService is not initialized yet");
    } catch (...) {
        return ll::makeExceptionError();
    }
}

void DbService::executeAsync(
    std::string_view                                  ownerMod,
    std::string                                       sql,
    std::vector<DbValue>                              params,
    std::function<void(ll::Expected<int64_t> const&)> onDone
) {
    try {
        static_cast<void>(ownerMod);
        static_cast<void>(sql);
        static_cast<void>(params);
        static_cast<void>(onDone);
    } catch (...) {}
}

void DbService::executeTransactionAsync(
    std::string_view                                  ownerMod,
    std::vector<DbStatement>                          stmts,
    std::function<void(ll::Expected<int64_t> const&)> onDone
) {
    try {
        static_cast<void>(ownerMod);
        static_cast<void>(stmts);
        static_cast<void>(onDone);
    } catch (...) {}
}

void DbService::cancelByOwner(std::string_view ownerMod) {
    try {
        static_cast<void>(ownerMod);
    } catch (...) {}
}

} // namespace sks::core
