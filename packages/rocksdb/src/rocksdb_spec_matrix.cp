// packages/rocksdb/src/rocksdb_spec_matrix.cp — RocksDB C-API Tuning Rules, Subcodes, Status Severities & Compatibility Matrix

const std = @import("std");
import { ErrorKind } from "./error.cp";
import { DBCompressionType, DBCompactionStyle, DBRecoveryMode } from "./options_types.cp";

pub enum StatusSubCode {
    None,
    MutexTimeout,
    LockTimeout,
    LockLimit,
    NoSpace,
    Deadlock,
    StaleFile,
    MemoryLimit,
    SpaceLimit,
    PathNotFound,
    MergeOperandsInsufficientCapacity,
    ManualCompactionPaused,
    Overwritten,
    TxnNotPrepared,
    IoFenced,
    MergeOperatorFailed,
    MergeOperandThresholdExceeded,
}

pub enum StatusSeverity {
    NoError,
    SoftError,
    HardError,
    FatalError,
    UnrecoverableError,
}

pub fn statusSubCodeName(sc: StatusSubCode): []const u8 {
    switch (sc) {
        StatusSubCode.None => return "None",
        StatusSubCode.MutexTimeout => return "MutexTimeout",
        StatusSubCode.LockTimeout => return "LockTimeout",
        StatusSubCode.LockLimit => return "LockLimit",
        StatusSubCode.NoSpace => return "NoSpace",
        StatusSubCode.Deadlock => return "Deadlock",
        StatusSubCode.StaleFile => return "StaleFile",
        StatusSubCode.MemoryLimit => return "MemoryLimit",
        StatusSubCode.SpaceLimit => return "SpaceLimit",
        StatusSubCode.PathNotFound => return "PathNotFound",
        StatusSubCode.MergeOperandsInsufficientCapacity => return "MergeOperandsInsufficientCapacity",
        StatusSubCode.ManualCompactionPaused => return "ManualCompactionPaused",
        StatusSubCode.Overwritten => return "Overwritten",
        StatusSubCode.TxnNotPrepared => return "TxnNotPrepared",
        StatusSubCode.IoFenced => return "IoFenced",
        StatusSubCode.MergeOperatorFailed => return "MergeOperatorFailed",
        StatusSubCode.MergeOperandThresholdExceeded => return "MergeOperandThresholdExceeded",
    }
}

pub fn statusSeverityName(sev: StatusSeverity): []const u8 {
    switch (sev) {
        StatusSeverity.NoError => return "NoError",
        StatusSeverity.SoftError => return "SoftError",
        StatusSeverity.HardError => return "HardError",
        StatusSeverity.FatalError => return "FatalError",
        StatusSeverity.UnrecoverableError => return "UnrecoverableError",
    }
}

pub fn isCompressionSupported(c: DBCompressionType): bool {
    switch (c) {
        DBCompressionType.None => return true,
        DBCompressionType.Snappy => return true,
        DBCompressionType.Zlib => return true,
        DBCompressionType.Bz2 => return true,
        DBCompressionType.Lz4 => return true,
        DBCompressionType.Lz4hc => return true,
        DBCompressionType.Zstd => return true,
    }
}

pub fn defaultCompressionRatioEstimate(c: DBCompressionType): f64 {
    switch (c) {
        DBCompressionType.None => return 1.0,
        DBCompressionType.Snappy => return 2.1,
        DBCompressionType.Zlib => return 3.2,
        DBCompressionType.Bz2 => return 3.8,
        DBCompressionType.Lz4 => return 2.2,
        DBCompressionType.Lz4hc => return 2.8,
        DBCompressionType.Zstd => return 3.5,
    }
}

pub struct TuningRule {
    pub id: u32;
    pub option_name: []const u8;
    pub scope: []const u8;
    pub min_val: u64;
    pub max_val: u64;
    pub default_val: u64;
    pub guidance: []const u8;
}

pub const TUNING_RULE_COUNT: usize = 80;

// Rule #1: write_buffer_size (CF) — Amount of data to build up in memory before converting to a sorted on-disk file
pub fn tuningRuleWriteBufferSize(): TuningRule {
    return TuningRule { id: 1, option_name: "write_buffer_size", scope: "CF", min_val: 1048576, max_val: 4294967296, default_val: 67108864, guidance: "Amount of data to build up in memory before converting to a sorted on-disk file" };
}

pub fn validateRuleWriteBufferSize(val: u64): bool {
    return val >= 1048576 && val <= 4294967296;
}

// Rule #2: max_write_buffer_number (CF) — Maximum number of write buffers that are built up in memory
pub fn tuningRuleMaxWriteBufferNumber(): TuningRule {
    return TuningRule { id: 2, option_name: "max_write_buffer_number", scope: "CF", min_val: 1, max_val: 64, default_val: 2, guidance: "Maximum number of write buffers that are built up in memory" };
}

pub fn validateRuleMaxWriteBufferNumber(val: u64): bool {
    return val >= 1 && val <= 64;
}

// Rule #3: min_write_buffer_number_to_merge (CF) — Minimum number of write buffers that will be merged together before writing to storage
pub fn tuningRuleMinWriteBufferNumberToMerge(): TuningRule {
    return TuningRule { id: 3, option_name: "min_write_buffer_number_to_merge", scope: "CF", min_val: 1, max_val: 32, default_val: 1, guidance: "Minimum number of write buffers that will be merged together before writing to storage" };
}

pub fn validateRuleMinWriteBufferNumberToMerge(val: u64): bool {
    return val >= 1 && val <= 32;
}

// Rule #4: max_write_buffer_number_to_maintain (CF) — Total maximum write buffers to maintain in memory for conflict checking
pub fn tuningRuleMaxWriteBufferNumberToMaintain(): TuningRule {
    return TuningRule { id: 4, option_name: "max_write_buffer_number_to_maintain", scope: "CF", min_val: 0, max_val: 64, default_val: 0, guidance: "Total maximum write buffers to maintain in memory for conflict checking" };
}

pub fn validateRuleMaxWriteBufferNumberToMaintain(val: u64): bool {
    return val >= 0 && val <= 64;
}

// Rule #5: target_file_size_base (CF) — Target file size for compaction at level-1
pub fn tuningRuleTargetFileSizeBase(): TuningRule {
    return TuningRule { id: 5, option_name: "target_file_size_base", scope: "CF", min_val: 1048576, max_val: 1073741824, default_val: 67108864, guidance: "Target file size for compaction at level-1" };
}

pub fn validateRuleTargetFileSizeBase(val: u64): bool {
    return val >= 1048576 && val <= 1073741824;
}

// Rule #6: target_file_size_multiplier (CF) — Multiplier for target file size across successive LSM levels
pub fn tuningRuleTargetFileSizeMultiplier(): TuningRule {
    return TuningRule { id: 6, option_name: "target_file_size_multiplier", scope: "CF", min_val: 1, max_val: 16, default_val: 1, guidance: "Multiplier for target file size across successive LSM levels" };
}

pub fn validateRuleTargetFileSizeMultiplier(val: u64): bool {
    return val >= 1 && val <= 16;
}

// Rule #7: max_bytes_for_level_base (CF) — Control maximum total data size for level-1
pub fn tuningRuleMaxBytesForLevelBase(): TuningRule {
    return TuningRule { id: 7, option_name: "max_bytes_for_level_base", scope: "CF", min_val: 10485760, max_val: 10737418240, default_val: 268435456, guidance: "Control maximum total data size for level-1" };
}

pub fn validateRuleMaxBytesForLevelBase(val: u64): bool {
    return val >= 10485760 && val <= 10737418240;
}

// Rule #8: max_bytes_for_level_multiplier (CF) — Multiplier for max total data size per level
pub fn tuningRuleMaxBytesForLevelMultiplier(): TuningRule {
    return TuningRule { id: 8, option_name: "max_bytes_for_level_multiplier", scope: "CF", min_val: 2, max_val: 20, default_val: 10, guidance: "Multiplier for max total data size per level" };
}

pub fn validateRuleMaxBytesForLevelMultiplier(val: u64): bool {
    return val >= 2 && val <= 20;
}

// Rule #9: level0_file_num_compaction_trigger (CF) — Number of files to trigger level-0 compaction
pub fn tuningRuleLevel0FileNumCompactionTrigger(): TuningRule {
    return TuningRule { id: 9, option_name: "level0_file_num_compaction_trigger", scope: "CF", min_val: 1, max_val: 100, default_val: 4, guidance: "Number of files to trigger level-0 compaction" };
}

pub fn validateRuleLevel0FileNumCompactionTrigger(val: u64): bool {
    return val >= 1 && val <= 100;
}

// Rule #10: level0_slowdown_writes_trigger (CF) — Soft limit on number of level-0 files before slowing down writes
pub fn tuningRuleLevel0SlowdownWritesTrigger(): TuningRule {
    return TuningRule { id: 10, option_name: "level0_slowdown_writes_trigger", scope: "CF", min_val: 4, max_val: 200, default_val: 20, guidance: "Soft limit on number of level-0 files before slowing down writes" };
}

pub fn validateRuleLevel0SlowdownWritesTrigger(val: u64): bool {
    return val >= 4 && val <= 200;
}

// Rule #11: level0_stop_writes_trigger (CF) — Hard limit on number of level-0 files before stopping writes
pub fn tuningRuleLevel0StopWritesTrigger(): TuningRule {
    return TuningRule { id: 11, option_name: "level0_stop_writes_trigger", scope: "CF", min_val: 8, max_val: 400, default_val: 36, guidance: "Hard limit on number of level-0 files before stopping writes" };
}

pub fn validateRuleLevel0StopWritesTrigger(val: u64): bool {
    return val >= 8 && val <= 400;
}

// Rule #12: num_levels (CF) — Number of levels for this LSM database
pub fn tuningRuleNumLevels(): TuningRule {
    return TuningRule { id: 12, option_name: "num_levels", scope: "CF", min_val: 1, max_val: 64, default_val: 7, guidance: "Number of levels for this LSM database" };
}

pub fn validateRuleNumLevels(val: u64): bool {
    return val >= 1 && val <= 64;
}

// Rule #13: max_compaction_bytes (CF) — Maximum number of bytes in all compacted files
pub fn tuningRuleMaxCompactionBytes(): TuningRule {
    return TuningRule { id: 13, option_name: "max_compaction_bytes", scope: "CF", min_val: 67108864, max_val: 17179869184, default_val: 1677721600, guidance: "Maximum number of bytes in all compacted files" };
}

pub fn validateRuleMaxCompactionBytes(val: u64): bool {
    return val >= 67108864 && val <= 17179869184;
}

// Rule #14: soft_pending_compaction_bytes_limit (CF) — Threshold of pending compaction bytes that triggers write slowdown
pub fn tuningRuleSoftPendingCompactionBytesLimit(): TuningRule {
    return TuningRule { id: 14, option_name: "soft_pending_compaction_bytes_limit", scope: "CF", min_val: 1073741824, max_val: 1099511627776, default_val: 68719476736, guidance: "Threshold of pending compaction bytes that triggers write slowdown" };
}

pub fn validateRuleSoftPendingCompactionBytesLimit(val: u64): bool {
    return val >= 1073741824 && val <= 1099511627776;
}

// Rule #15: hard_pending_compaction_bytes_limit (CF) — Threshold of pending compaction bytes that stops writes
pub fn tuningRuleHardPendingCompactionBytesLimit(): TuningRule {
    return TuningRule { id: 15, option_name: "hard_pending_compaction_bytes_limit", scope: "CF", min_val: 4294967296, max_val: 4398046511104, default_val: 274877906944, guidance: "Threshold of pending compaction bytes that stops writes" };
}

pub fn validateRuleHardPendingCompactionBytesLimit(val: u64): bool {
    return val >= 4294967296 && val <= 4398046511104;
}

// Rule #16: max_background_jobs (DB) — Maximum number of concurrent background jobs (compactions and flushes)
pub fn tuningRuleMaxBackgroundJobs(): TuningRule {
    return TuningRule { id: 16, option_name: "max_background_jobs", scope: "DB", min_val: 1, max_val: 128, default_val: 2, guidance: "Maximum number of concurrent background jobs (compactions and flushes)" };
}

pub fn validateRuleMaxBackgroundJobs(val: u64): bool {
    return val >= 1 && val <= 128;
}

// Rule #17: max_subcompactions (DB) — Maximum number of threads that may concurrently perform a single compaction
pub fn tuningRuleMaxSubcompactions(): TuningRule {
    return TuningRule { id: 17, option_name: "max_subcompactions", scope: "DB", min_val: 1, max_val: 64, default_val: 1, guidance: "Maximum number of threads that may concurrently perform a single compaction" };
}

pub fn validateRuleMaxSubcompactions(val: u64): bool {
    return val >= 1 && val <= 64;
}

// Rule #18: max_open_files (DB) — Number of open files that can be used by the DB
pub fn tuningRuleMaxOpenFiles(): TuningRule {
    return TuningRule { id: 18, option_name: "max_open_files", scope: "DB", min_val: 16, max_val: 1048576, default_val: 65536, guidance: "Number of open files that can be used by the DB" };
}

pub fn validateRuleMaxOpenFiles(val: u64): bool {
    return val >= 16 && val <= 1048576;
}

// Rule #19: table_cache_num_shard_bits (DB) — Number of shards used for table cache
pub fn tuningRuleTableCacheNumShardBits(): TuningRule {
    return TuningRule { id: 19, option_name: "table_cache_num_shard_bits", scope: "DB", min_val: 0, max_val: 10, default_val: 6, guidance: "Number of shards used for table cache" };
}

pub fn validateRuleTableCacheNumShardBits(val: u64): bool {
    return val >= 0 && val <= 10;
}

// Rule #20: max_total_wal_size (DB) — Once WAL exceeds this size, column families with old data are flushed
pub fn tuningRuleMaxTotalWalSize(): TuningRule {
    return TuningRule { id: 20, option_name: "max_total_wal_size", scope: "DB", min_val: 0, max_val: 107374182400, default_val: 0, guidance: "Once WAL exceeds this size, column families with old data are flushed" };
}

pub fn validateRuleMaxTotalWalSize(val: u64): bool {
    return val >= 0 && val <= 107374182400;
}

// Rule #21: wal_ttl_seconds (DB) — TTL for archived write-ahead logs in seconds
pub fn tuningRuleWalTtlSeconds(): TuningRule {
    return TuningRule { id: 21, option_name: "wal_ttl_seconds", scope: "DB", min_val: 0, max_val: 8640000, default_val: 0, guidance: "TTL for archived write-ahead logs in seconds" };
}

pub fn validateRuleWalTtlSeconds(val: u64): bool {
    return val >= 0 && val <= 8640000;
}

// Rule #22: wal_size_limit_mb (DB) — Size limit in MB for archived write-ahead logs
pub fn tuningRuleWalSizeLimitMb(): TuningRule {
    return TuningRule { id: 22, option_name: "wal_size_limit_mb", scope: "DB", min_val: 0, max_val: 1048576, default_val: 0, guidance: "Size limit in MB for archived write-ahead logs" };
}

pub fn validateRuleWalSizeLimitMb(val: u64): bool {
    return val >= 0 && val <= 1048576;
}

// Rule #23: bytes_per_sync (DB) — Allows OS to incrementally sync SST files to disk while being written
pub fn tuningRuleBytesPerSync(): TuningRule {
    return TuningRule { id: 23, option_name: "bytes_per_sync", scope: "DB", min_val: 0, max_val: 67108864, default_val: 1048576, guidance: "Allows OS to incrementally sync SST files to disk while being written" };
}

pub fn validateRuleBytesPerSync(val: u64): bool {
    return val >= 0 && val <= 67108864;
}

// Rule #24: wal_bytes_per_sync (DB) — Allows OS to incrementally sync WAL files to disk while being written
pub fn tuningRuleWalBytesPerSync(): TuningRule {
    return TuningRule { id: 24, option_name: "wal_bytes_per_sync", scope: "DB", min_val: 0, max_val: 67108864, default_val: 1048576, guidance: "Allows OS to incrementally sync WAL files to disk while being written" };
}

pub fn validateRuleWalBytesPerSync(val: u64): bool {
    return val >= 0 && val <= 67108864;
}

// Rule #25: writable_file_max_buffer_size (DB) — Maximum buffer size used by WritableFileWriter
pub fn tuningRuleWritableFileMaxBufferSize(): TuningRule {
    return TuningRule { id: 25, option_name: "writable_file_max_buffer_size", scope: "DB", min_val: 4096, max_val: 67108864, default_val: 1048576, guidance: "Maximum buffer size used by WritableFileWriter" };
}

pub fn validateRuleWritableFileMaxBufferSize(val: u64): bool {
    return val >= 4096 && val <= 67108864;
}

// Rule #26: delayed_write_rate (DB) — Limited write rate to DB when write stall slowdown is active
pub fn tuningRuleDelayedWriteRate(): TuningRule {
    return TuningRule { id: 26, option_name: "delayed_write_rate", scope: "DB", min_val: 1048576, max_val: 1073741824, default_val: 16777216, guidance: "Limited write rate to DB when write stall slowdown is active" };
}

pub fn validateRuleDelayedWriteRate(val: u64): bool {
    return val >= 1048576 && val <= 1073741824;
}

// Rule #27: delete_obsolete_files_period_micros (DB) — Periodicity when obsolete files get deleted
pub fn tuningRuleDeleteObsoleteFilesPeriodMicros(): TuningRule {
    return TuningRule { id: 27, option_name: "delete_obsolete_files_period_micros", scope: "DB", min_val: 1000000, max_val: 86400000000, default_val: 21600000000, guidance: "Periodicity when obsolete files get deleted" };
}

pub fn validateRuleDeleteObsoleteFilesPeriodMicros(val: u64): bool {
    return val >= 1000000 && val <= 86400000000;
}

// Rule #28: max_manifest_file_size (DB) — MANIFEST file is rolled over on reaching this limit
pub fn tuningRuleMaxManifestFileSize(): TuningRule {
    return TuningRule { id: 28, option_name: "max_manifest_file_size", scope: "DB", min_val: 1048576, max_val: 4294967296, default_val: 1073741824, guidance: "MANIFEST file is rolled over on reaching this limit" };
}

pub fn validateRuleMaxManifestFileSize(val: u64): bool {
    return val >= 1048576 && val <= 4294967296;
}

// Rule #29: keep_log_file_num (DB) — Maximum number of info log files to be kept
pub fn tuningRuleKeepLogFileNum(): TuningRule {
    return TuningRule { id: 29, option_name: "keep_log_file_num", scope: "DB", min_val: 1, max_val: 10000, default_val: 1000, guidance: "Maximum number of info log files to be kept" };
}

pub fn validateRuleKeepLogFileNum(val: u64): bool {
    return val >= 1 && val <= 10000;
}

// Rule #30: recycle_log_file_num (DB) — Number of WAL log files to keep around for recycling
pub fn tuningRuleRecycleLogFileNum(): TuningRule {
    return TuningRule { id: 30, option_name: "recycle_log_file_num", scope: "DB", min_val: 0, max_val: 1000, default_val: 0, guidance: "Number of WAL log files to keep around for recycling" };
}

pub fn validateRuleRecycleLogFileNum(val: u64): bool {
    return val >= 0 && val <= 1000;
}

// Rule #31: manifest_preallocation_size (DB) — Number of bytes to preallocate for MANIFEST files
pub fn tuningRuleManifestPreallocationSize(): TuningRule {
    return TuningRule { id: 31, option_name: "manifest_preallocation_size", scope: "DB", min_val: 65536, max_val: 67108864, default_val: 4194304, guidance: "Number of bytes to preallocate for MANIFEST files" };
}

pub fn validateRuleManifestPreallocationSize(val: u64): bool {
    return val >= 65536 && val <= 67108864;
}

// Rule #32: block_size (Table) — Approximate size of user data packed per SST data block
pub fn tuningRuleBlockSize(): TuningRule {
    return TuningRule { id: 32, option_name: "block_size", scope: "Table", min_val: 1024, max_val: 1048576, default_val: 4096, guidance: "Approximate size of user data packed per SST data block" };
}

pub fn validateRuleBlockSize(val: u64): bool {
    return val >= 1024 && val <= 1048576;
}

// Rule #33: block_size_deviation (Table) — Percentage of free space for close-to-full block cutoff
pub fn tuningRuleBlockSizeDeviation(): TuningRule {
    return TuningRule { id: 33, option_name: "block_size_deviation", scope: "Table", min_val: 0, max_val: 100, default_val: 10, guidance: "Percentage of free space for close-to-full block cutoff" };
}

pub fn validateRuleBlockSizeDeviation(val: u64): bool {
    return val >= 0 && val <= 100;
}

// Rule #34: block_restart_interval (Table) — Number of keys between restart points for delta encoding
pub fn tuningRuleBlockRestartInterval(): TuningRule {
    return TuningRule { id: 34, option_name: "block_restart_interval", scope: "Table", min_val: 1, max_val: 256, default_val: 16, guidance: "Number of keys between restart points for delta encoding" };
}

pub fn validateRuleBlockRestartInterval(val: u64): bool {
    return val >= 1 && val <= 256;
}

// Rule #35: index_block_restart_interval (Table) — Number of keys between restart points for index block delta encoding
pub fn tuningRuleIndexBlockRestartInterval(): TuningRule {
    return TuningRule { id: 35, option_name: "index_block_restart_interval", scope: "Table", min_val: 1, max_val: 64, default_val: 1, guidance: "Number of keys between restart points for index block delta encoding" };
}

pub fn validateRuleIndexBlockRestartInterval(val: u64): bool {
    return val >= 1 && val <= 64;
}

// Rule #36: metadata_block_size (Table) — Block size for partitioned metadata (index and filter blocks)
pub fn tuningRuleMetadataBlockSize(): TuningRule {
    return TuningRule { id: 36, option_name: "metadata_block_size", scope: "Table", min_val: 1024, max_val: 1048576, default_val: 4096, guidance: "Block size for partitioned metadata (index and filter blocks)" };
}

pub fn validateRuleMetadataBlockSize(val: u64): bool {
    return val >= 1024 && val <= 1048576;
}

// Rule #37: format_version (Table) — BlockBasedTable format version controlling checksums and index layout
pub fn tuningRuleFormatVersion(): TuningRule {
    return TuningRule { id: 37, option_name: "format_version", scope: "Table", min_val: 0, max_val: 6, default_val: 5, guidance: "BlockBasedTable format version controlling checksums and index layout" };
}

pub fn validateRuleFormatVersion(val: u64): bool {
    return val >= 0 && val <= 6;
}

// Rule #38: bloom_bits_per_key (Filter) — Bits per key allocated for Bloom filter policy
pub fn tuningRuleBloomBitsPerKey(): TuningRule {
    return TuningRule { id: 38, option_name: "bloom_bits_per_key", scope: "Filter", min_val: 1, max_val: 32, default_val: 10, guidance: "Bits per key allocated for Bloom filter policy" };
}

pub fn validateRuleBloomBitsPerKey(val: u64): bool {
    return val >= 1 && val <= 32;
}

// Rule #39: ribbon_filter_bits (Filter) — Bloom-equivalent bits per key for Ribbon filter policy
pub fn tuningRuleRibbonFilterBits(): TuningRule {
    return TuningRule { id: 39, option_name: "ribbon_filter_bits", scope: "Filter", min_val: 1, max_val: 32, default_val: 10, guidance: "Bloom-equivalent bits per key for Ribbon filter policy" };
}

pub fn validateRuleRibbonFilterBits(val: u64): bool {
    return val >= 1 && val <= 32;
}

// Rule #40: block_cache_capacity (Cache) — Total memory budget for sharded LRU or HyperClock block cache
pub fn tuningRuleBlockCacheCapacity(): TuningRule {
    return TuningRule { id: 40, option_name: "block_cache_capacity", scope: "Cache", min_val: 1048576, max_val: 549755813888, default_val: 33554432, guidance: "Total memory budget for sharded LRU or HyperClock block cache" };
}

pub fn validateRuleBlockCacheCapacity(val: u64): bool {
    return val >= 1048576 && val <= 549755813888;
}

// Rule #41: row_cache_capacity (Cache) — Total memory budget for uncompressed row cache
pub fn tuningRuleRowCacheCapacity(): TuningRule {
    return TuningRule { id: 41, option_name: "row_cache_capacity", scope: "Cache", min_val: 0, max_val: 68719476736, default_val: 0, guidance: "Total memory budget for uncompressed row cache" };
}

pub fn validateRuleRowCacheCapacity(val: u64): bool {
    return val >= 0 && val <= 68719476736;
}

// Rule #42: write_buffer_manager_size (Memory) — Global memory cap across all memtables of all column families
pub fn tuningRuleWriteBufferManagerSize(): TuningRule {
    return TuningRule { id: 42, option_name: "write_buffer_manager_size", scope: "Memory", min_val: 0, max_val: 137438953472, default_val: 0, guidance: "Global memory cap across all memtables of all column families" };
}

pub fn validateRuleWriteBufferManagerSize(val: u64): bool {
    return val >= 0 && val <= 137438953472;
}

// Rule #43: min_blob_size (BlobDB) — Values at or above this threshold are stored in separate blob files
pub fn tuningRuleMinBlobSize(): TuningRule {
    return TuningRule { id: 43, option_name: "min_blob_size", scope: "BlobDB", min_val: 0, max_val: 67108864, default_val: 0, guidance: "Values at or above this threshold are stored in separate blob files" };
}

pub fn validateRuleMinBlobSize(val: u64): bool {
    return val >= 0 && val <= 67108864;
}

// Rule #44: blob_file_size (BlobDB) — Target size limit for individual BlobDB files
pub fn tuningRuleBlobFileSize(): TuningRule {
    return TuningRule { id: 44, option_name: "blob_file_size", scope: "BlobDB", min_val: 1048576, max_val: 4294967296, default_val: 268435456, guidance: "Target size limit for individual BlobDB files" };
}

pub fn validateRuleBlobFileSize(val: u64): bool {
    return val >= 1048576 && val <= 4294967296;
}

// Rule #45: blob_file_starting_level (BlobDB) — Minimum LSM level at which blob files are created
pub fn tuningRuleBlobFileStartingLevel(): TuningRule {
    return TuningRule { id: 45, option_name: "blob_file_starting_level", scope: "BlobDB", min_val: 0, max_val: 7, default_val: 0, guidance: "Minimum LSM level at which blob files are created" };
}

pub fn validateRuleBlobFileStartingLevel(val: u64): bool {
    return val >= 0 && val <= 7;
}

// Rule #46: compaction_readahead_size (Compaction) — Readahead buffer size for sequential compaction reads
pub fn tuningRuleCompactionReadaheadSize(): TuningRule {
    return TuningRule { id: 46, option_name: "compaction_readahead_size", scope: "Compaction", min_val: 0, max_val: 67108864, default_val: 2097152, guidance: "Readahead buffer size for sequential compaction reads" };
}

pub fn validateRuleCompactionReadaheadSize(val: u64): bool {
    return val >= 0 && val <= 67108864;
}

// Rule #47: periodic_compaction_seconds (Compaction) — Force compaction of files older than this duration in seconds
pub fn tuningRulePeriodicCompactionSeconds(): TuningRule {
    return TuningRule { id: 47, option_name: "periodic_compaction_seconds", scope: "Compaction", min_val: 0, max_val: 31536000, default_val: 0, guidance: "Force compaction of files older than this duration in seconds" };
}

pub fn validateRulePeriodicCompactionSeconds(val: u64): bool {
    return val >= 0 && val <= 31536000;
}

// Rule #48: ttl_seconds (Compaction) — Soft TTL hint for triggering bottommost compaction
pub fn tuningRuleTtlSeconds(): TuningRule {
    return TuningRule { id: 48, option_name: "ttl_seconds", scope: "Compaction", min_val: 0, max_val: 31536000, default_val: 2592000, guidance: "Soft TTL hint for triggering bottommost compaction" };
}

pub fn validateRuleTtlSeconds(val: u64): bool {
    return val >= 0 && val <= 31536000;
}

// Rule #49: stats_dump_period_sec (Stats) — Interval in seconds to dump DB stats to info log
pub fn tuningRuleStatsDumpPeriodSec(): TuningRule {
    return TuningRule { id: 49, option_name: "stats_dump_period_sec", scope: "Stats", min_val: 0, max_val: 86400, default_val: 600, guidance: "Interval in seconds to dump DB stats to info log" };
}

pub fn validateRuleStatsDumpPeriodSec(val: u64): bool {
    return val >= 0 && val <= 86400;
}

// Rule #50: stats_persist_period_sec (Stats) — Interval in seconds to persist stats to internal CF
pub fn tuningRuleStatsPersistPeriodSec(): TuningRule {
    return TuningRule { id: 50, option_name: "stats_persist_period_sec", scope: "Stats", min_val: 0, max_val: 86400, default_val: 600, guidance: "Interval in seconds to persist stats to internal CF" };
}

pub fn validateRuleStatsPersistPeriodSec(val: u64): bool {
    return val >= 0 && val <= 86400;
}

// Rule #51: max_file_opening_threads (DB) — Maximum threads used to open SST files during DB::Open
pub fn tuningRuleMaxFileOpeningThreads(): TuningRule {
    return TuningRule { id: 51, option_name: "max_file_opening_threads", scope: "DB", min_val: 1, max_val: 64, default_val: 16, guidance: "Maximum threads used to open SST files during DB::Open" };
}

pub fn validateRuleMaxFileOpeningThreads(val: u64): bool {
    return val >= 1 && val <= 64;
}

// Rule #52: arena_block_size (MemTable) — Size of one block in arena memory allocation for memtable
pub fn tuningRuleArenaBlockSize(): TuningRule {
    return TuningRule { id: 52, option_name: "arena_block_size", scope: "MemTable", min_val: 4096, max_val: 67108864, default_val: 1048576, guidance: "Size of one block in arena memory allocation for memtable" };
}

pub fn validateRuleArenaBlockSize(val: u64): bool {
    return val >= 4096 && val <= 67108864;
}

// Rule #53: inplace_update_locks (MemTable) — Number of locks used for in-place memtable updates
pub fn tuningRuleInplaceUpdateLocks(): TuningRule {
    return TuningRule { id: 53, option_name: "inplace_update_locks", scope: "MemTable", min_val: 1, max_val: 1000000, default_val: 10000, guidance: "Number of locks used for in-place memtable updates" };
}

pub fn validateRuleInplaceUpdateLocks(val: u64): bool {
    return val >= 1 && val <= 1000000;
}

// Rule #54: max_successive_merges (MemTable) — Maximum number of successive merge operations on a key in memtable
pub fn tuningRuleMaxSuccessiveMerges(): TuningRule {
    return TuningRule { id: 54, option_name: "max_successive_merges", scope: "MemTable", min_val: 0, max_val: 10000, default_val: 0, guidance: "Maximum number of successive merge operations on a key in memtable" };
}

pub fn validateRuleMaxSuccessiveMerges(val: u64): bool {
    return val >= 0 && val <= 10000;
}

// Rule #55: bloom_locality (MemTable) — Control locality of bloom filter probes to improve CPU cache hit rate
pub fn tuningRuleBloomLocality(): TuningRule {
    return TuningRule { id: 55, option_name: "bloom_locality", scope: "MemTable", min_val: 0, max_val: 1, default_val: 0, guidance: "Control locality of bloom filter probes to improve CPU cache hit rate" };
}

pub fn validateRuleBloomLocality(val: u64): bool {
    return val >= 0 && val <= 1;
}

// Rule #56: memtable_max_range_deletions (MemTable) — Maximum range tombstones before forcing memtable flush
pub fn tuningRuleMemtableMaxRangeDeletions(): TuningRule {
    return TuningRule { id: 56, option_name: "memtable_max_range_deletions", scope: "MemTable", min_val: 0, max_val: 100000, default_val: 0, guidance: "Maximum range tombstones before forcing memtable flush" };
}

pub fn validateRuleMemtableMaxRangeDeletions(val: u64): bool {
    return val >= 0 && val <= 100000;
}

// Rule #57: max_sequential_skip_in_iterations (Read) — Threshold of sequential skips before iterator re-seeks
pub fn tuningRuleMaxSequentialSkipInIterations(): TuningRule {
    return TuningRule { id: 57, option_name: "max_sequential_skip_in_iterations", scope: "Read", min_val: 1, max_val: 1024, default_val: 8, guidance: "Threshold of sequential skips before iterator re-seeks" };
}

pub fn validateRuleMaxSequentialSkipInIterations(val: u64): bool {
    return val >= 1 && val <= 1024;
}

// Rule #58: readahead_size (Read) — Iterator readahead buffer size for sequential scans
pub fn tuningRuleReadaheadSize(): TuningRule {
    return TuningRule { id: 58, option_name: "readahead_size", scope: "Read", min_val: 0, max_val: 67108864, default_val: 0, guidance: "Iterator readahead buffer size for sequential scans" };
}

pub fn validateRuleReadaheadSize(val: u64): bool {
    return val >= 0 && val <= 67108864;
}

// Rule #59: max_skippable_internal_keys (Read) — Maximum tombstones skipped before iterator returns Incomplete
pub fn tuningRuleMaxSkippableInternalKeys(): TuningRule {
    return TuningRule { id: 59, option_name: "max_skippable_internal_keys", scope: "Read", min_val: 0, max_val: 1000000, default_val: 0, guidance: "Maximum tombstones skipped before iterator returns Incomplete" };
}

pub fn validateRuleMaxSkippableInternalKeys(val: u64): bool {
    return val >= 0 && val <= 1000000;
}

// Rule #60: transaction_lock_timeout_ms (Txn) — Default lock wait timeout in milliseconds for pessimistic transactions
pub fn tuningRuleTransactionLockTimeoutMs(): TuningRule {
    return TuningRule { id: 60, option_name: "transaction_lock_timeout_ms", scope: "Txn", min_val: 1, max_val: 600000, default_val: 1000, guidance: "Default lock wait timeout in milliseconds for pessimistic transactions" };
}

pub fn validateRuleTransactionLockTimeoutMs(val: u64): bool {
    return val >= 1 && val <= 600000;
}

// Rule #61: transaction_max_num_locks (Txn) — Maximum number of simultaneous row locks held by TransactionDB
pub fn tuningRuleTransactionMaxNumLocks(): TuningRule {
    return TuningRule { id: 61, option_name: "transaction_max_num_locks", scope: "Txn", min_val: 0, max_val: 10000000, default_val: 1000000, guidance: "Maximum number of simultaneous row locks held by TransactionDB" };
}

pub fn validateRuleTransactionMaxNumLocks(val: u64): bool {
    return val >= 0 && val <= 10000000;
}

// Rule #62: transaction_num_stripes (Txn) — Number of lock table stripes for reducing lock manager contention
pub fn tuningRuleTransactionNumStripes(): TuningRule {
    return TuningRule { id: 62, option_name: "transaction_num_stripes", scope: "Txn", min_val: 1, max_val: 1024, default_val: 16, guidance: "Number of lock table stripes for reducing lock manager contention" };
}

pub fn validateRuleTransactionNumStripes(val: u64): bool {
    return val >= 1 && val <= 1024;
}

// Rule #63: deadlock_detect_depth (Txn) — Maximum cycle search depth in wait-for graph deadlock detection
pub fn tuningRuleDeadlockDetectDepth(): TuningRule {
    return TuningRule { id: 63, option_name: "deadlock_detect_depth", scope: "Txn", min_val: 1, max_val: 1000, default_val: 50, guidance: "Maximum cycle search depth in wait-for graph deadlock detection" };
}

pub fn validateRuleDeadlockDetectDepth(val: u64): bool {
    return val >= 1 && val <= 1000;
}

// Rule #64: universal_size_ratio (Universal) — Percentage flexibility while comparing file size in universal compaction
pub fn tuningRuleUniversalSizeRatio(): TuningRule {
    return TuningRule { id: 64, option_name: "universal_size_ratio", scope: "Universal", min_val: 0, max_val: 100, default_val: 1, guidance: "Percentage flexibility while comparing file size in universal compaction" };
}

pub fn validateRuleUniversalSizeRatio(val: u64): bool {
    return val >= 0 && val <= 100;
}

// Rule #65: universal_min_merge_width (Universal) — Minimum number of files in a single universal compaction run
pub fn tuningRuleUniversalMinMergeWidth(): TuningRule {
    return TuningRule { id: 65, option_name: "universal_min_merge_width", scope: "Universal", min_val: 2, max_val: 64, default_val: 2, guidance: "Minimum number of files in a single universal compaction run" };
}

pub fn validateRuleUniversalMinMergeWidth(val: u64): bool {
    return val >= 2 && val <= 64;
}

// Rule #66: universal_max_merge_width (Universal) — Maximum number of files in a single universal compaction run
pub fn tuningRuleUniversalMaxMergeWidth(): TuningRule {
    return TuningRule { id: 66, option_name: "universal_max_merge_width", scope: "Universal", min_val: 2, max_val: 1024, default_val: 1024, guidance: "Maximum number of files in a single universal compaction run" };
}

pub fn validateRuleUniversalMaxMergeWidth(val: u64): bool {
    return val >= 2 && val <= 1024;
}

// Rule #67: universal_max_size_amplification_percent (Universal) — Maximum allowed space amplification percentage before full compaction
pub fn tuningRuleUniversalMaxSizeAmplificationPercent(): TuningRule {
    return TuningRule { id: 67, option_name: "universal_max_size_amplification_percent", scope: "Universal", min_val: 25, max_val: 1000, default_val: 200, guidance: "Maximum allowed space amplification percentage before full compaction" };
}

pub fn validateRuleUniversalMaxSizeAmplificationPercent(val: u64): bool {
    return val >= 25 && val <= 1000;
}

// Rule #68: fifo_max_table_files_size (FIFO) — Maximum total SST size before FIFO drops oldest files
pub fn tuningRuleFifoMaxTableFilesSize(): TuningRule {
    return TuningRule { id: 68, option_name: "fifo_max_table_files_size", scope: "FIFO", min_val: 1048576, max_val: 1099511627776, default_val: 1073741824, guidance: "Maximum total SST size before FIFO drops oldest files" };
}

pub fn validateRuleFifoMaxTableFilesSize(val: u64): bool {
    return val >= 1048576 && val <= 1099511627776;
}

// Rule #69: rate_limiter_bytes_per_sec (IO) — Background flush and compaction IO bandwidth cap in bytes per second
pub fn tuningRuleRateLimiterBytesPerSec(): TuningRule {
    return TuningRule { id: 69, option_name: "rate_limiter_bytes_per_sec", scope: "IO", min_val: 0, max_val: 10737418240, default_val: 0, guidance: "Background flush and compaction IO bandwidth cap in bytes per second" };
}

pub fn validateRuleRateLimiterBytesPerSec(val: u64): bool {
    return val >= 0 && val <= 10737418240;
}

// Rule #70: rate_limiter_refill_period_us (IO) — Token bucket refill period in microseconds
pub fn tuningRuleRateLimiterRefillPeriodUs(): TuningRule {
    return TuningRule { id: 70, option_name: "rate_limiter_refill_period_us", scope: "IO", min_val: 1000, max_val: 1000000, default_val: 100000, guidance: "Token bucket refill period in microseconds" };
}

pub fn validateRuleRateLimiterRefillPeriodUs(val: u64): bool {
    return val >= 1000 && val <= 1000000;
}

// Rule #71: rate_limiter_fairness (IO) — Fairness ratio between high-priority and low-priority IO requests
pub fn tuningRuleRateLimiterFairness(): TuningRule {
    return TuningRule { id: 71, option_name: "rate_limiter_fairness", scope: "IO", min_val: 1, max_val: 100, default_val: 10, guidance: "Fairness ratio between high-priority and low-priority IO requests" };
}

pub fn validateRuleRateLimiterFairness(val: u64): bool {
    return val >= 1 && val <= 100;
}

// Rule #72: write_thread_max_yield_usec (Write) — Maximum microseconds a write thread yields before blocking
pub fn tuningRuleWriteThreadMaxYieldUsec(): TuningRule {
    return TuningRule { id: 72, option_name: "write_thread_max_yield_usec", scope: "Write", min_val: 0, max_val: 10000, default_val: 100, guidance: "Maximum microseconds a write thread yields before blocking" };
}

pub fn validateRuleWriteThreadMaxYieldUsec(val: u64): bool {
    return val >= 0 && val <= 10000;
}

// Rule #73: write_thread_slow_yield_usec (Write) — Threshold for slow yield detection in write thread group commit
pub fn tuningRuleWriteThreadSlowYieldUsec(): TuningRule {
    return TuningRule { id: 73, option_name: "write_thread_slow_yield_usec", scope: "Write", min_val: 0, max_val: 1000, default_val: 3, guidance: "Threshold for slow yield detection in write thread group commit" };
}

pub fn validateRuleWriteThreadSlowYieldUsec(val: u64): bool {
    return val >= 0 && val <= 1000;
}

// Rule #74: compression_max_dict_bytes (Compression) — Maximum dictionary size in bytes for Zstd/LZ4 dictionary compression
pub fn tuningRuleCompressionMaxDictBytes(): TuningRule {
    return TuningRule { id: 74, option_name: "compression_max_dict_bytes", scope: "Compression", min_val: 0, max_val: 1048576, default_val: 0, guidance: "Maximum dictionary size in bytes for Zstd/LZ4 dictionary compression" };
}

pub fn validateRuleCompressionMaxDictBytes(val: u64): bool {
    return val >= 0 && val <= 1048576;
}

// Rule #75: zstd_max_train_bytes (Compression) — Maximum sample bytes fed into Zstd dictionary trainer
pub fn tuningRuleZstdMaxTrainBytes(): TuningRule {
    return TuningRule { id: 75, option_name: "zstd_max_train_bytes", scope: "Compression", min_val: 0, max_val: 16777216, default_val: 0, guidance: "Maximum sample bytes fed into Zstd dictionary trainer" };
}

pub fn validateRuleZstdMaxTrainBytes(val: u64): bool {
    return val >= 0 && val <= 16777216;
}

// Rule #76: backup_max_background_ops (Backup) — Parallel file copy threads used by BackupEngine
pub fn tuningRuleBackupMaxBackgroundOps(): TuningRule {
    return TuningRule { id: 76, option_name: "backup_max_background_ops", scope: "Backup", min_val: 1, max_val: 64, default_val: 1, guidance: "Parallel file copy threads used by BackupEngine" };
}

pub fn validateRuleBackupMaxBackgroundOps(val: u64): bool {
    return val >= 1 && val <= 64;
}

// Rule #77: checkpoint_log_size_for_flush (Checkpoint) — WAL size threshold that triggers memtable flush during checkpoint
pub fn tuningRuleCheckpointLogSizeForFlush(): TuningRule {
    return TuningRule { id: 77, option_name: "checkpoint_log_size_for_flush", scope: "Checkpoint", min_val: 0, max_val: 1073741824, default_val: 0, guidance: "WAL size threshold that triggers memtable flush during checkpoint" };
}

pub fn validateRuleCheckpointLogSizeForFlush(val: u64): bool {
    return val >= 0 && val <= 1073741824;
}

// Rule #78: sst_writer_block_size (SstWriter) — Data block size for externally built SST files via SstFileWriter
pub fn tuningRuleSstWriterBlockSize(): TuningRule {
    return TuningRule { id: 78, option_name: "sst_writer_block_size", scope: "SstWriter", min_val: 1024, max_val: 1048576, default_val: 4096, guidance: "Data block size for externally built SST files via SstFileWriter" };
}

pub fn validateRuleSstWriterBlockSize(val: u64): bool {
    return val >= 1024 && val <= 1048576;
}

// Rule #79: ingest_allow_global_seqno (Ingest) — Allow assigning a global sequence number to ingested SST files
pub fn tuningRuleIngestAllowGlobalSeqno(): TuningRule {
    return TuningRule { id: 79, option_name: "ingest_allow_global_seqno", scope: "Ingest", min_val: 0, max_val: 1, default_val: 1, guidance: "Allow assigning a global sequence number to ingested SST files" };
}

pub fn validateRuleIngestAllowGlobalSeqno(val: u64): bool {
    return val >= 0 && val <= 1;
}

// Rule #80: ingest_snapshot_consistency (Ingest) — Ensure ingested keys do not violate active snapshot consistency
pub fn tuningRuleIngestSnapshotConsistency(): TuningRule {
    return TuningRule { id: 80, option_name: "ingest_snapshot_consistency", scope: "Ingest", min_val: 0, max_val: 1, default_val: 1, guidance: "Ensure ingested keys do not violate active snapshot consistency" };
}

pub fn validateRuleIngestSnapshotConsistency(val: u64): bool {
    return val >= 0 && val <= 1;
}

pub fn lookupTuningRule(name: []const u8): (TuningRule)? {
    if (std.mem.eql(u8, name, "write_buffer_size")) { return tuningRuleWriteBufferSize(); }
    if (std.mem.eql(u8, name, "max_write_buffer_number")) { return tuningRuleMaxWriteBufferNumber(); }
    if (std.mem.eql(u8, name, "min_write_buffer_number_to_merge")) { return tuningRuleMinWriteBufferNumberToMerge(); }
    if (std.mem.eql(u8, name, "max_write_buffer_number_to_maintain")) { return tuningRuleMaxWriteBufferNumberToMaintain(); }
    if (std.mem.eql(u8, name, "target_file_size_base")) { return tuningRuleTargetFileSizeBase(); }
    if (std.mem.eql(u8, name, "target_file_size_multiplier")) { return tuningRuleTargetFileSizeMultiplier(); }
    if (std.mem.eql(u8, name, "max_bytes_for_level_base")) { return tuningRuleMaxBytesForLevelBase(); }
    if (std.mem.eql(u8, name, "max_bytes_for_level_multiplier")) { return tuningRuleMaxBytesForLevelMultiplier(); }
    if (std.mem.eql(u8, name, "level0_file_num_compaction_trigger")) { return tuningRuleLevel0FileNumCompactionTrigger(); }
    if (std.mem.eql(u8, name, "level0_slowdown_writes_trigger")) { return tuningRuleLevel0SlowdownWritesTrigger(); }
    if (std.mem.eql(u8, name, "level0_stop_writes_trigger")) { return tuningRuleLevel0StopWritesTrigger(); }
    if (std.mem.eql(u8, name, "num_levels")) { return tuningRuleNumLevels(); }
    if (std.mem.eql(u8, name, "max_compaction_bytes")) { return tuningRuleMaxCompactionBytes(); }
    if (std.mem.eql(u8, name, "soft_pending_compaction_bytes_limit")) { return tuningRuleSoftPendingCompactionBytesLimit(); }
    if (std.mem.eql(u8, name, "hard_pending_compaction_bytes_limit")) { return tuningRuleHardPendingCompactionBytesLimit(); }
    if (std.mem.eql(u8, name, "max_background_jobs")) { return tuningRuleMaxBackgroundJobs(); }
    if (std.mem.eql(u8, name, "max_subcompactions")) { return tuningRuleMaxSubcompactions(); }
    if (std.mem.eql(u8, name, "max_open_files")) { return tuningRuleMaxOpenFiles(); }
    if (std.mem.eql(u8, name, "table_cache_num_shard_bits")) { return tuningRuleTableCacheNumShardBits(); }
    if (std.mem.eql(u8, name, "max_total_wal_size")) { return tuningRuleMaxTotalWalSize(); }
    if (std.mem.eql(u8, name, "wal_ttl_seconds")) { return tuningRuleWalTtlSeconds(); }
    if (std.mem.eql(u8, name, "wal_size_limit_mb")) { return tuningRuleWalSizeLimitMb(); }
    if (std.mem.eql(u8, name, "bytes_per_sync")) { return tuningRuleBytesPerSync(); }
    if (std.mem.eql(u8, name, "wal_bytes_per_sync")) { return tuningRuleWalBytesPerSync(); }
    if (std.mem.eql(u8, name, "writable_file_max_buffer_size")) { return tuningRuleWritableFileMaxBufferSize(); }
    if (std.mem.eql(u8, name, "delayed_write_rate")) { return tuningRuleDelayedWriteRate(); }
    if (std.mem.eql(u8, name, "delete_obsolete_files_period_micros")) { return tuningRuleDeleteObsoleteFilesPeriodMicros(); }
    if (std.mem.eql(u8, name, "max_manifest_file_size")) { return tuningRuleMaxManifestFileSize(); }
    if (std.mem.eql(u8, name, "keep_log_file_num")) { return tuningRuleKeepLogFileNum(); }
    if (std.mem.eql(u8, name, "recycle_log_file_num")) { return tuningRuleRecycleLogFileNum(); }
    if (std.mem.eql(u8, name, "manifest_preallocation_size")) { return tuningRuleManifestPreallocationSize(); }
    if (std.mem.eql(u8, name, "block_size")) { return tuningRuleBlockSize(); }
    if (std.mem.eql(u8, name, "block_size_deviation")) { return tuningRuleBlockSizeDeviation(); }
    if (std.mem.eql(u8, name, "block_restart_interval")) { return tuningRuleBlockRestartInterval(); }
    if (std.mem.eql(u8, name, "index_block_restart_interval")) { return tuningRuleIndexBlockRestartInterval(); }
    if (std.mem.eql(u8, name, "metadata_block_size")) { return tuningRuleMetadataBlockSize(); }
    if (std.mem.eql(u8, name, "format_version")) { return tuningRuleFormatVersion(); }
    if (std.mem.eql(u8, name, "bloom_bits_per_key")) { return tuningRuleBloomBitsPerKey(); }
    if (std.mem.eql(u8, name, "ribbon_filter_bits")) { return tuningRuleRibbonFilterBits(); }
    if (std.mem.eql(u8, name, "block_cache_capacity")) { return tuningRuleBlockCacheCapacity(); }
    if (std.mem.eql(u8, name, "row_cache_capacity")) { return tuningRuleRowCacheCapacity(); }
    if (std.mem.eql(u8, name, "write_buffer_manager_size")) { return tuningRuleWriteBufferManagerSize(); }
    if (std.mem.eql(u8, name, "min_blob_size")) { return tuningRuleMinBlobSize(); }
    if (std.mem.eql(u8, name, "blob_file_size")) { return tuningRuleBlobFileSize(); }
    if (std.mem.eql(u8, name, "blob_file_starting_level")) { return tuningRuleBlobFileStartingLevel(); }
    if (std.mem.eql(u8, name, "compaction_readahead_size")) { return tuningRuleCompactionReadaheadSize(); }
    if (std.mem.eql(u8, name, "periodic_compaction_seconds")) { return tuningRulePeriodicCompactionSeconds(); }
    if (std.mem.eql(u8, name, "ttl_seconds")) { return tuningRuleTtlSeconds(); }
    if (std.mem.eql(u8, name, "stats_dump_period_sec")) { return tuningRuleStatsDumpPeriodSec(); }
    if (std.mem.eql(u8, name, "stats_persist_period_sec")) { return tuningRuleStatsPersistPeriodSec(); }
    if (std.mem.eql(u8, name, "max_file_opening_threads")) { return tuningRuleMaxFileOpeningThreads(); }
    if (std.mem.eql(u8, name, "arena_block_size")) { return tuningRuleArenaBlockSize(); }
    if (std.mem.eql(u8, name, "inplace_update_locks")) { return tuningRuleInplaceUpdateLocks(); }
    if (std.mem.eql(u8, name, "max_successive_merges")) { return tuningRuleMaxSuccessiveMerges(); }
    if (std.mem.eql(u8, name, "bloom_locality")) { return tuningRuleBloomLocality(); }
    if (std.mem.eql(u8, name, "memtable_max_range_deletions")) { return tuningRuleMemtableMaxRangeDeletions(); }
    if (std.mem.eql(u8, name, "max_sequential_skip_in_iterations")) { return tuningRuleMaxSequentialSkipInIterations(); }
    if (std.mem.eql(u8, name, "readahead_size")) { return tuningRuleReadaheadSize(); }
    if (std.mem.eql(u8, name, "max_skippable_internal_keys")) { return tuningRuleMaxSkippableInternalKeys(); }
    if (std.mem.eql(u8, name, "transaction_lock_timeout_ms")) { return tuningRuleTransactionLockTimeoutMs(); }
    if (std.mem.eql(u8, name, "transaction_max_num_locks")) { return tuningRuleTransactionMaxNumLocks(); }
    if (std.mem.eql(u8, name, "transaction_num_stripes")) { return tuningRuleTransactionNumStripes(); }
    if (std.mem.eql(u8, name, "deadlock_detect_depth")) { return tuningRuleDeadlockDetectDepth(); }
    if (std.mem.eql(u8, name, "universal_size_ratio")) { return tuningRuleUniversalSizeRatio(); }
    if (std.mem.eql(u8, name, "universal_min_merge_width")) { return tuningRuleUniversalMinMergeWidth(); }
    if (std.mem.eql(u8, name, "universal_max_merge_width")) { return tuningRuleUniversalMaxMergeWidth(); }
    if (std.mem.eql(u8, name, "universal_max_size_amplification_percent")) { return tuningRuleUniversalMaxSizeAmplificationPercent(); }
    if (std.mem.eql(u8, name, "fifo_max_table_files_size")) { return tuningRuleFifoMaxTableFilesSize(); }
    if (std.mem.eql(u8, name, "rate_limiter_bytes_per_sec")) { return tuningRuleRateLimiterBytesPerSec(); }
    if (std.mem.eql(u8, name, "rate_limiter_refill_period_us")) { return tuningRuleRateLimiterRefillPeriodUs(); }
    if (std.mem.eql(u8, name, "rate_limiter_fairness")) { return tuningRuleRateLimiterFairness(); }
    if (std.mem.eql(u8, name, "write_thread_max_yield_usec")) { return tuningRuleWriteThreadMaxYieldUsec(); }
    if (std.mem.eql(u8, name, "write_thread_slow_yield_usec")) { return tuningRuleWriteThreadSlowYieldUsec(); }
    if (std.mem.eql(u8, name, "compression_max_dict_bytes")) { return tuningRuleCompressionMaxDictBytes(); }
    if (std.mem.eql(u8, name, "zstd_max_train_bytes")) { return tuningRuleZstdMaxTrainBytes(); }
    if (std.mem.eql(u8, name, "backup_max_background_ops")) { return tuningRuleBackupMaxBackgroundOps(); }
    if (std.mem.eql(u8, name, "checkpoint_log_size_for_flush")) { return tuningRuleCheckpointLogSizeForFlush(); }
    if (std.mem.eql(u8, name, "sst_writer_block_size")) { return tuningRuleSstWriterBlockSize(); }
    if (std.mem.eql(u8, name, "ingest_allow_global_seqno")) { return tuningRuleIngestAllowGlobalSeqno(); }
    if (std.mem.eql(u8, name, "ingest_snapshot_consistency")) { return tuningRuleIngestSnapshotConsistency(); }
    return null;
}

pub fn validateOptionValue(name: []const u8, val: u64): bool {
    if (rule := lookupTuningRule(name)) {
        return val >= rule.min_val && val <= rule.max_val;
    }
    return true;
}
