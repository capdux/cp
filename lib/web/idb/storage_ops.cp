// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// Shared low-level SQLite record & index maintenance operations used by both
// IDBObjectStore and IDBCursor (update/delete/multiEntry/compound index sync).

import std from "std";
import { ManagedVec } from "cap:col";
import { Database, SQLITE_CONSTRAINT } from "cap:sqlite";
import { IDBError } from "./types.cp";
import {
    IDBKey,
    freeKeys,
    extractKeyFromJson,
    extractMultiEntryKeysFromJson,
    isUncloneablePayload,
} from "./key.cp";

pub struct IndexMeta {
    pub index_id: i64,
    pub key_path: []u8,
    pub is_unique: bool,
    pub multi_entry: bool,
}

pub fn loadStoreIndexes(db: *Database, alloc: std.mem.Allocator, store_id: i64): ([]IndexMeta)! {
    let stmt = db.prepare(
        "SELECT index_id, key_path, is_unique, multi_entry FROM _idb_indexes WHERE store_id = ?1 ORDER BY index_id ASC",
    ) catch return IDBError.StorageError;
    defer stmt.close();
    stmt.bindInt(1, store_id) catch return IDBError.StorageError;

    let list = ManagedVec<IndexMeta>.init(alloc);
    errdefer {
        let i: usize = 0;
        while (i < list.items.len) : (i += 1) {
            unsafe {
                alloc.free(list.items[i].key_path);
            }
        }
        list.deinit();
    }

    while (true) {
        const has_row = stmt.step() catch return IDBError.StorageError;
        if (!has_row) break;
        const id = stmt.columnInt(0);
        const kp = unsafe { alloc.dupe(u8, stmt.columnText(1)) } catch return IDBError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(kp);
            }
        }
        const uniq = stmt.columnInt(2) != 0;
        const multi = stmt.columnInt(3) != 0;
        list.push(IndexMeta {
            index_id: id,
            key_path: kp,
            is_unique: uniq,
            multi_entry: multi,
        }) catch return IDBError.OutOfMemory;
    }
    const owned = unsafe { alloc.dupe(IndexMeta, list.asSlice()) } catch return IDBError.OutOfMemory;
    list.deinit();
    return owned;
}

pub fn freeStoreIndexes(alloc: std.mem.Allocator, list: []IndexMeta) {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        unsafe {
            alloc.free(list[i].key_path);
        }
    }
    if (list.len > 0) {
        unsafe {
            alloc.free(list);
        }
    }
}

pub fn insertSingleIndexEntry(
    db: *Database,
    index_id: i64,
    idx_sort: []const u8,
    pk_sort: []const u8,
    record_id: i64,
    is_unique: bool,
): void! {
    let ins = db.prepare(
        "INSERT INTO _idb_index_entries (index_id, index_key_sort, primary_key_sort, record_id, is_unique) " ++
        "VALUES (?1, ?2, ?3, ?4, ?5)",
    ) catch return IDBError.StorageError;
    defer ins.close();
    ins.bindInt(1, index_id) catch return IDBError.StorageError;
    ins.bindBlob(2, idx_sort) catch return IDBError.StorageError;
    ins.bindBlob(3, pk_sort) catch return IDBError.StorageError;
    ins.bindInt(4, record_id) catch return IDBError.StorageError;
    ins.bindInt(5, if (is_unique) 1 else 0) catch return IDBError.StorageError;
    ins.run() catch {
        if ((db.errcode() & 0xFF) == SQLITE_CONSTRAINT) {
            return IDBError.ConstraintError;
        }
        return IDBError.StorageError;
    };
}

pub fn indexRecordForSingleIndex(
    db: *Database,
    alloc: std.mem.Allocator,
    index_id: i64,
    key_path: []const u8,
    is_unique: bool,
    multi_entry: bool,
    record_id: i64,
    pk_sort: []const u8,
    value: []const u8,
): void! {
    if (multi_entry) {
        const keys = extractMultiEntryKeysFromJson(alloc, value, key_path)?;
        defer freeKeys(alloc, keys);
        let k_idx: usize = 0;
        while (k_idx < keys.len) : (k_idx += 1) {
            const idx_sort = keys[k_idx].encodeOrdered(alloc)?;
            defer {
                unsafe {
                    alloc.free(idx_sort);
                }
            }
            insertSingleIndexEntry(db, index_id, idx_sort, pk_sort, record_id, is_unique)?;
        }
        return;
    }

    const idx_key_opt = extractKeyFromJson(alloc, value, key_path)?;
    if (idx_key_val := idx_key_opt) {
        let idx_key = idx_key_val;
        defer idx_key.deinit(alloc);
        const idx_sort = idx_key.encodeOrdered(alloc)?;
        defer {
            unsafe {
                alloc.free(idx_sort);
            }
        }
        insertSingleIndexEntry(db, index_id, idx_sort, pk_sort, record_id, is_unique)?;
    }
}

pub fn indexRecordAllIndexes(
    db: *Database,
    alloc: std.mem.Allocator,
    store_id: i64,
    record_id: i64,
    pk_sort: []const u8,
    value: []const u8,
): void! {
    const indexes = loadStoreIndexes(db, alloc, store_id)?;
    defer freeStoreIndexes(alloc, indexes);

    let i: usize = 0;
    while (i < indexes.len) : (i += 1) {
        const meta = indexes[i];
        indexRecordForSingleIndex(
            db,
            alloc,
            meta.index_id,
            meta.key_path,
            meta.is_unique,
            meta.multi_entry,
            record_id,
            pk_sort,
            value,
        )?;
    }
}

pub fn updateRecordByPrimaryKey(
    db: *Database,
    alloc: std.mem.Allocator,
    store_id: i64,
    primary_key: IDBKey,
    new_value: []const u8,
): void! {
    if (isUncloneablePayload(new_value)) {
        return IDBError.DataCloneError;
    }
    const pk_sort = primary_key.encodeOrdered(alloc)?;
    defer {
        unsafe {
            alloc.free(pk_sort);
        }
    }

    db.savepoint("_idb_cursor_upd") catch return IDBError.StorageError;
    let sp_active = true;
    errdefer {
        if (sp_active) {
            * = db.rollbackTo("_idb_cursor_upd") catch {};
            * = db.releaseSavepoint("_idb_cursor_upd") catch {};
        }
    }

    let record_id: i64 = 0;
    {
        let sel = db.prepare("SELECT record_id FROM _idb_records WHERE store_id = ?1 AND key_sort = ?2") catch return IDBError.StorageError;
        defer sel.close();
        sel.bindInt(1, store_id) catch return IDBError.StorageError;
        sel.bindBlob(2, pk_sort) catch return IDBError.StorageError;
        if (!(sel.step() catch return IDBError.StorageError)) {
            return IDBError.NotFoundError;
        }
        record_id = sel.columnInt(0);
    }

    {
        let del_idx = db.prepare("DELETE FROM _idb_index_entries WHERE record_id = ?1") catch return IDBError.StorageError;
        defer del_idx.close();
        del_idx.bindInt(1, record_id) catch return IDBError.StorageError;
        del_idx.run() catch return IDBError.StorageError;
    }

    {
        let upd = db.prepare("UPDATE _idb_records SET value = ?1 WHERE record_id = ?2") catch return IDBError.StorageError;
        defer upd.close();
        upd.bindBlob(1, new_value) catch return IDBError.StorageError;
        upd.bindInt(2, record_id) catch return IDBError.StorageError;
        upd.run() catch return IDBError.StorageError;
    }

    indexRecordAllIndexes(db, alloc, store_id, record_id, pk_sort, new_value)?;

    db.releaseSavepoint("_idb_cursor_upd") catch return IDBError.StorageError;
    sp_active = false;
}

pub fn deleteRecordByPrimaryKey(
    db: *Database,
    alloc: std.mem.Allocator,
    store_id: i64,
    primary_key: IDBKey,
): void! {
    const pk_sort = primary_key.encodeOrdered(alloc)?;
    defer {
        unsafe {
            alloc.free(pk_sort);
        }
    }

    let rec_id: i64 = 0;
    {
        let sel = db.prepare("SELECT record_id FROM _idb_records WHERE store_id = ?1 AND key_sort = ?2") catch return IDBError.StorageError;
        defer sel.close();
        sel.bindInt(1, store_id) catch return IDBError.StorageError;
        sel.bindBlob(2, pk_sort) catch return IDBError.StorageError;
        if (sel.step() catch return IDBError.StorageError) {
            rec_id = sel.columnInt(0);
        }
    }
    if (rec_id == 0) return;

    {
        let del_idx = db.prepare("DELETE FROM _idb_index_entries WHERE record_id = ?1") catch return IDBError.StorageError;
        defer del_idx.close();
        del_idx.bindInt(1, rec_id) catch return IDBError.StorageError;
        del_idx.run() catch return IDBError.StorageError;
    }
    {
        let del_rec = db.prepare("DELETE FROM _idb_records WHERE record_id = ?1") catch return IDBError.StorageError;
        defer del_rec.close();
        del_rec.bindInt(1, rec_id) catch return IDBError.StorageError;
        del_rec.run() catch return IDBError.StorageError;
    }
}
