// packages/rocksdb/src/storage_engine.cp — Pure-CP MVCC Multi-CF LSM-tree storage engine

const std = @import("std");
import { Status, RocksError, bytesCompare, bytesEqual, bytesStartsWith } from "./error.cp";
import { Options } from "./options_db.cp";
import { ReadOptions, WriteOptions } from "./options_types.cp";
import { DEFAULT_COLUMN_FAMILY_NAME, ColumnFamilyHandle, MergeOperator, MergeOperands, BloomFilter } from "./column_family.cp";
import { MAX_KEY_BYTES, MAX_VAL_BYTES, WriteBatch, WriteBatchOpKind } from "./write_batch.cp";
import { DBRawIterator, IterateBounds, IteratorMode, DBIterator, DBPinnableSlice } from "./iterator.cp";
import { Statistics, Ticker, Histogram } from "./statistics.cp";
import { PerfContext, PerfMetric, MemoryUsageStats } from "./properties_perf.cp";

pub const MAX_CF_COUNT: usize = 8;
pub const MAX_MEM_RECORDS: usize = 128;
pub const MAX_SST_FILES: usize = 16;
pub const MAX_RANGE_TOMBSTONES: usize = 32;

pub enum RecordType {
    Value,
    Deletion,
    Merge,
}

pub struct MvccRecord {
    pub key_buf: [MAX_KEY_BYTES]u8;
    pub key_len: usize;
    pub val_buf: [MAX_VAL_BYTES]u8;
    pub val_len: usize;
    pub seq: u64;
    pub rec_type: RecordType;
    pub in_sst: bool;
    pub sst_level: u32;

    pub static fn init(k: []const u8, v: []const u8, seq: u64, rtype: RecordType): MvccRecord {
        let r = std.mem.zeroes(MvccRecord);
        let kn = if (k.len < MAX_KEY_BYTES) k.len else MAX_KEY_BYTES;
        @memcpy(r.key_buf[0..kn], k[0..kn]);
        r.key_len = kn;
        let vn = if (v.len < MAX_VAL_BYTES) v.len else MAX_VAL_BYTES;
        @memcpy(r.val_buf[0..vn], v[0..vn]);
        r.val_len = vn;
        r.seq = seq;
        r.rec_type = rtype;
        return r;
    }

    pub fn key(*_): []const u8 { return _.key_buf[0.._.key_len]; }
    pub fn value(*_): []const u8 { return _.val_buf[0.._.val_len]; }
}

pub struct RangeTombstone {
    pub start_buf: [MAX_KEY_BYTES]u8;
    pub start_len: usize;
    pub end_buf: [MAX_KEY_BYTES]u8;
    pub end_len: usize;
    pub seq: u64;

    pub static fn init(start: []const u8, end: []const u8, seq: u64): RangeTombstone {
        let t = std.mem.zeroes(RangeTombstone);
        let sn = if (start.len < MAX_KEY_BYTES) start.len else MAX_KEY_BYTES;
        @memcpy(t.start_buf[0..sn], start[0..sn]);
        t.start_len = sn;
        let en = if (end.len < MAX_KEY_BYTES) end.len else MAX_KEY_BYTES;
        @memcpy(t.end_buf[0..en], end[0..en]);
        t.end_len = en;
        t.seq = seq;
        return t;
    }

    pub fn covers(k: []const u8, at_seq: u64): bool {
        if (_.seq > at_seq) { return false; }
        return bytesCompare(k, _.start_buf[0.._.start_len]) >= 0 &&
               bytesCompare(k, _.end_buf[0.._.end_len]) < 0;
    }
}

pub struct LiveFile {
    pub cf_name: []const u8;
    pub file_number: u64;
    pub level: u32;
    pub size_bytes: u64;
    pub num_entries: u64;
    pub num_deletions: u64;
    pub start_key_buf: [MAX_KEY_BYTES]u8;
    pub start_key_len: usize;
    pub end_key_buf: [MAX_KEY_BYTES]u8;
    pub end_key_len: usize;

    pub fn startKey(*_): []const u8 { return _.start_key_buf[0.._.start_key_len]; }
    pub fn endKey(*_): []const u8 { return _.end_key_buf[0.._.end_key_len]; }
}

pub struct ColumnFamilyStore {
    pub id: u32;
    pub name_buf: [64]u8;
    pub name_len: usize;
    pub active: bool;
    pub options: Options;
    pub merge_op: MergeOperator;
    pub bloom: BloomFilter;
    pub records: [MAX_MEM_RECORDS]MvccRecord;
    pub record_count: usize;
    pub range_tombstones: [MAX_RANGE_TOMBSTONES]RangeTombstone;
    pub range_tombstone_count: usize;
    pub sst_files: [MAX_SST_FILES]LiveFile;
    pub sst_file_count: usize;
    pub memtable_bytes: u64;
    pub sst_bytes: u64;
    pub flush_count: u64;
    pub compaction_count: u64;

    pub static fn init(id: u32, cf_name: []const u8, opts: Options): ColumnFamilyStore {
        let cf = std.mem.zeroes(ColumnFamilyStore);
        cf.id = id;
        let nn = if (cf_name.len < 64) cf_name.len else 64;
        @memcpy(cf.name_buf[0..nn], cf_name[0..nn]);
        cf.name_len = nn;
        cf.active = true;
        cf.options = opts;
        cf.merge_op = MergeOperator.concat();
        cf.bloom = BloomFilter.init(10);
        return cf;
    }

    pub fn name(*_): []const u8 { return _.name_buf[0.._.name_len]; }

    pub fn handle(*_): ColumnFamilyHandle {
        return ColumnFamilyHandle.init(_.id, _.name());
    }

    pub fn appendRecord(*_, k: []const u8, v: []const u8, seq: u64, rtype: RecordType): Status {
        if (_.record_count >= MAX_MEM_RECORDS) {
            _.compactInternal(0);
        }
        if (_.record_count >= MAX_MEM_RECORDS) {
            return Status.fail(RocksError.busy("Resource busy: memtable capacity reached"));
        }
        _.records[_.record_count] = MvccRecord.init(k, v, seq, rtype);
        _.record_count += 1;
        _.memtable_bytes += @as(u64, k.len + v.len + 24);
        if (rtype != RecordType.Deletion) {
            _.bloom.add(k);
        }
        return Status.ok();
    }

    pub fn appendRangeDelete(*_, start: []const u8, end: []const u8, seq: u64): Status {
        if (_.range_tombstone_count >= MAX_RANGE_TOMBSTONES) {
            return Status.fail(RocksError.busy("Resource busy: range tombstone capacity reached"));
        }
        _.range_tombstones[_.range_tombstone_count] = RangeTombstone.init(start, end, seq);
        _.range_tombstone_count += 1;
        return Status.ok();
    }

    pub fn isRangeDeleted(key: []const u8, at_seq: u64, key_seq: u64): bool {
        let i: usize = 0;
        while (i < _.range_tombstone_count) {
            let rt = _.range_tombstones[i];
            if (rt.seq > key_seq && rt.covers(key, at_seq)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn getAtSeq(key: []const u8, max_seq: u64, out_buf: []u8): (usize)? {
        if (!_.bloom.mayContain(key)) { return null; }
        let operands = MergeOperands.init();
        let base_found: bool = false;
        let base_val_buf = std.mem.zeroes([MAX_VAL_BYTES]u8);
        let base_val_len: usize = 0;
        let latest_seq: u64 = 0;

        // Walk newest-to-oldest (reverse order)
        let i: i64 = @as(i64, @intCast(_.record_count)) - 1;
        while (i >= 0) {
            let idx = @as(usize, @intCast(i));
            let rec = _.records[idx];
            if (rec.seq <= max_seq && bytesEqual(rec.key_buf[0..rec.key_len], key)) {
                if (latest_seq == 0) { latest_seq = rec.seq; }
                if (_.isRangeDeleted(key, max_seq, rec.seq)) {
                    break;
                }
                if (rec.rec_type == RecordType.Deletion) {
                    break;
                } else if (rec.rec_type == RecordType.Value) {
                    @memcpy(base_val_buf[0..rec.val_len], rec.val_buf[0..rec.val_len]);
                    base_val_len = rec.val_len;
                    base_found = true;
                    break;
                } else if (rec.rec_type == RecordType.Merge) {
                    * = operands.push(_.records[idx].val_buf[0.._.records[idx].val_len]);
                }
            }
            i -= 1;
        }

        if (!base_found && operands.isEmpty()) { return null; }
        if (operands.isEmpty()) {
            let n = if (base_val_len <= out_buf.len) base_val_len else out_buf.len;
            @memcpy(out_buf[0..n], base_val_buf[0..n]);
            return n;
        }
        // Reverse operands so oldest merge is applied first
        let ordered = MergeOperands.init();
        let k: i64 = @as(i64, @intCast(operands.count)) - 1;
        while (k >= 0) {
            if (op := operands.items[@as(usize, @intCast(k))]) {
                * = ordered.push(op);
            }
            k -= 1;
        }
        let ex: ([]const u8)? = if (base_found) base_val_buf[0..base_val_len] else null;
        return _.merge_op.fullMerge(ex, ordered, out_buf);
    }

    pub fn flush(*_, next_file_num: *u64) {
        let flushed_entries: u64 = 0;
        let flushed_deletions: u64 = 0;
        let flushed_bytes: u64 = 0;
        let i: usize = 0;
        while (i < _.record_count) {
            if (!_.records[i].in_sst) {
                _.records[i].in_sst = true;
                _.records[i].sst_level = 0;
                flushed_entries += 1;
                if (_.records[i].rec_type == RecordType.Deletion) { flushed_deletions += 1; }
                flushed_bytes += @as(u64, _.records[i].key_len + _.records[i].val_len + 16);
            }
            i += 1;
        }
        if (flushed_entries > 0 && _.sst_file_count < MAX_SST_FILES) {
            let lf = std.mem.zeroes(LiveFile);
            lf.cf_name = _.name_buf[0.._.name_len];
            lf.file_number = next_file_num.*;
            next_file_num.* += 1;
            lf.level = 0;
            lf.size_bytes = flushed_bytes;
            lf.num_entries = flushed_entries;
            lf.num_deletions = flushed_deletions;
            _.sst_files[_.sst_file_count] = lf;
            _.sst_file_count += 1;
            _.sst_bytes += flushed_bytes;
            _.memtable_bytes = 0;
            _.flush_count += 1;
        }
    }

    pub fn compactInternal(*_, min_snapshot_seq: u64) {
        // Deduplicate keys keeping only latest visible version when no older snapshot needs them
        if (min_snapshot_seq > 0) { return; }
        let kept = std.mem.zeroes([MAX_MEM_RECORDS]MvccRecord);
        let kept_count: usize = 0;
        let i: i64 = @as(i64, @intCast(_.record_count)) - 1;
        while (i >= 0) {
            let rec = _.records[@as(usize, @intCast(i))];
            let k = rec.key_buf[0..rec.key_len];
            let seen: bool = false;
            let j: usize = 0;
            while (j < kept_count) {
                if (bytesEqual(kept[j].key_buf[0..kept[j].key_len], k)) {
                    seen = true;
                    break;
                }
                j += 1;
            }
            if (!seen && rec.rec_type == RecordType.Value && !_.isRangeDeleted(k, 0xFFFFFFFFFFFFFFFF, rec.seq)) {
                let copy = rec;
                copy.in_sst = true;
                copy.sst_level = 1;
                kept[kept_count] = copy;
                kept_count += 1;
            }
            i -= 1;
        }
        // Reverse back into chronological order
        let idx: usize = 0;
        while (idx < kept_count) {
            _.records[idx] = kept[kept_count - 1 - idx];
            idx += 1;
        }
        _.record_count = kept_count;
        _.range_tombstone_count = 0;
        _.compaction_count += 1;
    }

    pub fn buildRawIterator(max_seq: u64, bounds: IterateBounds, prefix: ([]const u8)?): DBRawIterator {
        let it = DBRawIterator.empty();
        it.bounds = bounds;
        it.prefix_filter = prefix;
        // Collect unique keys at max_seq
        let seen_keys = std.mem.zeroes([MAX_MEM_RECORDS][MAX_KEY_BYTES]u8);
        let seen_lens = std.mem.zeroes([MAX_MEM_RECORDS]usize);
        let seen_count: usize = 0;
        let i: i64 = @as(i64, @intCast(_.record_count)) - 1;
        while (i >= 0) {
            let rec = _.records[@as(usize, @intCast(i))];
            if (rec.seq <= max_seq) {
                let k = rec.key_buf[0..rec.key_len];
                let dup: bool = false;
                let s: usize = 0;
                while (s < seen_count) {
                    if (bytesEqual(seen_keys[s][0..seen_lens[s]], k)) { dup = true; break; }
                    s += 1;
                }
                if (!dup) {
                    @memcpy(seen_keys[seen_count][0..rec.key_len], k);
                    seen_lens[seen_count] = rec.key_len;
                    seen_count += 1;
                    let vbuf = std.mem.zeroes([MAX_VAL_BYTES]u8);
                    if (vlen := _.getAtSeq(k, max_seq, vbuf[0..MAX_VAL_BYTES])) {
                        it.addItem(k, vbuf[0..vlen], rec.seq);
                    }
                }
            }
            i -= 1;
        }
        it.sortItems();
        return it;
    }

    pub fn estimateNumKeys(max_seq: u64): u64 {
        let it = _.buildRawIterator(max_seq, IterateBounds.unbounded(), null);
        return @as(u64, it.len());
    }
}
