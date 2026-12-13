// packages/rocksdb/src/options_db.cp — Complete RocksDB Options (DBOptions + ColumnFamilyOptions)

const std = @import("std");
import {
    LogLevel, CompactionPri, DataBlockIndexType, DBCompressionType, DBCompactionStyle, DBRecoveryMode,
    MemtableFactoryKind, AccessHint, Cache, WriteBufferManager, Env,
    BlockBasedOptions, CuckooTableOptions, PlainTableFactoryOptions,
    FifoCompactOptions, UniversalCompactOptions,
} from "./options_types.cp";
import { StatsLevel } from "./statistics.cp";

pub struct Options {
    pub create_if_missing: bool;
    pub create_missing_column_families: bool;
    pub error_if_exists: bool;
    pub paranoid_checks: bool;
    pub use_fsync: bool;
    pub allow_mmap_reads: bool;
    pub allow_mmap_writes: bool;
    pub use_direct_reads: bool;
    pub use_direct_io_for_flush_and_compaction: bool;
    pub is_fd_close_on_exec: bool;
    pub skip_stats_update_on_db_open: bool;
    pub skip_checking_sst_file_sizes_on_db_open: bool;
    pub enable_pipelined_write: bool;
    pub unordered_write: bool;
    pub allow_concurrent_memtable_write: bool;
    pub enable_write_thread_adaptive_yield: bool;
    pub use_adaptive_mutex: bool;
    pub manual_wal_flush: bool;
    pub atomic_flush: bool;
    pub avoid_flush_during_recovery: bool;
    pub avoid_flush_during_shutdown: bool;
    pub avoid_unnecessary_blocking_io: bool;
    pub advise_random_on_open: bool;
    pub optimize_filters_for_hits: bool;
    pub level_compaction_dynamic_level_bytes: bool;
    pub disable_auto_compactions: bool;
    pub force_consistency_checks: bool;
    pub report_bg_io_stats: bool;
    pub enable_blob_files: bool;
    pub enable_blob_gc: bool;
    pub allow_ingest_behind: bool;
    pub dump_malloc_stats: bool;
    pub memtable_whole_key_filtering: bool;
    pub inplace_update_support: bool;
    pub enable_statistics: bool;
    pub best_efforts_recovery: bool;
    pub track_and_verify_wals_in_manifest: bool;
    pub fail_if_options_file_error: bool;
    pub allow_2pc: bool;
    pub recycle_log_file_num_enabled: bool;
    pub preserve_internal_time_seconds_enabled: bool;
    pub prepopulate_blob_cache: bool;
    pub check_flush_compaction_key_order: bool;
    pub paranoid_file_checks: bool;
    pub verify_sst_unique_id_in_manifest: bool;
    pub flush_verify_memtable_count: bool;
    pub compaction_verify_record_count: bool;
    pub max_total_wal_size: u64;
    pub wal_ttl_seconds: u64;
    pub wal_size_limit_mb: u64;
    pub target_file_size_base: u64;
    pub max_bytes_for_level_base: u64;
    pub max_compaction_bytes: u64;
    pub bytes_per_sync: u64;
    pub wal_bytes_per_sync: u64;
    pub writable_file_max_buffer_size: u64;
    pub delayed_write_rate: u64;
    pub delete_obsolete_files_period_micros: u64;
    pub max_manifest_file_size: u64;
    pub max_log_file_size: u64;
    pub log_file_time_to_roll: u64;
    pub keep_log_file_num: u64;
    pub recycle_log_file_num: u64;
    pub manifest_preallocation_size: u64;
    pub max_sequential_skip_in_iterations: u64;
    pub periodic_compaction_seconds: u64;
    pub ttl_seconds: u64;
    pub min_blob_size: u64;
    pub blob_file_size: u64;
    pub blob_file_starting_level: u64;
    pub compaction_readahead_size: u64;
    pub max_write_buffer_size_to_maintain: u64;
    pub soft_pending_compaction_bytes_limit: u64;
    pub hard_pending_compaction_bytes_limit: u64;
    pub rate_limiter_bytes_per_sec: u64;
    pub max_subcompactions: u64;
    pub stats_dump_period_sec: u64;
    pub stats_persist_period_sec: u64;
    pub max_file_opening_threads: u64;
    pub db_write_buffer_size: u64;
    pub write_buffer_size: u64;
    pub arena_block_size: u64;
    pub memtable_huge_page_size: u64;
    pub inplace_update_locks: u64;
    pub max_successive_merges: u64;
    pub bloom_locality: u64;
    pub memtable_max_range_deletions: u64;
    pub preclude_last_level_data_seconds: u64;
    pub preserve_internal_time_seconds: u64;
    pub max_open_files: i32;
    pub max_write_buffer_number: i32;
    pub min_write_buffer_number_to_merge: i32;
    pub max_write_buffer_number_to_maintain: i32;
    pub num_levels: i32;
    pub level0_file_num_compaction_trigger: i32;
    pub level0_slowdown_writes_trigger: i32;
    pub level0_stop_writes_trigger: i32;
    pub target_file_size_multiplier: i32;
    pub max_background_jobs: i32;
    pub max_background_compactions: i32;
    pub max_background_flushes: i32;
    pub table_cache_num_shard_bits: i32;
    pub compression_window_bits: i32;
    pub compression_level: i32;
    pub compression_strategy: i32;
    pub compression_max_dict_bytes: i32;
    pub zstd_max_train_bytes: i32;
    pub bottommost_compression_level: i32;
    pub bottommost_compression_max_dict_bytes: i32;
    pub min_level_to_compress: i32;
    pub increase_parallelism_threads: i32;
    pub max_compaction_threads: i32;
    pub max_flush_threads: i32;
    pub write_thread_max_yield_usec: i32;
    pub write_thread_slow_yield_usec: i32;
    pub max_bytes_for_level_multiplier: f64;
    pub memtable_prefix_bloom_ratio: f64;
    pub blob_garbage_collection_age_cutoff: f64;
    pub blob_garbage_collection_force_threshold: f64;
    pub sample_for_compression: f64;
    pub experimental_mempurge_threshold: f64;
    pub compression_type: DBCompressionType;
    pub bottommost_compression_type: DBCompressionType;
    pub blob_compression_type: DBCompressionType;
    pub compression_per_level: [7]DBCompressionType;
    pub compression_per_level_count: usize;
    pub compaction_style: DBCompactionStyle;
    pub compaction_pri: CompactionPri;
    pub wal_recovery_mode: DBRecoveryMode;
    pub log_level: LogLevel;
    pub stats_level: StatsLevel;
    pub memtable_factory: MemtableFactoryKind;
    pub access_hint_on_compaction_start: AccessHint;
    pub block_based_options: BlockBasedOptions;
    pub cuckoo_options: CuckooTableOptions;
    pub plain_table_options: PlainTableFactoryOptions;
    pub fifo_compaction_options: FifoCompactOptions;
    pub universal_compaction_options: UniversalCompactOptions;
    pub has_row_cache: bool;
    pub row_cache_capacity: usize;
    pub has_write_buffer_manager: bool;
    pub write_buffer_manager_size: usize;
    pub db_log_dir: ([]const u8)?;
    pub wal_dir: ([]const u8)?;
    pub comparator_name: ([]const u8)?;
    pub merge_operator_name: ([]const u8)?;
    pub compaction_filter_name: ([]const u8)?;
    pub prefix_extractor_len: usize;
    pub max_bytes_for_level_multiplier_additional: [7]i32;

    pub static fn init(): Options {
        let o = std.mem.zeroes(Options);
        o.paranoid_checks = true;
        o.is_fd_close_on_exec = true;
        o.allow_concurrent_memtable_write = true;
        o.enable_write_thread_adaptive_yield = true;
        o.advise_random_on_open = true;
        o.force_consistency_checks = true;
        o.check_flush_compaction_key_order = true;
        o.verify_sst_unique_id_in_manifest = true;
        o.flush_verify_memtable_count = true;
        o.compaction_verify_record_count = true;
        o.target_file_size_base = 67108864;
        o.max_bytes_for_level_base = 268435456;
        o.max_compaction_bytes = 1677721600;
        o.writable_file_max_buffer_size = 1048576;
        o.delayed_write_rate = 16777216;
        o.delete_obsolete_files_period_micros = 21600000000;
        o.max_manifest_file_size = 1073741824;
        o.keep_log_file_num = 1000;
        o.manifest_preallocation_size = 4194304;
        o.max_sequential_skip_in_iterations = 8;
        o.ttl_seconds = 2592000;
        o.blob_file_size = 268435456;
        o.soft_pending_compaction_bytes_limit = 68719476736;
        o.hard_pending_compaction_bytes_limit = 274877906944;
        o.max_subcompactions = 1;
        o.stats_dump_period_sec = 600;
        o.stats_persist_period_sec = 600;
        o.max_file_opening_threads = 16;
        o.write_buffer_size = 67108864;
        o.inplace_update_locks = 10000;
        o.max_open_files = -1;
        o.max_write_buffer_number = 2;
        o.min_write_buffer_number_to_merge = 1;
        o.num_levels = 7;
        o.level0_file_num_compaction_trigger = 4;
        o.level0_slowdown_writes_trigger = 20;
        o.level0_stop_writes_trigger = 36;
        o.target_file_size_multiplier = 1;
        o.max_background_jobs = 2;
        o.max_background_compactions = -1;
        o.max_background_flushes = -1;
        o.table_cache_num_shard_bits = 6;
        o.compression_window_bits = -14;
        o.compression_level = 32767;
        o.bottommost_compression_level = 32767;
        o.min_level_to_compress = -1;
        o.increase_parallelism_threads = 1;
        o.max_compaction_threads = 1;
        o.max_flush_threads = 1;
        o.write_thread_max_yield_usec = 100;
        o.write_thread_slow_yield_usec = 3;
        o.max_bytes_for_level_multiplier = 10.0;
        o.blob_garbage_collection_age_cutoff = 0.25;
        o.blob_garbage_collection_force_threshold = 1.0;
        o.compression_type = DBCompressionType.Lz4;
        o.bottommost_compression_type = DBCompressionType.None;
        o.blob_compression_type = DBCompressionType.None;
        o.compaction_style = DBCompactionStyle.Level;
        o.compaction_pri = CompactionPri.ByCompensatedSize;
        o.wal_recovery_mode = DBRecoveryMode.PointInTime;
        o.log_level = LogLevel.Info;
        o.stats_level = StatsLevel.ExceptDetailedTimers;
        o.memtable_factory = MemtableFactoryKind.SkipList;
        o.access_hint_on_compaction_start = AccessHint.Normal;
        o.block_based_options = BlockBasedOptions.init();
        o.cuckoo_options = CuckooTableOptions.init();
        o.plain_table_options = PlainTableFactoryOptions.init();
        o.fifo_compaction_options = FifoCompactOptions.init();
        o.universal_compaction_options = UniversalCompactOptions.init();
        let i: usize = 0;
        while (i < 7) { o.max_bytes_for_level_multiplier_additional[i] = 1; i += 1; }
        return o;
    }

    pub fn createIfMissing(*_, v: bool) { _.create_if_missing = v; }
    pub fn getCreateIfMissing(): bool { return _.create_if_missing; }
    pub fn createMissingColumnFamilies(*_, v: bool) { _.create_missing_column_families = v; }
    pub fn getCreateMissingColumnFamilies(): bool { return _.create_missing_column_families; }
    pub fn setErrorIfExists(*_, v: bool) { _.error_if_exists = v; }
    pub fn getErrorIfExists(): bool { return _.error_if_exists; }
    pub fn setParanoidChecks(*_, v: bool) { _.paranoid_checks = v; }
    pub fn getParanoidChecks(): bool { return _.paranoid_checks; }
    pub fn setUseFsync(*_, v: bool) { _.use_fsync = v; }
    pub fn getUseFsync(): bool { return _.use_fsync; }
    pub fn setAllowMmapReads(*_, v: bool) { _.allow_mmap_reads = v; }
    pub fn getAllowMmapReads(): bool { return _.allow_mmap_reads; }
    pub fn setAllowMmapWrites(*_, v: bool) { _.allow_mmap_writes = v; }
    pub fn getAllowMmapWrites(): bool { return _.allow_mmap_writes; }
    pub fn setUseDirectReads(*_, v: bool) { _.use_direct_reads = v; }
    pub fn getUseDirectReads(): bool { return _.use_direct_reads; }
    pub fn setUseDirectIoForFlushAndCompaction(*_, v: bool) { _.use_direct_io_for_flush_and_compaction = v; }
    pub fn getUseDirectIoForFlushAndCompaction(): bool { return _.use_direct_io_for_flush_and_compaction; }
    pub fn setIsFdCloseOnExec(*_, v: bool) { _.is_fd_close_on_exec = v; }
    pub fn getIsFdCloseOnExec(): bool { return _.is_fd_close_on_exec; }
    pub fn setSkipStatsUpdateOnDbOpen(*_, v: bool) { _.skip_stats_update_on_db_open = v; }
    pub fn getSkipStatsUpdateOnDbOpen(): bool { return _.skip_stats_update_on_db_open; }
    pub fn setSkipCheckingSstFileSizesOnDbOpen(*_, v: bool) { _.skip_checking_sst_file_sizes_on_db_open = v; }
    pub fn getSkipCheckingSstFileSizesOnDbOpen(): bool { return _.skip_checking_sst_file_sizes_on_db_open; }
    pub fn setEnablePipelinedWrite(*_, v: bool) { _.enable_pipelined_write = v; }
    pub fn getEnablePipelinedWrite(): bool { return _.enable_pipelined_write; }
    pub fn setUnorderedWrite(*_, v: bool) { _.unordered_write = v; }
    pub fn getUnorderedWrite(): bool { return _.unordered_write; }
    pub fn setAllowConcurrentMemtableWrite(*_, v: bool) { _.allow_concurrent_memtable_write = v; }
    pub fn getAllowConcurrentMemtableWrite(): bool { return _.allow_concurrent_memtable_write; }
    pub fn setEnableWriteThreadAdaptiveYield(*_, v: bool) { _.enable_write_thread_adaptive_yield = v; }
    pub fn getEnableWriteThreadAdaptiveYield(): bool { return _.enable_write_thread_adaptive_yield; }
    pub fn setUseAdaptiveMutex(*_, v: bool) { _.use_adaptive_mutex = v; }
    pub fn getUseAdaptiveMutex(): bool { return _.use_adaptive_mutex; }
    pub fn setManualWalFlush(*_, v: bool) { _.manual_wal_flush = v; }
    pub fn getManualWalFlush(): bool { return _.manual_wal_flush; }
    pub fn setAtomicFlush(*_, v: bool) { _.atomic_flush = v; }
    pub fn getAtomicFlush(): bool { return _.atomic_flush; }
    pub fn setAvoidFlushDuringRecovery(*_, v: bool) { _.avoid_flush_during_recovery = v; }
    pub fn getAvoidFlushDuringRecovery(): bool { return _.avoid_flush_during_recovery; }
    pub fn setAvoidFlushDuringShutdown(*_, v: bool) { _.avoid_flush_during_shutdown = v; }
    pub fn getAvoidFlushDuringShutdown(): bool { return _.avoid_flush_during_shutdown; }
    pub fn setAvoidUnnecessaryBlockingIo(*_, v: bool) { _.avoid_unnecessary_blocking_io = v; }
    pub fn getAvoidUnnecessaryBlockingIo(): bool { return _.avoid_unnecessary_blocking_io; }
    pub fn setAdviseRandomOnOpen(*_, v: bool) { _.advise_random_on_open = v; }
    pub fn getAdviseRandomOnOpen(): bool { return _.advise_random_on_open; }
    pub fn setOptimizeFiltersForHits(*_, v: bool) { _.optimize_filters_for_hits = v; }
    pub fn getOptimizeFiltersForHits(): bool { return _.optimize_filters_for_hits; }
    pub fn setLevelCompactionDynamicLevelBytes(*_, v: bool) { _.level_compaction_dynamic_level_bytes = v; }
    pub fn getLevelCompactionDynamicLevelBytes(): bool { return _.level_compaction_dynamic_level_bytes; }
    pub fn setDisableAutoCompactions(*_, v: bool) { _.disable_auto_compactions = v; }
    pub fn getDisableAutoCompactions(): bool { return _.disable_auto_compactions; }
    pub fn setForceConsistencyChecks(*_, v: bool) { _.force_consistency_checks = v; }
    pub fn getForceConsistencyChecks(): bool { return _.force_consistency_checks; }
    pub fn setReportBgIoStats(*_, v: bool) { _.report_bg_io_stats = v; }
    pub fn getReportBgIoStats(): bool { return _.report_bg_io_stats; }
    pub fn setEnableBlobFiles(*_, v: bool) { _.enable_blob_files = v; }
    pub fn getEnableBlobFiles(): bool { return _.enable_blob_files; }
    pub fn setEnableBlobGc(*_, v: bool) { _.enable_blob_gc = v; }
    pub fn getEnableBlobGc(): bool { return _.enable_blob_gc; }
    pub fn setAllowIngestBehind(*_, v: bool) { _.allow_ingest_behind = v; }
    pub fn getAllowIngestBehind(): bool { return _.allow_ingest_behind; }
    pub fn setDumpMallocStats(*_, v: bool) { _.dump_malloc_stats = v; }
    pub fn getDumpMallocStats(): bool { return _.dump_malloc_stats; }
    pub fn setMemtableWholeKeyFiltering(*_, v: bool) { _.memtable_whole_key_filtering = v; }
    pub fn getMemtableWholeKeyFiltering(): bool { return _.memtable_whole_key_filtering; }
    pub fn setInplaceUpdateSupport(*_, v: bool) { _.inplace_update_support = v; }
    pub fn getInplaceUpdateSupport(): bool { return _.inplace_update_support; }
    pub fn enableStatistics(*_, v: bool) { _.enable_statistics = v; }
    pub fn getEnableStatistics(): bool { return _.enable_statistics; }
    pub fn setBestEffortsRecovery(*_, v: bool) { _.best_efforts_recovery = v; }
    pub fn getBestEffortsRecovery(): bool { return _.best_efforts_recovery; }
    pub fn setTrackAndVerifyWalsInManifest(*_, v: bool) { _.track_and_verify_wals_in_manifest = v; }
    pub fn getTrackAndVerifyWalsInManifest(): bool { return _.track_and_verify_wals_in_manifest; }
    pub fn setFailIfOptionsFileError(*_, v: bool) { _.fail_if_options_file_error = v; }
    pub fn getFailIfOptionsFileError(): bool { return _.fail_if_options_file_error; }
    pub fn setAllow2pc(*_, v: bool) { _.allow_2pc = v; }
    pub fn getAllow2pc(): bool { return _.allow_2pc; }
    pub fn setRecycleLogFileNumEnabled(*_, v: bool) { _.recycle_log_file_num_enabled = v; }
    pub fn getRecycleLogFileNumEnabled(): bool { return _.recycle_log_file_num_enabled; }
    pub fn setPreserveInternalTimeEnabled(*_, v: bool) { _.preserve_internal_time_seconds_enabled = v; }
    pub fn getPreserveInternalTimeSecondsEnabled(): bool { return _.preserve_internal_time_seconds_enabled; }
    pub fn setPrepopulateBlobCache(*_, v: bool) { _.prepopulate_blob_cache = v; }
    pub fn getPrepopulateBlobCache(): bool { return _.prepopulate_blob_cache; }
    pub fn setCheckFlushCompactionKeyOrder(*_, v: bool) { _.check_flush_compaction_key_order = v; }
    pub fn getCheckFlushCompactionKeyOrder(): bool { return _.check_flush_compaction_key_order; }
    pub fn setParanoidFileChecks(*_, v: bool) { _.paranoid_file_checks = v; }
    pub fn getParanoidFileChecks(): bool { return _.paranoid_file_checks; }
    pub fn setVerifySstUniqueIdInManifest(*_, v: bool) { _.verify_sst_unique_id_in_manifest = v; }
    pub fn getVerifySstUniqueIdInManifest(): bool { return _.verify_sst_unique_id_in_manifest; }
    pub fn setFlushVerifyMemtableCount(*_, v: bool) { _.flush_verify_memtable_count = v; }
    pub fn getFlushVerifyMemtableCount(): bool { return _.flush_verify_memtable_count; }
    pub fn setCompactionVerifyRecordCount(*_, v: bool) { _.compaction_verify_record_count = v; }
    pub fn getCompactionVerifyRecordCount(): bool { return _.compaction_verify_record_count; }

    pub fn setMaxTotalWalSize(*_, v: u64) { _.max_total_wal_size = v; }
    pub fn getMaxTotalWalSize(): u64 { return _.max_total_wal_size; }
    pub fn setWalTtlSeconds(*_, v: u64) { _.wal_ttl_seconds = v; }
    pub fn getWalTtlSeconds(): u64 { return _.wal_ttl_seconds; }
    pub fn setWalSizeLimitMb(*_, v: u64) { _.wal_size_limit_mb = v; }
    pub fn getWalSizeLimitMb(): u64 { return _.wal_size_limit_mb; }
    pub fn setTargetFileSizeBase(*_, v: u64) { _.target_file_size_base = v; }
    pub fn getTargetFileSizeBase(): u64 { return _.target_file_size_base; }
    pub fn setMaxBytesForLevelBase(*_, v: u64) { _.max_bytes_for_level_base = v; }
    pub fn getMaxBytesForLevelBase(): u64 { return _.max_bytes_for_level_base; }
    pub fn setMaxCompactionBytes(*_, v: u64) { _.max_compaction_bytes = v; }
    pub fn getMaxCompactionBytes(): u64 { return _.max_compaction_bytes; }
    pub fn setBytesPerSync(*_, v: u64) { _.bytes_per_sync = v; }
    pub fn getBytesPerSync(): u64 { return _.bytes_per_sync; }
    pub fn setWalBytesPerSync(*_, v: u64) { _.wal_bytes_per_sync = v; }
    pub fn getWalBytesPerSync(): u64 { return _.wal_bytes_per_sync; }
    pub fn setWritableFileMaxBufferSize(*_, v: u64) { _.writable_file_max_buffer_size = v; }
    pub fn getWritableFileMaxBufferSize(): u64 { return _.writable_file_max_buffer_size; }
    pub fn setDelayedWriteRate(*_, v: u64) { _.delayed_write_rate = v; }
    pub fn getDelayedWriteRate(): u64 { return _.delayed_write_rate; }
    pub fn setDeleteObsoleteFilesPeriodMicros(*_, v: u64) { _.delete_obsolete_files_period_micros = v; }
    pub fn getDeleteObsoleteFilesPeriodMicros(): u64 { return _.delete_obsolete_files_period_micros; }
    pub fn setMaxManifestFileSize(*_, v: u64) { _.max_manifest_file_size = v; }
    pub fn getMaxManifestFileSize(): u64 { return _.max_manifest_file_size; }
    pub fn setMaxLogFileSize(*_, v: u64) { _.max_log_file_size = v; }
    pub fn getMaxLogFileSize(): u64 { return _.max_log_file_size; }
    pub fn setLogFileTimeToRoll(*_, v: u64) { _.log_file_time_to_roll = v; }
    pub fn getLogFileTimeToRoll(): u64 { return _.log_file_time_to_roll; }
    pub fn setKeepLogFileNum(*_, v: u64) { _.keep_log_file_num = v; }
    pub fn getKeepLogFileNum(): u64 { return _.keep_log_file_num; }
    pub fn setRecycleLogFileNum(*_, v: u64) { _.recycle_log_file_num = v; }
    pub fn getRecycleLogFileNum(): u64 { return _.recycle_log_file_num; }
    pub fn setManifestPreallocationSize(*_, v: u64) { _.manifest_preallocation_size = v; }
    pub fn getManifestPreallocationSize(): u64 { return _.manifest_preallocation_size; }
    pub fn setMaxSequentialSkipInIterations(*_, v: u64) { _.max_sequential_skip_in_iterations = v; }
    pub fn getMaxSequentialSkipInIterations(): u64 { return _.max_sequential_skip_in_iterations; }
    pub fn setPeriodicCompactionSeconds(*_, v: u64) { _.periodic_compaction_seconds = v; }
    pub fn getPeriodicCompactionSeconds(): u64 { return _.periodic_compaction_seconds; }
    pub fn setTtl(*_, v: u64) { _.ttl_seconds = v; }
    pub fn getTtlSeconds(): u64 { return _.ttl_seconds; }
    pub fn setMinBlobSize(*_, v: u64) { _.min_blob_size = v; }
    pub fn getMinBlobSize(): u64 { return _.min_blob_size; }
    pub fn setBlobFileSize(*_, v: u64) { _.blob_file_size = v; }
    pub fn getBlobFileSize(): u64 { return _.blob_file_size; }
    pub fn setBlobFileStartingLevel(*_, v: u64) { _.blob_file_starting_level = v; }
    pub fn getBlobFileStartingLevel(): u64 { return _.blob_file_starting_level; }
    pub fn setCompactionReadaheadSize(*_, v: u64) { _.compaction_readahead_size = v; }
    pub fn getCompactionReadaheadSize(): u64 { return _.compaction_readahead_size; }
    pub fn setMaxWriteBufferSizeToMaintain(*_, v: u64) { _.max_write_buffer_size_to_maintain = v; }
    pub fn getMaxWriteBufferSizeToMaintain(): u64 { return _.max_write_buffer_size_to_maintain; }
    pub fn setSoftPendingCompactionBytesLimit(*_, v: u64) { _.soft_pending_compaction_bytes_limit = v; }
    pub fn getSoftPendingCompactionBytesLimit(): u64 { return _.soft_pending_compaction_bytes_limit; }
    pub fn setHardPendingCompactionBytesLimit(*_, v: u64) { _.hard_pending_compaction_bytes_limit = v; }
    pub fn getHardPendingCompactionBytesLimit(): u64 { return _.hard_pending_compaction_bytes_limit; }
    pub fn setRatelimiter(*_, v: u64) { _.rate_limiter_bytes_per_sec = v; }
    pub fn getRateLimiterBytesPerSec(): u64 { return _.rate_limiter_bytes_per_sec; }
    pub fn setMaxSubcompactions(*_, v: u64) { _.max_subcompactions = v; }
    pub fn getMaxSubcompactions(): u64 { return _.max_subcompactions; }
    pub fn setStatsDumpPeriodSec(*_, v: u64) { _.stats_dump_period_sec = v; }
    pub fn getStatsDumpPeriodSec(): u64 { return _.stats_dump_period_sec; }
    pub fn setStatsPersistPeriodSec(*_, v: u64) { _.stats_persist_period_sec = v; }
    pub fn getStatsPersistPeriodSec(): u64 { return _.stats_persist_period_sec; }
    pub fn setMaxFileOpeningThreads(*_, v: u64) { _.max_file_opening_threads = v; }
    pub fn getMaxFileOpeningThreads(): u64 { return _.max_file_opening_threads; }
    pub fn setDbWriteBufferSize(*_, v: u64) { _.db_write_buffer_size = v; }
    pub fn getDbWriteBufferSize(): u64 { return _.db_write_buffer_size; }
    pub fn setWriteBufferSize(*_, v: u64) { _.write_buffer_size = v; }
    pub fn getWriteBufferSize(): u64 { return _.write_buffer_size; }
    pub fn setArenaBlockSize(*_, v: u64) { _.arena_block_size = v; }
    pub fn getArenaBlockSize(): u64 { return _.arena_block_size; }
    pub fn setMemtableHugePageSize(*_, v: u64) { _.memtable_huge_page_size = v; }
    pub fn getMemtableHugePageSize(): u64 { return _.memtable_huge_page_size; }
    pub fn setInplaceUpdateLocks(*_, v: u64) { _.inplace_update_locks = v; }
    pub fn getInplaceUpdateLocks(): u64 { return _.inplace_update_locks; }
    pub fn setMaxSuccessiveMerges(*_, v: u64) { _.max_successive_merges = v; }
    pub fn getMaxSuccessiveMerges(): u64 { return _.max_successive_merges; }
    pub fn setBloomLocality(*_, v: u64) { _.bloom_locality = v; }
    pub fn getBloomLocality(): u64 { return _.bloom_locality; }
    pub fn setMemtableMaxRangeDeletions(*_, v: u64) { _.memtable_max_range_deletions = v; }
    pub fn getMemtableMaxRangeDeletions(): u64 { return _.memtable_max_range_deletions; }
    pub fn setPrecludeLastLevelDataSeconds(*_, v: u64) { _.preclude_last_level_data_seconds = v; }
    pub fn getPrecludeLastLevelDataSeconds(): u64 { return _.preclude_last_level_data_seconds; }
    pub fn setPreserveInternalTimeSeconds(*_, v: u64) { _.preserve_internal_time_seconds = v; }
    pub fn getPreserveInternalTimeSeconds(): u64 { return _.preserve_internal_time_seconds; }

    pub fn setMaxOpenFiles(*_, v: i32) { _.max_open_files = v; }
    pub fn getMaxOpenFiles(): i32 { return _.max_open_files; }
    pub fn setMaxWriteBufferNumber(*_, v: i32) { _.max_write_buffer_number = v; }
    pub fn getMaxWriteBufferNumber(): i32 { return _.max_write_buffer_number; }
    pub fn setMinWriteBufferNumberToMerge(*_, v: i32) { _.min_write_buffer_number_to_merge = v; }
    pub fn getMinWriteBufferNumberToMerge(): i32 { return _.min_write_buffer_number_to_merge; }
    pub fn setMaxWriteBufferNumberToMaintain(*_, v: i32) { _.max_write_buffer_number_to_maintain = v; }
    pub fn getMaxWriteBufferNumberToMaintain(): i32 { return _.max_write_buffer_number_to_maintain; }
    pub fn setNumLevels(*_, v: i32) { _.num_levels = v; }
    pub fn getNumLevels(): i32 { return _.num_levels; }
    pub fn setLevelZeroFileNumCompactionTrigger(*_, v: i32) { _.level0_file_num_compaction_trigger = v; }
    pub fn getLevel0FileNumCompactionTrigger(): i32 { return _.level0_file_num_compaction_trigger; }
    pub fn setLevelZeroSlowdownWritesTrigger(*_, v: i32) { _.level0_slowdown_writes_trigger = v; }
    pub fn getLevel0SlowdownWritesTrigger(): i32 { return _.level0_slowdown_writes_trigger; }
    pub fn setLevelZeroStopWritesTrigger(*_, v: i32) { _.level0_stop_writes_trigger = v; }
    pub fn getLevel0StopWritesTrigger(): i32 { return _.level0_stop_writes_trigger; }
    pub fn setTargetFileSizeMultiplier(*_, v: i32) { _.target_file_size_multiplier = v; }
    pub fn getTargetFileSizeMultiplier(): i32 { return _.target_file_size_multiplier; }
    pub fn setMaxBackgroundJobs(*_, v: i32) { _.max_background_jobs = v; }
    pub fn getMaxBackgroundJobs(): i32 { return _.max_background_jobs; }
    pub fn setMaxBackgroundCompactions(*_, v: i32) { _.max_background_compactions = v; }
    pub fn getMaxBackgroundCompactions(): i32 { return _.max_background_compactions; }
    pub fn setMaxBackgroundFlushes(*_, v: i32) { _.max_background_flushes = v; }
    pub fn getMaxBackgroundFlushes(): i32 { return _.max_background_flushes; }
    pub fn setTableCacheNumShardBits(*_, v: i32) { _.table_cache_num_shard_bits = v; }
    pub fn getTableCacheNumShardBits(): i32 { return _.table_cache_num_shard_bits; }
    pub fn setCompressionWindowBits(*_, v: i32) { _.compression_window_bits = v; }
    pub fn getCompressionWindowBits(): i32 { return _.compression_window_bits; }
    pub fn setCompressionLevel(*_, v: i32) { _.compression_level = v; }
    pub fn getCompressionLevel(): i32 { return _.compression_level; }
    pub fn setCompressionStrategy(*_, v: i32) { _.compression_strategy = v; }
    pub fn getCompressionStrategy(): i32 { return _.compression_strategy; }
    pub fn setCompressionMaxDictBytes(*_, v: i32) { _.compression_max_dict_bytes = v; }
    pub fn getCompressionMaxDictBytes(): i32 { return _.compression_max_dict_bytes; }
    pub fn setZstdMaxTrainBytes(*_, v: i32) { _.zstd_max_train_bytes = v; }
    pub fn getZstdMaxTrainBytes(): i32 { return _.zstd_max_train_bytes; }
    pub fn setBottommostCompressionLevel(*_, v: i32) { _.bottommost_compression_level = v; }
    pub fn getBottommostCompressionLevel(): i32 { return _.bottommost_compression_level; }
    pub fn setBottommostCompressionMaxDictBytes(*_, v: i32) { _.bottommost_compression_max_dict_bytes = v; }
    pub fn getBottommostCompressionMaxDictBytes(): i32 { return _.bottommost_compression_max_dict_bytes; }
    pub fn setMinLevelToCompress(*_, v: i32) { _.min_level_to_compress = v; }
    pub fn getMinLevelToCompress(): i32 { return _.min_level_to_compress; }
    pub fn increaseParallelism(*_, v: i32) { _.increase_parallelism_threads = v; }
    pub fn getIncreaseParallelismThreads(): i32 { return _.increase_parallelism_threads; }
    pub fn setMaxCompactionThreads(*_, v: i32) { _.max_compaction_threads = v; }
    pub fn getMaxCompactionThreads(): i32 { return _.max_compaction_threads; }
    pub fn setMaxFlushThreads(*_, v: i32) { _.max_flush_threads = v; }
    pub fn getMaxFlushThreads(): i32 { return _.max_flush_threads; }
    pub fn setWriteThreadMaxYieldUsec(*_, v: i32) { _.write_thread_max_yield_usec = v; }
    pub fn getWriteThreadMaxYieldUsec(): i32 { return _.write_thread_max_yield_usec; }
    pub fn setWriteThreadSlowYieldUsec(*_, v: i32) { _.write_thread_slow_yield_usec = v; }
    pub fn getWriteThreadSlowYieldUsec(): i32 { return _.write_thread_slow_yield_usec; }

    pub fn setMaxBytesForLevelMultiplier(*_, v: f64) { _.max_bytes_for_level_multiplier = v; }
    pub fn getMaxBytesForLevelMultiplier(): f64 { return _.max_bytes_for_level_multiplier; }
    pub fn setMemtablePrefixBloomRatio(*_, v: f64) { _.memtable_prefix_bloom_ratio = v; }
    pub fn getMemtablePrefixBloomRatio(): f64 { return _.memtable_prefix_bloom_ratio; }
    pub fn setBlobGarbageCollectionAgeCutoff(*_, v: f64) { _.blob_garbage_collection_age_cutoff = v; }
    pub fn getBlobGarbageCollectionAgeCutoff(): f64 { return _.blob_garbage_collection_age_cutoff; }
    pub fn setBlobGarbageCollectionForceThreshold(*_, v: f64) { _.blob_garbage_collection_force_threshold = v; }
    pub fn getBlobGarbageCollectionForceThreshold(): f64 { return _.blob_garbage_collection_force_threshold; }
    pub fn setSampleForCompression(*_, v: f64) { _.sample_for_compression = v; }
    pub fn getSampleForCompression(): f64 { return _.sample_for_compression; }
    pub fn setExperimentalMempurgeThreshold(*_, v: f64) { _.experimental_mempurge_threshold = v; }
    pub fn getExperimentalMempurgeThreshold(): f64 { return _.experimental_mempurge_threshold; }

    pub fn setCompressionType(*_, t: DBCompressionType) { _.compression_type = t; }
    pub fn getCompressionType(): DBCompressionType { return _.compression_type; }
    pub fn setBottommostCompressionType(*_, t: DBCompressionType) { _.bottommost_compression_type = t; }
    pub fn setBlobCompressionType(*_, t: DBCompressionType) { _.blob_compression_type = t; }
    pub fn setCompressionPerLevel(*_, levels: []const DBCompressionType) {
        let n = if (levels.len < 7) levels.len else 7;
        let i: usize = 0;
        while (i < n) { _.compression_per_level[i] = levels[i]; i += 1; }
        _.compression_per_level_count = n;
    }
    pub fn setCompactionStyle(*_, s: DBCompactionStyle) { _.compaction_style = s; }
    pub fn getCompactionStyle(): DBCompactionStyle { return _.compaction_style; }
    pub fn setCompactionPri(*_, p: CompactionPri) { _.compaction_pri = p; }
    pub fn setWalRecoveryMode(*_, m: DBRecoveryMode) { _.wal_recovery_mode = m; }
    pub fn setLogLevel(*_, lvl: LogLevel) { _.log_level = lvl; }
    pub fn setStatsLevel(*_, lvl: StatsLevel) { _.stats_level = lvl; }
    pub fn setMemtableFactory(*_, kind: MemtableFactoryKind) { _.memtable_factory = kind; }
    pub fn setAccessHintOnCompactionStart(*_, hint: AccessHint) { _.access_hint_on_compaction_start = hint; }
    pub fn setBlockBasedTableFactory(*_, opts: BlockBasedOptions) { _.block_based_options = opts; }
    pub fn setCuckooTableFactory(*_, opts: CuckooTableOptions) { _.cuckoo_options = opts; }
    pub fn setPlainTableFactory(*_, opts: PlainTableFactoryOptions) { _.plain_table_options = opts; }
    pub fn setFifoCompactionOptions(*_, opts: FifoCompactOptions) { _.fifo_compaction_options = opts; }
    pub fn setUniversalCompactionOptions(*_, opts: UniversalCompactOptions) { _.universal_compaction_options = opts; }
    pub fn setRowCache(*_, cache: Cache) { _.has_row_cache = true; _.row_cache_capacity = cache.capacity; }
    pub fn setWriteBufferManager(*_, wbm: WriteBufferManager) { _.has_write_buffer_manager = true; _.write_buffer_manager_size = wbm.buffer_size; }
    pub fn setEnv(*_, env: Env) { _.max_background_jobs = env.bg_threads; }
    pub fn setDbLogDir(*_, path: []const u8) { _.db_log_dir = path; }
    pub fn setWalDir(*_, path: []const u8) { _.wal_dir = path; }
    pub fn setComparatorName(*_, name: []const u8) { _.comparator_name = name; }
    pub fn setMergeOperatorName(*_, name: []const u8) { _.merge_operator_name = name; }
    pub fn setCompactionFilterName(*_, name: []const u8) { _.compaction_filter_name = name; }
    pub fn setFixedPrefixExtractor(*_, prefix_len: usize) { _.prefix_extractor_len = prefix_len; }

    pub fn optimizeLevelStyleCompaction(*_, memtable_memory_budget: usize) {
        _.write_buffer_size = @as(u64, memtable_memory_budget) / 4;
        _.min_write_buffer_number_to_merge = 2;
        _.max_write_buffer_number = 6;
        _.level0_file_num_compaction_trigger = 2;
        _.target_file_size_base = @as(u64, memtable_memory_budget) / 8;
        _.max_bytes_for_level_base = @as(u64, memtable_memory_budget);
        _.compaction_style = DBCompactionStyle.Level;
    }

    pub fn optimizeUniversalStyleCompaction(*_, memtable_memory_budget: usize) {
        _.write_buffer_size = @as(u64, memtable_memory_budget) / 4;
        _.min_write_buffer_number_to_merge = 2;
        _.max_write_buffer_number = 6;
        _.level0_file_num_compaction_trigger = 8;
        _.level0_slowdown_writes_trigger = 20;
        _.level0_stop_writes_trigger = 30;
        _.compaction_style = DBCompactionStyle.Universal;
    }

    pub fn optimizeForPointLookup(*_, block_cache_size_mb: u64) {
        _.block_based_options.setBloomFilter(10.0, false);
        _.block_based_options.setDataBlockIndexType( DataBlockIndexType.BinaryAndHash );
        _.block_based_options.setBlockCache(Cache.newLruCache(@as(usize, block_cache_size_mb) * 1024 * 1024));
        _.memtable_prefix_bloom_ratio = 0.02;
        _.memtable_whole_key_filtering = true;
    }

    pub fn prepareForBulkLoad(*_) {
        _.level0_file_num_compaction_trigger = 1073741824;
        _.level0_slowdown_writes_trigger = 1073741824;
        _.level0_stop_writes_trigger = 1073741824;
        _.disable_auto_compactions = true;
        _.max_bytes_for_level_base = 536870912;
        _.target_file_size_base = 67108864;
    }

    pub fn setOptionByName(*_, key: []const u8, val: []const u8): bool {
        if (std.mem.eql(u8, key, "disable_auto_compactions")) {
            _.disable_auto_compactions = std.mem.eql(u8, val, "true");
            return true;
        }
        if (std.mem.eql(u8, key, "create_if_missing")) {
            _.create_if_missing = std.mem.eql(u8, val, "true");
            return true;
        }
        if (std.mem.eql(u8, key, "paranoid_checks")) {
            _.paranoid_checks = std.mem.eql(u8, val, "true");
            return true;
        }
        if (std.mem.eql(u8, key, "write_buffer_size")) {
            let parsed = std.fmt.parseInt(u64, val, 10) catch 0;
            if (parsed > 0) { _.write_buffer_size = parsed; return true; }
        }
        if (std.mem.eql(u8, key, "max_write_buffer_number")) {
            let parsed = std.fmt.parseInt(i32, val, 10) catch 0;
            if (parsed > 0) { _.max_write_buffer_number = parsed; return true; }
        }
        if (std.mem.eql(u8, key, "target_file_size_base")) {
            let parsed = std.fmt.parseInt(u64, val, 10) catch 0;
            if (parsed > 0) { _.target_file_size_base = parsed; return true; }
        }
        if (std.mem.eql(u8, key, "max_bytes_for_level_base")) {
            let parsed = std.fmt.parseInt(u64, val, 10) catch 0;
            if (parsed > 0) { _.max_bytes_for_level_base = parsed; return true; }
        }
        if (std.mem.eql(u8, key, "max_background_jobs")) {
            let parsed = std.fmt.parseInt(i32, val, 10) catch 0;
            if (parsed > 0) { _.max_background_jobs = parsed; return true; }
        }
        if (std.mem.eql(u8, key, "compression")) {
            if (std.mem.eql(u8, val, "kNoCompression")) { _.compression_type = DBCompressionType.None; return true; }
            if (std.mem.eql(u8, val, "kSnappyCompression")) { _.compression_type = DBCompressionType.Snappy; return true; }
            if (std.mem.eql(u8, val, "kLZ4Compression")) { _.compression_type = DBCompressionType.Lz4; return true; }
            if (std.mem.eql(u8, val, "kZSTD")) { _.compression_type = DBCompressionType.Zstd; return true; }
        }
        return false;
    }

    pub fn validate(): bool {
        if (_.num_levels < 1 || _.num_levels > 64) { return false; }
        if (_.max_write_buffer_number < 1) { return false; }
        if (_.min_write_buffer_number_to_merge < 1) { return false; }
        if (_.write_buffer_size == 0) { return false; }
        if (_.max_bytes_for_level_multiplier < 1.0) { return false; }
        return true;
    }

    pub fn estimatedLevelMaxBytes(level: usize): u64 {
        if (level == 0) { return _.write_buffer_size * @as(u64, @intCast(_.level0_file_num_compaction_trigger)); }
        let bytes: f64 = @as(f64, @floatFromInt(_.max_bytes_for_level_base));
        let lv: usize = 1;
        while (lv < level) {
            bytes *= _.max_bytes_for_level_multiplier;
            lv += 1;
        }
        return @as(u64, @intFromFloat(bytes));
    }
}
