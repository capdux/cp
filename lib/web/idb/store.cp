// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB 3.0 ObjectStore (IDBObjectStore) backed by cap:sqlite with CRUD,
// persistent key_gen autoIncrement, nested/compound keyPath, multiEntry/compound indexes,
// deleteIndex, transaction state guards, range queries, and bound cursor iteration.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Database, SQLITE_CONSTRAINT } from "cap:sqlite";
import {
    IDBError,
    IDBCursorDirection,
    IDBTransactionMode,
    IDBTransactionState,
    IndexOptions,
} from "./types.cp";
import {
    IDBKey,
    IDBKeyKind,
    IDBRecord,
    extractKeyFromJson,
    isCompoundKeyPath,
    serializeKeyPaths,
    isUncloneablePayload,
} from "./key.cp";
import { IDBKeyRange } from "./range.cp";
import { IDBCursor } from "./cursor.cp";
import { IDBIndex } from "./index_store.cp";
import {
    indexRecordAllIndexes,
    indexRecordForSingleIndex,
    deleteRecordByPrimaryKey,
} from "./storage_ops.cp";

const MAX_KEY_GEN: i64 = 9007199254740992;

pub struct IDBObjectStore {
    pub db: *Database,
    pub store_id: i64 = 0,
    pub auto_increment: bool = false,
    pub has_key_path: bool = false,
    pub key_path_buf: [256]u8 = undefined,
    pub key_path_len: usize = 0,
    pub readonly: bool = false,
    pub tx_state: (*const IDBTransactionState)? = null,
    pub tx_mode: IDBTransactionMode = IDBTransactionMode.ReadWrite,

    pub static fn init(
        db: *Database,
        store_id: i64,
        key_path_opt: ([]const u8)?,
        auto_increment: bool,
        readonly: bool,
    ): IDBObjectStore {
        return IDBObjectStore.initWithTx(
            db,
            store_id,
            key_path_opt,
            auto_increment,
            readonly,
            null,
            if (readonly) IDBTransactionMode.ReadOnly else IDBTransactionMode.ReadWrite,
        );
    }

    pub static fn initWithTx(
        db: *Database,
        store_id: i64,
        key_path_opt: ([]const u8)?,
        auto_increment: bool,
        readonly: bool,
        tx_state: (*const IDBTransactionState)?,
        tx_mode: IDBTransactionMode,
    ): IDBObjectStore {
        let store = IDBObjectStore {
            db: db,
            store_id: store_id,
            auto_increment: auto_increment,
            has_key_path: false,
            key_path_buf: undefined,
            key_path_len: 0,
            readonly: readonly,
            tx_state: tx_state,
            tx_mode: tx_mode,
        };
        if (kp := key_path_opt) {
            if (kp.len > 0 && kp.len <= 256) {
                @memcpy(store.key_path_buf[0..kp.len], kp);
                store.key_path_len = kp.len;
                store.has_key_path = true;
            }
        }
        return store;
    }

    fn ensureActive(): void! {
        if (st := _.tx_state) {
            if (st.* != IDBTransactionState.Active) {
                return IDBError.TransactionInactiveError;
            }
        }
    }

    pub fn keyPath(): ([]const u8)? {
        if (!_.has_key_path) return null;
        return _.key_path_buf[0.._.key_path_len];
    }

    fn nextAutoKey(*_): f64! {
        let sel = _.db.prepare("SELECT key_gen FROM _idb_stores WHERE store_id = ?1") catch return IDBError.StorageError;
        defer sel.close();
        sel.bindInt(1, _.store_id) catch return IDBError.StorageError;
        const has_row = sel.step() catch return IDBError.StorageError;
        if (!has_row) return IDBError.NotFoundError;
        const cur_gen: i64 = sel.columnInt(0);
        if (cur_gen >= MAX_KEY_GEN) {
            return IDBError.ConstraintError;
        }
        const next_gen: i64 = cur_gen + 1;

        let upd = _.db.prepare("UPDATE _idb_stores SET key_gen = ?1 WHERE store_id = ?2") catch return IDBError.StorageError;
        defer upd.close();
        upd.bindInt(1, next_gen) catch return IDBError.StorageError;
        upd.bindInt(2, _.store_id) catch return IDBError.StorageError;
        upd.run() catch return IDBError.StorageError;
        return @floatFromInt(next_gen);
    }

    fn maybeAdvanceGenerator(*_, key: IDBKey): void! {
        if (!_.auto_increment) return;
        if (key.kind != IDBKeyKind.Number) return;
        if (key.num < 1.0) return;
        const floored = @floor(key.num);
        const clamped: i64 = if (floored >= 9007199254740992.0) MAX_KEY_GEN else @intFromFloat(floored);
        let upd = _.db.prepare(
            "UPDATE _idb_stores SET key_gen = ?1 WHERE store_id = ?2 AND key_gen < ?1",
        ) catch return IDBError.StorageError;
        defer upd.close();
        upd.bindInt(1, clamped) catch return IDBError.StorageError;
        upd.bindInt(2, _.store_id) catch return IDBError.StorageError;
        upd.run() catch return IDBError.StorageError;
    }

    fn writeRecord(*_, alloc: std.mem.Allocator, key_opt: IDBKey?, value: []const u8, no_overwrite: bool): IDBKey! {
        _.ensureActive()?;
        if (_.readonly) {
            return IDBError.ReadOnlyError;
        }
        if (isUncloneablePayload(value)) {
            return IDBError.DataCloneError;
        }

        // W3C spec: out-of-line key cannot be supplied when store uses in-line keyPath.
        if (_.has_key_path && key_opt != null) {
            return IDBError.DataError;
        }

        // Resolve effective primary key
        let resolved_key = IDBKey.number(0.0)?;
        if (k := key_opt) {
            k.validate()?;
            resolved_key = k.clone(alloc)?;
        } else if (_.has_key_path) {
            const kp = _.key_path_buf[0.._.key_path_len];
            const extracted = extractKeyFromJson(alloc, value, kp)?;
            if (ek := extracted) {
                resolved_key = ek;
            } else if (_.auto_increment) {
                const gen_val = _.nextAutoKey()?;
                resolved_key = IDBKey.number(gen_val)?;
            } else {
                return IDBError.DataError;
            }
        } else if (_.auto_increment) {
            const gen_val = _.nextAutoKey()?;
            resolved_key = IDBKey.number(gen_val)?;
        } else {
            return IDBError.DataError;
        }
        errdefer resolved_key.deinit(alloc);

        const pk_sort = resolved_key.encodeOrdered(alloc)?;
        defer {
            unsafe {
                alloc.free(pk_sort);
            }
        }

        _.db.savepoint("_idb_write") catch return IDBError.StorageError;
        let sp_active = true;
        errdefer {
            if (sp_active) {
                * = _.db.rollbackTo("_idb_write") catch {};
                * = _.db.releaseSavepoint("_idb_write") catch {};
            }
        }

        // Check existing record
        let existing_id: i64 = 0;
        {
            let chk = _.db.prepare("SELECT record_id FROM _idb_records WHERE store_id = ?1 AND key_sort = ?2") catch return IDBError.StorageError;
            defer chk.close();
            chk.bindInt(1, _.store_id) catch return IDBError.StorageError;
            chk.bindBlob(2, pk_sort) catch return IDBError.StorageError;
            const found = chk.step() catch return IDBError.StorageError;
            if (found) {
                existing_id = chk.columnInt(0);
            }
        }

        if (existing_id > 0 && no_overwrite) {
            return IDBError.ConstraintError;
        }

        let record_id: i64 = existing_id;
        if (existing_id > 0) {
            // Remove old index entries before replacing value
            {
                let del_idx = _.db.prepare("DELETE FROM _idb_index_entries WHERE record_id = ?1") catch return IDBError.StorageError;
                defer del_idx.close();
                del_idx.bindInt(1, existing_id) catch return IDBError.StorageError;
                del_idx.run() catch return IDBError.StorageError;
            }
            {
                let upd = _.db.prepare("UPDATE _idb_records SET value = ?1 WHERE record_id = ?2") catch return IDBError.StorageError;
                defer upd.close();
                upd.bindBlob(1, value) catch return IDBError.StorageError;
                upd.bindInt(2, existing_id) catch return IDBError.StorageError;
                upd.run() catch return IDBError.StorageError;
            }
        } else {
            let ins = _.db.prepare("INSERT INTO _idb_records (store_id, key_sort, value) VALUES (?1, ?2, ?3)") catch return IDBError.StorageError;
            defer ins.close();
            ins.bindInt(1, _.store_id) catch return IDBError.StorageError;
            ins.bindBlob(2, pk_sort) catch return IDBError.StorageError;
            ins.bindBlob(3, value) catch return IDBError.StorageError;
            ins.run() catch {
                if ((_.db.errcode() & 0xFF) == SQLITE_CONSTRAINT) {
                    return IDBError.ConstraintError;
                }
                return IDBError.StorageError;
            };
            record_id = _.db.lastInsertRowid();
        }

        _.maybeAdvanceGenerator(resolved_key)?;
        indexRecordAllIndexes(_.db, alloc, _.store_id, record_id, pk_sort, value)?;

        _.db.releaseSavepoint("_idb_write") catch return IDBError.StorageError;
        sp_active = false;
        return resolved_key;
    }

    pub fn put(*_, alloc: std.mem.Allocator, key_opt: IDBKey?, value: []const u8): IDBKey! {
        return _.writeRecord(alloc, key_opt, value, false);
    }

    pub fn add(*_, alloc: std.mem.Allocator, key_opt: IDBKey?, value: []const u8): IDBKey! {
        return _.writeRecord(alloc, key_opt, value, true);
    }

    pub fn get(*_, alloc: std.mem.Allocator, key: IDBKey): (([]u8)?)! {
        _.ensureActive()?;
        const pk_sort = key.encodeOrdered(alloc)?;
        defer {
            unsafe {
                alloc.free(pk_sort);
            }
        }

        let stmt = _.db.prepare("SELECT value FROM _idb_records WHERE store_id = ?1 AND key_sort = ?2") catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindInt(1, _.store_id) catch return IDBError.StorageError;
        stmt.bindBlob(2, pk_sort) catch return IDBError.StorageError;
        const has_row = stmt.step() catch return IDBError.StorageError;
        if (!has_row) return null;
        return unsafe { alloc.dupe(u8, stmt.columnBlob(0)) } catch return IDBError.OutOfMemory;
    }

    pub fn queryRecords(
        *_,
        alloc: std.mem.Allocator,
        range_opt: IDBKeyRange?,
        direction: IDBCursorDirection,
        limit: usize,
    ): ([]IDBRecord)! {
        _.ensureActive()?;
        let lower_enc: ([]u8)? = null;
        let upper_enc: ([]u8)? = null;
        defer {
            if (lb := lower_enc) {
                unsafe {
                    alloc.free(lb);
                }
            }
            if (ub := upper_enc) {
                unsafe {
                    alloc.free(ub);
                }
            }
        }

        let sql_buf = OwnedBytes.init(alloc);
        defer sql_buf.deinit();
        sql_buf.appendSlice("SELECT key_sort, value FROM _idb_records WHERE store_id = ?1") catch return IDBError.OutOfMemory;

        let next_param: i32 = 2;
        let lower_param: i32 = 0;
        let upper_param: i32 = 0;

        if (r := range_opt) {
            r.validate()?;
            if (lo := r.lower) {
                lower_enc = lo.encodeOrdered(alloc)?;
                lower_param = next_param;
                next_param += 1;
                if (r.lower_open) {
                    sql_buf.appendSlice(" AND key_sort > ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(" AND key_sort >= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.appendByte(@intCast('0' + lower_param)) catch return IDBError.OutOfMemory;
            }
            if (hi := r.upper) {
                upper_enc = hi.encodeOrdered(alloc)?;
                upper_param = next_param;
                next_param += 1;
                if (r.upper_open) {
                    sql_buf.appendSlice(" AND key_sort < ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(" AND key_sort <= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.appendByte(@intCast('0' + upper_param)) catch return IDBError.OutOfMemory;
            }
        }

        if (direction.isReverse()) {
            sql_buf.appendSlice(" ORDER BY key_sort DESC") catch return IDBError.OutOfMemory;
        } else {
            sql_buf.appendSlice(" ORDER BY key_sort ASC") catch return IDBError.OutOfMemory;
        }

        let limit_param: i32 = 0;
        if (limit > 0) {
            limit_param = next_param;
            next_param += 1;
            sql_buf.appendSlice(" LIMIT ?") catch return IDBError.OutOfMemory;
            sql_buf.appendByte(@intCast('0' + limit_param)) catch return IDBError.OutOfMemory;
        }

        let stmt = _.db.prepare(sql_buf.asSlice()) catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindInt(1, _.store_id) catch return IDBError.StorageError;
        if (lower_param > 0) {
            if (lb := lower_enc) stmt.bindBlob(lower_param, lb) catch return IDBError.StorageError;
        }
        if (upper_param > 0) {
            if (ub := upper_enc) stmt.bindBlob(upper_param, ub) catch return IDBError.StorageError;
        }
        if (limit_param > 0) {
            stmt.bindInt(limit_param, @intCast(limit)) catch return IDBError.StorageError;
        }

        let out = ManagedVec<IDBRecord>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < out.items.len) : (i += 1) {
                out.items[i].deinit(alloc);
            }
            out.deinit();
        }

        while (true) {
            const has_row = stmt.step() catch return IDBError.StorageError;
            if (!has_row) break;
            const key_blob = stmt.columnBlob(0);
            let k1 = IDBKey.decodeOrdered(alloc, key_blob)?;
            errdefer k1.deinit(alloc);
            let k2 = IDBKey.decodeOrdered(alloc, key_blob)?;
            errdefer k2.deinit(alloc);
            const val = unsafe { alloc.dupe(u8, stmt.columnBlob(1)) } catch return IDBError.OutOfMemory;
            errdefer {
                unsafe {
                    alloc.free(val);
                }
            }

            out.push(IDBRecord {
                key: k1,
                primary_key: k2,
                value: val,
            }) catch return IDBError.OutOfMemory;
        }
        const owned = unsafe { alloc.dupe(IDBRecord, out.asSlice()) } catch return IDBError.OutOfMemory;
        out.deinit();
        return owned;
    }

    pub fn getAll(*_, alloc: std.mem.Allocator, range_opt: IDBKeyRange?, limit: usize): ([]IDBRecord)! {
        return _.queryRecords(alloc, range_opt, IDBCursorDirection.Next, limit);
    }

    pub fn delete(*_, alloc: std.mem.Allocator, key: IDBKey): void! {
        _.ensureActive()?;
        if (_.readonly) return IDBError.ReadOnlyError;
        deleteRecordByPrimaryKey(_.db, alloc, _.store_id, key)?;
    }

    pub fn clear(*_): void! {
        _.ensureActive()?;
        if (_.readonly) return IDBError.ReadOnlyError;
        {
            let del_idx = _.db.prepare(
                "DELETE FROM _idb_index_entries WHERE index_id IN (SELECT index_id FROM _idb_indexes WHERE store_id = ?1)",
            ) catch return IDBError.StorageError;
            defer del_idx.close();
            del_idx.bindInt(1, _.store_id) catch return IDBError.StorageError;
            del_idx.run() catch return IDBError.StorageError;
        }
        {
            let del_rec = _.db.prepare("DELETE FROM _idb_records WHERE store_id = ?1") catch return IDBError.StorageError;
            defer del_rec.close();
            del_rec.bindInt(1, _.store_id) catch return IDBError.StorageError;
            del_rec.run() catch return IDBError.StorageError;
        }
    }

    pub fn count(*_, alloc: std.mem.Allocator, range_opt: IDBKeyRange?): u64! {
        _.ensureActive()?;
        let lower_enc: ([]u8)? = null;
        let upper_enc: ([]u8)? = null;
        defer {
            if (lb := lower_enc) {
                unsafe {
                    alloc.free(lb);
                }
            }
            if (ub := upper_enc) {
                unsafe {
                    alloc.free(ub);
                }
            }
        }

        let sql_buf = OwnedBytes.init(alloc);
        defer sql_buf.deinit();
        sql_buf.appendSlice("SELECT COUNT(*) FROM _idb_records WHERE store_id = ?1") catch return IDBError.OutOfMemory;

        let next_param: i32 = 2;
        let lower_param: i32 = 0;
        let upper_param: i32 = 0;

        if (r := range_opt) {
            r.validate()?;
            if (lo := r.lower) {
                lower_enc = lo.encodeOrdered(alloc)?;
                lower_param = next_param;
                next_param += 1;
                if (r.lower_open) {
                    sql_buf.appendSlice(" AND key_sort > ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(" AND key_sort >= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.appendByte(@intCast('0' + lower_param)) catch return IDBError.OutOfMemory;
            }
            if (hi := r.upper) {
                upper_enc = hi.encodeOrdered(alloc)?;
                upper_param = next_param;
                next_param += 1;
                if (r.upper_open) {
                    sql_buf.appendSlice(" AND key_sort < ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(" AND key_sort <= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.appendByte(@intCast('0' + upper_param)) catch return IDBError.OutOfMemory;
            }
        }

        let stmt = _.db.prepare(sql_buf.asSlice()) catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindInt(1, _.store_id) catch return IDBError.StorageError;
        if (lower_param > 0) {
            if (lb := lower_enc) stmt.bindBlob(lower_param, lb) catch return IDBError.StorageError;
        }
        if (upper_param > 0) {
            if (ub := upper_enc) stmt.bindBlob(upper_param, ub) catch return IDBError.StorageError;
        }
        const has_row = stmt.step() catch return IDBError.StorageError;
        if (!has_row) return 0;
        return @intCast(stmt.columnInt(0));
    }

    fn makeIndexHandle(index_id: i64, is_unique: bool, multi_entry: bool): IDBIndex {
        let idx = IDBIndex {
            db: _.db,
            index_id: index_id,
            store_id: _.store_id,
            is_unique: is_unique,
            multi_entry: multi_entry,
            readonly: _.readonly,
            tx_state: _.tx_state,
            has_store_key_path: _.has_key_path,
            store_key_path_buf: undefined,
            store_key_path_len: _.key_path_len,
        };
        if (_.has_key_path && _.key_path_len > 0) {
            @memcpy(idx.store_key_path_buf[0.._.key_path_len], _.key_path_buf[0.._.key_path_len]);
        }
        return idx;
    }

    pub fn createIndex(*_, alloc: std.mem.Allocator, name: []const u8, key_path: []const u8, opts: IndexOptions): IDBIndex! {
        _.ensureActive()?;
        if (_.readonly) return IDBError.ReadOnlyError;
        if (_.tx_state != null && _.tx_mode != IDBTransactionMode.VersionChange) {
            return IDBError.InvalidStateError;
        }
        if (name.len == 0 || key_path.len == 0) return IDBError.DataError;
        if (opts.multi_entry && isCompoundKeyPath(key_path)) {
            return IDBError.DataError;
        }

        _.db.savepoint("_idb_create_idx") catch return IDBError.StorageError;
        let sp_active = true;
        errdefer {
            if (sp_active) {
                * = _.db.rollbackTo("_idb_create_idx") catch {};
                * = _.db.releaseSavepoint("_idb_create_idx") catch {};
            }
        }

        {
            let ins = _.db.prepare(
                "INSERT INTO _idb_indexes (store_id, name, key_path, is_unique, multi_entry) VALUES (?1, ?2, ?3, ?4, ?5)",
            ) catch return IDBError.StorageError;
            defer ins.close();
            ins.bindInt(1, _.store_id) catch return IDBError.StorageError;
            ins.bindText(2, name) catch return IDBError.StorageError;
            ins.bindText(3, key_path) catch return IDBError.StorageError;
            ins.bindInt(4, if (opts.unique) 1 else 0) catch return IDBError.StorageError;
            ins.bindInt(5, if (opts.multi_entry) 1 else 0) catch return IDBError.StorageError;
            ins.run() catch {
                if ((_.db.errcode() & 0xFF) == SQLITE_CONSTRAINT) {
                    return IDBError.ConstraintError;
                }
                return IDBError.StorageError;
            };
        }

        const idx_id = _.db.lastInsertRowid();

        // Backfill existing records into the newly created index
        {
            let scan = _.db.prepare(
                "SELECT record_id, key_sort, value FROM _idb_records WHERE store_id = ?1",
            ) catch return IDBError.StorageError;
            defer scan.close();
            scan.bindInt(1, _.store_id) catch return IDBError.StorageError;

            while (true) {
                const has_row = scan.step() catch return IDBError.StorageError;
                if (!has_row) break;
                const rec_id = scan.columnInt(0);
                const pk_sort = scan.columnBlob(1);
                const val = scan.columnBlob(2);
                indexRecordForSingleIndex(
                    _.db,
                    alloc,
                    idx_id,
                    key_path,
                    opts.unique,
                    opts.multi_entry,
                    rec_id,
                    pk_sort,
                    val,
                )?;
            }
        }

        _.db.releaseSavepoint("_idb_create_idx") catch return IDBError.StorageError;
        sp_active = false;

        return _.makeIndexHandle(idx_id, opts.unique, opts.multi_entry);
    }

    pub fn createIndexCompound(
        *_,
        alloc: std.mem.Allocator,
        name: []const u8,
        key_paths: []const []const u8,
        opts: IndexOptions,
    ): IDBIndex! {
        if (opts.multi_entry) {
            return IDBError.DataError;
        }
        const serialized = serializeKeyPaths(alloc, key_paths)?;
        defer {
            unsafe {
                alloc.free(serialized);
            }
        }
        return _.createIndex(alloc, name, serialized, opts);
    }

    pub fn deleteIndex(*_, name: []const u8): void! {
        _.ensureActive()?;
        if (_.readonly) return IDBError.ReadOnlyError;
        if (_.tx_state != null && _.tx_mode != IDBTransactionMode.VersionChange) {
            return IDBError.InvalidStateError;
        }

        let idx_id: i64 = 0;
        {
            let sel = _.db.prepare(
                "SELECT index_id FROM _idb_indexes WHERE store_id = ?1 AND name = ?2",
            ) catch return IDBError.StorageError;
            defer sel.close();
            sel.bindInt(1, _.store_id) catch return IDBError.StorageError;
            sel.bindText(2, name) catch return IDBError.StorageError;
            if (!(sel.step() catch return IDBError.StorageError)) {
                return IDBError.NotFoundError;
            }
            idx_id = sel.columnInt(0);
        }

        {
            let d1 = _.db.prepare("DELETE FROM _idb_index_entries WHERE index_id = ?1") catch return IDBError.StorageError;
            defer d1.close();
            d1.bindInt(1, idx_id) catch return IDBError.StorageError;
            d1.run() catch return IDBError.StorageError;
        }
        {
            let d2 = _.db.prepare("DELETE FROM _idb_indexes WHERE index_id = ?1") catch return IDBError.StorageError;
            defer d2.close();
            d2.bindInt(1, idx_id) catch return IDBError.StorageError;
            d2.run() catch return IDBError.StorageError;
        }
    }

    pub fn index(*_, name: []const u8): IDBIndex! {
        _.ensureActive()?;
        let stmt = _.db.prepare(
            "SELECT index_id, is_unique, multi_entry FROM _idb_indexes WHERE store_id = ?1 AND name = ?2",
        ) catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindInt(1, _.store_id) catch return IDBError.StorageError;
        stmt.bindText(2, name) catch return IDBError.StorageError;
        const has_row = stmt.step() catch return IDBError.StorageError;
        if (!has_row) {
            return IDBError.NotFoundError;
        }
        return _.makeIndexHandle(stmt.columnInt(0), stmt.columnInt(1) != 0, stmt.columnInt(2) != 0);
    }

    pub fn indexNames(*_, alloc: std.mem.Allocator): ([][]u8)! {
        _.ensureActive()?;
        let stmt = _.db.prepare(
            "SELECT name FROM _idb_indexes WHERE store_id = ?1 ORDER BY name ASC",
        ) catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindInt(1, _.store_id) catch return IDBError.StorageError;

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
        const owned = unsafe { alloc.dupe([]u8, list.asSlice()) } catch return IDBError.OutOfMemory;
        list.deinit();
        return owned;
    }

    pub fn openCursor(*_, alloc: std.mem.Allocator, range_opt: IDBKeyRange?, direction: IDBCursorDirection): IDBCursor! {
        _.ensureActive()?;
        const recs = _.queryRecords(alloc, range_opt, direction, 0)?;
        const kp_opt: ([]const u8)? = if (_.has_key_path) _.key_path_buf[0.._.key_path_len] else null;
        return IDBCursor.initBound(
            alloc,
            recs,
            direction,
            _.db,
            _.store_id,
            false,
            _.readonly,
            _.tx_state,
            kp_opt,
        );
    }
}
