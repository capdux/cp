// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB 3.0 Database (IDBDatabase) backed by cap:sqlite WAL persistence and ":memory:",
// with versionchange / onupgradeneeded / blocked state machine and atomic upgrade rollback.

import std from "std";
import { ManagedVec } from "cap:col";
import { Database, SQLITE_CONSTRAINT } from "cap:sqlite";
import {
    IDBError,
    IDBTransactionMode,
    IDBTransactionState,
    IDBOpenStatus,
    ObjectStoreOptions,
} from "./types.cp";
import { compareBytes, isCompoundKeyPath, serializeKeyPaths } from "./key.cp";
import { IDBObjectStore } from "./store.cp";
import { IDBTransaction } from "./transaction.cp";

pub type UpgradeCallback = fn (tx: *IDBTransaction, old_version: u64, new_version: u64, ctx: usize): anyerror!void;

const IDB_SCHEMA_SQL: []const u8 =
    "CREATE TABLE IF NOT EXISTS _idb_meta (" ++
    "singleton INTEGER PRIMARY KEY CHECK(singleton = 1)," ++
    "name TEXT NOT NULL," ++
    "version INTEGER NOT NULL" ++
    ");" ++
    "CREATE TABLE IF NOT EXISTS _idb_stores (" ++
    "store_id INTEGER PRIMARY KEY AUTOINCREMENT," ++
    "name TEXT NOT NULL UNIQUE," ++
    "key_path TEXT," ++
    "auto_increment INTEGER NOT NULL DEFAULT 0," ++
    "key_gen INTEGER NOT NULL DEFAULT 0" ++
    ");" ++
    "CREATE TABLE IF NOT EXISTS _idb_indexes (" ++
    "index_id INTEGER PRIMARY KEY AUTOINCREMENT," ++
    "store_id INTEGER NOT NULL," ++
    "name TEXT NOT NULL," ++
    "key_path TEXT NOT NULL," ++
    "is_unique INTEGER NOT NULL DEFAULT 0," ++
    "multi_entry INTEGER NOT NULL DEFAULT 0," ++
    "UNIQUE(store_id, name)" ++
    ");" ++
    "CREATE TABLE IF NOT EXISTS _idb_records (" ++
    "record_id INTEGER PRIMARY KEY AUTOINCREMENT," ++
    "store_id INTEGER NOT NULL," ++
    "key_sort BLOB NOT NULL," ++
    "value BLOB NOT NULL," ++
    "UNIQUE(store_id, key_sort)" ++
    ");" ++
    "CREATE TABLE IF NOT EXISTS _idb_index_entries (" ++
    "index_id INTEGER NOT NULL," ++
    "index_key_sort BLOB NOT NULL," ++
    "primary_key_sort BLOB NOT NULL," ++
    "record_id INTEGER NOT NULL," ++
    "is_unique INTEGER NOT NULL DEFAULT 0," ++
    "PRIMARY KEY (index_id, index_key_sort, primary_key_sort)" ++
    ");" ++
    "CREATE UNIQUE INDEX IF NOT EXISTS idx_idb_unique_entries " ++
    "ON _idb_index_entries(index_id, index_key_sort) WHERE is_unique = 1;" ++
    "CREATE INDEX IF NOT EXISTS idx_idb_entries_record ON _idb_index_entries(record_id);";

// ============================================================================
// In-Process Active Connection Registry (for W3C `blocked` versionchange detection)
// ============================================================================

const MAX_CONN_SLOTS: usize = 64;

struct ConnSlot {
    in_use: bool = false,
    count: u32 = 0,
    path_len: usize = 0,
    path_buf: [512]u8 = undefined,
}

let g_conn_slots: [MAX_CONN_SLOTS]ConnSlot = undefined;
let g_conn_inited: bool = false;

fn ensureConnSlotsInit() {
    if (g_conn_inited) return;
    let i: usize = 0;
    while (i < MAX_CONN_SLOTS) : (i += 1) {
        g_conn_slots[i] = ConnSlot {};
    }
    g_conn_inited = true;
}

fn connCountForPath(path: []const u8): u32 {
    ensureConnSlotsInit();
    if (path.len == 0 || compareBytes(path, ":memory:") == 0) return 0;
    let i: usize = 0;
    while (i < MAX_CONN_SLOTS) : (i += 1) {
        if (g_conn_slots[i].in_use && g_conn_slots[i].path_len == path.len) {
            if (compareBytes(g_conn_slots[i].path_buf[0..path.len], path) == 0) {
                return g_conn_slots[i].count;
            }
        }
    }
    return 0;
}

fn registerConnPath(path: []const u8) {
    ensureConnSlotsInit();
    if (path.len == 0 || path.len > 512 || compareBytes(path, ":memory:") == 0) return;
    let i: usize = 0;
    while (i < MAX_CONN_SLOTS) : (i += 1) {
        if (g_conn_slots[i].in_use && g_conn_slots[i].path_len == path.len) {
            if (compareBytes(g_conn_slots[i].path_buf[0..path.len], path) == 0) {
                g_conn_slots[i].count += 1;
                return;
            }
        }
    }
    i = 0;
    while (i < MAX_CONN_SLOTS) : (i += 1) {
        if (!g_conn_slots[i].in_use) {
            g_conn_slots[i].in_use = true;
            g_conn_slots[i].count = 1;
            g_conn_slots[i].path_len = path.len;
            @memcpy(g_conn_slots[i].path_buf[0..path.len], path);
            return;
        }
    }
}

fn unregisterConnPath(path: []const u8) {
    ensureConnSlotsInit();
    if (path.len == 0 || path.len > 512 || compareBytes(path, ":memory:") == 0) return;
    let i: usize = 0;
    while (i < MAX_CONN_SLOTS) : (i += 1) {
        if (g_conn_slots[i].in_use && g_conn_slots[i].path_len == path.len) {
            if (compareBytes(g_conn_slots[i].path_buf[0..path.len], path) == 0) {
                if (g_conn_slots[i].count > 1) {
                    g_conn_slots[i].count -= 1;
                } else {
                    g_conn_slots[i].count = 0;
                    g_conn_slots[i].in_use = false;
                    g_conn_slots[i].path_len = 0;
                }
                return;
            }
        }
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IDBOpenResult {
    pub status: IDBOpenStatus = IDBOpenStatus.Open,
    pub db: IDBDatabase? = null,
    pub old_version: u64 = 0,
    pub new_version: u64 = 0,

    pub fn isBlocked(): bool {
        return _.status == IDBOpenStatus.Blocked;
    }

    pub fn isUpgraded(): bool {
        return _.status == IDBOpenStatus.Upgraded;
    }
}

let empty_bytes: [0]u8 = [];

pub struct IDBDatabase {
    pub db: Database,
    pub alloc: std.mem.Allocator,
    pub name: []u8 = &empty_bytes,
    pub path: []u8 = &empty_bytes,
    pub version: u64 = 1,
    pub upgraded: bool = false,
    pub old_version: u64 = 0,
    pub is_open: bool = false,

    pub static fn open(alloc: std.mem.Allocator, path: []const u8, name: []const u8, requested_version: u64): IDBDatabase! {
        const is_mem = compareBytes(path, ":memory:") == 0;
        let sqlite_db = if (is_mem)
            (Database.openMemory() catch return IDBError.StorageError)
        else
            (Database.openDefault(path) catch return IDBError.StorageError);
        errdefer sqlite_db.close();

        if (!is_mem) {
            * = sqlite_db.enableWal() catch {};
            * = sqlite_db.busyTimeout(5000) catch {};
        }
        sqlite_db.exec("PRAGMA foreign_keys = ON;") catch return IDBError.StorageError;
        sqlite_db.exec(IDB_SCHEMA_SQL) catch return IDBError.StorageError;

        // Inspect or initialize metadata version
        let existing_version: u64 = 0;
        let has_meta = false;
        {
            let sel = sqlite_db.prepare("SELECT version FROM _idb_meta WHERE singleton = 1") catch return IDBError.StorageError;
            defer sel.close();
            if (sel.step() catch return IDBError.StorageError) {
                has_meta = true;
                existing_version = @intCast(sel.columnInt(0));
            }
        }

        let target_version: u64 = requested_version;
        let did_upgrade = false;

        if (!has_meta) {
            if (target_version == 0) {
                target_version = 1;
            }
            let ins = sqlite_db.prepare("INSERT INTO _idb_meta (singleton, name, version) VALUES (1, ?1, ?2)") catch return IDBError.StorageError;
            defer ins.close();
            ins.bindText(1, name) catch return IDBError.StorageError;
            ins.bindInt(2, @intCast(target_version)) catch return IDBError.StorageError;
            ins.run() catch return IDBError.StorageError;
            did_upgrade = true;
        } else {
            if (target_version == 0) {
                target_version = existing_version;
            } else if (target_version < existing_version) {
                return IDBError.VersionError;
            } else if (target_version > existing_version) {
                let upd = sqlite_db.prepare("UPDATE _idb_meta SET version = ?1 WHERE singleton = 1") catch return IDBError.StorageError;
                defer upd.close();
                upd.bindInt(1, @intCast(target_version)) catch return IDBError.StorageError;
                upd.run() catch return IDBError.StorageError;
                did_upgrade = true;
            }
        }

        const dup_name = unsafe { alloc.dupe(u8, name) } catch return IDBError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(dup_name);
            }
        }
        const dup_path = unsafe { alloc.dupe(u8, path) } catch return IDBError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(dup_path);
            }
        }
        registerConnPath(path);

        return IDBDatabase {
            db: move sqlite_db,
            alloc: alloc,
            name: dup_name,
            path: dup_path,
            version: target_version,
            upgraded: did_upgrade,
            old_version: existing_version,
            is_open: true,
        };
    }

    /// W3C IndexedDB 3.0 `openWithUpgrade` state machine:
    /// - If `version < existing_version` (and `version != 0`) -> returns `IDBError.VersionError`.
    /// - If upgrade is needed and another connection to `db_path` is open -> returns `IDBOpenStatus.Blocked`.
    /// - Otherwise runs `on_upgrade_cb` inside an atomic `VersionChange` transaction:
    ///   - Callback success -> commits schema/version changes and returns `IDBOpenStatus.Upgraded`.
    ///   - Callback error or `tx.abort()` -> `ROLLBACK` restores old version & schema and returns `IDBError.AbortError`.
    /// - If no upgrade is needed -> returns `IDBOpenStatus.Open` without calling `on_upgrade_cb`.
    pub static fn openWithUpgrade(
        alloc: std.mem.Allocator,
        db_path: []const u8,
        name: []const u8,
        version: u64,
        on_upgrade_cb: UpgradeCallback?,
        ctx: usize,
    ): IDBOpenResult! {
        const is_mem = compareBytes(db_path, ":memory:") == 0;
        let upg_db = if (is_mem)
            (Database.openMemory() catch return IDBError.StorageError)
        else
            (Database.openDefault(db_path) catch return IDBError.StorageError);
        errdefer upg_db.close();

        if (!is_mem) {
            * = upg_db.enableWal() catch {};
            * = upg_db.busyTimeout(200) catch {};
        }
        upg_db.exec("PRAGMA foreign_keys = ON;") catch return IDBError.StorageError;
        upg_db.exec(IDB_SCHEMA_SQL) catch return IDBError.StorageError;

        let existing_version: u64 = 0;
        let has_meta = false;
        {
            let sel = upg_db.prepare("SELECT version FROM _idb_meta WHERE singleton = 1") catch return IDBError.StorageError;
            defer sel.close();
            if (sel.step() catch return IDBError.StorageError) {
                has_meta = true;
                existing_version = @intCast(sel.columnInt(0));
            }
        }

        let target_version: u64 = version;
        let needs_upgrade = false;
        if (!has_meta) {
            if (target_version == 0) {
                target_version = 1;
            }
            needs_upgrade = true;
        } else {
            if (target_version == 0) {
                target_version = existing_version;
            } else if (target_version < existing_version) {
                return IDBError.VersionError;
            } else if (target_version > existing_version) {
                needs_upgrade = true;
            }
        }

        if (needs_upgrade) {
            // Concurrent connection conflict -> W3C Blocked status
            if (!is_mem && connCountForPath(db_path) > 0) {
                upg_db.close();
                return IDBOpenResult {
                    status: IDBOpenStatus.Blocked,
                    db: null,
                    old_version: existing_version,
                    new_version: target_version,
                };
            }

            let tx = IDBTransaction.begin(&upg_db, IDBTransactionMode.VersionChange) catch |e| {
                if (e == IDBError.BlockedError) {
                    upg_db.close();
                    return IDBOpenResult {
                        status: IDBOpenStatus.Blocked,
                        db: null,
                        old_version: existing_version,
                        new_version: target_version,
                    };
                }
                return e;
            };
            tx.auto_commit = false;

            // Update or insert _idb_meta inside the versionchange transaction so ROLLBACK reverts version
            if (!has_meta) {
                let ins = upg_db.prepare(
                    "INSERT INTO _idb_meta (singleton, name, version) VALUES (1, ?1, ?2)",
                ) catch {
                    * = tx.abort() catch {};
                    return IDBError.StorageError;
                };
                defer ins.close();
                ins.bindText(1, name) catch {
                    * = tx.abort() catch {};
                    return IDBError.StorageError;
                };
                ins.bindInt(2, @intCast(target_version)) catch {
                    * = tx.abort() catch {};
                    return IDBError.StorageError;
                };
                ins.run() catch {
                    * = tx.abort() catch {};
                    return IDBError.StorageError;
                };
            } else {
                let upd = upg_db.prepare(
                    "UPDATE _idb_meta SET version = ?1 WHERE singleton = 1",
                ) catch {
                    * = tx.abort() catch {};
                    return IDBError.StorageError;
                };
                defer upd.close();
                upd.bindInt(1, @intCast(target_version)) catch {
                    * = tx.abort() catch {};
                    return IDBError.StorageError;
                };
                upd.run() catch {
                    * = tx.abort() catch {};
                    return IDBError.StorageError;
                };
            }

            if (cb := on_upgrade_cb) {
                let cb_failed = false;
                cb(&tx, existing_version, target_version, ctx) catch {
                    cb_failed = true;
                };
                if (cb_failed || tx.state == IDBTransactionState.Aborted) {
                    if (tx.state == IDBTransactionState.Active || tx.state == IDBTransactionState.Inactive) {
                        * = tx.abort() catch {};
                    }
                    return IDBError.AbortError;
                }
            }

            if (tx.state == IDBTransactionState.Active) {
                tx.commit() catch return IDBError.AbortError;
            } else if (tx.state == IDBTransactionState.Aborted) {
                return IDBError.AbortError;
            }
        }

        const dup_name = unsafe { alloc.dupe(u8, name) } catch return IDBError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(dup_name);
            }
        }
        const dup_path = unsafe { alloc.dupe(u8, db_path) } catch return IDBError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(dup_path);
            }
        }
        registerConnPath(db_path);

        return IDBOpenResult {
            status: if (needs_upgrade) IDBOpenStatus.Upgraded else IDBOpenStatus.Open,
            db: IDBDatabase {
                db: move upg_db,
                alloc: alloc,
                name: dup_name,
                path: dup_path,
                version: target_version,
                upgraded: needs_upgrade,
                old_version: existing_version,
                is_open: true,
            },
            old_version: existing_version,
            new_version: target_version,
        };
    }

    pub static fn openMemory(alloc: std.mem.Allocator, name: []const u8, version: u64): IDBDatabase! {
        return IDBDatabase.open(alloc, ":memory:", name, version);
    }

    pub fn getVersion(): u64 {
        return _.version;
    }

    pub fn getName(): []const u8 {
        return _.name;
    }

    pub fn objectStoreNames(alloc: std.mem.Allocator): ([][]u8)! {
        let stmt = _.db.prepare("SELECT name FROM _idb_stores ORDER BY name ASC") catch return IDBError.StorageError;
        defer stmt.close();

        let list = ManagedVec<[]u8>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) : (i += 1) {
                unsafe {
                    alloc.free(list.items[i]);
                }
            }
            list.deinit();
        }

        while (true) {
            const has_row = stmt.step() catch return IDBError.StorageError;
            if (!has_row) break;
            const s = unsafe { alloc.dupe(u8, stmt.columnText(0)) } catch return IDBError.OutOfMemory;
            errdefer {
                unsafe {
                    alloc.free(s);
                }
            }
            list.push(s) catch return IDBError.OutOfMemory;
        }
        const out = unsafe { alloc.dupe([]u8, list.asSlice()) } catch return IDBError.OutOfMemory;
        list.deinit();
        return out;
    }

    pub static fn freeNames(alloc: std.mem.Allocator, names: [][]u8) {
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            unsafe {
                alloc.free(names[i]);
            }
        }
        if (names.len > 0) {
            unsafe {
                alloc.free(names);
            }
        }
    }

    pub fn hasObjectStore(store_name: []const u8): bool! {
        let stmt = _.db.prepare("SELECT 1 FROM _idb_stores WHERE name = ?1") catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindText(1, store_name) catch return IDBError.StorageError;
        return stmt.step() catch return IDBError.StorageError;
    }

    pub fn createObjectStore(*_, store_name: []const u8, opts: ObjectStoreOptions): IDBObjectStore! {
        if (store_name.len == 0) return IDBError.DataError;

        let owned_kp: ([]u8)? = null;
        defer {
            if (okp := owned_kp) {
                unsafe {
                    _.alloc.free(okp);
                }
            }
        }
        let eff_kp: ([]const u8)? = opts.key_path;
        if (kps := opts.key_paths) {
            if (opts.auto_increment) {
                return IDBError.DataError;
            }
            const ser = serializeKeyPaths(_.alloc, kps)?;
            owned_kp = ser;
            eff_kp = ser;
        } else if (kp := opts.key_path) {
            if (opts.auto_increment && (kp.len == 0 || isCompoundKeyPath(kp))) {
                return IDBError.DataError;
            }
        }

        let ins = _.db.prepare(
            "INSERT INTO _idb_stores (name, key_path, auto_increment, key_gen) VALUES (?1, ?2, ?3, 0)",
        ) catch return IDBError.StorageError;
        defer ins.close();
        ins.bindText(1, store_name) catch return IDBError.StorageError;
        if (kp := eff_kp) {
            ins.bindText(2, kp) catch return IDBError.StorageError;
        } else {
            ins.bindNull(2) catch return IDBError.StorageError;
        }
        ins.bindInt(3, if (opts.auto_increment) 1 else 0) catch return IDBError.StorageError;
        ins.run() catch {
            if ((_.db.errcode() & 0xFF) == SQLITE_CONSTRAINT) {
                return IDBError.ConstraintError;
            }
            return IDBError.StorageError;
        };
        const sid = _.db.lastInsertRowid();
        return IDBObjectStore.init(&_.db, sid, eff_kp, opts.auto_increment, false);
    }

    pub fn deleteObjectStore(*_, store_name: []const u8): void! {
        let sid: i64 = 0;
        {
            let sel = _.db.prepare("SELECT store_id FROM _idb_stores WHERE name = ?1") catch return IDBError.StorageError;
            defer sel.close();
            sel.bindText(1, store_name) catch return IDBError.StorageError;
            if (!(sel.step() catch return IDBError.StorageError)) {
                return IDBError.NotFoundError;
            }
            sid = sel.columnInt(0);
        }
        {
            let d1 = _.db.prepare(
                "DELETE FROM _idb_index_entries WHERE index_id IN (SELECT index_id FROM _idb_indexes WHERE store_id = ?1)",
            ) catch return IDBError.StorageError;
            defer d1.close();
            d1.bindInt(1, sid) catch return IDBError.StorageError;
            d1.run() catch return IDBError.StorageError;
        }
        {
            let d2 = _.db.prepare("DELETE FROM _idb_indexes WHERE store_id = ?1") catch return IDBError.StorageError;
            defer d2.close();
            d2.bindInt(1, sid) catch return IDBError.StorageError;
            d2.run() catch return IDBError.StorageError;
        }
        {
            let d3 = _.db.prepare("DELETE FROM _idb_records WHERE store_id = ?1") catch return IDBError.StorageError;
            defer d3.close();
            d3.bindInt(1, sid) catch return IDBError.StorageError;
            d3.run() catch return IDBError.StorageError;
        }
        {
            let d4 = _.db.prepare("DELETE FROM _idb_stores WHERE store_id = ?1") catch return IDBError.StorageError;
            defer d4.close();
            d4.bindInt(1, sid) catch return IDBError.StorageError;
            d4.run() catch return IDBError.StorageError;
        }
    }

    pub fn transaction(*_, mode: IDBTransactionMode): IDBTransaction! {
        if (!_.is_open) {
            return IDBError.InvalidStateError;
        }
        return IDBTransaction.begin(&_.db, mode);
    }

    pub fn close(*_) {
        if (_.is_open) {
            unregisterConnPath(_.path);
            _.is_open = false;
        }
        _.db.close();
        if (_.name.len > 0) {
            unsafe {
                _.alloc.free(_.name);
            }
            _.name = &empty_bytes;
        }
        if (_.path.len > 0) {
            unsafe {
                _.alloc.free(_.path);
            }
            _.path = &empty_bytes;
        }
    }

    ~init() {
        _.close();
    }
}
