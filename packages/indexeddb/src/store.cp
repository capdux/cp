// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB ObjectStore (IDBObjectStore) backed by cap:sqlite with CRUD, autoIncrement,
// secondary index maintenance, range queries, and cursor iteration.

import std from "std";
import { Database, SQLITE_CONSTRAINT } from "cap:sqlite";
import { IDBError, IDBCursorDirection, IndexOptions } from "./types.cp";
import { IDBKey, IDBKeyKind, IDBRecord, extractKeyFromJson } from "./key.cp";
import { IDBKeyRange } from "./range.cp";
import { IDBCursor } from "./cursor.cp";
import { IDBIndex } from "./index_store.cp";

struct IndexMeta {
    index_id: i64,
    key_path: []u8,
    is_unique: bool,
}

pub struct IDBObjectStore {
    pub db: *Database,
    pub store_id: i64 = 0,
    pub auto_increment: bool = false,
    pub has_key_path: bool = false,
    pub key_path_buf: [256]u8 = undefined,
    pub key_path_len: usize = 0,
    pub readonly: bool = false,

    pub static fn init(
        db: *Database,
        store_id: i64,
        key_path_opt: ([]const u8)?,
        auto_increment: bool,
        readonly: bool,
    ): IDBObjectStore {
        let store = IDBObjectStore {
            db: db,
            store_id: store_id,
            auto_increment: auto_increment,
            has_key_path: false,
            key_path_buf: undefined,
            key_path_len: 0,
            readonly: readonly,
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

    pub fn keyPath(): ([]const u8)? {
        if (!_.has_key_path) return null;
        return _.key_path_buf[0.._.key_path_len];
    }

    fn nextAutoKey(*_): f64! {
        let sel = _.db.prepare("SELECT generator FROM _idb_stores WHERE store_id = ?1") catch return IDBError.StorageError;
        defer sel.close();
        sel.bindInt(1, _.store_id) catch return IDBError.StorageError;
        const has_row = sel.step() catch return IDBError.StorageError;
        if (!has_row) return IDBError.NotFoundError;
        const next_gen: i64 = sel.columnInt(0) + 1;

        let upd = _.db.prepare("UPDATE _idb_stores SET generator = ?1 WHERE store_id = ?2") catch return IDBError.StorageError;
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
        const floor_val: i64 = @intFromFloat(@floor(key.num));
        let upd = _.db.prepare(
            "UPDATE _idb_stores SET generator = ?1 WHERE store_id = ?2 AND generator < ?1",
        ) catch return IDBError.StorageError;
        defer upd.close();
        upd.bindInt(1, floor_val) catch return IDBError.StorageError;
        upd.bindInt(2, _.store_id) catch return IDBError.StorageError;
        upd.run() catch return IDBError.StorageError;
    }

    fn loadIndexes(*_, alloc: std.mem.Allocator): ([]IndexMeta)! {
        let stmt = _.db.prepare(
            "SELECT index_id, key_path, is_unique FROM _idb_indexes WHERE store_id = ?1 ORDER BY index_id ASC",
        ) catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindInt(1, _.store_id) catch return IDBError.StorageError;

        let list: std.ArrayListUnmanaged(IndexMeta) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) : (i += 1) {
                alloc.free(list.items[i].key_path);
            }
            list.deinit(alloc);
        }

        while (true) {
            const has_row = stmt.step() catch return IDBError.StorageError;
            if (!has_row) break;
            const id = stmt.columnInt(0);
            const kp = alloc.dupe(u8, stmt.columnText(1)) catch return IDBError.OutOfMemory;
            errdefer alloc.free(kp);
            const uniq = stmt.columnInt(2) != 0;
            list.append(alloc, IndexMeta {
                index_id: id,
                key_path: kp,
                is_unique: uniq,
            }) catch return IDBError.OutOfMemory;
        }
        return list.toOwnedSlice(alloc) catch return IDBError.OutOfMemory;
    }

    fn freeIndexes(alloc: std.mem.Allocator, list: []IndexMeta) {
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            alloc.free(list[i].key_path);
        }
        if (list.len > 0) {
            alloc.free(list);
        }
    }

    fn indexRecord(*_, alloc: std.mem.Allocator, record_id: i64, pk_sort: []const u8, value: []const u8): void! {
        const indexes = _.loadIndexes(alloc)?;
        defer IDBObjectStore.freeIndexes(alloc, indexes);

        let i: usize = 0;
        while (i < indexes.len) : (i += 1) {
            const idx_meta = indexes[i];
            const idx_key_opt = extractKeyFromJson(alloc, value, idx_meta.key_path)?;
            if (idx_key_val := idx_key_opt) {
                let idx_key = idx_key_val;
                defer idx_key.deinit(alloc);
                const idx_sort = idx_key.encodeOrdered(alloc)?;
                defer alloc.free(idx_sort);

                let ins = _.db.prepare(
                    "INSERT INTO _idb_index_entries (index_id, index_key_sort, primary_key_sort, record_id, is_unique) " ++
                    "VALUES (?1, ?2, ?3, ?4, ?5)",
                ) catch return IDBError.StorageError;
                defer ins.close();
                ins.bindInt(1, idx_meta.index_id) catch return IDBError.StorageError;
                ins.bindBlob(2, idx_sort) catch return IDBError.StorageError;
                ins.bindBlob(3, pk_sort) catch return IDBError.StorageError;
                ins.bindInt(4, record_id) catch return IDBError.StorageError;
                ins.bindInt(5, if (idx_meta.is_unique) 1 else 0) catch return IDBError.StorageError;
                ins.run() catch {
                    if ((_.db.errcode() & 0xFF) == SQLITE_CONSTRAINT) {
                        return IDBError.ConstraintError;
                    }
                    return IDBError.StorageError;
                };
            }
        }
    }

    fn writeRecord(*_, alloc: std.mem.Allocator, key_opt: IDBKey?, value: []const u8, no_overwrite: bool): IDBKey! {
        if (_.readonly) {
            return IDBError.ReadOnlyError;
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
        defer alloc.free(pk_sort);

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
        _.indexRecord(alloc, record_id, pk_sort, value)?;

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
        const pk_sort = key.encodeOrdered(alloc)?;
        defer alloc.free(pk_sort);

        let stmt = _.db.prepare("SELECT value FROM _idb_records WHERE store_id = ?1 AND key_sort = ?2") catch return IDBError.StorageError;
        defer stmt.close();
        stmt.bindInt(1, _.store_id) catch return IDBError.StorageError;
        stmt.bindBlob(2, pk_sort) catch return IDBError.StorageError;
        const has_row = stmt.step() catch return IDBError.StorageError;
        if (!has_row) return null;
        return alloc.dupe(u8, stmt.columnBlob(0)) catch return IDBError.OutOfMemory;
    }

    pub fn queryRecords(
        *_,
        alloc: std.mem.Allocator,
        range_opt: IDBKeyRange?,
        direction: IDBCursorDirection,
        limit: usize,
    ): ([]IDBRecord)! {
        let lower_enc: ([]u8)? = null;
        let upper_enc: ([]u8)? = null;
        defer {
            if (lb := lower_enc) alloc.free(lb);
            if (ub := upper_enc) alloc.free(ub);
        }

        let sql_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer sql_buf.deinit(alloc);
        sql_buf.appendSlice(alloc, "SELECT key_sort, value FROM _idb_records WHERE store_id = ?1") catch return IDBError.OutOfMemory;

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
                    sql_buf.appendSlice(alloc, " AND key_sort > ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(alloc, " AND key_sort >= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.append(alloc, @intCast('0' + lower_param)) catch return IDBError.OutOfMemory;
            }
            if (hi := r.upper) {
                upper_enc = hi.encodeOrdered(alloc)?;
                upper_param = next_param;
                next_param += 1;
                if (r.upper_open) {
                    sql_buf.appendSlice(alloc, " AND key_sort < ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(alloc, " AND key_sort <= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.append(alloc, @intCast('0' + upper_param)) catch return IDBError.OutOfMemory;
            }
        }

        if (direction.isReverse()) {
            sql_buf.appendSlice(alloc, " ORDER BY key_sort DESC") catch return IDBError.OutOfMemory;
        } else {
            sql_buf.appendSlice(alloc, " ORDER BY key_sort ASC") catch return IDBError.OutOfMemory;
        }

        let limit_param: i32 = 0;
        if (limit > 0) {
            limit_param = next_param;
            next_param += 1;
            sql_buf.appendSlice(alloc, " LIMIT ?") catch return IDBError.OutOfMemory;
            sql_buf.append(alloc, @intCast('0' + limit_param)) catch return IDBError.OutOfMemory;
        }

        let stmt = _.db.prepare(sql_buf.items) catch return IDBError.StorageError;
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

        let out: std.ArrayListUnmanaged(IDBRecord) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < out.items.len) : (i += 1) {
                out.items[i].deinit(alloc);
            }
            out.deinit(alloc);
        }

        while (true) {
            const has_row = stmt.step() catch return IDBError.StorageError;
            if (!has_row) break;
            const key_blob = stmt.columnBlob(0);
            let k1 = IDBKey.decodeOrdered(alloc, key_blob)?;
            errdefer k1.deinit(alloc);
            let k2 = IDBKey.decodeOrdered(alloc, key_blob)?;
            errdefer k2.deinit(alloc);
            const val = alloc.dupe(u8, stmt.columnBlob(1)) catch return IDBError.OutOfMemory;
            errdefer alloc.free(val);

            out.append(alloc, IDBRecord {
                key: k1,
                primary_key: k2,
                value: val,
            }) catch return IDBError.OutOfMemory;
        }
        return out.toOwnedSlice(alloc) catch return IDBError.OutOfMemory;
    }

    pub fn getAll(*_, alloc: std.mem.Allocator, range_opt: IDBKeyRange?, limit: usize): ([]IDBRecord)! {
        return _.queryRecords(alloc, range_opt, IDBCursorDirection.Next, limit);
    }

    pub fn delete(*_, alloc: std.mem.Allocator, key: IDBKey): void! {
        if (_.readonly) return IDBError.ReadOnlyError;
        const pk_sort = key.encodeOrdered(alloc)?;
        defer alloc.free(pk_sort);

        let rec_id: i64 = 0;
        {
            let sel = _.db.prepare("SELECT record_id FROM _idb_records WHERE store_id = ?1 AND key_sort = ?2") catch return IDBError.StorageError;
            defer sel.close();
            sel.bindInt(1, _.store_id) catch return IDBError.StorageError;
            sel.bindBlob(2, pk_sort) catch return IDBError.StorageError;
            if (sel.step() catch return IDBError.StorageError) {
                rec_id = sel.columnInt(0);
            }
        }
        if (rec_id == 0) return;

        {
            let del_idx = _.db.prepare("DELETE FROM _idb_index_entries WHERE record_id = ?1") catch return IDBError.StorageError;
            defer del_idx.close();
            del_idx.bindInt(1, rec_id) catch return IDBError.StorageError;
            del_idx.run() catch return IDBError.StorageError;
        }
        {
            let del_rec = _.db.prepare("DELETE FROM _idb_records WHERE record_id = ?1") catch return IDBError.StorageError;
            defer del_rec.close();
            del_rec.bindInt(1, rec_id) catch return IDBError.StorageError;
            del_rec.run() catch return IDBError.StorageError;
        }
    }

    pub fn clear(*_): void! {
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
        let lower_enc: ([]u8)? = null;
        let upper_enc: ([]u8)? = null;
        defer {
            if (lb := lower_enc) alloc.free(lb);
            if (ub := upper_enc) alloc.free(ub);
        }

        let sql_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer sql_buf.deinit(alloc);
        sql_buf.appendSlice(alloc, "SELECT COUNT(*) FROM _idb_records WHERE store_id = ?1") catch return IDBError.OutOfMemory;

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
                    sql_buf.appendSlice(alloc, " AND key_sort > ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(alloc, " AND key_sort >= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.append(alloc, @intCast('0' + lower_param)) catch return IDBError.OutOfMemory;
            }
            if (hi := r.upper) {
                upper_enc = hi.encodeOrdered(alloc)?;
                upper_param = next_param;
                next_param += 1;
                if (r.upper_open) {
                    sql_buf.appendSlice(alloc, " AND key_sort < ?") catch return IDBError.OutOfMemory;
                } else {
                    sql_buf.appendSlice(alloc, " AND key_sort <= ?") catch return IDBError.OutOfMemory;
                }
                sql_buf.append(alloc, @intCast('0' + upper_param)) catch return IDBError.OutOfMemory;
            }
        }

        let stmt = _.db.prepare(sql_buf.items) catch return IDBError.StorageError;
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

    pub fn createIndex(*_, alloc: std.mem.Allocator, name: []const u8, key_path: []const u8, opts: IndexOptions): IDBIndex! {
        if (_.readonly) return IDBError.ReadOnlyError;
        if (name.len == 0 || key_path.len == 0) return IDBError.DataError;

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
                const extracted = extractKeyFromJson(alloc, val, key_path)?;
                if (idx_key_val := extracted) {
                    let idx_key = idx_key_val;
                    defer idx_key.deinit(alloc);
                    const idx_sort = idx_key.encodeOrdered(alloc)?;
                    defer alloc.free(idx_sort);

                    let ins_e = _.db.prepare(
                        "INSERT INTO _idb_index_entries (index_id, index_key_sort, primary_key_sort, record_id, is_unique) " ++
                        "VALUES (?1, ?2, ?3, ?4, ?5)",
                    ) catch return IDBError.StorageError;
                    defer ins_e.close();
                    ins_e.bindInt(1, idx_id) catch return IDBError.StorageError;
                    ins_e.bindBlob(2, idx_sort) catch return IDBError.StorageError;
                    ins_e.bindBlob(3, pk_sort) catch return IDBError.StorageError;
                    ins_e.bindInt(4, rec_id) catch return IDBError.StorageError;
                    ins_e.bindInt(5, if (opts.unique) 1 else 0) catch return IDBError.StorageError;
                    ins_e.run() catch {
                        if ((_.db.errcode() & 0xFF) == SQLITE_CONSTRAINT) {
                            return IDBError.ConstraintError;
                        }
                        return IDBError.StorageError;
                    };
                }
            }
        }

        _.db.releaseSavepoint("_idb_create_idx") catch return IDBError.StorageError;
        sp_active = false;

        return IDBIndex {
            db: _.db,
            index_id: idx_id,
            store_id: _.store_id,
            is_unique: opts.unique,
            multi_entry: opts.multi_entry,
        };
    }

    pub fn index(*_, name: []const u8): IDBIndex! {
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
        return IDBIndex {
            db: _.db,
            index_id: stmt.columnInt(0),
            store_id: _.store_id,
            is_unique: stmt.columnInt(1) != 0,
            multi_entry: stmt.columnInt(2) != 0,
        };
    }

    pub fn openCursor(*_, alloc: std.mem.Allocator, range_opt: IDBKeyRange?, direction: IDBCursorDirection): IDBCursor! {
        const recs = _.queryRecords(alloc, range_opt, direction, 0)?;
        return IDBCursor.init(alloc, recs, direction);
    }
}
