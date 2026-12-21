// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB 3.0 Transaction (IDBTransaction) backed by real SQLite BEGIN/COMMIT/ROLLBACK
// with Active/Inactive/Committing/Finished/Aborted state machine, auto-commit, and atomic rollback.

import std from "std";
import { Database, SQLITE_CONSTRAINT, SQLITE_BUSY, SQLITE_LOCKED } from "cap:sqlite";
import {
    IDBError,
    IDBTransactionMode,
    IDBTransactionState,
    ObjectStoreOptions,
} from "./types.cp";
import { isCompoundKeyPath, serializeKeyPaths } from "./key.cp";
import { IDBObjectStore } from "./store.cp";

pub struct IDBTransaction {
    pub db: *Database,
    pub mode: IDBTransactionMode = IDBTransactionMode.ReadOnly,
    pub state: IDBTransactionState = IDBTransactionState.Active,
    pub active: bool = false,
    pub committed: bool = false,
    pub aborted: bool = false,
    pub auto_commit: bool = true,
    pub alloc: std.mem.Allocator = std.heap.page_allocator,

    pub static fn begin(db: *Database, mode: IDBTransactionMode): IDBTransaction! {
        if (mode == IDBTransactionMode.ReadOnly) {
            db.begin() catch {
                const ec = db.errcode() & 0xFF;
                if (ec == SQLITE_BUSY || ec == SQLITE_LOCKED) {
                    return IDBError.BlockedError;
                }
                return IDBError.StorageError;
            };
        } else {
            db.beginImmediate() catch {
                const ec = db.errcode() & 0xFF;
                if (ec == SQLITE_BUSY || ec == SQLITE_LOCKED) {
                    return IDBError.BlockedError;
                }
                return IDBError.StorageError;
            };
        }
        return IDBTransaction {
            db: db,
            mode: mode,
            state: IDBTransactionState.Active,
            active: true,
            committed: false,
            aborted: false,
            auto_commit: true,
            alloc: std.heap.page_allocator,
        };
    }

    pub fn isActive(): bool {
        return _.state == IDBTransactionState.Active;
    }

    pub fn getState(): IDBTransactionState {
        return _.state;
    }

    pub fn deactivate(*_) {
        if (_.state == IDBTransactionState.Active) {
            _.state = IDBTransactionState.Inactive;
            _.active = false;
        }
    }

    pub fn reactivate(*_) {
        if (_.state == IDBTransactionState.Inactive) {
            _.state = IDBTransactionState.Active;
            _.active = true;
        }
    }

    pub fn objectStore(*_, name: []const u8): IDBObjectStore! {
        if (_.state != IDBTransactionState.Active) {
            return IDBError.TransactionInactiveError;
        }
        let stmt = _.db.prepare(
            "SELECT store_id, key_path, auto_increment FROM _idb_stores WHERE name = ?1",
        ) catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindText(1, name) catch return IDBError.StorageError;
        const has_row = stmt.step() catch return IDBError.StorageError;
        if (!has_row) {
            return IDBError.NotFoundError;
        }
        const sid = stmt.columnInt(0);
        const kp_opt: ([]const u8)? = if (stmt.columnIsNull(1)) null else stmt.columnText(1);
        const auto_inc = stmt.columnInt(2) != 0;
        const ro = _.mode == IDBTransactionMode.ReadOnly;
        return IDBObjectStore.initWithTx(_.db, sid, kp_opt, auto_inc, ro, &_.state, _.mode);
    }

    pub fn createObjectStore(*_, name: []const u8, opts: ObjectStoreOptions): IDBObjectStore! {
        if (_.state != IDBTransactionState.Active) {
            return IDBError.TransactionInactiveError;
        }
        if (_.mode != IDBTransactionMode.VersionChange) {
            return IDBError.InvalidStateError;
        }
        if (name.len == 0) {
            return IDBError.DataError;
        }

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
        ins.bindText(1, name) catch return IDBError.StorageError;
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
        return IDBObjectStore.initWithTx(_.db, sid, eff_kp, opts.auto_increment, false, &_.state, _.mode);
    }

    pub fn deleteObjectStore(*_, name: []const u8): void! {
        if (_.state != IDBTransactionState.Active) {
            return IDBError.TransactionInactiveError;
        }
        if (_.mode != IDBTransactionMode.VersionChange) {
            return IDBError.InvalidStateError;
        }

        let sid: i64 = 0;
        {
            let sel = _.db.prepare("SELECT store_id FROM _idb_stores WHERE name = ?1") catch return IDBError.StorageError;
            defer sel.close();
            sel.bindText(1, name) catch return IDBError.StorageError;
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

    pub fn commit(*_): void! {
        if (_.state != IDBTransactionState.Active) {
            return IDBError.TransactionInactiveError;
        }
        _.state = IDBTransactionState.Committing;
        _.active = false;
        _.db.commit() catch {
            * = _.db.rollback() catch {};
            _.state = IDBTransactionState.Aborted;
            _.aborted = true;
            return IDBError.AbortError;
        };
        _.state = IDBTransactionState.Finished;
        _.committed = true;
    }

    pub fn abort(*_): void! {
        if (_.state == IDBTransactionState.Finished ||
            _.state == IDBTransactionState.Aborted ||
            _.state == IDBTransactionState.Committing)
        {
            return IDBError.InvalidStateError;
        }
        _.db.rollback() catch return IDBError.StorageError;
        _.state = IDBTransactionState.Aborted;
        _.active = false;
        _.aborted = true;
    }

    ~init() {
        if (_.state == IDBTransactionState.Active) {
            if (_.auto_commit) {
                * = _.commit() catch {};
            } else {
                * = _.abort() catch {};
            }
        }
    }
}
