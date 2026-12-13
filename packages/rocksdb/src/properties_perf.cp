// packages/rocksdb/src/properties_perf.cp — RocksDB Properties, PropName, PerfContext, MemoryUsage

const std = @import("std");

pub struct PropName {
    pub raw: []const u8;
    pub static fn new(s: []const u8): PropName { return PropName { raw: s }; }
    pub fn asStr(): []const u8 { return _.raw; }
    pub fn len(): usize { return _.raw.len; }
}

pub struct PropertyName {
    pub buf: [96]u8;
    pub len_val: usize;

    pub static fn fromSlice(s: []const u8): PropertyName {
        let p = std.mem.zeroes(PropertyName);
        let n = if (s.len < 96) s.len else 96;
        @memcpy(p.buf[0..n], s[0..n]);
        p.len_val = n;
        return p;
    }

    pub fn asStr(*_): []const u8 { return _.buf[0.._.len_val]; }
}

pub fn numFilesAtLevel(level: usize): PropertyName {
    let p = std.mem.zeroes(PropertyName);
    let prefix = "rocksdb.num-files-at-level";
    @memcpy(p.buf[0..prefix.len], prefix);
    let idx: usize = prefix.len;
    if (level >= 10) {
        p.buf[idx] = @as(u8, @truncate('0' + (level / 10)));
        idx += 1;
    }
    p.buf[idx] = @as(u8, @truncate('0' + (level % 10)));
    p.len_val = idx + 1;
    return p;
}

pub fn compressionRatioAtLevel(level: usize): PropertyName {
    let p = std.mem.zeroes(PropertyName);
    let prefix = "rocksdb.compression-ratio-at-level";
    @memcpy(p.buf[0..prefix.len], prefix);
    let idx: usize = prefix.len;
    if (level >= 10) {
        p.buf[idx] = @as(u8, @truncate('0' + (level / 10)));
        idx += 1;
    }
    p.buf[idx] = @as(u8, @truncate('0' + (level % 10)));
    p.len_val = idx + 1;
    return p;
}

pub const PROP_STATS: []const u8 = "rocksdb.stats";
pub const PROP_SSTABLES: []const u8 = "rocksdb.sstables";
pub const PROP_CFSTATS: []const u8 = "rocksdb.CFSTATS";
pub const PROP_CFSTATS_NO_FILE_HISTOGRAM: []const u8 = "rocksdb.cfstats-no-file-histogram";
pub const PROP_CF_FILE_HISTOGRAM: []const u8 = "rocksdb.cf-file-histogram";
pub const PROP_DBSTATS: []const u8 = "rocksdb.dbstats";
pub const PROP_LEVELSTATS: []const u8 = "rocksdb.levelstats";
pub const PROP_NUM_IMMUTABLE_MEM_TABLE: []const u8 = "rocksdb.num-immutable-mem-table";
pub const PROP_NUM_IMMUTABLE_MEM_TABLE_FLUSHED: []const u8 = "rocksdb.num-immutable-mem-table-flushed";
pub const PROP_MEM_TABLE_FLUSH_PENDING: []const u8 = "rocksdb.mem-table-flush-pending";
pub const PROP_NUM_RUNNING_FLUSHES: []const u8 = "rocksdb.num-running-flushes";
pub const PROP_COMPACTION_PENDING: []const u8 = "rocksdb.compaction-pending";
pub const PROP_NUM_RUNNING_COMPACTIONS: []const u8 = "rocksdb.num-running-compactions";
pub const PROP_BACKGROUND_ERRORS: []const u8 = "rocksdb.background-errors";
pub const PROP_CUR_SIZE_ACTIVE_MEM_TABLE: []const u8 = "rocksdb.cur-size-active-mem-table";
pub const PROP_CUR_SIZE_ALL_MEM_TABLES: []const u8 = "rocksdb.cur-size-all-mem-tables";
pub const PROP_SIZE_ALL_MEM_TABLES: []const u8 = "rocksdb.size-all-mem-tables";
pub const PROP_NUM_ENTRIES_ACTIVE_MEM_TABLE: []const u8 = "rocksdb.num-entries-active-mem-table";
pub const PROP_NUM_ENTRIES_IMM_MEM_TABLES: []const u8 = "rocksdb.num-entries-imm-mem-tables";
pub const PROP_NUM_DELETES_ACTIVE_MEM_TABLE: []const u8 = "rocksdb.num-deletes-active-mem-table";
pub const PROP_NUM_DELETES_IMM_MEM_TABLES: []const u8 = "rocksdb.num-deletes-imm-mem-tables";
pub const PROP_ESTIMATE_NUM_KEYS: []const u8 = "rocksdb.estimate-num-keys";
pub const PROP_ESTIMATE_TABLE_READERS_MEM: []const u8 = "rocksdb.estimate-table-readers-mem";
pub const PROP_IS_FILE_DELETIONS_ENABLED: []const u8 = "rocksdb.is-file-deletions-enabled";
pub const PROP_NUM_SNAPSHOTS: []const u8 = "rocksdb.num-snapshots";
pub const PROP_OLDEST_SNAPSHOT_TIME: []const u8 = "rocksdb.oldest-snapshot-time";
pub const PROP_NUM_LIVE_VERSIONS: []const u8 = "rocksdb.num-live-versions";
pub const PROP_CURRENT_SUPER_VERSION_NUMBER: []const u8 = "rocksdb.current-super-version-number";
pub const PROP_ESTIMATE_LIVE_DATA_SIZE: []const u8 = "rocksdb.estimate-live-data-size";
pub const PROP_MIN_LOG_NUMBER_TO_KEEP: []const u8 = "rocksdb.min-log-number-to-keep";
pub const PROP_MIN_OBSOLETE_SST_NUMBER_TO_KEEP: []const u8 = "rocksdb.min-obsolete-sst-number-to-keep";
pub const PROP_TOTAL_SST_FILES_SIZE: []const u8 = "rocksdb.total-sst-files-size";
pub const PROP_LIVE_SST_FILES_SIZE: []const u8 = "rocksdb.live-sst-files-size";
pub const PROP_BASE_LEVEL: []const u8 = "rocksdb.base-level";
pub const PROP_AGGREGATED_TABLE_PROPERTIES: []const u8 = "rocksdb.aggregated-table-properties";
pub const PROP_ACTUAL_DELAYED_WRITE_RATE: []const u8 = "rocksdb.actual-delayed-write-rate";
pub const PROP_IS_WRITE_STOPPED: []const u8 = "rocksdb.is-write-stopped";
pub const PROP_ESTIMATE_OLDEST_KEY_TIME: []const u8 = "rocksdb.estimate-oldest-key-time";
pub const PROP_BLOCK_CACHE_CAPACITY: []const u8 = "rocksdb.block-cache-capacity";
pub const PROP_BLOCK_CACHE_USAGE: []const u8 = "rocksdb.block-cache-usage";
pub const PROP_BLOCK_CACHE_PINNED_USAGE: []const u8 = "rocksdb.block-cache-pinned-usage";
pub const PROP_OPTIONS_STATISTICS: []const u8 = "rocksdb.options-statistics";

pub fn isKnownProperty(name: []const u8): bool {
    if (std.mem.eql(u8, name, PROP_STATS)) { return true; }
    if (std.mem.eql(u8, name, PROP_SSTABLES)) { return true; }
    if (std.mem.eql(u8, name, PROP_CFSTATS)) { return true; }
    if (std.mem.eql(u8, name, PROP_CFSTATS_NO_FILE_HISTOGRAM)) { return true; }
    if (std.mem.eql(u8, name, PROP_CF_FILE_HISTOGRAM)) { return true; }
    if (std.mem.eql(u8, name, PROP_DBSTATS)) { return true; }
    if (std.mem.eql(u8, name, PROP_LEVELSTATS)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_IMMUTABLE_MEM_TABLE)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_IMMUTABLE_MEM_TABLE_FLUSHED)) { return true; }
    if (std.mem.eql(u8, name, PROP_MEM_TABLE_FLUSH_PENDING)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_RUNNING_FLUSHES)) { return true; }
    if (std.mem.eql(u8, name, PROP_COMPACTION_PENDING)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_RUNNING_COMPACTIONS)) { return true; }
    if (std.mem.eql(u8, name, PROP_BACKGROUND_ERRORS)) { return true; }
    if (std.mem.eql(u8, name, PROP_CUR_SIZE_ACTIVE_MEM_TABLE)) { return true; }
    if (std.mem.eql(u8, name, PROP_CUR_SIZE_ALL_MEM_TABLES)) { return true; }
    if (std.mem.eql(u8, name, PROP_SIZE_ALL_MEM_TABLES)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_ENTRIES_ACTIVE_MEM_TABLE)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_ENTRIES_IMM_MEM_TABLES)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_DELETES_ACTIVE_MEM_TABLE)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_DELETES_IMM_MEM_TABLES)) { return true; }
    if (std.mem.eql(u8, name, PROP_ESTIMATE_NUM_KEYS)) { return true; }
    if (std.mem.eql(u8, name, PROP_ESTIMATE_TABLE_READERS_MEM)) { return true; }
    if (std.mem.eql(u8, name, PROP_IS_FILE_DELETIONS_ENABLED)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_SNAPSHOTS)) { return true; }
    if (std.mem.eql(u8, name, PROP_OLDEST_SNAPSHOT_TIME)) { return true; }
    if (std.mem.eql(u8, name, PROP_NUM_LIVE_VERSIONS)) { return true; }
    if (std.mem.eql(u8, name, PROP_CURRENT_SUPER_VERSION_NUMBER)) { return true; }
    if (std.mem.eql(u8, name, PROP_ESTIMATE_LIVE_DATA_SIZE)) { return true; }
    if (std.mem.eql(u8, name, PROP_MIN_LOG_NUMBER_TO_KEEP)) { return true; }
    if (std.mem.eql(u8, name, PROP_MIN_OBSOLETE_SST_NUMBER_TO_KEEP)) { return true; }
    if (std.mem.eql(u8, name, PROP_TOTAL_SST_FILES_SIZE)) { return true; }
    if (std.mem.eql(u8, name, PROP_LIVE_SST_FILES_SIZE)) { return true; }
    if (std.mem.eql(u8, name, PROP_BASE_LEVEL)) { return true; }
    if (std.mem.eql(u8, name, PROP_AGGREGATED_TABLE_PROPERTIES)) { return true; }
    if (std.mem.eql(u8, name, PROP_ACTUAL_DELAYED_WRITE_RATE)) { return true; }
    if (std.mem.eql(u8, name, PROP_IS_WRITE_STOPPED)) { return true; }
    if (std.mem.eql(u8, name, PROP_ESTIMATE_OLDEST_KEY_TIME)) { return true; }
    if (std.mem.eql(u8, name, PROP_BLOCK_CACHE_CAPACITY)) { return true; }
    if (std.mem.eql(u8, name, PROP_BLOCK_CACHE_USAGE)) { return true; }
    if (std.mem.eql(u8, name, PROP_BLOCK_CACHE_PINNED_USAGE)) { return true; }
    if (std.mem.eql(u8, name, PROP_OPTIONS_STATISTICS)) { return true; }
    if (std.mem.startsWith(u8, name, "rocksdb.num-files-at-level")) { return true; }
    if (std.mem.startsWith(u8, name, "rocksdb.compression-ratio-at-level")) { return true; }
    return false;
}

pub enum PerfStatsLevel {
    Uninitialized,
    Disable,
    EnableCount,
    EnableTimeExceptForMutex,
    EnableTimeAndCPUTimeExceptForMutex,
    EnableTime,
    OutOfBound,
}

pub const PERF_METRIC_COUNT: usize = 69;

pub enum PerfMetric {
    UserKeyComparisonCount,
    BlockCacheHitCount,
    BlockReadCount,
    BlockReadByte,
    BlockReadTime,
    BlockChecksumTime,
    BlockDecompressTime,
    GetReadBytes,
    MultigetReadBytes,
    IterReadBytes,
    InternalKeySkippedCount,
    InternalDeleteSkippedCount,
    InternalRecentSkippedCount,
    InternalMergeCount,
    GetSnapshotTime,
    GetFromMemtableTime,
    GetFromMemtableCount,
    GetPostProcessTime,
    GetFromOutputFilesTime,
    SeekOnMemtableTime,
    SeekOnMemtableCount,
    NextOnMemtableCount,
    PrevOnMemtableCount,
    SeekChildSeekTime,
    SeekChildSeekCount,
    SeekMinHeapTime,
    SeekMaxHeapTime,
    SeekInternalSeekTime,
    FindNextUserEntryTime,
    WriteWalTime,
    WriteMemtableTime,
    WriteDelayTime,
    WritePreAndPostProcessTime,
    DbMutexLockNanos,
    DbConditionWaitNanos,
    MergeOperatorTimeNanos,
    ReadIndexBlockNanos,
    ReadFilterBlockNanos,
    NewTableBlockIterNanos,
    NewTableIteratorNanos,
    BlockSeekNanos,
    FindTableNanos,
    BloomMemtableHitCount,
    BloomMemtableMissCount,
    BloomSstHitCount,
    BloomSstMissCount,
    KeyLockWaitTime,
    KeyLockWaitCount,
    EnvNewSequentialFileNanos,
    EnvNewRandomAccessFileNanos,
    EnvNewWritableFileNanos,
    EnvReuseWritableFileNanos,
    EnvNewRandomRwFileNanos,
    EnvNewDirectoryNanos,
    EnvFileExistsNanos,
    EnvGetChildrenNanos,
    EnvGetChildrenFileAttributesNanos,
    EnvDeleteFileNanos,
    EnvCreateDirNanos,
    EnvCreateDirIfMissingNanos,
    EnvDeleteDirNanos,
    EnvGetFileSizeNanos,
    EnvGetFileModificationTimeNanos,
    EnvRenameFileNanos,
    EnvLinkFileNanos,
    EnvLockFileNanos,
    EnvUnlockFileNanos,
    EnvNewLoggerNanos,
    TotalMetricCount,
}

pub fn perfMetricIndex(m: PerfMetric): usize {
    switch (m) {
        PerfMetric.UserKeyComparisonCount => return 0,
        PerfMetric.BlockCacheHitCount => return 1,
        PerfMetric.BlockReadCount => return 2,
        PerfMetric.BlockReadByte => return 3,
        PerfMetric.BlockReadTime => return 4,
        PerfMetric.BlockChecksumTime => return 5,
        PerfMetric.BlockDecompressTime => return 6,
        PerfMetric.GetReadBytes => return 7,
        PerfMetric.MultigetReadBytes => return 8,
        PerfMetric.IterReadBytes => return 9,
        PerfMetric.InternalKeySkippedCount => return 10,
        PerfMetric.InternalDeleteSkippedCount => return 11,
        PerfMetric.InternalRecentSkippedCount => return 12,
        PerfMetric.InternalMergeCount => return 13,
        PerfMetric.GetSnapshotTime => return 14,
        PerfMetric.GetFromMemtableTime => return 15,
        PerfMetric.GetFromMemtableCount => return 16,
        PerfMetric.GetPostProcessTime => return 17,
        PerfMetric.GetFromOutputFilesTime => return 18,
        PerfMetric.SeekOnMemtableTime => return 19,
        PerfMetric.SeekOnMemtableCount => return 20,
        PerfMetric.NextOnMemtableCount => return 21,
        PerfMetric.PrevOnMemtableCount => return 22,
        PerfMetric.SeekChildSeekTime => return 23,
        PerfMetric.SeekChildSeekCount => return 24,
        PerfMetric.SeekMinHeapTime => return 25,
        PerfMetric.SeekMaxHeapTime => return 26,
        PerfMetric.SeekInternalSeekTime => return 27,
        PerfMetric.FindNextUserEntryTime => return 28,
        PerfMetric.WriteWalTime => return 29,
        PerfMetric.WriteMemtableTime => return 30,
        PerfMetric.WriteDelayTime => return 31,
        PerfMetric.WritePreAndPostProcessTime => return 32,
        PerfMetric.DbMutexLockNanos => return 33,
        PerfMetric.DbConditionWaitNanos => return 34,
        PerfMetric.MergeOperatorTimeNanos => return 35,
        PerfMetric.ReadIndexBlockNanos => return 36,
        PerfMetric.ReadFilterBlockNanos => return 37,
        PerfMetric.NewTableBlockIterNanos => return 38,
        PerfMetric.NewTableIteratorNanos => return 39,
        PerfMetric.BlockSeekNanos => return 40,
        PerfMetric.FindTableNanos => return 41,
        PerfMetric.BloomMemtableHitCount => return 42,
        PerfMetric.BloomMemtableMissCount => return 43,
        PerfMetric.BloomSstHitCount => return 44,
        PerfMetric.BloomSstMissCount => return 45,
        PerfMetric.KeyLockWaitTime => return 46,
        PerfMetric.KeyLockWaitCount => return 47,
        PerfMetric.EnvNewSequentialFileNanos => return 48,
        PerfMetric.EnvNewRandomAccessFileNanos => return 49,
        PerfMetric.EnvNewWritableFileNanos => return 50,
        PerfMetric.EnvReuseWritableFileNanos => return 51,
        PerfMetric.EnvNewRandomRwFileNanos => return 52,
        PerfMetric.EnvNewDirectoryNanos => return 53,
        PerfMetric.EnvFileExistsNanos => return 54,
        PerfMetric.EnvGetChildrenNanos => return 55,
        PerfMetric.EnvGetChildrenFileAttributesNanos => return 56,
        PerfMetric.EnvDeleteFileNanos => return 57,
        PerfMetric.EnvCreateDirNanos => return 58,
        PerfMetric.EnvCreateDirIfMissingNanos => return 59,
        PerfMetric.EnvDeleteDirNanos => return 60,
        PerfMetric.EnvGetFileSizeNanos => return 61,
        PerfMetric.EnvGetFileModificationTimeNanos => return 62,
        PerfMetric.EnvRenameFileNanos => return 63,
        PerfMetric.EnvLinkFileNanos => return 64,
        PerfMetric.EnvLockFileNanos => return 65,
        PerfMetric.EnvUnlockFileNanos => return 66,
        PerfMetric.EnvNewLoggerNanos => return 67,
        PerfMetric.TotalMetricCount => return 68,
    }
}

pub fn perfMetricName(m: PerfMetric): []const u8 {
    switch (m) {
        PerfMetric.UserKeyComparisonCount => return "UserKeyComparisonCount",
        PerfMetric.BlockCacheHitCount => return "BlockCacheHitCount",
        PerfMetric.BlockReadCount => return "BlockReadCount",
        PerfMetric.BlockReadByte => return "BlockReadByte",
        PerfMetric.BlockReadTime => return "BlockReadTime",
        PerfMetric.BlockChecksumTime => return "BlockChecksumTime",
        PerfMetric.BlockDecompressTime => return "BlockDecompressTime",
        PerfMetric.GetReadBytes => return "GetReadBytes",
        PerfMetric.MultigetReadBytes => return "MultigetReadBytes",
        PerfMetric.IterReadBytes => return "IterReadBytes",
        PerfMetric.InternalKeySkippedCount => return "InternalKeySkippedCount",
        PerfMetric.InternalDeleteSkippedCount => return "InternalDeleteSkippedCount",
        PerfMetric.InternalRecentSkippedCount => return "InternalRecentSkippedCount",
        PerfMetric.InternalMergeCount => return "InternalMergeCount",
        PerfMetric.GetSnapshotTime => return "GetSnapshotTime",
        PerfMetric.GetFromMemtableTime => return "GetFromMemtableTime",
        PerfMetric.GetFromMemtableCount => return "GetFromMemtableCount",
        PerfMetric.GetPostProcessTime => return "GetPostProcessTime",
        PerfMetric.GetFromOutputFilesTime => return "GetFromOutputFilesTime",
        PerfMetric.SeekOnMemtableTime => return "SeekOnMemtableTime",
        PerfMetric.SeekOnMemtableCount => return "SeekOnMemtableCount",
        PerfMetric.NextOnMemtableCount => return "NextOnMemtableCount",
        PerfMetric.PrevOnMemtableCount => return "PrevOnMemtableCount",
        PerfMetric.SeekChildSeekTime => return "SeekChildSeekTime",
        PerfMetric.SeekChildSeekCount => return "SeekChildSeekCount",
        PerfMetric.SeekMinHeapTime => return "SeekMinHeapTime",
        PerfMetric.SeekMaxHeapTime => return "SeekMaxHeapTime",
        PerfMetric.SeekInternalSeekTime => return "SeekInternalSeekTime",
        PerfMetric.FindNextUserEntryTime => return "FindNextUserEntryTime",
        PerfMetric.WriteWalTime => return "WriteWalTime",
        PerfMetric.WriteMemtableTime => return "WriteMemtableTime",
        PerfMetric.WriteDelayTime => return "WriteDelayTime",
        PerfMetric.WritePreAndPostProcessTime => return "WritePreAndPostProcessTime",
        PerfMetric.DbMutexLockNanos => return "DbMutexLockNanos",
        PerfMetric.DbConditionWaitNanos => return "DbConditionWaitNanos",
        PerfMetric.MergeOperatorTimeNanos => return "MergeOperatorTimeNanos",
        PerfMetric.ReadIndexBlockNanos => return "ReadIndexBlockNanos",
        PerfMetric.ReadFilterBlockNanos => return "ReadFilterBlockNanos",
        PerfMetric.NewTableBlockIterNanos => return "NewTableBlockIterNanos",
        PerfMetric.NewTableIteratorNanos => return "NewTableIteratorNanos",
        PerfMetric.BlockSeekNanos => return "BlockSeekNanos",
        PerfMetric.FindTableNanos => return "FindTableNanos",
        PerfMetric.BloomMemtableHitCount => return "BloomMemtableHitCount",
        PerfMetric.BloomMemtableMissCount => return "BloomMemtableMissCount",
        PerfMetric.BloomSstHitCount => return "BloomSstHitCount",
        PerfMetric.BloomSstMissCount => return "BloomSstMissCount",
        PerfMetric.KeyLockWaitTime => return "KeyLockWaitTime",
        PerfMetric.KeyLockWaitCount => return "KeyLockWaitCount",
        PerfMetric.EnvNewSequentialFileNanos => return "EnvNewSequentialFileNanos",
        PerfMetric.EnvNewRandomAccessFileNanos => return "EnvNewRandomAccessFileNanos",
        PerfMetric.EnvNewWritableFileNanos => return "EnvNewWritableFileNanos",
        PerfMetric.EnvReuseWritableFileNanos => return "EnvReuseWritableFileNanos",
        PerfMetric.EnvNewRandomRwFileNanos => return "EnvNewRandomRwFileNanos",
        PerfMetric.EnvNewDirectoryNanos => return "EnvNewDirectoryNanos",
        PerfMetric.EnvFileExistsNanos => return "EnvFileExistsNanos",
        PerfMetric.EnvGetChildrenNanos => return "EnvGetChildrenNanos",
        PerfMetric.EnvGetChildrenFileAttributesNanos => return "EnvGetChildrenFileAttributesNanos",
        PerfMetric.EnvDeleteFileNanos => return "EnvDeleteFileNanos",
        PerfMetric.EnvCreateDirNanos => return "EnvCreateDirNanos",
        PerfMetric.EnvCreateDirIfMissingNanos => return "EnvCreateDirIfMissingNanos",
        PerfMetric.EnvDeleteDirNanos => return "EnvDeleteDirNanos",
        PerfMetric.EnvGetFileSizeNanos => return "EnvGetFileSizeNanos",
        PerfMetric.EnvGetFileModificationTimeNanos => return "EnvGetFileModificationTimeNanos",
        PerfMetric.EnvRenameFileNanos => return "EnvRenameFileNanos",
        PerfMetric.EnvLinkFileNanos => return "EnvLinkFileNanos",
        PerfMetric.EnvLockFileNanos => return "EnvLockFileNanos",
        PerfMetric.EnvUnlockFileNanos => return "EnvUnlockFileNanos",
        PerfMetric.EnvNewLoggerNanos => return "EnvNewLoggerNanos",
        PerfMetric.TotalMetricCount => return "TotalMetricCount",
    }
}

pub fn perfMetricFromName(name: []const u8): (PerfMetric)? {
    if (std.mem.eql(u8, name, "UserKeyComparisonCount")) { return PerfMetric.UserKeyComparisonCount; }
    if (std.mem.eql(u8, name, "BlockCacheHitCount")) { return PerfMetric.BlockCacheHitCount; }
    if (std.mem.eql(u8, name, "BlockReadCount")) { return PerfMetric.BlockReadCount; }
    if (std.mem.eql(u8, name, "BlockReadByte")) { return PerfMetric.BlockReadByte; }
    if (std.mem.eql(u8, name, "BlockReadTime")) { return PerfMetric.BlockReadTime; }
    if (std.mem.eql(u8, name, "BlockChecksumTime")) { return PerfMetric.BlockChecksumTime; }
    if (std.mem.eql(u8, name, "BlockDecompressTime")) { return PerfMetric.BlockDecompressTime; }
    if (std.mem.eql(u8, name, "GetReadBytes")) { return PerfMetric.GetReadBytes; }
    if (std.mem.eql(u8, name, "MultigetReadBytes")) { return PerfMetric.MultigetReadBytes; }
    if (std.mem.eql(u8, name, "IterReadBytes")) { return PerfMetric.IterReadBytes; }
    if (std.mem.eql(u8, name, "InternalKeySkippedCount")) { return PerfMetric.InternalKeySkippedCount; }
    if (std.mem.eql(u8, name, "InternalDeleteSkippedCount")) { return PerfMetric.InternalDeleteSkippedCount; }
    if (std.mem.eql(u8, name, "InternalRecentSkippedCount")) { return PerfMetric.InternalRecentSkippedCount; }
    if (std.mem.eql(u8, name, "InternalMergeCount")) { return PerfMetric.InternalMergeCount; }
    if (std.mem.eql(u8, name, "GetSnapshotTime")) { return PerfMetric.GetSnapshotTime; }
    if (std.mem.eql(u8, name, "GetFromMemtableTime")) { return PerfMetric.GetFromMemtableTime; }
    if (std.mem.eql(u8, name, "GetFromMemtableCount")) { return PerfMetric.GetFromMemtableCount; }
    if (std.mem.eql(u8, name, "GetPostProcessTime")) { return PerfMetric.GetPostProcessTime; }
    if (std.mem.eql(u8, name, "GetFromOutputFilesTime")) { return PerfMetric.GetFromOutputFilesTime; }
    if (std.mem.eql(u8, name, "SeekOnMemtableTime")) { return PerfMetric.SeekOnMemtableTime; }
    if (std.mem.eql(u8, name, "SeekOnMemtableCount")) { return PerfMetric.SeekOnMemtableCount; }
    if (std.mem.eql(u8, name, "NextOnMemtableCount")) { return PerfMetric.NextOnMemtableCount; }
    if (std.mem.eql(u8, name, "PrevOnMemtableCount")) { return PerfMetric.PrevOnMemtableCount; }
    if (std.mem.eql(u8, name, "SeekChildSeekTime")) { return PerfMetric.SeekChildSeekTime; }
    if (std.mem.eql(u8, name, "SeekChildSeekCount")) { return PerfMetric.SeekChildSeekCount; }
    if (std.mem.eql(u8, name, "SeekMinHeapTime")) { return PerfMetric.SeekMinHeapTime; }
    if (std.mem.eql(u8, name, "SeekMaxHeapTime")) { return PerfMetric.SeekMaxHeapTime; }
    if (std.mem.eql(u8, name, "SeekInternalSeekTime")) { return PerfMetric.SeekInternalSeekTime; }
    if (std.mem.eql(u8, name, "FindNextUserEntryTime")) { return PerfMetric.FindNextUserEntryTime; }
    if (std.mem.eql(u8, name, "WriteWalTime")) { return PerfMetric.WriteWalTime; }
    if (std.mem.eql(u8, name, "WriteMemtableTime")) { return PerfMetric.WriteMemtableTime; }
    if (std.mem.eql(u8, name, "WriteDelayTime")) { return PerfMetric.WriteDelayTime; }
    if (std.mem.eql(u8, name, "WritePreAndPostProcessTime")) { return PerfMetric.WritePreAndPostProcessTime; }
    if (std.mem.eql(u8, name, "DbMutexLockNanos")) { return PerfMetric.DbMutexLockNanos; }
    if (std.mem.eql(u8, name, "DbConditionWaitNanos")) { return PerfMetric.DbConditionWaitNanos; }
    if (std.mem.eql(u8, name, "MergeOperatorTimeNanos")) { return PerfMetric.MergeOperatorTimeNanos; }
    if (std.mem.eql(u8, name, "ReadIndexBlockNanos")) { return PerfMetric.ReadIndexBlockNanos; }
    if (std.mem.eql(u8, name, "ReadFilterBlockNanos")) { return PerfMetric.ReadFilterBlockNanos; }
    if (std.mem.eql(u8, name, "NewTableBlockIterNanos")) { return PerfMetric.NewTableBlockIterNanos; }
    if (std.mem.eql(u8, name, "NewTableIteratorNanos")) { return PerfMetric.NewTableIteratorNanos; }
    if (std.mem.eql(u8, name, "BlockSeekNanos")) { return PerfMetric.BlockSeekNanos; }
    if (std.mem.eql(u8, name, "FindTableNanos")) { return PerfMetric.FindTableNanos; }
    if (std.mem.eql(u8, name, "BloomMemtableHitCount")) { return PerfMetric.BloomMemtableHitCount; }
    if (std.mem.eql(u8, name, "BloomMemtableMissCount")) { return PerfMetric.BloomMemtableMissCount; }
    if (std.mem.eql(u8, name, "BloomSstHitCount")) { return PerfMetric.BloomSstHitCount; }
    if (std.mem.eql(u8, name, "BloomSstMissCount")) { return PerfMetric.BloomSstMissCount; }
    if (std.mem.eql(u8, name, "KeyLockWaitTime")) { return PerfMetric.KeyLockWaitTime; }
    if (std.mem.eql(u8, name, "KeyLockWaitCount")) { return PerfMetric.KeyLockWaitCount; }
    if (std.mem.eql(u8, name, "EnvNewSequentialFileNanos")) { return PerfMetric.EnvNewSequentialFileNanos; }
    if (std.mem.eql(u8, name, "EnvNewRandomAccessFileNanos")) { return PerfMetric.EnvNewRandomAccessFileNanos; }
    if (std.mem.eql(u8, name, "EnvNewWritableFileNanos")) { return PerfMetric.EnvNewWritableFileNanos; }
    if (std.mem.eql(u8, name, "EnvReuseWritableFileNanos")) { return PerfMetric.EnvReuseWritableFileNanos; }
    if (std.mem.eql(u8, name, "EnvNewRandomRwFileNanos")) { return PerfMetric.EnvNewRandomRwFileNanos; }
    if (std.mem.eql(u8, name, "EnvNewDirectoryNanos")) { return PerfMetric.EnvNewDirectoryNanos; }
    if (std.mem.eql(u8, name, "EnvFileExistsNanos")) { return PerfMetric.EnvFileExistsNanos; }
    if (std.mem.eql(u8, name, "EnvGetChildrenNanos")) { return PerfMetric.EnvGetChildrenNanos; }
    if (std.mem.eql(u8, name, "EnvGetChildrenFileAttributesNanos")) { return PerfMetric.EnvGetChildrenFileAttributesNanos; }
    if (std.mem.eql(u8, name, "EnvDeleteFileNanos")) { return PerfMetric.EnvDeleteFileNanos; }
    if (std.mem.eql(u8, name, "EnvCreateDirNanos")) { return PerfMetric.EnvCreateDirNanos; }
    if (std.mem.eql(u8, name, "EnvCreateDirIfMissingNanos")) { return PerfMetric.EnvCreateDirIfMissingNanos; }
    if (std.mem.eql(u8, name, "EnvDeleteDirNanos")) { return PerfMetric.EnvDeleteDirNanos; }
    if (std.mem.eql(u8, name, "EnvGetFileSizeNanos")) { return PerfMetric.EnvGetFileSizeNanos; }
    if (std.mem.eql(u8, name, "EnvGetFileModificationTimeNanos")) { return PerfMetric.EnvGetFileModificationTimeNanos; }
    if (std.mem.eql(u8, name, "EnvRenameFileNanos")) { return PerfMetric.EnvRenameFileNanos; }
    if (std.mem.eql(u8, name, "EnvLinkFileNanos")) { return PerfMetric.EnvLinkFileNanos; }
    if (std.mem.eql(u8, name, "EnvLockFileNanos")) { return PerfMetric.EnvLockFileNanos; }
    if (std.mem.eql(u8, name, "EnvUnlockFileNanos")) { return PerfMetric.EnvUnlockFileNanos; }
    if (std.mem.eql(u8, name, "EnvNewLoggerNanos")) { return PerfMetric.EnvNewLoggerNanos; }
    if (std.mem.eql(u8, name, "TotalMetricCount")) { return PerfMetric.TotalMetricCount; }
    return null;
}

pub struct PerfContext {
    pub level: PerfStatsLevel;
    pub metrics: [PERF_METRIC_COUNT]u64;

    pub static fn init(): PerfContext {
        let c = std.mem.zeroes(PerfContext);
        c.level = PerfStatsLevel.EnableCount;
        return c;
    }

    pub fn setPerfStats(*_, lvl: PerfStatsLevel) { _.level = lvl; }
    pub fn getPerfStats(): PerfStatsLevel { return _.level; }
    pub fn reset(*_) { _.metrics = std.mem.zeroes([PERF_METRIC_COUNT]u64); }
    pub fn addMetric(*_, m: PerfMetric, delta: u64) {
        if (_.level == PerfStatsLevel.Disable) { return; }
        _.metrics[perfMetricIndex(m)] += delta;
    }
    pub fn metric(m: PerfMetric): u64 { return _.metrics[perfMetricIndex(m)]; }
    pub fn totalNonZeroMetrics(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < PERF_METRIC_COUNT) {
            if (_.metrics[i] != 0) { cnt += 1; }
            i += 1;
        }
        return cnt;
    }
}

pub struct MemoryUsageStats {
    pub mem_table_total: u64;
    pub mem_table_unflushed: u64;
    pub mem_table_readers_total: u64;
    pub cache_total: u64;

    pub static fn init(): MemoryUsageStats { return std.mem.zeroes(MemoryUsageStats); }
    pub fn approximateMemTableTotal(): u64 { return _.mem_table_total; }
    pub fn approximateMemTableUnflushed(): u64 { return _.mem_table_unflushed; }
    pub fn approximateMemTableReadersTotal(): u64 { return _.mem_table_readers_total; }
    pub fn approximateCacheTotal(): u64 { return _.cache_total; }
    pub fn totalBytes(): u64 {
        return _.mem_table_total + _.mem_table_readers_total + _.cache_total;
    }
}
