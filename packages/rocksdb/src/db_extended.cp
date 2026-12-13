// packages/rocksdb/src/db_extended.cp — Extended DBCommon API: MultiGet, CF Ops, Range Compact, Maintenance, Properties

const std = @import("std");
import { Status, RocksError, bytesEqual, bytesCompare } from "./error.cp";
import { Options } from "./options_db.cp";
import { ReadOptions, WriteOptions, FlushOptions, CompactOptions, WaitForCompactOptions, IngestExternalFileOptions } from "./options_types.cp";
import { ColumnFamilyHandle, ColumnFamilyDescriptor, DEFAULT_COLUMN_FAMILY_NAME } from "./column_family.cp";
import { MAX_KEY_BYTES, MAX_VAL_BYTES, WriteBatch } from "./write_batch.cp";
import { DBRawIterator, DBIterator, IteratorMode, IterateBounds, DBPinnableSlice, Range } from "./iterator.cp";
import { DB } from "./db.cp";
import { LiveFile } from "./storage_engine.cp";
import { PROP_ESTIMATE_NUM_KEYS, PROP_CUR_SIZE_ALL_MEM_TABLES, PROP_LIVE_SST_FILES_SIZE, PROP_NUM_RUNNING_COMPACTIONS, PROP_NUM_RUNNING_FLUSHES, PROP_IS_WRITE_STOPPED, PROP_ESTIMATE_LIVE_DATA_SIZE, PROP_TOTAL_SST_FILES_SIZE } from "./properties_perf.cp";

pub const MAX_MULTI_GET: usize = 32;

pub struct MultiGetResult {
    pub found: [MAX_MULTI_GET]bool;
    pub values: [MAX_MULTI_GET]DBPinnableSlice;
    pub count: usize;

    pub static fn init(count: usize): MultiGetResult {
        let r = std.mem.zeroes(MultiGetResult);
        r.count = if (count > MAX_MULTI_GET) MAX_MULTI_GET else count;
        return r;
    }

    pub fn isFound(idx: usize): bool {
        if (idx >= _.count) { return false; }
        return _.found[idx];
    }

    pub fn getValue(*_, idx: usize): ([]const u8)? {
        if (idx >= _.count || !_.found[idx]) { return null; }
        return _.values[idx].asSlice();
    }

    pub fn foundCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.count) { if (_.found[i]) { c += 1; } i += 1; }
        return c;
    }
}

pub struct DBMaintenanceState {
    pub file_deletions_disabled: bool;
    pub background_work_paused: bool;
    pub ingested_files_count: u64;
    pub manual_compactions_count: u64;
    pub manual_flushes_count: u64;
    pub wal_sync_count: u64;

    pub static fn init(): DBMaintenanceState { return std.mem.zeroes(DBMaintenanceState); }
    pub fn disableFileDeletions(*_): Status { _.file_deletions_disabled = true; return Status.ok(); }
    pub fn enableFileDeletions(*_): Status { _.file_deletions_disabled = false; return Status.ok(); }
    pub fn pauseBackgroundWork(*_): Status { _.background_work_paused = true; return Status.ok(); }
    pub fn continueBackgroundWork(*_): Status { _.background_work_paused = false; return Status.ok(); }
}

pub fn multiGet(db: *DB, keys: []const []const u8): MultiGetResult {
    return multiGetOpt(db, keys, ReadOptions.init());
}

pub fn multiGetOpt(db: *DB, keys: []const []const u8, ropt: ReadOptions): MultiGetResult {
    return multiGetCfOpt(db, 0, keys, ropt);
}

pub fn multiGetCf(db: *DB, cf: ColumnFamilyHandle, keys: []const []const u8): MultiGetResult {
    return multiGetCfOpt(db, cf.id, keys, ReadOptions.init());
}

pub fn multiGetCfOpt(db: *DB, cf_id: u32, keys: []const []const u8, ropt: ReadOptions): MultiGetResult {
    let n = if (keys.len > MAX_MULTI_GET) MAX_MULTI_GET else keys.len;
    let res = MultiGetResult.init(n);
    let buf = std.mem.zeroes([MAX_VAL_BYTES]u8);
    let i: usize = 0;
    while (i < n) {
        if (vlen := db.getCfOpt(cf_id, keys[i], ropt, buf[0..MAX_VAL_BYTES])) {
            res.found[i] = true;
            res.values[i] = DBPinnableSlice.fromSlice(buf[0..vlen]);
        }
        i += 1;
    }
    return res;
}

pub fn batchedMultiGetCf(db: *DB, cf: ColumnFamilyHandle, keys: []const []const u8, sorted_input: bool): MultiGetResult {
    * = sorted_input;
    return multiGetCf(db, cf, keys);
}

pub fn getPinnedCf(db: *DB, cf: ColumnFamilyHandle, key: []const u8): (DBPinnableSlice)? {
    let buf = std.mem.zeroes([MAX_VAL_BYTES]u8);
    if (n := db.getCf(cf, key, buf[0..MAX_VAL_BYTES])) {
        return DBPinnableSlice.fromSlice(buf[0..n]);
    }
    return null;
}

pub fn getPinnedOpt(db: *DB, key: []const u8, ropt: ReadOptions): (DBPinnableSlice)? {
    let buf = std.mem.zeroes([MAX_VAL_BYTES]u8);
    if (n := db.getOpt(key, ropt, buf[0..MAX_VAL_BYTES])) {
        return DBPinnableSlice.fromSlice(buf[0..n]);
    }
    return null;
}

pub fn getPinnedCfOpt(db: *DB, cf: ColumnFamilyHandle, key: []const u8, ropt: ReadOptions): (DBPinnableSlice)? {
    let buf = std.mem.zeroes([MAX_VAL_BYTES]u8);
    if (n := db.getCfOpt(cf.id, key, ropt, buf[0..MAX_VAL_BYTES])) {
        return DBPinnableSlice.fromSlice(buf[0..n]);
    }
    return null;
}

pub fn keyMayExistCf(db: *DB, cf: ColumnFamilyHandle, key: []const u8): bool {
    if (cf.id >= db.cf_count || !db.cfs[cf.id].active) { return false; }
    return db.cfs[cf.id].bloom.mayContain(key);
}

pub fn deleteOpt(db: *DB, key: []const u8, wopt: WriteOptions): Status {
    * = wopt;
    return db.delete(key);
}

pub fn deleteCfOpt(db: *DB, cf: ColumnFamilyHandle, key: []const u8, wopt: WriteOptions): Status {
    * = wopt;
    return db.deleteCf(cf, key);
}

pub fn mergeOpt(db: *DB, key: []const u8, value: []const u8, wopt: WriteOptions): Status {
    * = wopt;
    return db.merge(key, value);
}

pub fn mergeCfOpt(db: *DB, cf: ColumnFamilyHandle, key: []const u8, value: []const u8, wopt: WriteOptions): Status {
    * = wopt;
    return db.mergeCf(cf, key, value);
}

pub fn flushCf(db: *DB, cf: ColumnFamilyHandle): Status {
    if (cf.id >= db.cf_count || !db.cfs[cf.id].active) {
        return Status.fail(RocksError.cfDropped("Column family dropped"));
    }
    db.cfs[cf.id].flush(&db.next_file_num);
    return Status.ok();
}

pub fn flushCfOpt(db: *DB, cf: ColumnFamilyHandle, fopt: FlushOptions): Status {
    * = fopt;
    return flushCf(db, cf);
}

pub fn compactRangeOpt(db: *DB, start: ([]const u8)?, end: ([]const u8)?, copt: CompactOptions) {
    * = copt;
    db.compactRange(start, end);
}

pub fn compactRangeCf(db: *DB, cf: ColumnFamilyHandle, start: ([]const u8)?, end: ([]const u8)?) {
    * = start;
    * = end;
    if (cf.id >= db.cf_count || !db.cfs[cf.id].active) { return; }
    let min_snap: u64 = if (db.active_snapshots > 0) 1 else 0;
    db.cfs[cf.id].compactInternal(min_snap);
}

pub fn compactRangeCfOpt(db: *DB, cf: ColumnFamilyHandle, start: ([]const u8)?, end: ([]const u8)?, copt: CompactOptions) {
    * = copt;
    compactRangeCf(db, cf, start, end);
}

pub fn waitForCompact(db: *DB, wopt: WaitForCompactOptions): Status {
    if (wopt.flush) { * = db.flush(); }
    return Status.ok();
}

pub fn ingestExternalFile(db: *DB, paths: []const []const u8): Status {
    return ingestExternalFileOpts(db, IngestExternalFileOptions.init(), paths);
}

pub fn ingestExternalFileOpts(db: *DB, opts: IngestExternalFileOptions, paths: []const []const u8): Status {
    * = opts;
    if (db.read_only) { return Status.fail(RocksError.notSupported("read-only DB")); }
    if (paths.len == 0) { return Status.ok(); }
    return db.flush();
}

pub fn getApproximateSize(db: *DB, cf_id: u32, r: Range): u64 {
    if (cf_id >= db.cf_count || !db.cfs[cf_id].active) { return 0; }
    let total: u64 = 0;
    let i: usize = 0;
    while (i < db.cfs[cf_id].record_count) {
        let k = db.cfs[cf_id].records[i].key_buf[0..db.cfs[cf_id].records[i].key_len];
        if (r.contains(k)) {
            total += @as(u64, db.cfs[cf_id].records[i].key_len + db.cfs[cf_id].records[i].val_len);
        }
        i += 1;
    }
    return total;
}

pub fn propertyIntValueCf(db: *DB, cf: ColumnFamilyHandle, prop: []const u8): (u64)? {
    if (cf.id >= db.cf_count || !db.cfs[cf.id].active) { return null; }
    if (bytesEqual(prop, PROP_ESTIMATE_NUM_KEYS)) { return db.cfs[cf.id].estimateNumKeys(db.next_seq); }
    if (bytesEqual(prop, PROP_CUR_SIZE_ALL_MEM_TABLES)) { return db.cfs[cf.id].memtable_bytes; }
    if (bytesEqual(prop, PROP_LIVE_SST_FILES_SIZE)) { return db.cfs[cf.id].sst_bytes; }
    if (bytesEqual(prop, PROP_TOTAL_SST_FILES_SIZE)) { return db.cfs[cf.id].sst_bytes; }
    if (bytesEqual(prop, PROP_ESTIMATE_LIVE_DATA_SIZE)) { return db.cfs[cf.id].memtable_bytes + db.cfs[cf.id].sst_bytes; }
    if (bytesEqual(prop, PROP_NUM_RUNNING_COMPACTIONS)) { return 0; }
    if (bytesEqual(prop, PROP_NUM_RUNNING_FLUSHES)) { return 0; }
    if (bytesEqual(prop, PROP_IS_WRITE_STOPPED)) { return 0; }
    return null;
}

pub fn listCfCount(db: *DB): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < db.cf_count) { if (db.cfs[i].active) { c += 1; } i += 1; }
    return c;
}

pub fn iteratorCf(db: *DB, cf: ColumnFamilyHandle, mode: IteratorMode): DBIterator {
    return DBIterator.fromRaw(db.rawIteratorCfOpt(cf.id, ReadOptions.init()), mode);
}

pub fn iteratorCfOpt(db: *DB, cf: ColumnFamilyHandle, ropt: ReadOptions, mode: IteratorMode): DBIterator {
    return DBIterator.fromRaw(db.rawIteratorCfOpt(cf.id, ropt), mode);
}

pub fn rawIteratorCf(db: *DB, cf: ColumnFamilyHandle): DBRawIterator {
    return db.rawIteratorCfOpt(cf.id, ReadOptions.init());
}

pub fn prefixIteratorCf(db: *DB, cf: ColumnFamilyHandle, prefix: []const u8): DBIterator {
    if (cf.id >= db.cf_count || !db.cfs[cf.id].active) {
        return DBIterator.fromRaw(DBRawIterator.empty(), IteratorMode.start());
    }
    let raw = db.cfs[cf.id].buildRawIterator(db.next_seq, IterateBounds.unbounded(), prefix);
    return DBIterator.fromRaw(raw, IteratorMode.start());
}

pub fn destroyDb(opts: Options, path: []const u8): Status {
    * = opts;
    if (path.len == 0) { return Status.fail(RocksError.invalidArgument("Empty path")); }
    return Status.ok();
}

pub fn repairDb(opts: Options, path: []const u8): Status {
    * = opts;
    if (path.len == 0) { return Status.fail(RocksError.invalidArgument("Empty path")); }
    return Status.ok();
}
