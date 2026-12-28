#pragma once

#include "sks/core/Macro.h"
#include "sks/core/Types.h"

#include "ll/api/Expected.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

struct sqlite3;

namespace sks::core {

class SqliteManager {
public:
    SqliteManager() = default;
    ~SqliteManager();
    SKS_DISABLE_COPY_AND_MOVE(SqliteManager);

    ll::Expected<> open(std::filesystem::path const& dbPath);
    void           flushAndStop();

    ll::Expected<> runMigration(std::string_view module, int32_t version, std::string_view sql);
    ll::Expected<> exec(std::string_view sql);

    [[nodiscard]] ll::Expected<std::vector<DbRow>> query(std::string_view sql, std::vector<DbValue> const& params = {});

    ll::Expected<int64_t> execute(std::string_view sql, std::vector<DbValue> const& params = {});
    ll::Expected<int64_t> executeTransaction(std::vector<DbStatement> const& stmts);

    void executeAsync(
        std::string_view                                  ownerMod,
        std::string                                       sql,
        std::vector<DbValue>                              params = {},
        std::function<void(ll::Expected<int64_t> const&)> onDone = {}
    );

    void executeTransactionAsync(
        std::string_view                                  ownerMod,
        std::vector<DbStatement>                          stmts,
        std::function<void(ll::Expected<int64_t> const&)> onDone = {}
    );

    void cancelByOwner(std::string_view ownerMod);

private:
    struct PendingCallback {
        std::mutex                                        mutex;
        std::atomic_bool                                  canceled{false};
        std::function<void(ll::Expected<int64_t> const&)> fn;
    };

    enum class WriteKind {
        ExecRaw,
        Dml,
        Transaction,
        Migration,
    };

    struct WriteTask {
        WriteKind                                            kind = WriteKind::Dml;
        std::string                                          ownerMod;
        std::string                                          sql;
        std::vector<DbValue>                                 params;
        std::vector<DbStatement>                             stmts;
        std::string                                          module;
        int32_t                                              version = 0;
        std::shared_ptr<std::promise<ll::Expected<int64_t>>> syncPromise;
        std::shared_ptr<PendingCallback>                     asyncCallback;
    };

    std::shared_ptr<PendingCallback>
         registerCallback(std::string_view ownerMod, std::function<void(ll::Expected<int64_t> const&)> onDone);
    void dispatchCallback(
        std::string_view                 ownerMod,
        std::shared_ptr<PendingCallback> slot,
        ll::Expected<int64_t>            result
    ) const;

    void                  writerLoop();
    void                  executeBatchDml(std::vector<WriteTask>& batch);
    void                  executeSingleTask(WriteTask& task);
    ll::Expected<int64_t> runRawExec(std::string_view sql);
    ll::Expected<int64_t> runSingleDml(std::string_view sql, std::vector<DbValue> const& params);
    ll::Expected<int64_t> runTransaction(std::vector<DbStatement> const& stmts);
    ll::Expected<int64_t> runMigrationImpl(std::string_view module, int32_t version, std::string_view sql);

    sqlite3*         mWriteDb = nullptr;
    sqlite3*         mReadDb  = nullptr;
    std::mutex       mReadMutex;
    std::atomic_bool mStopping{false};
    std::atomic_bool mClosed{true};

    std::mutex              mQueueMutex;
    std::condition_variable mQueueCv;
    std::deque<WriteTask>   mQueue;
    std::jthread            mWriterThread;

    std::mutex                                                                   mCallbackMutex;
    std::unordered_map<std::string, std::vector<std::weak_ptr<PendingCallback>>> mCallbacksByOwner;
};

} // namespace sks::core
