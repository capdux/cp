// Origin: Pure-CP Stdlib (Cross-Platform Zstd Warm Pool & Dual-Mode Agent Session Store) | Created: 2026-12-16
// Ultra-low-memory cross-platform Zstd warm memory pool and dual-mode storage abstraction
// for AI Agent session hibernation:
//   - `ZstdWarmPool`: 100% pure-CP RFC 8878 Zstandard user-space warm pool (Linux / macOS / Windows,
//     no kernel zram required) compressing idle/LLM-waiting agent sessions 4x-8x smaller in heap
//   - `LocalSqliteSessionStore`: zero-setup standalone local persistence over `cap:sqlite`
//     using table `agent_sessions(session_id TEXT PRIMARY KEY, updated_at INTEGER, raw_len INTEGER, blob BLOB)`
//   - `ExternalStoreHooks`: zero-`anyopaque` (`userdata: usize`) callback bridge for Capdux
//     `Actor` / `WebActor` (`_.kv.put` / `_.kv.get` / `{sleep, state}` / 3-node `ha_repl`)

import std from "std";
import { ManagedVec } from "cap:col";
import {
    zstdCompressWithLevel,
    zstdCompressWithDict,
    zstdDecompress,
    zstdDecompressWithDict,
} from "cap:pack";
import { Database } from "cap:sqlite";

// ============================================================================
// 1. Constants, Errors & Storage Mode Enum
// ============================================================================

/// Default Zstd warm-pool compression level (1..=6 configurable; default 3 balanced).
pub const WARM_POOL_DEFAULT_LEVEL: i32 = 3;

/// Default maximum decompressed session size (16 MiB) to guard against malformed frames.
pub const WARM_POOL_DEFAULT_MAX_DECOMPRESSED: usize = 16 * 1024 * 1024;

/// Explicit error variants for compressed agent session storage.
pub err CompressedStoreError {
    OutOfMemory,
    CompressFailed,
    DecompressFailed,
    PayloadTooLarge,
    SqliteError,
    ExternalHookMissing,
    ExternalHookFailed,
    NotFound,
    InvalidSessionId,
}

/// Dual-mode (plus pure warm-memory) storage backend selector for `AgentRuntime`.
pub enum SessionStorageMode {
    LocalSqlite,
    CapduxActorCallback,
    InMemoryZstdWarm,
}

/// Metadata summary for a persisted compressed session blob.
pub struct SessionBlobMeta {
    updated_at: i64 = 0;
    raw_len: usize = 0;
    compressed_len: usize = 0;
}

// ============================================================================
// 2. Cross-Platform User-Space Zstd Warm Memory Pool
// ============================================================================

/// Single compressed session entry held in the user-space Zstd warm pool.
pub struct WarmPoolEntry {
    session_id: []u8 = "",
    compressed_blob: []u8 = "",
    raw_len: usize = 0,
    updated_at: i64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.session_id.len > 0) {
            unsafe {
                alloc.free(_.session_id);
            }
            _.session_id = "";
        }
        if (_.compressed_blob.len > 0) {
            unsafe {
                alloc.free(_.compressed_blob);
            }
            _.compressed_blob = "";
        }
        _.raw_len = 0;
        _.updated_at = 0;
    }
}

/// Cross-platform user-space Zstd warm memory pool (identical on Linux, macOS, and Windows).
/// Keeps idle or LLM-waiting agent sessions Zstd-compressed in heap instead of live structs,
/// while tracking cumulative raw vs compressed byte ratios.
pub struct ZstdWarmPool {
    compression_level: i32 = WARM_POOL_DEFAULT_LEVEL,
    write_checksum: bool = true,
    max_decompressed_bytes: usize = WARM_POOL_DEFAULT_MAX_DECOMPRESSED,
    /// Optional shared read-only Zstd dictionary (Raw Content or Formatted `0xEC30A437`), non-owning.
    dict: []const u8 = "",
    raw_bytes_total: u64 = 0,
    compressed_bytes_total: u64 = 0,
    compress_ops: u64 = 0,
    decompress_ops: u64 = 0,
    warm_raw_bytes: u64 = 0,
    warm_compressed_bytes: u64 = 0,
    entries: ManagedVec<WarmPoolEntry>? = null,

    /// Creates a new `ZstdWarmPool` with compression level clamped to `1..=6`.
    pub static fn init(level: i32 = WARM_POOL_DEFAULT_LEVEL): ZstdWarmPool {
        return ZstdWarmPool.initWithDict(level, "");
    }

    /// Creates a new `ZstdWarmPool` with compression level (`1..=6`, clamped) and
    /// an optional shared read-only Zstd dictionary (`dict`, non-owning).
    pub static fn initWithDict(
        level: i32 = WARM_POOL_DEFAULT_LEVEL,
        dict: []const u8 = "",
    ): ZstdWarmPool {
        let clamped: i32 = level;
        if (clamped < 1) {
            clamped = 1;
        } else if (clamped > 6) {
            clamped = 6;
        }
        return ZstdWarmPool {
            compression_level: clamped,
            write_checksum: true,
            max_decompressed_bytes: WARM_POOL_DEFAULT_MAX_DECOMPRESSED,
            dict: dict,
            raw_bytes_total: 0,
            compressed_bytes_total: 0,
            compress_ops: 0,
            decompress_ops: 0,
            warm_raw_bytes: 0,
            warm_compressed_bytes: 0,
            entries: null,
        };
    }

    /// Attaches or replaces the shared read-only Zstd dictionary slice (non-owning).
    pub fn setSharedDict(*_, dict: []const u8) {
        _.dict = dict;
    }

    /// Compresses raw serialized agent session bytes into a compact RFC 8878 Zstd heap slice.
    /// Uses `_.compression_level` (`1..=6`) and `_.dict` when configured.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn compressSession(
        *_,
        alloc: std.mem.Allocator,
        raw: []const u8,
    ): []u8 ! CompressedStoreError {
        const compressed: []u8 = if (_.dict.len > 0)
            (zstdCompressWithDict(alloc, raw, _.dict, _.compression_level, _.write_checksum) catch {
                return CompressedStoreError.CompressFailed;
            })
        else
            (zstdCompressWithLevel(alloc, raw, _.compression_level, _.write_checksum) catch {
                return CompressedStoreError.CompressFailed;
            });
        _.raw_bytes_total += @as(u64, @intCast(raw.len));
        _.compressed_bytes_total += @as(u64, @intCast(compressed.len));
        _.compress_ops += 1;
        return compressed;
    }

    /// Decompresses a Zstd-compressed session blob back into raw serialized bytes.
    /// Uses `_.dict` when configured. Caller owns the returned slice (`alloc.free`).
    pub fn decompressSession(
        *_,
        alloc: std.mem.Allocator,
        compressed: []const u8,
    ): []u8 ! CompressedStoreError {
        if (compressed.len == 0) {
            return CompressedStoreError.DecompressFailed;
        }
        const raw: []u8 = if (_.dict.len > 0)
            (zstdDecompressWithDict(alloc, compressed, _.dict, _.max_decompressed_bytes) catch {
                return CompressedStoreError.DecompressFailed;
            })
        else
            (zstdDecompress(alloc, compressed, _.max_decompressed_bytes) catch {
                return CompressedStoreError.DecompressFailed;
            });
        _.decompress_ops += 1;
        return raw;
    }

    /// Returns compressed-to-raw percentage (`0..=100+`; e.g., `20` means 5x smaller).
    /// Returns `100` if no bytes have been compressed yet.
    pub fn ratioPct(): u32 {
        if (_.raw_bytes_total == 0) {
            return 100;
        }
        const pct: u64 = (_.compressed_bytes_total * 100) / _.raw_bytes_total;
        if (pct > 0xFFFFFFFF) {
            return 0xFFFFFFFF;
        }
        return @as(u32, @intCast(pct));
    }

    /// Returns total cumulative bytes saved across all `compressSession` calls.
    pub fn savedBytes(): u64 {
        if (_.raw_bytes_total > _.compressed_bytes_total) {
            return _.raw_bytes_total - _.compressed_bytes_total;
        }
        return 0;
    }

    /// Resets cumulative compression counters without evicting cached warm entries.
    pub fn resetStats(*_) {
        _.raw_bytes_total = 0;
        _.compressed_bytes_total = 0;
        _.compress_ops = 0;
        _.decompress_ops = 0;
    }

    fn findIndex(session_id: []const u8): usize? {
        if (entries := _.entries) {
            let i: usize = 0;
            while (i < entries.items.len) : (i += 1) {
                if (std.mem.eql(u8, entries.items[i].session_id, session_id)) {
                    return i;
                }
            }
        }
        return null;
    }

    /// Stores an already-compressed session blob in the warm pool (deep-copying into pool ownership).
    pub fn putCompressed(
        *_,
        alloc: std.mem.Allocator,
        session_id: []const u8,
        compressed: []const u8,
        raw_len: usize,
        updated_at: i64,
    ): void ! CompressedStoreError {
        if (session_id.len == 0) {
            return CompressedStoreError.InvalidSessionId;
        }
        if (_.entries == null) {
            _.entries = ManagedVec<WarmPoolEntry>.init(alloc);
        }

        const blob_copy: []u8 = unsafe { alloc.alloc(u8, compressed.len) } catch {
            return CompressedStoreError.OutOfMemory;
        };
        if (compressed.len > 0) {
            @memcpy(blob_copy, compressed);
        }

        if (idx := _.findIndex(session_id)) {
            const old_raw: u64 = @as(u64, @intCast(_.entries.?.items[idx].raw_len));
            const old_comp: u64 = @as(u64, @intCast(_.entries.?.items[idx].compressed_blob.len));
            if (_.warm_raw_bytes >= old_raw) {
                _.warm_raw_bytes -= old_raw;
            } else {
                _.warm_raw_bytes = 0;
            }
            if (_.warm_compressed_bytes >= old_comp) {
                _.warm_compressed_bytes -= old_comp;
            } else {
                _.warm_compressed_bytes = 0;
            }
            if (_.entries.?.items[idx].compressed_blob.len > 0) {
                unsafe {
                    alloc.free(_.entries.?.items[idx].compressed_blob);
                }
            }
            _.entries.?.items[idx].compressed_blob = blob_copy;
            _.entries.?.items[idx].raw_len = raw_len;
            _.entries.?.items[idx].updated_at = updated_at;
            _.warm_raw_bytes += @as(u64, @intCast(raw_len));
            _.warm_compressed_bytes += @as(u64, @intCast(blob_copy.len));
            return;
        }

        const sid_copy: []u8 = unsafe { alloc.alloc(u8, session_id.len) } catch {
            unsafe {
                alloc.free(blob_copy);
            }
            return CompressedStoreError.OutOfMemory;
        };
        @memcpy(sid_copy, session_id);

        _.entries.?.push(WarmPoolEntry {
            session_id: sid_copy,
            compressed_blob: blob_copy,
            raw_len: raw_len,
            updated_at: updated_at,
        }) catch {
            unsafe {
                alloc.free(sid_copy);
                alloc.free(blob_copy);
            }
            return CompressedStoreError.OutOfMemory;
        };
        _.warm_raw_bytes += @as(u64, @intCast(raw_len));
        _.warm_compressed_bytes += @as(u64, @intCast(blob_copy.len));
    }

    /// Compresses `raw` via `compressSession` and stores it under `session_id` in the warm pool.
    pub fn put(
        *_,
        alloc: std.mem.Allocator,
        session_id: []const u8,
        raw: []const u8,
        updated_at: i64,
    ): usize ! CompressedStoreError {
        if (session_id.len == 0) {
            return CompressedStoreError.InvalidSessionId;
        }
        const compressed = _.compressSession(alloc, raw)?;
        defer {
            unsafe {
                alloc.free(compressed);
            }
        }
        _.putCompressed(alloc, session_id, compressed, raw.len, updated_at)?;
        return compressed.len;
    }

    /// Returns a zero-copy read-only view of the compressed blob in the warm pool, or `null`.
    pub fn getCompressed(session_id: []const u8): ([]const u8)? {
        if (idx := _.findIndex(session_id)) {
            return _.entries.?.items[idx].compressed_blob;
        }
        return null;
    }

    /// Fetches and decompresses `session_id` from the warm pool, returning a caller-owned slice or `null`.
    pub fn get(
        *_,
        alloc: std.mem.Allocator,
        session_id: []const u8,
    ): ([]u8)? ! CompressedStoreError {
        if (idx := _.findIndex(session_id)) {
            const blob = _.entries.?.items[idx].compressed_blob;
            const raw = _.decompressSession(alloc, blob)?;
            return raw;
        }
        return null;
    }

    /// Returns `true` if `session_id` currently resides in the warm pool.
    pub fn contains(session_id: []const u8): bool {
        return _.findIndex(session_id) != null;
    }

    /// Returns the number of compressed sessions currently held in the warm pool.
    pub fn count(): usize {
        if (entries := _.entries) {
            return entries.items.len;
        }
        return 0;
    }

    /// Removes and frees `session_id` from the warm pool. Returns `true` if removed.
    pub fn remove(*_, alloc: std.mem.Allocator, session_id: []const u8): bool {
        if (idx := _.findIndex(session_id)) {
            const old_raw: u64 = @as(u64, @intCast(_.entries.?.items[idx].raw_len));
            const old_comp: u64 = @as(u64, @intCast(_.entries.?.items[idx].compressed_blob.len));
            if (_.warm_raw_bytes >= old_raw) {
                _.warm_raw_bytes -= old_raw;
            } else {
                _.warm_raw_bytes = 0;
            }
            if (_.warm_compressed_bytes >= old_comp) {
                _.warm_compressed_bytes -= old_comp;
            } else {
                _.warm_compressed_bytes = 0;
            }
            _.entries.?.items[idx].deinit(alloc);
            * = _.entries.?.swapRemove(idx);
            return true;
        }
        return false;
    }

    /// Releases all warm-pool session buffers and backing storage.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entries != null) {
            let i: usize = 0;
            while (i < _.entries.?.items.len) : (i += 1) {
                _.entries.?.items[i].deinit(alloc);
            }
            _.entries.?.deinit();
            _.entries = null;
        }
        _.warm_raw_bytes = 0;
        _.warm_compressed_bytes = 0;
    }
}

// ============================================================================
// 3. Mode A: Local Standalone SQLite Session Store (`cap:sqlite`)
// ============================================================================

const AGENT_SESSIONS_DDL: string =
    "CREATE TABLE IF NOT EXISTS agent_sessions (session_id TEXT PRIMARY KEY, updated_at INTEGER NOT NULL, raw_len INTEGER NOT NULL, blob BLOB NOT NULL);";

const SQL_UPSERT_SESSION: string =
    "INSERT OR REPLACE INTO agent_sessions (session_id, updated_at, raw_len, blob) VALUES (?1, ?2, ?3, ?4);";

const SQL_SELECT_BLOB: string =
    "SELECT blob FROM agent_sessions WHERE session_id = ?1;";

const SQL_SELECT_META: string =
    "SELECT updated_at, raw_len, length(blob) FROM agent_sessions WHERE session_id = ?1;";

const SQL_DELETE_SESSION: string =
    "DELETE FROM agent_sessions WHERE session_id = ?1;";

const SQL_COUNT_SESSIONS: string =
    "SELECT COUNT(*) FROM agent_sessions;";

/// Standalone local SQLite store for persisting Zstd-compressed agent sessions
/// without requiring Capdux or external databases.
pub struct LocalSqliteSessionStore {
    db: Database,
    is_open: bool = false,

    /// Opens (or creates) a local SQLite database at `path`, enables WAL mode,
    /// and ensures the `agent_sessions` table exists.
    pub static fn open(path: []const u8): LocalSqliteSessionStore ! CompressedStoreError {
        let file_db = Database.openDefault(path) catch {
            return CompressedStoreError.SqliteError;
        };
        file_db.busyTimeout(5000) catch {};
        file_db.enableWal() catch {};
        file_db.exec(AGENT_SESSIONS_DDL) catch {
            file_db.close();
            return CompressedStoreError.SqliteError;
        };
        return LocalSqliteSessionStore {
            db: move file_db,
            is_open: true,
        };
    }

    /// Opens an in-memory SQLite database (`:memory:`) with the `agent_sessions` table.
    pub static fn openMemory(): LocalSqliteSessionStore ! CompressedStoreError {
        let mem_db = Database.openMemory() catch {
            return CompressedStoreError.SqliteError;
        };
        mem_db.exec(AGENT_SESSIONS_DDL) catch {
            mem_db.close();
            return CompressedStoreError.SqliteError;
        };
        return LocalSqliteSessionStore {
            db: move mem_db,
            is_open: true,
        };
    }

    /// Inserts or replaces a Zstd-compressed session blob in `agent_sessions`.
    pub fn putBlob(
        *_,
        session_id: []const u8,
        updated_at: i64,
        raw_len: usize,
        blob: []const u8,
    ): void ! CompressedStoreError {
        if (!_.is_open) return CompressedStoreError.SqliteError;
        if (session_id.len == 0) return CompressedStoreError.InvalidSessionId;

        let stmt = _.db.query(SQL_UPSERT_SESSION) catch {
            return CompressedStoreError.SqliteError;
        };
        defer stmt.close();

        stmt.bindText(1, session_id) catch return CompressedStoreError.SqliteError;
        stmt.bindInt(2, updated_at) catch return CompressedStoreError.SqliteError;
        stmt.bindInt(3, @as(i64, @intCast(raw_len))) catch return CompressedStoreError.SqliteError;
        stmt.bindBlob(4, blob) catch return CompressedStoreError.SqliteError;
        stmt.run() catch return CompressedStoreError.SqliteError;
    }

    /// Reads a Zstd-compressed session blob by `session_id` into a caller-owned slice,
    /// or returns `null` if not found.
    pub fn getBlob(
        *_,
        alloc: std.mem.Allocator,
        session_id: []const u8,
    ): ([]u8)? ! CompressedStoreError {
        if (!_.is_open) return CompressedStoreError.SqliteError;
        if (session_id.len == 0) return CompressedStoreError.InvalidSessionId;

        let stmt = _.db.query(SQL_SELECT_BLOB) catch {
            return CompressedStoreError.SqliteError;
        };
        defer stmt.close();

        stmt.bindText(1, session_id) catch return CompressedStoreError.SqliteError;
        const has_row = stmt.step() catch return CompressedStoreError.SqliteError;
        if (!has_row) {
            return null;
        }

        const view = stmt.columnBlob(0);
        const out: []u8 = unsafe { alloc.alloc(u8, view.len) } catch {
            return CompressedStoreError.OutOfMemory;
        };
        if (view.len > 0) {
            @memcpy(out, view);
        }
        return out;
    }

    /// Reads metadata (`updated_at`, `raw_len`, `compressed_len`) for `session_id`, or `null`.
    pub fn getMeta(*_, session_id: []const u8): SessionBlobMeta? ! CompressedStoreError {
        if (!_.is_open) return CompressedStoreError.SqliteError;
        if (session_id.len == 0) return CompressedStoreError.InvalidSessionId;

        let stmt = _.db.query(SQL_SELECT_META) catch {
            return CompressedStoreError.SqliteError;
        };
        defer stmt.close();

        stmt.bindText(1, session_id) catch return CompressedStoreError.SqliteError;
        const has_row = stmt.step() catch return CompressedStoreError.SqliteError;
        if (!has_row) {
            return null;
        }

        const upd = stmt.columnInt(0);
        const raw_i = stmt.columnInt(1);
        const comp_i = stmt.columnInt(2);
        return SessionBlobMeta {
            updated_at: upd,
            raw_len: if (raw_i > 0) @as(usize, @intCast(raw_i)) else 0,
            compressed_len: if (comp_i > 0) @as(usize, @intCast(comp_i)) else 0,
        };
    }

    /// Deletes a session row by `session_id`. Returns `true` if a row was deleted.
    pub fn deleteSession(*_, session_id: []const u8): bool ! CompressedStoreError {
        if (!_.is_open) return CompressedStoreError.SqliteError;
        if (session_id.len == 0) return CompressedStoreError.InvalidSessionId;

        let stmt = _.db.query(SQL_DELETE_SESSION) catch {
            return CompressedStoreError.SqliteError;
        };
        defer stmt.close();

        stmt.bindText(1, session_id) catch return CompressedStoreError.SqliteError;
        stmt.run() catch return CompressedStoreError.SqliteError;
        return _.db.changes() > 0;
    }

    /// Returns total number of persisted sessions in `agent_sessions`.
    pub fn countSessions(*_): u64 ! CompressedStoreError {
        if (!_.is_open) return CompressedStoreError.SqliteError;

        let stmt = _.db.query(SQL_COUNT_SESSIONS) catch {
            return CompressedStoreError.SqliteError;
        };
        defer stmt.close();

        const has_row = stmt.step() catch return CompressedStoreError.SqliteError;
        if (!has_row) return 0;
        const cnt = stmt.columnInt(0);
        return if (cnt > 0) @as(u64, @intCast(cnt)) else 0;
    }

    /// Idempotently closes the underlying SQLite connection.
    pub fn close(*_) {
        if (_.is_open) {
            _.db.close();
            _.is_open = false;
        }
    }
}

// ============================================================================
// 4. Mode B: Zero-`anyopaque` External Store Hooks (Capdux Actor / WebActor)
// ============================================================================

/// Callback signature to persist a Zstd-compressed session blob into an external store
/// (e.g., Capdux `_.kv.put` / `{sleep, state}` / 3-node `ha_repl`). Returns `true` on success.
pub type ExternalStorePutFn = *const fn(
    userdata: usize,
    session_id: []const u8,
    blob: []const u8,
    raw_len: usize,
    updated_at: i64,
): bool;

/// Callback signature to retrieve a Zstd-compressed session blob from an external store.
/// Must allocate the returned slice with `alloc` (caller frees), or return `null` if absent.
pub type ExternalStoreGetFn = *const fn(
    userdata: usize,
    alloc: std.mem.Allocator,
    session_id: []const u8,
): ([]u8)?;

/// Callback signature to delete a session blob from an external store. Returns `true` if deleted.
pub type ExternalStoreDelFn = *const fn(
    userdata: usize,
    session_id: []const u8,
): bool;

/// Tiny zero-`anyopaque` callback table (`userdata: usize`) allowing a Capdux `Actor` / `WebActor`
/// to plug in its existing `_.kv.put` / `_.kv.get` / `_.mem` / `{sleep, state}` + `ha_repl`
/// with zero duplicated storage logic.
pub struct ExternalStoreHooks {
    userdata: usize = 0,
    putFn: ExternalStorePutFn? = null,
    getFn: ExternalStoreGetFn? = null,
    delFn: ExternalStoreDelFn? = null,

    /// Returns `true` when both `putFn` and `getFn` callbacks are bound.
    pub fn isReady(): bool {
        return _.putFn != null && _.getFn != null;
    }

    /// Invokes `putFn` to store a compressed session blob externally.
    pub fn put(
        session_id: []const u8,
        blob: []const u8,
        raw_len: usize,
        updated_at: i64,
    ): void ! CompressedStoreError {
        if (session_id.len == 0) return CompressedStoreError.InvalidSessionId;
        if (f := _.putFn) {
            if (!f(_.userdata, session_id, blob, raw_len, updated_at)) {
                return CompressedStoreError.ExternalHookFailed;
            }
            return;
        }
        return CompressedStoreError.ExternalHookMissing;
    }

    /// Invokes `getFn` to fetch a compressed session blob externally (caller owns returned slice).
    pub fn get(
        alloc: std.mem.Allocator,
        session_id: []const u8,
    ): ([]u8)? ! CompressedStoreError {
        if (session_id.len == 0) return CompressedStoreError.InvalidSessionId;
        if (f := _.getFn) {
            return f(_.userdata, alloc, session_id);
        }
        return CompressedStoreError.ExternalHookMissing;
    }

    /// Invokes `delFn` (if bound) to delete a session blob externally.
    pub fn del(session_id: []const u8): bool ! CompressedStoreError {
        if (session_id.len == 0) return CompressedStoreError.InvalidSessionId;
        if (f := _.delFn) {
            return f(_.userdata, session_id);
        }
        return false;
    }
}
