#include "sks/core/DbService.h"

#include "db/SqliteManager.h"

#include <filesystem>
#include <string>

namespace sks::core {

struct DbService::Impl {
    SqliteManager manager;
};

DbService::DbService() : mImpl(std::make_unique<Impl>()) {}

DbService::~DbService() = default;

ll::Expected<> DbService::open(std::string_view dbPathUtf8) {
    try {
        std::u8string u8;
        u8.reserve(dbPathUtf8.size());
        for (char const c : dbPathUtf8) {
            u8.push_back(static_cast<char8_t>(c));
        }
        return mImpl->manager.open(std::filesystem::path{u8});
    } catch (...) {
        return ll::makeExceptionError();
    }
}

void DbService::flushAndStop() {
    try {
        mImpl->manager.flushAndStop();
    } catch (...) {}
}

ll::Expected<> DbService::runMigration(std::string_view module, int32_t version, std::string_view sql) {
    try {
        return mImpl->manager.runMigration(module, version, sql);
    } catch (...) {
        return ll::makeExceptionError();
    }
}

ll::Expected<> DbService::exec(std::string_view sql) {
    try {
        return mImpl->manager.exec(sql);
    } catch (...) {
        return ll::makeExceptionError();
    }
}

ll::Expected<std::vector<DbRow>> DbService::query(std::string_view sql, std::vector<DbValue> const& params) {
    try {
        return mImpl->manager.query(sql, params);
    } catch (...) {
        return ll::makeExceptionError();
    }
}

ll::Expected<int64_t> DbService::execute(std::string_view sql, std::vector<DbValue> const& params) {
    try {
        return mImpl->manager.execute(sql, params);
    } catch (...) {
        return ll::makeExceptionError();
    }
}

ll::Expected<int64_t> DbService::executeTransaction(std::vector<DbStatement> const& stmts) {
    try {
        return mImpl->manager.executeTransaction(stmts);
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
        mImpl->manager.executeAsync(ownerMod, std::move(sql), std::move(params), std::move(onDone));
    } catch (...) {}
}

void DbService::executeTransactionAsync(
    std::string_view                                  ownerMod,
    std::vector<DbStatement>                          stmts,
    std::function<void(ll::Expected<int64_t> const&)> onDone
) {
    try {
        mImpl->manager.executeTransactionAsync(ownerMod, std::move(stmts), std::move(onDone));
    } catch (...) {}
}

void DbService::cancelByOwner(std::string_view ownerMod) {
    try {
        mImpl->manager.cancelByOwner(ownerMod);
    } catch (...) {}
}

} // namespace sks::core
