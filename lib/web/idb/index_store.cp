// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB 3.0 Index (IDBIndex) backed by cap:sqlite _idb_index_entries,
// with transaction state guards and full bound IDBCursor support.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Database } from "cap:sqlite";
import { IDBError, IDBCursorDirection, IDBTransactionState } from "./types.cp";
import { IDBKey, IDBRecord, freeRecords } from "./key.cp";
import { IDBKeyRange } from "./range.cp";
import { IDBCursor } from "./cursor.cp";

pub struct IDBIndex {
    pub db: *Database,
    pub index_id: i64 = 0,
    pub store_id: i64 = 0,
    pub is_unique: bool = false,
    pub multi_entry: bool = false,
    pub readonly: bool = false,
    pub tx_state: (*const IDBTransactionState)? = null,
    pub has_store_key_path: bool = false,
    pub store_key_path_buf: [256]u8 = undefined,
    pub store_key_path_len: usize = 0,

    fn ensureActive(): void! {
        if (st := _.tx_state) {
            if (st.* != IDBTransactionState.Active) {
                return IDBError.TransactionInactiveError;
            }
        }
    }

    pub fn get(*_, alloc: std.mem.Allocator, key: IDBKey): (([]u8)?)! {
        _.ensureActive()?;
        const encoded = key.encodeOrdered(alloc)?;
        defer {
            unsafe {
                alloc.free(encoded);
            }
        }

        let stmt = _.db.prepare(
            "SELECT r.value FROM _idb_index_entries e " ++
            "JOIN _idb_records r ON r.record_id = e.record_id " ++
            "WHERE e.index_id = ?1 AND e.index_key_sort = ?2 " ++
            "ORDER BY e.primary_key_sort ASC LIMIT 1",
        ) catch return IDBError.StorageError;
        defer stmt.close();

        stmt.bindInt(1, _.index_id) catch return IDBError.StorageError;
        stmt.bindBlob(2, encoded) catch return IDBError.StorageError;
        const has_row = stmt.step() catch return IDBError.StorageError;
        if (!has_row) {
            return null;
        }
        const blob = stmt.columnBlob(0);
        return unsafe { alloc.dupe(u8, blob) } catch return IDBError.OutOfMemory;
    }

    pub fn getKey(*_, alloc: std.mem.Allocator, key: IDBKey): (IDBKey?)! {
        _.ensureActive()?;
        const encoded = key.encodeOrdered(alloc)?;
        defer {
            unsafe {
                alloc.free(encoded);
            }
        }

        let stmt = _.db.prepare(
            "SELECT e.primary_key_sort FROM _idb_index_entries e " ++
            "WHERE e.index_id = ?1 AND e.index_key_sort = ?2 " ++
            "ORDER BY e.primary_key_sort ASC LIMIT 1",
        ) catch return IDBError.StorageError;
        defer stmt.close();

        stmt.bindInt(1, _.index_id) catch return IDBError.StorageError;
        stmt.bindBlob(2, encoded) catch return IDBError.StorageError;
        const has_row = stmt.step() catch return IDBError.StorageError;
        if (!has_row) {
            return null;
        }
        const pk_blob = stmt.columnBlob(0);
        return IDBKey.decodeOrdered(alloc, pk_blob)?;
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

        sql_buf.appendSlice(
            "SELECT e.index_key_sort, e.primary_key_sort, r.value " ++
            "FROM _idb_index_entries e " ++
            "JOIN _idb_records r ON r.record_id = e.record_id " ++
            "WHERE e.index_id = ?1",
        ) catch return IDBError.OutOfMemory;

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
                    sql_buf.appendSlice(" AND e.index_key_sort > ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(" AND e.index_key_sort >= ?") catch return IDBError.OutOfMemory;
                }
                const digit: u8 = @intCast('0' + lower_param);
                sql_buf.appendByte(digit) catch return IDBError.OutOfMemory;
            }
            if (hi := r.upper) {
                upper_enc = hi.encodeOrdered(alloc)?;
                upper_param = next_param;
                next_param += 1;
                if (r.upper_open) {
                    sql_buf.appendSlice(" AND e.index_key_sort < ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(" AND e.index_key_sort <= ?") catch return IDBError.OutOfMemory;
                }
                const digit: u8 = @intCast('0' + upper_param);
                sql_buf.appendByte(digit) catch return IDBError.OutOfMemory;
            }
        }

        if (direction.isUnique()) {
            sql_buf.appendSlice(
                " AND e.primary_key_sort = (SELECT min(g.primary_key_sort) " ++
                "FROM _idb_index_entries g WHERE g.index_id = e.index_id AND g.index_key_sort = e.index_key_sort)",
            ) catch return IDBError.OutOfMemory;
        }

        if (direction.isReverse()) {
            sql_buf.appendSlice(" ORDER BY e.index_key_sort DESC, e.primary_key_sort DESC") catch return IDBError.OutOfMemory;
        } else {
            sql_buf.appendSlice(" ORDER BY e.index_key_sort ASC, e.primary_key_sort ASC") catch return IDBError.OutOfMemory;
        }

        let limit_param: i32 = 0;
        if (limit > 0) {
            limit_param = next_param;
            next_param += 1;
            sql_buf.appendSlice(" LIMIT ?") catch return IDBError.OutOfMemory;
            const digit: u8 = @intCast('0' + limit_param);
            sql_buf.appendByte(digit) catch return IDBError.OutOfMemory;
        }

        let stmt = _.db.prepare(sql_buf.asSlice()) catch return IDBError.StorageError;
        defer stmt.close();

        stmt.bindInt(1, _.index_id) catch return IDBError.StorageError;
        if (lower_param > 0) {
            if (lb := lower_enc) {
                stmt.bindBlob(lower_param, lb) catch return IDBError.StorageError;
            }
        }
        if (upper_param > 0) {
            if (ub := upper_enc) {
                stmt.bindBlob(upper_param, ub) catch return IDBError.StorageError;
            }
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
            let idx_key = IDBKey.decodeOrdered(alloc, stmt.columnBlob(0))?;
            errdefer idx_key.deinit(alloc);
            let pk = IDBKey.decodeOrdered(alloc, stmt.columnBlob(1))?;
            errdefer pk.deinit(alloc);
            const val = unsafe { alloc.dupe(u8, stmt.columnBlob(2)) } catch return IDBError.OutOfMemory;
            errdefer {
                unsafe {
                    alloc.free(val);
                }
            }

            out.push(IDBRecord {
                key: idx_key,
                primary_key: pk,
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
        sql_buf.appendSlice("SELECT COUNT(*) FROM _idb_index_entries WHERE index_id = ?1") catch return IDBError.OutOfMemory;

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
                    sql_buf.appendSlice(" AND index_key_sort > ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(" AND index_key_sort >= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.appendByte(@intCast('0' + lower_param)) catch return IDBError.OutOfMemory;
            }
            if (hi := r.upper) {
                upper_enc = hi.encodeOrdered(alloc)?;
                upper_param = next_param;
                next_param += 1;
                if (r.upper_open) {
                    sql_buf.appendSlice(" AND index_key_sort < ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(" AND index_key_sort <= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.appendByte(@intCast('0' + upper_param)) catch return IDBError.OutOfMemory;
            }
        }

        let stmt = _.db.prepare(sql_buf.asSlice()) catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindInt(1, _.index_id) catch return IDBError.StorageError;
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

    pub fn openCursor(*_, alloc: std.mem.Allocator, range_opt: IDBKeyRange?, direction: IDBCursorDirection): IDBCursor! {
        _.ensureActive()?;
        const recs = _.queryRecords(alloc, range_opt, direction, 0)?;
        const kp_opt: ([]const u8)? = if (_.has_store_key_path) _.store_key_path_buf[0.._.store_key_path_len] else null;
        return IDBCursor.initBound(
            alloc,
            recs,
            direction,
            _.db,
            _.store_id,
            true,
            _.readonly,
            _.tx_state,
            kp_opt,
        );
    }
}
