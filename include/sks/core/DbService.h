#pragma once

#include "sks/core/Macro.h"
#include "sks/core/Types.h"

#include "ll/api/Expected.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace sks::core {

class SksCore;

class DbService {
    struct Impl;
    std::unique_ptr<Impl> mImpl;

    DbService();
    ~DbService();
    friend class SksCore;

    ll::Expected<> open(std::string_view dbPathUtf8);
    void           flushAndStop();

public:
    SKS_DISABLE_COPY_AND_MOVE(DbService);

    SKS_CORE_API ll::Expected<> runMigration(std::string_view module, int32_t version, std::string_view sql);
    SKS_CORE_API ll::Expected<> exec(std::string_view sql);

    SKS_CORE_NDAPI ll::Expected<std::vector<DbRow>>
                   query(std::string_view sql, std::vector<DbValue> const& params = {});

    SKS_CORE_API ll::Expected<int64_t> execute(std::string_view sql, std::vector<DbValue> const& params = {});

    // 原子参数化多语句事务（例如 SKS-Teams 成对写入/删除盟友）
    SKS_CORE_API ll::Expected<int64_t> executeTransaction(std::vector<DbStatement> const& stmts);

    SKS_CORE_API void executeAsync(
        std::string_view                                  ownerMod,
        std::string                                       sql,
        std::vector<DbValue>                              params = {},
        std::function<void(ll::Expected<int64_t> const&)> onDone = {}
    );

    SKS_CORE_API void executeTransactionAsync(
        std::string_view                                  ownerMod,
        std::vector<DbStatement>                          stmts,
        std::function<void(ll::Expected<int64_t> const&)> onDone = {}
    );

    // 子插件 disable() 必调：取消尚未执行的 onDone 回调（SQL 写入仍安全落盘）
    SKS_CORE_API void cancelByOwner(std::string_view ownerMod);
};

} // namespace sks::core
