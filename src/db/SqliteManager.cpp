#include "db/SqliteManager.h"

#include "mod/SksCore.h"

#include "ll/api/thread/ServerThreadExecutor.h"

#include <sqlite3.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <limits>
#include <utility>

namespace sks::core {

namespace {

constexpr size_t           kMaxDmlBatchSize = 64;
constexpr std::string_view kWritePragmas    = "PRAGMA journal_mode = WAL;"
                                              "PRAGMA synchronous = NORMAL;"
                                              "PRAGMA foreign_keys = ON;"
                                              "PRAGMA busy_timeout = 5000;";
constexpr std::string_view kReadPragmas     = "PRAGMA busy_timeout = 5000;";
constexpr std::string_view kMigrationsDdl   = "CREATE TABLE IF NOT EXISTS sks_core_migrations ("
                                              "module     TEXT    NOT NULL,"
                                              "version    INTEGER NOT NULL,"
                                              "applied_at INTEGER NOT NULL,"
                                              "PRIMARY KEY (module, version)"
                                              ");";
constexpr std::string_view kCorePlayersDdl  = "CREATE TABLE IF NOT EXISTS sks_core_players ("
                                              "xuid       TEXT    PRIMARY KEY,"
                                              "uuid       TEXT    NOT NULL,"
                                              "name       TEXT    NOT NULL,"
                                              "last_seen  INTEGER NOT NULL"
                                              ");"
                                              "CREATE INDEX IF NOT EXISTS idx_sks_core_players_name "
                                              "ON sks_core_players(name COLLATE NOCASE);"
                                              "CREATE INDEX IF NOT EXISTS idx_sks_core_players_uuid "
                                              "ON sks_core_players(uuid);";

struct StmtGuard {
    sqlite3_stmt* stmt = nullptr;
    explicit StmtGuard(sqlite3_stmt* s = nullptr) : stmt(s) {}
    ~StmtGuard() {
        if (stmt != nullptr) {
            sqlite3_finalize(stmt);
        }
    }
    StmtGuard(StmtGuard const&)            = delete;
    StmtGuard& operator=(StmtGuard const&) = delete;
    StmtGuard(StmtGuard&&)                 = delete;
    StmtGuard& operator=(StmtGuard&&)      = delete;
};

std::string pathToUtf8(std::filesystem::path const& path) {
    auto const u8 = path.u8string();
    return std::string{reinterpret_cast<char const*>(u8.data()), u8.size()};
}

std::string getSqliteError(sqlite3* db, char const* fallback) {
    if (db == nullptr) {
        return fallback != nullptr ? std::string{fallback} : std::string{"sqlite error"};
    }
    char const* msg = sqlite3_errmsg(db);
    return msg != nullptr ? std::string{msg} : std::string{fallback != nullptr ? fallback : "sqlite error"};
}

ll::Expected<> execSimpleSql(sqlite3* db, std::string_view sql) {
    std::string sqlStr{sql};
    char*       errMsg = nullptr;
    int const   rc     = sqlite3_exec(db, sqlStr.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::string msg = errMsg != nullptr ? std::string{errMsg} : getSqliteError(db, "sqlite3_exec failed");
        if (errMsg != nullptr) {
            sqlite3_free(errMsg);
        }
        return ll::makeStringError(std::move(msg));
    }
    return {};
}

bool startsWithCaseInsensitive(std::string_view text, std::string_view prefix) {
    if (text.size() < prefix.size()) {
        return false;
    }
    for (size_t i = 0; i < prefix.size(); ++i) {
        auto const c1 = static_cast<unsigned char>(text[i]);
        auto const c2 = static_cast<unsigned char>(prefix[i]);
        if (std::toupper(c1) != std::toupper(c2)) {
            return false;
        }
    }
    return text.size() == prefix.size() || std::isspace(static_cast<unsigned char>(text[prefix.size()])) != 0;
}

bool isBatchableDml(std::string_view sql) {
    size_t pos = 0;
    while (pos < sql.size()) {
        if (std::isspace(static_cast<unsigned char>(sql[pos])) != 0) {
            ++pos;
            continue;
        }
        if (pos + 1 < sql.size() && sql[pos] == '-' && sql[pos + 1] == '-') {
            pos += 2;
            while (pos < sql.size() && sql[pos] != '\n') {
                ++pos;
            }
            continue;
        }
        if (pos + 1 < sql.size() && sql[pos] == '/' && sql[pos + 1] == '*') {
            pos            += 2;
            auto const end  = sql.find("*/", pos);
            if (end == std::string_view::npos) {
                return false;
            }
            pos = end + 2;
            continue;
        }
        break;
    }

    auto const head = sql.substr(pos);
    return startsWithCaseInsensitive(head, "INSERT") || startsWithCaseInsensitive(head, "UPDATE")
        || startsWithCaseInsensitive(head, "DELETE") || startsWithCaseInsensitive(head, "REPLACE");
}

ll::Expected<> bindParams(sqlite3* db, sqlite3_stmt* stmt, std::vector<DbValue> const& params) {
    constexpr auto kMaxInt = static_cast<size_t>(std::numeric_limits<int>::max());
    for (size_t i = 0; i < params.size(); ++i) {
        if (i >= kMaxInt) {
            return ll::makeStringError("Too many SQL bind parameters");
        }
        int const idx = static_cast<int>(i + 1);
        int       rc  = SQLITE_OK;

        std::visit(
            [&](auto const& val) {
                using T = std::decay_t<decltype(val)>;
                if constexpr (std::is_same_v<T, std::monostate>) {
                    rc = sqlite3_bind_null(stmt, idx);
                } else if constexpr (std::is_same_v<T, int64_t>) {
                    rc = sqlite3_bind_int64(stmt, idx, val);
                } else if constexpr (std::is_same_v<T, double>) {
                    rc = sqlite3_bind_double(stmt, idx, val);
                } else if constexpr (std::is_same_v<T, std::string>) {
                    if (val.size() > kMaxInt) {
                        rc = SQLITE_TOOBIG;
                    } else {
                        rc = sqlite3_bind_text(stmt, idx, val.data(), static_cast<int>(val.size()), SQLITE_TRANSIENT);
                    }
                } else if constexpr (std::is_same_v<T, std::vector<uint8_t>>) {
                    if (val.size() > kMaxInt) {
                        rc = SQLITE_TOOBIG;
                    } else if (val.empty()) {
                        rc = sqlite3_bind_blob(stmt, idx, "", 0, SQLITE_STATIC);
                    } else {
                        rc = sqlite3_bind_blob(stmt, idx, val.data(), static_cast<int>(val.size()), SQLITE_TRANSIENT);
                    }
                }
            },
            params[i]
        );

        if (rc != SQLITE_OK) {
            return ll::makeStringError(getSqliteError(db, "sqlite3_bind failed"));
        }
    }
    return {};
}

bool hasTrailingSql(std::string_view sql, char const* tail) {
    if (tail == nullptr) {
        return false;
    }
    char const* const end = sql.data() + sql.size();
    while (tail < end) {
        auto const ch = static_cast<unsigned char>(*tail);
        if (std::isspace(ch) == 0 && ch != ';') {
            return true;
        }
        ++tail;
    }
    return false;
}

ll::Expected<int64_t> runPreparedDml(sqlite3* db, std::string_view sql, std::vector<DbValue> const& params) {
    if (sql.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
        return ll::makeStringError("SQL statement is too large");
    }

    sqlite3_stmt* rawStmt = nullptr;
    char const*   tail    = nullptr;
    int const     prepRc  = sqlite3_prepare_v2(db, sql.data(), static_cast<int>(sql.size()), &rawStmt, &tail);
    StmtGuard     stmt{rawStmt};
    if (prepRc != SQLITE_OK || rawStmt == nullptr) {
        return ll::makeStringError(getSqliteError(db, "sqlite3_prepare_v2 failed"));
    }
    if (hasTrailingSql(sql, tail)) {
        return ll::makeStringError("Multiple SQL statements are not allowed in parameterized execute");
    }

    if (auto bound = bindParams(db, rawStmt, params); !bound) {
        return ll::forwardError(bound.error());
    }

    int stepRc = SQLITE_OK;
    do {
        stepRc = sqlite3_step(rawStmt);
    } while (stepRc == SQLITE_ROW);

    if (stepRc != SQLITE_DONE) {
        return ll::makeStringError(getSqliteError(db, "sqlite3_step failed"));
    }

    return sqlite3_changes64(db);
}

int64_t currentUnixSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

} // namespace

SqliteManager::~SqliteManager() { flushAndStop(); }

ll::Expected<> SqliteManager::open(std::filesystem::path const& dbPath) {
    if (mWriteDb != nullptr || mReadDb != nullptr || mWriterThread.joinable()) {
        return ll::makeStringError("SqliteManager is already open");
    }

    if (dbPath.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(dbPath.parent_path(), ec);
        if (ec) {
            return ll::makeStringError("Failed to create database directory: " + ec.message());
        }
    }

    std::string const utf8Path = pathToUtf8(dbPath);

    sqlite3*  writeDb = nullptr;
    int const writeRc = sqlite3_open_v2(
        utf8Path.c_str(),
        &writeDb,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
        nullptr
    );
    if (writeRc != SQLITE_OK || writeDb == nullptr) {
        std::string msg = "Failed to open write database: " + getSqliteError(writeDb, "sqlite3_open_v2 failed");
        if (writeDb != nullptr) {
            sqlite3_close_v2(writeDb);
        }
        return ll::makeStringError(std::move(msg));
    }

    if (auto res = execSimpleSql(writeDb, kWritePragmas); !res) {
        sqlite3_close_v2(writeDb);
        return ll::makeStringError("Failed to apply write database PRAGMAs: " + res.error().message());
    }

    sqlite3*  readDb = nullptr;
    int const readRc =
        sqlite3_open_v2(utf8Path.c_str(), &readDb, SQLITE_OPEN_READONLY | SQLITE_OPEN_FULLMUTEX, nullptr);
    if (readRc != SQLITE_OK || readDb == nullptr) {
        std::string msg = "Failed to open read database: " + getSqliteError(readDb, "sqlite3_open_v2 failed");
        if (readDb != nullptr) {
            sqlite3_close_v2(readDb);
        }
        sqlite3_close_v2(writeDb);
        return ll::makeStringError(std::move(msg));
    }

    if (auto res = execSimpleSql(readDb, kReadPragmas); !res) {
        sqlite3_close_v2(readDb);
        sqlite3_close_v2(writeDb);
        return ll::makeStringError("Failed to apply read database PRAGMAs: " + res.error().message());
    }

    {
        std::lock_guard readLock{mReadMutex};
        std::lock_guard queueLock{mQueueMutex};
        mWriteDb = writeDb;
        mReadDb  = readDb;
        mStopping.store(false, std::memory_order_release);
        mClosed.store(false, std::memory_order_release);
        mQueue.clear();
    }

    mWriterThread = std::jthread([this] { writerLoop(); });

    if (auto res = exec(kMigrationsDdl); !res) {
        flushAndStop();
        return ll::makeStringError("Failed to create sks_core_migrations: " + res.error().message());
    }

    if (auto res = runMigration("sks_core", 1, kCorePlayersDdl); !res) {
        flushAndStop();
        return ll::makeStringError("Failed to run sks_core v1 migration: " + res.error().message());
    }

    return {};
}

void SqliteManager::flushAndStop() {
    {
        std::lock_guard lock{mQueueMutex};
        mClosed.store(true, std::memory_order_release);
        mStopping.store(true, std::memory_order_release);
    }

    // Clear all pending async callbacks synchronously so no unloaded std::function survives shutdown.
    std::vector<std::weak_ptr<PendingCallback>> allPending;
    {
        std::lock_guard lock{mCallbackMutex};
        for (auto& [owner, slots] : mCallbacksByOwner) {
            static_cast<void>(owner);
            allPending.insert(allPending.end(), slots.begin(), slots.end());
        }
        mCallbacksByOwner.clear();
    }
    for (auto const& weak : allPending) {
        if (auto slot = weak.lock()) {
            std::lock_guard slotLock{slot->mutex};
            slot->canceled.store(true, std::memory_order_release);
            slot->fn = nullptr;
        }
    }

    mQueueCv.notify_all();

    if (mWriterThread.joinable()) {
        mWriterThread.join();
    }

    if (mWriteDb != nullptr) {
        sqlite3_close_v2(mWriteDb);
        mWriteDb = nullptr;
    }

    {
        std::lock_guard readLock{mReadMutex};
        if (mReadDb != nullptr) {
            sqlite3_close_v2(mReadDb);
            mReadDb = nullptr;
        }
    }
}

ll::Expected<> SqliteManager::runMigration(std::string_view module, int32_t version, std::string_view sql) {
    auto promise = std::make_shared<std::promise<ll::Expected<int64_t>>>();
    auto future  = promise->get_future();

    {
        std::lock_guard lock{mQueueMutex};
        if (mClosed.load(std::memory_order_acquire) || mStopping.load(std::memory_order_acquire)) {
            return ll::makeStringError("Database is closed");
        }
        WriteTask task{};
        task.kind        = WriteKind::Migration;
        task.module      = std::string{module};
        task.version     = version;
        task.sql         = std::string{sql};
        task.syncPromise = promise;
        mQueue.push_back(std::move(task));
    }
    mQueueCv.notify_one();

    auto res = future.get();
    if (!res) {
        return ll::forwardError(res.error());
    }
    return {};
}

ll::Expected<> SqliteManager::exec(std::string_view sql) {
    auto promise = std::make_shared<std::promise<ll::Expected<int64_t>>>();
    auto future  = promise->get_future();

    {
        std::lock_guard lock{mQueueMutex};
        if (mClosed.load(std::memory_order_acquire) || mStopping.load(std::memory_order_acquire)) {
            return ll::makeStringError("Database is closed");
        }
        WriteTask task{};
        task.kind        = WriteKind::ExecRaw;
        task.sql         = std::string{sql};
        task.syncPromise = promise;
        mQueue.push_back(std::move(task));
    }
    mQueueCv.notify_one();

    auto res = future.get();
    if (!res) {
        return ll::forwardError(res.error());
    }
    return {};
}

ll::Expected<std::vector<DbRow>> SqliteManager::query(std::string_view sql, std::vector<DbValue> const& params) {
    std::lock_guard lock{mReadMutex};
    if (mClosed.load(std::memory_order_acquire) || mReadDb == nullptr) {
        return ll::makeStringError("Database is closed");
    }

    if (sql.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
        return ll::makeStringError("SQL statement is too large");
    }

    sqlite3_stmt* rawStmt = nullptr;
    char const*   tail    = nullptr;
    int const     prepRc  = sqlite3_prepare_v2(mReadDb, sql.data(), static_cast<int>(sql.size()), &rawStmt, &tail);
    StmtGuard     stmt{rawStmt};
    if (prepRc != SQLITE_OK || rawStmt == nullptr) {
        return ll::makeStringError(getSqliteError(mReadDb, "sqlite3_prepare_v2 failed"));
    }
    if (hasTrailingSql(sql, tail)) {
        return ll::makeStringError("Multiple SQL statements are not allowed in parameterized query");
    }

    if (auto bound = bindParams(mReadDb, rawStmt, params); !bound) {
        return ll::forwardError(bound.error());
    }

    std::vector<DbRow> rows;
    int const          colCount = sqlite3_column_count(rawStmt);

    while (true) {
        int const stepRc = sqlite3_step(rawStmt);
        if (stepRc == SQLITE_DONE) {
            break;
        }
        if (stepRc != SQLITE_ROW) {
            return ll::makeStringError(getSqliteError(mReadDb, "sqlite3_step failed"));
        }

        DbRow row;
        row.reserve(static_cast<size_t>(std::max(colCount, 0)));
        for (int col = 0; col < colCount; ++col) {
            int const type = sqlite3_column_type(rawStmt, col);
            switch (type) {
            case SQLITE_INTEGER:
                row.emplace_back(static_cast<int64_t>(sqlite3_column_int64(rawStmt, col)));
                break;
            case SQLITE_FLOAT:
                row.emplace_back(sqlite3_column_double(rawStmt, col));
                break;
            case SQLITE_TEXT: {
                auto const* text = reinterpret_cast<char const*>(sqlite3_column_text(rawStmt, col));
                int const   len  = sqlite3_column_bytes(rawStmt, col);
                if (text == nullptr || len <= 0) {
                    row.emplace_back(std::string{});
                } else {
                    row.emplace_back(std::string{text, static_cast<size_t>(len)});
                }
                break;
            }
            case SQLITE_BLOB: {
                auto const* blob = static_cast<uint8_t const*>(sqlite3_column_blob(rawStmt, col));
                int const   len  = sqlite3_column_bytes(rawStmt, col);
                if (blob == nullptr || len <= 0) {
                    row.emplace_back(std::vector<uint8_t>{});
                } else {
                    row.emplace_back(std::vector<uint8_t>{blob, blob + len});
                }
                break;
            }
            case SQLITE_NULL:
            default:
                row.emplace_back(std::monostate{});
                break;
            }
        }
        rows.push_back(std::move(row));
    }

    return rows;
}

ll::Expected<int64_t> SqliteManager::execute(std::string_view sql, std::vector<DbValue> const& params) {
    auto promise = std::make_shared<std::promise<ll::Expected<int64_t>>>();
    auto future  = promise->get_future();

    {
        std::lock_guard lock{mQueueMutex};
        if (mClosed.load(std::memory_order_acquire) || mStopping.load(std::memory_order_acquire)) {
            return ll::makeStringError("Database is closed");
        }
        WriteTask task{};
        task.kind        = WriteKind::Dml;
        task.sql         = std::string{sql};
        task.params      = params;
        task.syncPromise = promise;
        mQueue.push_back(std::move(task));
    }
    mQueueCv.notify_one();

    return future.get();
}

ll::Expected<int64_t> SqliteManager::executeTransaction(std::vector<DbStatement> const& stmts) {
    auto promise = std::make_shared<std::promise<ll::Expected<int64_t>>>();
    auto future  = promise->get_future();

    {
        std::lock_guard lock{mQueueMutex};
        if (mClosed.load(std::memory_order_acquire) || mStopping.load(std::memory_order_acquire)) {
            return ll::makeStringError("Database is closed");
        }
        WriteTask task{};
        task.kind        = WriteKind::Transaction;
        task.stmts       = stmts;
        task.syncPromise = promise;
        mQueue.push_back(std::move(task));
    }
    mQueueCv.notify_one();

    return future.get();
}

void SqliteManager::executeAsync(
    std::string_view                                  ownerMod,
    std::string                                       sql,
    std::vector<DbValue>                              params,
    std::function<void(ll::Expected<int64_t> const&)> onDone
) {
    std::lock_guard lock{mQueueMutex};
    if (mClosed.load(std::memory_order_acquire) || mStopping.load(std::memory_order_acquire)) {
        return;
    }

    WriteTask task{};
    task.kind          = WriteKind::Dml;
    task.ownerMod      = std::string{ownerMod};
    task.sql           = std::move(sql);
    task.params        = std::move(params);
    task.asyncCallback = registerCallback(ownerMod, std::move(onDone));
    mQueue.push_back(std::move(task));
    mQueueCv.notify_one();
}

void SqliteManager::executeTransactionAsync(
    std::string_view                                  ownerMod,
    std::vector<DbStatement>                          stmts,
    std::function<void(ll::Expected<int64_t> const&)> onDone
) {
    std::lock_guard lock{mQueueMutex};
    if (mClosed.load(std::memory_order_acquire) || mStopping.load(std::memory_order_acquire)) {
        return;
    }

    WriteTask task{};
    task.kind          = WriteKind::Transaction;
    task.ownerMod      = std::string{ownerMod};
    task.stmts         = std::move(stmts);
    task.asyncCallback = registerCallback(ownerMod, std::move(onDone));
    mQueue.push_back(std::move(task));
    mQueueCv.notify_one();
}

void SqliteManager::cancelByOwner(std::string_view ownerMod) {
    std::vector<std::weak_ptr<PendingCallback>> toCancel;
    {
        std::lock_guard lock{mCallbackMutex};
        auto const      it = mCallbacksByOwner.find(std::string{ownerMod});
        if (it == mCallbacksByOwner.end()) {
            return;
        }
        toCancel = std::move(it->second);
        mCallbacksByOwner.erase(it);
    }

    for (auto const& weak : toCancel) {
        if (auto slot = weak.lock()) {
            std::lock_guard slotLock{slot->mutex};
            slot->canceled.store(true, std::memory_order_release);
            slot->fn = nullptr;
        }
    }
}

std::shared_ptr<SqliteManager::PendingCallback>
SqliteManager::registerCallback(std::string_view ownerMod, std::function<void(ll::Expected<int64_t> const&)> onDone) {
    if (!onDone) {
        return nullptr;
    }

    auto slot = std::make_shared<PendingCallback>();
    slot->fn  = std::move(onDone);

    std::lock_guard lock{mCallbackMutex};
    auto&           vec = mCallbacksByOwner[std::string{ownerMod}];
    std::erase_if(vec, [](std::weak_ptr<PendingCallback> const& w) { return w.expired(); });
    vec.emplace_back(slot);
    return slot;
}

void SqliteManager::dispatchCallback(
    std::string_view                 ownerMod,
    std::shared_ptr<PendingCallback> slot,
    ll::Expected<int64_t>            result
) const {
    if (!slot || slot->canceled.load(std::memory_order_acquire) || mStopping.load(std::memory_order_acquire)) {
        if (!result) {
            try {
                SksCore::getInstance().getSelf().getLogger().warn(
                    "Async SQLite write failed (owner='{}'): {}",
                    ownerMod.empty() ? "<unknown>" : ownerMod,
                    result.error().message()
                );
            } catch (...) {}
        }
        return;
    }

    // ll::Error is move-only; wrap Expected in shared_ptr so the lambda fits std::function<void()>.
    auto sharedResult = std::make_shared<ll::Expected<int64_t>>(std::move(result));
    ll::thread::ServerThreadExecutor::getDefault().execute([slot         = std::move(slot),
                                                            sharedResult = std::move(sharedResult)]() {
        std::function<void(ll::Expected<int64_t> const&)> cb;
        {
            std::lock_guard slotLock{slot->mutex};
            if (slot->canceled.load(std::memory_order_acquire) || !slot->fn) {
                slot->fn = nullptr;
                return;
            }
            cb = std::move(slot->fn);
        }
        try {
            cb(*sharedResult);
        } catch (...) {}
    });
}

void SqliteManager::writerLoop() {
    while (true) {
        std::vector<WriteTask> batch;
        WriteTask              single;
        bool                   isBatch = false;

        {
            std::unique_lock lock{mQueueMutex};
            mQueueCv.wait(lock, [this] { return !mQueue.empty() || mStopping.load(std::memory_order_acquire); });
            if (mQueue.empty() && mStopping.load(std::memory_order_acquire)) {
                break;
            }

            if (mQueue.front().kind == WriteKind::Dml && !mQueue.front().syncPromise
                && isBatchableDml(mQueue.front().sql)) {
                while (!mQueue.empty() && batch.size() < kMaxDmlBatchSize) {
                    auto const& front = mQueue.front();
                    if (front.kind != WriteKind::Dml || front.syncPromise || !isBatchableDml(front.sql)) {
                        break;
                    }
                    batch.push_back(std::move(mQueue.front()));
                    mQueue.pop_front();
                }
                if (batch.size() >= 2) {
                    isBatch = true;
                } else {
                    single = std::move(batch.front());
                    batch.clear();
                }
            } else {
                single = std::move(mQueue.front());
                mQueue.pop_front();
            }
        }

        if (isBatch) {
            executeBatchDml(batch);
        } else {
            executeSingleTask(single);
        }
    }
}

void SqliteManager::executeBatchDml(std::vector<WriteTask>& batch) {
    if (auto beginRes = execSimpleSql(mWriteDb, "BEGIN IMMEDIATE;"); !beginRes) {
        for (auto& task : batch) {
            dispatchCallback(
                task.ownerMod,
                std::move(task.asyncCallback),
                ll::makeStringError(beginRes.error().message())
            );
        }
        return;
    }

    std::vector<ll::Expected<int64_t>> results;
    results.reserve(batch.size());

    for (size_t i = 0; i < batch.size(); ++i) {
        std::string const spName  = "sp_" + std::to_string(i);
        std::string const spBegin = "SAVEPOINT " + spName + ";";
        if (auto spRes = execSimpleSql(mWriteDb, spBegin); !spRes) {
            results.emplace_back(ll::makeStringError(spRes.error().message()));
            continue;
        }

        auto dmlRes = runPreparedDml(mWriteDb, batch[i].sql, batch[i].params);
        if (dmlRes) {
            std::string const spRelease = "RELEASE SAVEPOINT " + spName + ";";
            if (auto relRes = execSimpleSql(mWriteDb, spRelease); !relRes) {
                results.emplace_back(ll::makeStringError(relRes.error().message()));
            } else {
                results.emplace_back(dmlRes.value());
            }
        } else {
            std::string const errMsg     = dmlRes.error().message();
            std::string const spRollback = "ROLLBACK TO SAVEPOINT " + spName + "; RELEASE SAVEPOINT " + spName + ";";
            static_cast<void>(execSimpleSql(mWriteDb, spRollback));
            results.emplace_back(ll::makeStringError(errMsg));
        }
    }

    if (auto commitRes = execSimpleSql(mWriteDb, "COMMIT;"); !commitRes) {
        std::string const commitErr = commitRes.error().message();
        static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
        for (auto& task : batch) {
            dispatchCallback(task.ownerMod, std::move(task.asyncCallback), ll::makeStringError(commitErr));
        }
        return;
    }

    for (size_t i = 0; i < batch.size(); ++i) {
        dispatchCallback(batch[i].ownerMod, std::move(batch[i].asyncCallback), std::move(results[i]));
    }
}

void SqliteManager::executeSingleTask(WriteTask& task) {
    ll::Expected<int64_t> result = ll::makeStringError("Unknown write task");

    switch (task.kind) {
    case WriteKind::ExecRaw:
        result = runRawExec(task.sql);
        break;
    case WriteKind::Dml:
        result = runSingleDml(task.sql, task.params);
        break;
    case WriteKind::Transaction:
        result = runTransaction(task.stmts);
        break;
    case WriteKind::Migration:
        result = runMigrationImpl(task.module, task.version, task.sql);
        break;
    }

    if (task.syncPromise) {
        task.syncPromise->set_value(std::move(result));
    } else {
        dispatchCallback(task.ownerMod, std::move(task.asyncCallback), std::move(result));
    }
}

ll::Expected<int64_t> SqliteManager::runRawExec(std::string_view sql) {
    if (auto res = execSimpleSql(mWriteDb, sql); !res) {
        return ll::forwardError(res.error());
    }
    return 0;
}

ll::Expected<int64_t> SqliteManager::runSingleDml(std::string_view sql, std::vector<DbValue> const& params) {
    return runPreparedDml(mWriteDb, sql, params);
}

ll::Expected<int64_t> SqliteManager::runTransaction(std::vector<DbStatement> const& stmts) {
    if (auto beginRes = execSimpleSql(mWriteDb, "BEGIN IMMEDIATE;"); !beginRes) {
        return ll::forwardError(beginRes.error());
    }

    int64_t totalChanges = 0;
    for (auto const& stmt : stmts) {
        auto res = runPreparedDml(mWriteDb, stmt.sql, stmt.params);
        if (!res) {
            std::string const errMsg = res.error().message();
            static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
            return ll::makeStringError(errMsg);
        }
        totalChanges += res.value();
    }

    if (auto commitRes = execSimpleSql(mWriteDb, "COMMIT;"); !commitRes) {
        std::string const errMsg = commitRes.error().message();
        static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
        return ll::makeStringError(errMsg);
    }

    return totalChanges;
}

ll::Expected<int64_t> SqliteManager::runMigrationImpl(std::string_view module, int32_t version, std::string_view sql) {
    if (auto beginRes = execSimpleSql(mWriteDb, "BEGIN IMMEDIATE;"); !beginRes) {
        return ll::forwardError(beginRes.error());
    }

    bool alreadyApplied = false;
    {
        constexpr std::string_view kCheckSql =
            "SELECT 1 FROM sks_core_migrations WHERE module = ?1 AND version = ?2 LIMIT 1;";
        sqlite3_stmt* rawStmt = nullptr;
        int const     prepRc =
            sqlite3_prepare_v2(mWriteDb, kCheckSql.data(), static_cast<int>(kCheckSql.size()), &rawStmt, nullptr);
        StmtGuard stmt{rawStmt};
        if (prepRc != SQLITE_OK || rawStmt == nullptr) {
            std::string const errMsg = getSqliteError(mWriteDb, "Failed to prepare migration check");
            static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
            return ll::makeStringError(errMsg);
        }

        std::vector<DbValue> params;
        params.emplace_back(std::string{module});
        params.emplace_back(static_cast<int64_t>(version));
        if (auto bound = bindParams(mWriteDb, rawStmt, params); !bound) {
            std::string const errMsg = bound.error().message();
            static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
            return ll::makeStringError(errMsg);
        }

        int const stepRc = sqlite3_step(rawStmt);
        if (stepRc == SQLITE_ROW) {
            alreadyApplied = true;
        } else if (stepRc != SQLITE_DONE) {
            std::string const errMsg = getSqliteError(mWriteDb, "Failed to check migration state");
            static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
            return ll::makeStringError(errMsg);
        }
    }

    if (alreadyApplied) {
        if (auto commitRes = execSimpleSql(mWriteDb, "COMMIT;"); !commitRes) {
            std::string const errMsg = commitRes.error().message();
            static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
            return ll::makeStringError(errMsg);
        }
        return 0;
    }

    if (auto execRes = execSimpleSql(mWriteDb, sql); !execRes) {
        std::string const errMsg = execRes.error().message();
        static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
        return ll::makeStringError(errMsg);
    }

    {
        constexpr std::string_view kInsertSql =
            "INSERT INTO sks_core_migrations (module, version, applied_at) VALUES (?1, ?2, ?3);";
        std::vector<DbValue> params;
        params.emplace_back(std::string{module});
        params.emplace_back(static_cast<int64_t>(version));
        params.emplace_back(currentUnixSeconds());
        if (auto insRes = runPreparedDml(mWriteDb, kInsertSql, params); !insRes) {
            std::string const errMsg = insRes.error().message();
            static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
            return ll::makeStringError(errMsg);
        }
    }

    if (auto commitRes = execSimpleSql(mWriteDb, "COMMIT;"); !commitRes) {
        std::string const errMsg = commitRes.error().message();
        static_cast<void>(execSimpleSql(mWriteDb, "ROLLBACK;"));
        return ll::makeStringError(errMsg);
    }

    return 1;
}

} // namespace sks::core
