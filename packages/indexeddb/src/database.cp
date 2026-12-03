// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB Database (IDBDatabase) backed by cap:sqlite WAL persistence and ":memory:".

import std from "std";
import { Database, SQLITE_CONSTRAINT } from "cap:sqlite";
import { IDBError, IDBTransactionMode, ObjectStoreOptions } from "./types.cp";
import { compareBytes } from "./key.cp";
import { IDBObjectStore } from "./store.cp";
import { IDBTransaction } from "./transaction.cp";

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
    "generator INTEGER NOT NULL DEFAULT 0" ++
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

pub struct IDBDatabase {
    pub db: Database,
    pub alloc: std.mem.Allocator,
    pub name: []u8 = "",
    pub version: u64 = 1,
    pub upgraded: bool = false,
    pub old_version: u64 = 0,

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

        const dup_name = alloc.dupe(u8, name) catch return IDBError.OutOfMemory;
        return IDBDatabase {
            db: move sqlite_db,
            alloc: alloc,
            name: dup_name,
            version: target_version,
            upgraded: did_upgrade,
            old_version: existing_version,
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

        let list: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) : (i += 1) {
                alloc.free(list.items[i]);
            }
            list.deinit(alloc);
        }

        while (true) {
            const has_row = stmt.step() catch return IDBError.StorageError;
            if (!has_row) break;
            const s = alloc.dupe(u8, stmt.columnText(0)) catch return IDBError.OutOfMemory;
            errdefer alloc.free(s);
            list.append(alloc, s) catch return IDBError.OutOfMemory;
        }
        return list.toOwnedSlice(alloc) catch return IDBError.OutOfMemory;
    }

    pub static fn freeNames(alloc: std.mem.Allocator, names: [][]u8) {
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            alloc.free(names[i]);
        }
        if (names.len > 0) {
            alloc.free(names);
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
        let ins = _.db.prepare(
            "INSERT INTO _idb_stores (name, key_path, auto_increment, generator) VALUES (?1, ?2, ?3, 0)",
        ) catch return IDBError.StorageError;
        defer ins.close();
        ins.bindText(1, store_name) catch return IDBError.StorageError;
        if (kp := opts.key_path) {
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
        return IDBObjectStore.init(&_.db, sid, opts.key_path, opts.auto_increment, false);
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
        return IDBTransaction.begin(&_.db, mode);
    }

    pub fn close(*_) {
        _.db.close();
        if (_.name.len > 0) {
            _.alloc.free(_.name);
            _.name = "";
        }
    }

    ~init() {
        _.close();
    }
}
