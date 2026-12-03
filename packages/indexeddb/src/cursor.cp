// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB Cursor supporting Next, Prev, NextUnique, PrevUnique iteration and continueTo().

import std from "std";
import { IDBCursorDirection } from "./types.cp";
import { IDBKey, IDBRecord, freeRecords } from "./key.cp";

pub struct IDBCursor {
    pub records: []IDBRecord = "",
    pub pos: usize = 0,
    pub direction: IDBCursorDirection = IDBCursorDirection.Next,
    pub alloc: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(alloc: std.mem.Allocator, records: []IDBRecord, direction: IDBCursorDirection): IDBCursor {
        return IDBCursor {
            records: records,
            pos: 0,
            direction: direction,
            alloc: alloc,
        };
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

    pub fn deinit(*_) {
        if (_.records.len > 0) {
            freeRecords(_.alloc, _.records);
            _.records = "";
        }
        _.pos = 0;
    }
}
