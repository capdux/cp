// packages/rocksdb/src/write_batch.cp — RocksDB WriteBatch, WriteBatchWithTransaction, WriteBatchIterator

const std = @import("std");
import { encodeFixed64Le, decodeFixed64Le, encodeFixed32Le, decodeFixed32Le, encodeVarint64, decodeVarint64 } from "./error.cp";
import { ColumnFamilyHandle } from "./column_family.cp";

pub const MAX_BATCH_OPS: usize = 64;
pub const MAX_KEY_BYTES: usize = 64;
pub const MAX_VAL_BYTES: usize = 128;

pub enum WriteBatchOpKind {
    Put,
    Delete,
    SingleDelete,
    Merge,
    DeleteRange,
    LogData,
}

pub fn writeBatchOpTag(kind: WriteBatchOpKind, has_cf: bool): u8 {
    switch (kind) {
        WriteBatchOpKind.Put => return if (has_cf) 5 else 1,
        WriteBatchOpKind.Delete => return if (has_cf) 4 else 0,
        WriteBatchOpKind.SingleDelete => return if (has_cf) 8 else 7,
        WriteBatchOpKind.Merge => return if (has_cf) 6 else 2,
        WriteBatchOpKind.DeleteRange => return if (has_cf) 16 else 15,
        WriteBatchOpKind.LogData => return 3,
    }
}

pub struct WriteBatchEntry {
    pub kind: WriteBatchOpKind;
    pub cf_id: u32;
    pub key_buf: [MAX_KEY_BYTES]u8;
    pub key_len: usize;
    pub val_buf: [MAX_VAL_BYTES]u8;
    pub val_len: usize;
    pub ts_buf: [16]u8;
    pub ts_len: usize;

    pub static fn init(kind: WriteBatchOpKind, cf_id: u32, key_in: []const u8, val_in: []const u8): WriteBatchEntry {
        let e = std.mem.zeroes(WriteBatchEntry);
        e.kind = kind;
        e.cf_id = cf_id;
        let kn = if (key_in.len < MAX_KEY_BYTES) key_in.len else MAX_KEY_BYTES;
        @memcpy(e.key_buf[0..kn], key_in[0..kn]);
        e.key_len = kn;
        let vn = if (val_in.len < MAX_VAL_BYTES) val_in.len else MAX_VAL_BYTES;
        @memcpy(e.val_buf[0..vn], val_in[0..vn]);
        e.val_len = vn;
        return e;
    }

    pub fn key(*_): []const u8 { return _.key_buf[0.._.key_len]; }
    pub fn value(*_): []const u8 { return _.val_buf[0.._.val_len]; }
    pub fn timestamp(*_): []const u8 { return _.ts_buf[0.._.ts_len]; }
    pub fn encodedSize(): usize {
        return 1 + 4 + 2 + _.key_len + 2 + _.val_len + _.ts_len;
    }
}

pub struct WriteBatch {
    pub entries: [MAX_BATCH_OPS]WriteBatchEntry;
    pub count: usize;
    pub byte_size: usize;
    pub savepoints: [16]usize;
    pub savepoint_count: usize;
    pub sequence_number: u64;

    pub static fn new(): WriteBatch {
        let b = std.mem.zeroes(WriteBatch);
        b.byte_size = 12; // 8-byte seq + 4-byte count header
        return b;
    }

    pub static fn withCapacityBytes(cap: usize): WriteBatch {
        * = cap;
        return WriteBatch.new();
    }

    pub fn len(): usize { return _.count; }
    pub fn isEmpty(): bool { return _.count == 0; }
    pub fn sizeInBytes(): usize { return _.byte_size; }

    pub fn clear(*_) {
        _.count = 0;
        _.byte_size = 12;
        _.savepoint_count = 0;
    }

    pub fn put(*_, key: []const u8, value: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.Put, 0, key, value));
    }

    pub fn putCf(*_, cf: ColumnFamilyHandle, key: []const u8, value: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.Put, cf.id, key, value));
    }

    pub fn putWithTs(*_, key: []const u8, ts: []const u8, value: []const u8) {
        let e = WriteBatchEntry.init(WriteBatchOpKind.Put, 0, key, value);
        let tn = if (ts.len < 16) ts.len else 16;
        @memcpy(e.ts_buf[0..tn], ts[0..tn]);
        e.ts_len = tn;
        _.appendEntry(e);
    }

    pub fn merge(*_, key: []const u8, value: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.Merge, 0, key, value));
    }

    pub fn mergeCf(*_, cf: ColumnFamilyHandle, key: []const u8, value: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.Merge, cf.id, key, value));
    }

    pub fn delete(*_, key: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.Delete, 0, key, ""));
    }

    pub fn deleteCf(*_, cf: ColumnFamilyHandle, key: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.Delete, cf.id, key, ""));
    }

    pub fn singleDelete(*_, key: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.SingleDelete, 0, key, ""));
    }

    pub fn deleteRange(*_, from_key: []const u8, to_key: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.DeleteRange, 0, from_key, to_key));
    }

    pub fn deleteRangeCf(*_, cf: ColumnFamilyHandle, from_key: []const u8, to_key: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.DeleteRange, cf.id, from_key, to_key));
    }

    pub fn putLogData(*_, blob: []const u8) {
        _.appendEntry(WriteBatchEntry.init(WriteBatchOpKind.LogData, 0, "", blob));
    }

    pub fn setSavePoint(*_) {
        if (_.savepoint_count < 16) {
            _.savepoints[_.savepoint_count] = _.count;
            _.savepoint_count += 1;
        }
    }

    pub fn rollbackToSavePoint(*_): bool {
        if (_.savepoint_count == 0) { return false; }
        _.savepoint_count -= 1;
        let target = _.savepoints[_.savepoint_count];
        _.count = target;
        _.recomputeSize();
        return true;
    }

    pub fn popSavePoint(*_): bool {
        if (_.savepoint_count == 0) { return false; }
        _.savepoint_count -= 1;
        return true;
    }

    pub fn appendEntry(*_, entry: WriteBatchEntry) {
        if (_.count < MAX_BATCH_OPS) {
            _.entries[_.count] = entry;
            _.count += 1;
            _.byte_size += entry.encodedSize();
        }
    }

    pub fn recomputeSize(*_) {
        let total: usize = 12;
        let i: usize = 0;
        while (i < _.count) {
            total += _.entries[i].encodedSize();
            i += 1;
        }
        _.byte_size = total;
    }

    pub fn encodeHeader(out: *[12]u8) {
        let seq_buf = std.mem.zeroes([8]u8);
        encodeFixed64Le(_.sequence_number, &seq_buf);
        @memcpy(out[0..8], seq_buf[0..8]);
        let cnt_buf = std.mem.zeroes([4]u8);
        encodeFixed32Le(@as(u32, @truncate(_.count)), &cnt_buf);
        @memcpy(out[8..12], cnt_buf[0..4]);
    }

    pub fn serialize(out: []u8): usize {
        if (out.len < 12) { return 0; }
        let hdr = std.mem.zeroes([12]u8);
        _.encodeHeader(&hdr);
        @memcpy(out[0..12], hdr[0..12]);
        let pos: usize = 12;
        let i: usize = 0;
        while (i < _.count) {
            let e = _.entries[i];
            let has_cf = e.cf_id != 0;
            if (pos + 1 > out.len) { break; }
            out[pos] = writeBatchOpTag(e.kind, has_cf);
            pos += 1;
            if (has_cf) {
                let vbuf = std.mem.zeroes([10]u8);
                let vn = encodeVarint64(@as(u64, e.cf_id), &vbuf);
                if (pos + vn > out.len) { break; }
                @memcpy(out[pos..pos + vn], vbuf[0..vn]);
                pos += vn;
            }
            let kbuf = std.mem.zeroes([10]u8);
            let kn = encodeVarint64(@as(u64, e.key_len), &kbuf);
            if (pos + kn + e.key_len > out.len) { break; }
            @memcpy(out[pos..pos + kn], kbuf[0..kn]);
            pos += kn;
            @memcpy(out[pos..pos + e.key_len], e.key_buf[0..e.key_len]);
            pos += e.key_len;
            if (e.kind == WriteBatchOpKind.Put || e.kind == WriteBatchOpKind.Merge || e.kind == WriteBatchOpKind.DeleteRange) {
                let vlbuf = std.mem.zeroes([10]u8);
                let vln = encodeVarint64(@as(u64, e.val_len), &vlbuf);
                if (pos + vln + e.val_len > out.len) { break; }
                @memcpy(out[pos..pos + vln], vlbuf[0..vln]);
                pos += vln;
                @memcpy(out[pos..pos + e.val_len], e.val_buf[0..e.val_len]);
                pos += e.val_len;
            }
            i += 1;
        }
        return pos;
    }

    pub static fn fromData(data: []const u8): WriteBatch {
        let batch = WriteBatch.new();
        if (data.len < 12) { return batch; }
        batch.sequence_number = decodeFixed64Le(data[0..8]);
        let expected = decodeFixed32Le(data[8..12]);
        let pos: usize = 12;
        let idx: u32 = 0;
        while (idx < expected && pos < data.len) {
            let tag = data[pos];
            pos += 1;
            let cf_id: u32 = 0;
            let has_cf = (tag == 4 || tag == 5 || tag == 6 || tag == 8 || tag == 16);
            if (has_cf) {
                let used: usize = 0;
                cf_id = @as(u32, @truncate(decodeVarint64(data[pos..data.len], &used)));
                pos += used;
            }
            let kused: usize = 0;
            let klen = @as(usize, @intCast(decodeVarint64(data[pos..data.len], &kused)));
            pos += kused;
            if (pos + klen > data.len) { break; }
            let key = data[pos..pos + klen];
            pos += klen;
            let val: []const u8 = "";
            let kind = WriteBatchOpKind.Put;
            if (tag == 0 || tag == 4) { kind = WriteBatchOpKind.Delete; }
            else if (tag == 7 || tag == 8) { kind = WriteBatchOpKind.SingleDelete; }
            else if (tag == 2 || tag == 6) { kind = WriteBatchOpKind.Merge; }
            else if (tag == 15 || tag == 16) { kind = WriteBatchOpKind.DeleteRange; }
            else if (tag == 3) { kind = WriteBatchOpKind.LogData; }
            if (kind == WriteBatchOpKind.Put || kind == WriteBatchOpKind.Merge || kind == WriteBatchOpKind.DeleteRange) {
                let vused: usize = 0;
                let vlen = @as(usize, @intCast(decodeVarint64(data[pos..data.len], &vused)));
                pos += vused;
                if (pos + vlen > data.len) { break; }
                val = data[pos..pos + vlen];
                pos += vlen;
            }
            batch.appendEntry(WriteBatchEntry.init(kind, cf_id, key, val));
            idx += 1;
        }
        return batch;
    }
}

pub struct WriteBatchWithTransaction {
    pub inner: WriteBatch;
    pub indexed: bool;

    pub static fn new(indexed: bool): WriteBatchWithTransaction {
        return WriteBatchWithTransaction { inner: WriteBatch.new(), indexed: indexed };
    }

    pub fn put(*_, key: []const u8, value: []const u8) { _.inner.put(key, value); }
    pub fn putCf(*_, cf: ColumnFamilyHandle, key: []const u8, value: []const u8) { _.inner.putCf(cf, key, value); }
    pub fn merge(*_, key: []const u8, value: []const u8) { _.inner.merge(key, value); }
    pub fn delete(*_, key: []const u8) { _.inner.delete(key); }
    pub fn deleteRange(*_, from_key: []const u8, to_key: []const u8) { _.inner.deleteRange(from_key, to_key); }
    pub fn len(): usize { return _.inner.len(); }
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    pub fn sizeInBytes(): usize { return _.inner.sizeInBytes(); }
    pub fn clear(*_) { _.inner.clear(); }
    pub fn setSavePoint(*_) { _.inner.setSavePoint(); }
    pub fn rollbackToSavePoint(*_): bool { return _.inner.rollbackToSavePoint(); }
}
