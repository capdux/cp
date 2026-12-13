// packages/rocksdb/src/db.cp — RocksDB DB & DBWithThreadMode API

const std = @import("std");
import { Status, RocksError, bytesEqual } from "./error.cp";
import { Options } from "./options_db.cp";
import { ReadOptions, WriteOptions, FlushOptions, CompactOptions, IngestExternalFileOptions } from "./options_types.cp";
import { DEFAULT_COLUMN_FAMILY_NAME, ColumnFamilyDescriptor, ColumnFamilyHandle, MergeOperator } from "./column_family.cp";
import { MAX_KEY_BYTES, MAX_VAL_BYTES, WriteBatch, WriteBatchOpKind } from "./write_batch.cp";
import { DBRawIterator, DBIterator, IteratorMode, IterateBounds, DBPinnableSlice } from "./iterator.cp";
import { Statistics, Ticker, Histogram } from "./statistics.cp";
import { PerfContext, PerfMetric, MemoryUsageStats, PROP_ESTIMATE_NUM_KEYS, PROP_CUR_SIZE_ALL_MEM_TABLES, PROP_LIVE_SST_FILES_SIZE } from "./properties_perf.cp";
import { MAX_CF_COUNT, ColumnFamilyStore, RecordType, LiveFile } from "./storage_engine.cp";

pub enum ThreadMode {
    SingleThreaded,
    MultiThreaded,
}

pub struct DB {
    pub path_buf: [256]u8;
    pub path_len: usize;
    pub thread_mode: ThreadMode;
    pub read_only: bool;
    pub options: Options;
    pub cfs: [MAX_CF_COUNT]ColumnFamilyStore;
    pub cf_count: usize;
    pub next_seq: u64;
    pub next_file_num: u64;
    pub wal_unflushed_bytes: u64;
    pub stats: Statistics;
    pub perf: PerfContext;
    pub active_snapshots: usize;
    pub is_open: bool;

    pub static fn openDefault(db_path: []const u8): DB {
        let opts = Options.init();
        opts.createIfMissing(true);
        return DB.open(opts, db_path);
    }

    pub static fn open(opts: Options, db_path: []const u8): DB {
        let db = std.mem.zeroes(DB);
        let pn = if (db_path.len < 256) db_path.len else 256;
        @memcpy(db.path_buf[0..pn], db_path[0..pn]);
        db.path_len = pn;
        db.thread_mode = ThreadMode.SingleThreaded;
        db.options = opts;
        db.cfs[0] = ColumnFamilyStore.init(0, DEFAULT_COLUMN_FAMILY_NAME, opts);
        db.cf_count = 1;
        db.next_seq = 0;
        db.next_file_num = 1;
        db.stats = Statistics.init();
        db.perf = PerfContext.init();
        db.is_open = true;
        return db;
    }

    pub static fn openForReadOnly(opts: Options, db_path: []const u8): DB {
        let db = DB.open(opts, db_path);
        db.read_only = true;
        return db;
    }

    pub static fn openCfDescriptors(opts: Options, db_path: []const u8, descriptors: []const ColumnFamilyDescriptor): DB {
        let db = DB.open(opts, db_path);
        let i: usize = 0;
        while (i < descriptors.len) {
            let desc = descriptors[i];
            if (!bytesEqual(desc.cf_name, DEFAULT_COLUMN_FAMILY_NAME)) {
                * = db.createCf(desc.cf_name, desc.options);
            }
            i += 1;
        }
        return db;
    }

    pub fn path(*_): []const u8 { return _.path_buf[0.._.path_len]; }
    pub fn latestSequenceNumber(): u64 { return _.next_seq; }

    pub fn createCf(*_, name: []const u8, opts: Options): Status {
        if (_.read_only) { return Status.fail(RocksError.notSupported("read-only DB")); }
        let i: usize = 0;
        while (i < _.cf_count) {
            if (_.cfs[i].active && bytesEqual(_.cfs[i].name(), name)) {
                return Status.fail(RocksError.invalidArgument("Column family already exists"));
            }
            i += 1;
        }
        if (_.cf_count >= MAX_CF_COUNT) {
            return Status.fail(RocksError.busy("Max column families reached"));
        }
        let id = @as(u32, @truncate(_.cf_count));
        _.cfs[_.cf_count] = ColumnFamilyStore.init(id, name, opts);
        _.cf_count += 1;
        return Status.ok();
    }

    pub fn dropCf(*_, name: []const u8): Status {
        if (_.read_only) { return Status.fail(RocksError.notSupported("read-only DB")); }
        if (bytesEqual(name, DEFAULT_COLUMN_FAMILY_NAME)) {
            return Status.fail(RocksError.invalidArgument("Cannot drop default column family"));
        }
        let i: usize = 0;
        while (i < _.cf_count) {
            if (_.cfs[i].active && bytesEqual(_.cfs[i].name(), name)) {
                _.cfs[i].active = false;
                return Status.ok();
            }
            i += 1;
        }
        return Status.fail(RocksError.notFound("Column family not found"));
    }

    pub fn cfHandle(*_, name: []const u8): (ColumnFamilyHandle)? {
        let i: usize = 0;
        while (i < _.cf_count) {
            if (_.cfs[i].active && bytesEqual(_.cfs[i].name(), name)) {
                return _.cfs[i].handle();
            }
            i += 1;
        }
        return null;
    }

    pub fn setMergeOperator(*_, cf_id: u32, op: MergeOperator) {
        if (cf_id < _.cf_count) { _.cfs[cf_id].merge_op = op; }
    }

    pub fn put(*_, key: []const u8, value: []const u8): Status {
        return _.putCfOpt(0, key, value, WriteOptions.init());
    }

    pub fn putOpt(*_, key: []const u8, value: []const u8, wopt: WriteOptions): Status {
        return _.putCfOpt(0, key, value, wopt);
    }

    pub fn putCf(*_, cf: ColumnFamilyHandle, key: []const u8, value: []const u8): Status {
        return _.putCfOpt(cf.id, key, value, WriteOptions.init());
    }

    pub fn putCfOpt(*_, cf_id: u32, key: []const u8, value: []const u8, wopt: WriteOptions): Status {
        if (_.read_only) { return Status.fail(RocksError.notSupported("read-only DB")); }
        if (cf_id >= _.cf_count || !_.cfs[cf_id].active) {
            return Status.fail(RocksError.cfDropped("Column family dropped"));
        }
        _.next_seq += 1;
        let st = _.cfs[cf_id].appendRecord(key, value, _.next_seq, RecordType.Value);
        if (st.isOk()) {
            if (!wopt.disable_wal) { _.wal_unflushed_bytes += @as(u64, key.len + value.len + 16); }
            _.stats.recordTicker(Ticker.NumberKeysWritten, 1);
            _.stats.recordTicker(Ticker.BytesWritten, @as(u64, key.len + value.len));
        }
        return st;
    }

    pub fn merge(*_, key: []const u8, value: []const u8): Status {
        return _.mergeCf(ColumnFamilyHandle.init(0, DEFAULT_COLUMN_FAMILY_NAME), key, value);
    }

    pub fn mergeCf(*_, cf: ColumnFamilyHandle, key: []const u8, value: []const u8): Status {
        if (_.read_only) { return Status.fail(RocksError.notSupported("read-only DB")); }
        if (cf.id >= _.cf_count || !_.cfs[cf.id].active) {
            return Status.fail(RocksError.cfDropped("Column family dropped"));
        }
        _.next_seq += 1;
        let st = _.cfs[cf.id].appendRecord(key, value, _.next_seq, RecordType.Merge);
        if (st.isOk()) {
            _.stats.recordTicker(Ticker.NumberKeysUpdated, 1);
            _.perf.addMetric(PerfMetric.InternalMergeCount, 1);
        }
        return st;
    }

    pub fn delete(*_, key: []const u8): Status {
        return _.deleteCf(ColumnFamilyHandle.init(0, DEFAULT_COLUMN_FAMILY_NAME), key);
    }

    pub fn deleteCf(*_, cf: ColumnFamilyHandle, key: []const u8): Status {
        if (_.read_only) { return Status.fail(RocksError.notSupported("read-only DB")); }
        if (cf.id >= _.cf_count || !_.cfs[cf.id].active) {
            return Status.fail(RocksError.cfDropped("Column family dropped"));
        }
        _.next_seq += 1;
        return _.cfs[cf.id].appendRecord(key, "", _.next_seq, RecordType.Deletion);
    }

    pub fn deleteRangeCf(*_, cf: ColumnFamilyHandle, from_key: []const u8, to_key: []const u8): Status {
        if (_.read_only) { return Status.fail(RocksError.notSupported("read-only DB")); }
        if (cf.id >= _.cf_count || !_.cfs[cf.id].active) {
            return Status.fail(RocksError.cfDropped("Column family dropped"));
        }
        _.next_seq += 1;
        return _.cfs[cf.id].appendRangeDelete(from_key, to_key, _.next_seq);
    }

    pub fn write(*_, batch: WriteBatch): Status {
        return _.writeOpt(batch, WriteOptions.init());
    }

    pub fn writeWithoutWal(*_, batch: WriteBatch): Status {
        let wopt = WriteOptions.init();
        wopt.disableWal(true);
        return _.writeOpt(batch, wopt);
    }

    pub fn writeOpt(*_, batch: WriteBatch, wopt: WriteOptions): Status {
        if (_.read_only) { return Status.fail(RocksError.notSupported("read-only DB")); }
        let i: usize = 0;
        while (i < batch.count) {
            let e = batch.entries[i];
            let k = e.key_buf[0..e.key_len];
            let v = e.val_buf[0..e.val_len];
            let cf = ColumnFamilyHandle.init(e.cf_id, DEFAULT_COLUMN_FAMILY_NAME);
            if (e.kind == WriteBatchOpKind.Put) {
                let st = _.putCfOpt(e.cf_id, k, v, wopt);
                if (st.isErr()) { return st; }
            } else if (e.kind == WriteBatchOpKind.Delete || e.kind == WriteBatchOpKind.SingleDelete) {
                let st = _.deleteCf(cf, k);
                if (st.isErr()) { return st; }
            } else if (e.kind == WriteBatchOpKind.Merge) {
                let st = _.mergeCf(cf, k, v);
                if (st.isErr()) { return st; }
            } else if (e.kind == WriteBatchOpKind.DeleteRange) {
                let st = _.deleteRangeCf(cf, k, v);
                if (st.isErr()) { return st; }
            }
            i += 1;
        }
        return Status.ok();
    }

    pub fn get(*_, key: []const u8, out_buf: []u8): (usize)? {
        return _.getCfOpt(0, key, ReadOptions.init(), out_buf);
    }

    pub fn getOpt(*_, key: []const u8, ropt: ReadOptions, out_buf: []u8): (usize)? {
        return _.getCfOpt(0, key, ropt, out_buf);
    }

    pub fn getCf(*_, cf: ColumnFamilyHandle, key: []const u8, out_buf: []u8): (usize)? {
        return _.getCfOpt(cf.id, key, ReadOptions.init(), out_buf);
    }

    pub fn getCfOpt(*_, cf_id: u32, key: []const u8, ropt: ReadOptions, out_buf: []u8): (usize)? {
        if (cf_id >= _.cf_count || !_.cfs[cf_id].active) { return null; }
        let max_seq: u64 = _.next_seq;
        if (s := ropt.snapshot_seq) { max_seq = s; }
        _.stats.recordTicker(Ticker.NumberKeysRead, 1);
        _.perf.addMetric(PerfMetric.GetFromMemtableCount, 1);
        let res = _.cfs[cf_id].getAtSeq(key, max_seq, out_buf);
        if (n := res) {
            _.stats.recordTicker(Ticker.BytesRead, @as(u64, n));
            _.perf.addMetric(PerfMetric.GetReadBytes, @as(u64, n));
        }
        return res;
    }

    pub fn getPinned(*_, key: []const u8): (DBPinnableSlice)? {
        let buf = std.mem.zeroes([MAX_VAL_BYTES]u8);
        if (n := _.get(key, buf[0..MAX_VAL_BYTES])) {
            return DBPinnableSlice.fromSlice(buf[0..n]);
        }
        return null;
    }

    pub fn keyMayExist(key: []const u8): bool {
        if (_.cf_count == 0) { return false; }
        return _.cfs[0].bloom.mayContain(key);
    }

    pub fn flush(*_): Status {
        return _.flushOpt(FlushOptions.init());
    }

    pub fn flushOpt(*_, fopt: FlushOptions): Status {
        * = fopt;
        let i: usize = 0;
        while (i < _.cf_count) {
            if (_.cfs[i].active) { _.cfs[i].flush(&_.next_file_num); }
            i += 1;
        }
        _.stats.recordTicker(Ticker.FlushWriteBytes, 1);
        return Status.ok();
    }

    pub fn flushWal(*_, sync: bool): Status {
        * = sync;
        _.wal_unflushed_bytes = 0;
        return Status.ok();
    }

    pub fn compactRange(*_, start: ([]const u8)?, end: ([]const u8)?) {
        * = start;
        * = end;
        let min_snap: u64 = if (_.active_snapshots > 0) 1 else 0;
        _.cfs[0].compactInternal(min_snap);
    }

    pub fn rawIterator(*_): DBRawIterator {
        return _.rawIteratorOpt(ReadOptions.init());
    }

    pub fn rawIteratorOpt(*_, ropt: ReadOptions): DBRawIterator {
        return _.rawIteratorCfOpt(0, ropt);
    }

    pub fn rawIteratorCfOpt(*_, cf_id: u32, ropt: ReadOptions): DBRawIterator {
        if (cf_id >= _.cf_count || !_.cfs[cf_id].active) { return DBRawIterator.empty(); }
        let max_seq: u64 = _.next_seq;
        if (s := ropt.snapshot_seq) { max_seq = s; }
        let bounds = IterateBounds.init(ropt.iterate_lower_bound, ropt.iterate_upper_bound);
        return _.cfs[cf_id].buildRawIterator(max_seq, bounds, null);
    }

    pub fn iterator(*_, mode: IteratorMode): DBIterator {
        return DBIterator.fromRaw(_.rawIterator(), mode);
    }

    pub fn iteratorOpt(*_, mode: IteratorMode, ropt: ReadOptions): DBIterator {
        return DBIterator.fromRaw(_.rawIteratorOpt(ropt), mode);
    }

    pub fn prefixIterator(*_, prefix: []const u8): DBIterator {
        let raw = _.cfs[0].buildRawIterator(_.next_seq, IterateBounds.unbounded(), prefix);
        return DBIterator.fromRaw(raw, IteratorMode.start());
    }

    pub fn propertyIntValue(prop: []const u8): (u64)? {
        if (bytesEqual(prop, PROP_ESTIMATE_NUM_KEYS)) {
            return _.cfs[0].estimateNumKeys(_.next_seq);
        }
        if (bytesEqual(prop, PROP_CUR_SIZE_ALL_MEM_TABLES)) {
            return _.cfs[0].memtable_bytes;
        }
        if (bytesEqual(prop, PROP_LIVE_SST_FILES_SIZE)) {
            return _.cfs[0].sst_bytes;
        }
        return null;
    }

    pub fn setOptions(*_, key: []const u8, val: []const u8): Status {
        if (_.options.setOptionByName(key, val)) { return Status.ok(); }
        return Status.fail(RocksError.invalidArgument("Unknown option"));
    }

    pub fn getMemoryUsage(): MemoryUsageStats {
        let m = MemoryUsageStats.init();
        let i: usize = 0;
        while (i < _.cf_count) {
            if (_.cfs[i].active) {
                m.mem_table_total += _.cfs[i].memtable_bytes;
                m.mem_table_unflushed += _.cfs[i].memtable_bytes;
                m.mem_table_readers_total += _.cfs[i].sst_bytes;
            }
            i += 1;
        }
        return m;
    }

    pub fn cancelAllBackgroundWork(*_, wait: bool) { * = wait; }
}
