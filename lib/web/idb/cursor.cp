// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB 3.0 Cursor supporting Next, Prev, NextUnique, PrevUnique,
// advance(), continueTo(), continuePrimaryKey(), update(), and delete().

import std from "std";
import { Database } from "cap:sqlite";
import { IDBError, IDBCursorDirection, IDBTransactionState } from "./types.cp";
import { IDBKey, IDBRecord, freeRecords, extractKeyFromJson, isUncloneablePayload } from "./key.cp";
import { updateRecordByPrimaryKey, deleteRecordByPrimaryKey } from "./storage_ops.cp";

let empty_records: [0]IDBRecord = [];

pub struct IDBCursor {
    pub records: []IDBRecord = &empty_records,
    pub pos: usize = 0,
    pub direction: IDBCursorDirection = IDBCursorDirection.Next,
    pub alloc: std.mem.Allocator = std.heap.page_allocator,
    pub db: (*Database)? = null,
    pub store_id: i64 = 0,
    pub is_index_cursor: bool = false,
    pub readonly: bool = false,
    pub tx_state: (*const IDBTransactionState)? = null,
    pub has_key_path: bool = false,
    pub key_path_buf: [256]u8 = undefined,
    pub key_path_len: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, records: []IDBRecord, direction: IDBCursorDirection): IDBCursor {
        return IDBCursor {
            records: records,
            pos: 0,
            direction: direction,
            alloc: alloc,
            db: null,
            store_id: 0,
            is_index_cursor: false,
            readonly: false,
            tx_state: null,
            has_key_path: false,
            key_path_buf: undefined,
            key_path_len: 0,
        };
    }

    pub static fn initBound(
        alloc: std.mem.Allocator,
        records: []IDBRecord,
        direction: IDBCursorDirection,
        db: *Database,
        store_id: i64,
        is_index_cursor: bool,
        readonly: bool,
        tx_state: (*const IDBTransactionState)?,
        key_path_opt: ([]const u8)?,
    ): IDBCursor {
        let cur = IDBCursor {
            records: records,
            pos: 0,
            direction: direction,
            alloc: alloc,
            db: db,
            store_id: store_id,
            is_index_cursor: is_index_cursor,
            readonly: readonly,
            tx_state: tx_state,
            has_key_path: false,
            key_path_buf: undefined,
            key_path_len: 0,
        };
        if (kp := key_path_opt) {
            if (kp.len > 0 && kp.len <= 256) {
                @memcpy(cur.key_path_buf[0..kp.len], kp);
                cur.key_path_len = kp.len;
                cur.has_key_path = true;
            }
        }
        return cur;
    }

    fn ensureActive(): void! {
        if (st := _.tx_state) {
            if (st.* != IDBTransactionState.Active) {
                return IDBError.TransactionInactiveError;
            }
        }
    }

    pub fn hasValue(): bool {
        return _.pos < _.records.len;
    }

    pub fn len(): usize {
        return _.records.len;
    }

    pub fn key(): IDBKey? {
        if (_.pos >= _.records.len) return null;
        return _.records[_.pos].key;
    }

    pub fn primaryKey(): IDBKey? {
        if (_.pos >= _.records.len) return null;
        return _.records[_.pos].primary_key;
    }

    pub fn value(): ([]const u8)? {
        if (_.pos >= _.records.len) return null;
        return _.records[_.pos].value;
    }

    pub fn advance(*_, count: usize): bool {
        if (count == 0) return _.hasValue();
        if (_.pos + count >= _.records.len) {
            _.pos = _.records.len;
            return false;
        }
        _.pos += count;
        return true;
    }

    pub fn next(*_): bool {
        return _.advance(1);
    }

    /// Advance the cursor to the first record whose key is >= target_key (forward)
    /// or <= target_key (reverse).
    pub fn continueTo(*_, target_key: IDBKey): bool {
        const rev = _.direction.isReverse();
        if (_.pos < _.records.len) {
            _.pos += 1;
        }
        while (_.pos < _.records.len) : (_.pos += 1) {
            const cmp = IDBKey.compare(_.records[_.pos].key, target_key);
            if (!rev && cmp >= 0) {
                return true;
            }
            if (rev && cmp <= 0) {
                return true;
            }
        }
        return false;
    }

    /// W3C IndexedDB 3.0 continuePrimaryKey(key, primaryKey):
    /// Valid only on index cursors with direction Next or Prev (not Unique).
    /// Advances to the first record whose (key, primaryKey) >= (target_key, target_primary_key)
    /// for Next, or <= for Prev. Target must be strictly ahead of current cursor position.
    pub fn continuePrimaryKey(*_, target_key: IDBKey, target_primary_key: IDBKey): bool! {
        _.ensureActive()?;
        if (!_.is_index_cursor) {
            return IDBError.InvalidStateError;
        }
        if (_.direction.isUnique()) {
            return IDBError.InvalidStateError;
        }
        target_key.validate()?;
        target_primary_key.validate()?;

        if (!_.hasValue()) {
            return false;
        }

        const rev = _.direction.isReverse();
        const cur_k_cmp = IDBKey.compare(target_key, _.records[_.pos].key);
        const cur_pk_cmp = IDBKey.compare(target_primary_key, _.records[_.pos].primary_key);

        if (!rev) {
            if (cur_k_cmp < 0 || (cur_k_cmp == 0 && cur_pk_cmp <= 0)) {
                return IDBError.DataError;
            }
        } else {
            if (cur_k_cmp > 0 || (cur_k_cmp == 0 && cur_pk_cmp >= 0)) {
                return IDBError.DataError;
            }
        }

        _.pos += 1;
        while (_.pos < _.records.len) : (_.pos += 1) {
            const k_cmp = IDBKey.compare(_.records[_.pos].key, target_key);
            const pk_cmp = IDBKey.compare(_.records[_.pos].primary_key, target_primary_key);
            if (!rev) {
                if (k_cmp > 0 || (k_cmp == 0 && pk_cmp >= 0)) {
                    return true;
                }
            } else {
                if (k_cmp < 0 || (k_cmp == 0 && pk_cmp <= 0)) {
                    return true;
                }
            }
        }
        return false;
    }

    /// Update the value of the record at the current cursor position.
    /// Synchronizes main table and all secondary indexes (enforcing unique constraints).
    /// Returns a cloned primary key of the updated record.
    pub fn update(*_, new_value: []const u8): IDBKey! {
        _.ensureActive()?;
        if (_.readonly) {
            return IDBError.ReadOnlyError;
        }
        if (!_.hasValue()) {
            return IDBError.InvalidStateError;
        }
        if (isUncloneablePayload(new_value)) {
            return IDBError.DataCloneError;
        }
        const db_ptr = _.db orelse return IDBError.InvalidStateError;

        const cur_pk = _.records[_.pos].primary_key;
        if (_.has_key_path) {
            const kp = _.key_path_buf[0.._.key_path_len];
            const extracted_opt = extractKeyFromJson(_.alloc, new_value, kp)?;
            if (extracted := extracted_opt) {
                let ek = extracted;
                defer ek.deinit(_.alloc);
                if (!ek.equals(cur_pk)) {
                    return IDBError.DataError;
                }
            } else {
                return IDBError.DataError;
            }
        }

        updateRecordByPrimaryKey(db_ptr, _.alloc, _.store_id, cur_pk, new_value)?;

        const dup_val = unsafe { _.alloc.dupe(u8, new_value) } catch return IDBError.OutOfMemory;
        if (_.records[_.pos].value.len > 0) {
            unsafe {
                _.alloc.free(_.records[_.pos].value);
            }
        }
        _.records[_.pos].value = dup_val;
        return cur_pk.clone(_.alloc);
    }

    /// Delete the record at the current cursor position from the object store and all its indexes.
    pub fn delete(*_): void! {
        _.ensureActive()?;
        if (_.readonly) {
            return IDBError.ReadOnlyError;
        }
        if (!_.hasValue()) {
            return IDBError.InvalidStateError;
        }
        const db_ptr = _.db orelse return IDBError.InvalidStateError;
        deleteRecordByPrimaryKey(db_ptr, _.alloc, _.store_id, _.records[_.pos].primary_key)?;
    }

    pub fn deinit(*_) {
        if (_.records.len > 0) {
            freeRecords(_.alloc, _.records);
            _.records = &empty_records;
        }
        _.pos = 0;
    }
}
