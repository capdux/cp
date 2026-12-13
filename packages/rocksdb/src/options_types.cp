// packages/rocksdb/src/options_types.cp — RocksDB Option enums & auxiliary option structs

const std = @import("std");

pub enum LogLevel { Debug, Info, Warn, Error, Fatal, Header }
pub enum ReadTier { All, BlockCache, Persisted, Memtable }
pub enum CompactionPri { ByCompensatedSize, OldestLargestSeqFirst, OldestSmallestSeqFirst, MinOverlappingRatio, RoundRobin }
pub enum BlockBasedIndexType { BinarySearch, HashSearch, TwoLevelIndexSearch }
pub enum DataBlockIndexType { BinarySearch, BinaryAndHash }
pub enum BlockBasedTablePinningTier { Fallback, None, FlushAndSimilar, All }
pub enum ChecksumType { NoChecksum, CRC32c, XXHash, XXHash64, XXH3 }
pub enum KeyEncodingType { Plain, Prefix }
pub enum DBCompressionType { None, Snappy, Zlib, Bz2, Lz4, Lz4hc, Zstd }
pub enum DBCompactionStyle { Level, Universal, Fifo }
pub enum DBRecoveryMode { TolerateCorruptedTailRecords, AbsoluteConsistency, PointInTime, SkipAnyCorruptedRecord }
pub enum UniversalCompactionStopStyle { Similar, Total }
pub enum BottommostLevelCompaction { Skip, IfHaveCompactionFilter, Force, ForceOptimized }
pub enum MemtableFactoryKind { SkipList, Vector, HashSkipList, HashLinkList }
pub enum AccessHint { None, Normal, Sequential, WillNeed }
pub enum InfoLogLevel { Debug, Info, Warn, Error, Fatal, Header }

pub fn compressionTypeName(c: DBCompressionType): []const u8 {
    switch (c) {
        DBCompressionType.None => return "None",
        DBCompressionType.Snappy => return "Snappy",
        DBCompressionType.Zlib => return "Zlib",
        DBCompressionType.Bz2 => return "Bz2",
        DBCompressionType.Lz4 => return "Lz4",
        DBCompressionType.Lz4hc => return "Lz4hc",
        DBCompressionType.Zstd => return "Zstd",
    }
}

pub fn compactionStyleName(s: DBCompactionStyle): []const u8 {
    switch (s) {
        DBCompactionStyle.Level => return "Level",
        DBCompactionStyle.Universal => return "Universal",
        DBCompactionStyle.Fifo => return "Fifo",
    }
}

pub fn recoveryModeName(m: DBRecoveryMode): []const u8 {
    switch (m) {
        DBRecoveryMode.TolerateCorruptedTailRecords => return "TolerateCorruptedTailRecords",
        DBRecoveryMode.AbsoluteConsistency => return "AbsoluteConsistency",
        DBRecoveryMode.PointInTime => return "PointInTime",
        DBRecoveryMode.SkipAnyCorruptedRecord => return "SkipAnyCorruptedRecord",
    }
}

pub struct Cache {
    pub capacity: usize;
    pub usage: usize;
    pub pinned_usage: usize;
    pub num_shard_bits: i32;
    pub strict_capacity_limit: bool;
    pub high_pri_pool_ratio: f64;
    pub low_pri_pool_ratio: f64;
    pub is_hyper_clock: bool;
    pub hits: u64;
    pub misses: u64;

    pub static fn newLruCache(capacity: usize): Cache {
        let c = std.mem.zeroes(Cache);
        c.capacity = capacity;
        c.num_shard_bits = -1;
        return c;
    }

    pub static fn newHyperClockCache(capacity: usize, estimated_entry_charge: usize): Cache {
        * = estimated_entry_charge;
        let c = std.mem.zeroes(Cache);
        c.capacity = capacity;
        c.num_shard_bits = -1;
        c.is_hyper_clock = true;
        return c;
    }

    pub fn setCapacity(*_, cap: usize) { _.capacity = cap; }
    pub fn getCapacity(): usize { return _.capacity; }
    pub fn getUsage(): usize { return _.usage; }
    pub fn getPinnedUsage(): usize { return _.pinned_usage; }
    pub fn charge(*_, bytes: usize): bool {
        if (_.strict_capacity_limit && _.usage + bytes > _.capacity) { return false; }
        _.usage += bytes;
        if (_.usage > _.capacity && _.capacity > 0) { _.usage = _.capacity; }
        return true;
    }
    pub fn release(*_, bytes: usize) {
        if (bytes >= _.usage) { _.usage = 0; } else { _.usage -= bytes; }
    }
    pub fn pin(*_, bytes: usize) { _.pinned_usage += bytes; }
    pub fn unpin(*_, bytes: usize) {
        if (bytes >= _.pinned_usage) { _.pinned_usage = 0; } else { _.pinned_usage -= bytes; }
    }
    pub fn recordHit(*_) { _.hits += 1; }
    pub fn recordMiss(*_) { _.misses += 1; }
    pub fn hitRate(): f64 {
        let tot = _.hits + _.misses;
        if (tot == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(tot));
    }
}

pub struct WriteBufferManager {
    pub buffer_size: usize;
    pub usage: usize;
    pub allow_stall: bool;
    pub enabled_flag: bool;
    pub has_cache: bool;

    pub static fn newWriteBufferManager(flush_size: usize, allow_stall: bool): WriteBufferManager {
        return WriteBufferManager {
            buffer_size: flush_size,
            usage: 0,
            allow_stall: allow_stall,
            enabled_flag: flush_size > 0,
            has_cache: false,
        };
    }

    pub static fn newWriteBufferManagerWithCache(flush_size: usize, allow_stall: bool): WriteBufferManager {
        return WriteBufferManager {
            buffer_size: flush_size,
            usage: 0,
            allow_stall: allow_stall,
            enabled_flag: flush_size > 0,
            has_cache: true,
        };
    }

    pub fn getUsage(): usize { return _.usage; }
    pub fn getBufferSize(): usize { return _.buffer_size; }
    pub fn setBufferSize(*_, new_size: usize) { _.buffer_size = new_size; _.enabled_flag = new_size > 0; }
    pub fn enabled(): bool { return _.enabled_flag; }
    pub fn setAllowStall(*_, allow: bool) { _.allow_stall = allow; }
    pub fn reserveMem(*_, mem: usize) { _.usage += mem; }
    pub fn freeMem(*_, mem: usize) {
        if (mem >= _.usage) { _.usage = 0; } else { _.usage -= mem; }
    }
    pub fn shouldFlush(): bool { return _.enabled_flag && _.usage >= _.buffer_size; }
}

pub struct Env {
    pub is_mem_env: bool;
    pub bg_threads: i32;
    pub high_pri_threads: i32;
    pub low_pri_threads: i32;
    pub bottom_pri_threads: i32;
    pub io_priority_lowered: bool;
    pub high_pri_io_lowered: bool;
    pub cpu_priority_lowered: bool;
    pub high_pri_cpu_lowered: bool;

    pub static fn new(): Env {
        return Env {
            is_mem_env: false,
            bg_threads: 1,
            high_pri_threads: 1,
            low_pri_threads: 1,
            bottom_pri_threads: 0,
            io_priority_lowered: false,
            high_pri_io_lowered: false,
            cpu_priority_lowered: false,
            high_pri_cpu_lowered: false,
        };
    }

    pub static fn memEnv(): Env {
        let e = Env.new();
        e.is_mem_env = true;
        return e;
    }

    pub fn setBackgroundThreads(*_, n: i32) { _.bg_threads = n; }
    pub fn setHighPriorityBackgroundThreads(*_, n: i32) { _.high_pri_threads = n; }
    pub fn setLowPriorityBackgroundThreads(*_, n: i32) { _.low_pri_threads = n; }
    pub fn setBottomPriorityBackgroundThreads(*_, n: i32) { _.bottom_pri_threads = n; }
    pub fn joinAllThreads(*_) {}
    pub fn lowerThreadPoolIoPriority(*_) { _.io_priority_lowered = true; }
    pub fn lowerHighPriorityThreadPoolIoPriority(*_) { _.high_pri_io_lowered = true; }
    pub fn lowerThreadPoolCpuPriority(*_) { _.cpu_priority_lowered = true; }
    pub fn lowerHighPriorityThreadPoolCpuPriority(*_) { _.high_pri_cpu_lowered = true; }
}

pub struct BlockBasedOptions {
    pub block_size: usize;
    pub block_size_deviation: i32;
    pub metadata_block_size: u64;
    pub partition_filters: bool;
    pub has_block_cache: bool;
    pub block_cache_capacity: usize;
    pub disable_cache: bool;
    pub bloom_bits_per_key: f64;
    pub bloom_block_based: bool;
    pub ribbon_bloom_equivalent_bits: f64;
    pub ribbon_bloom_before_level: i32;
    pub cache_index_and_filter_blocks: bool;
    pub cache_index_and_filter_blocks_with_high_priority: bool;
    pub index_type: BlockBasedIndexType;
    pub pin_l0_filter_and_index_blocks_in_cache: bool;
    pub pin_top_level_index_and_filter: bool;
    pub format_version: i32;
    pub block_restart_interval: i32;
    pub index_block_restart_interval: i32;
    pub data_block_index_type: DataBlockIndexType;
    pub data_block_hash_ratio: f64;
    pub whole_key_filtering: bool;
    pub checksum_type: ChecksumType;
    pub index_shortening_mode: u8;
    pub flush_block_policy_size: usize;
    pub optimize_filters_for_memory: bool;
    pub metadata_cache_top_level: BlockBasedTablePinningTier;
    pub metadata_cache_partition: BlockBasedTablePinningTier;
    pub metadata_cache_unpartitioned: BlockBasedTablePinningTier;

    pub static fn init(): BlockBasedOptions {
        let o = std.mem.zeroes(BlockBasedOptions);
        o.block_size = 4096;
        o.block_size_deviation = 10;
        o.metadata_block_size = 4096;
        o.format_version = 5;
        o.block_restart_interval = 16;
        o.index_block_restart_interval = 1;
        o.data_block_hash_ratio = 0.75;
        o.whole_key_filtering = true;
        o.checksum_type = ChecksumType.CRC32c;
        o.index_type = BlockBasedIndexType.BinarySearch;
        o.data_block_index_type = DataBlockIndexType.BinarySearch;
        return o;
    }

    pub fn setBlockSize(*_, size: usize) { _.block_size = size; }
    pub fn setBlockSizeDeviation(*_, dev: i32) { _.block_size_deviation = dev; }
    pub fn setMetadataBlockSize(*_, size: u64) { _.metadata_block_size = size; }
    pub fn setPartitionFilters(*_, v: bool) { _.partition_filters = v; }
    pub fn setBlockCache(*_, cache: Cache) { _.has_block_cache = true; _.block_cache_capacity = cache.capacity; _.disable_cache = false; }
    pub fn disableCache(*_) { _.disable_cache = true; _.has_block_cache = false; }
    pub fn setBloomFilter(*_, bits_per_key: f64, block_based: bool) { _.bloom_bits_per_key = bits_per_key; _.bloom_block_based = block_based; }
    pub fn setRibbonFilter(*_, bits: f64) { _.ribbon_bloom_equivalent_bits = bits; _.ribbon_bloom_before_level = -1; }
    pub fn setHybridRibbonFilter(*_, bits: f64, bloom_before_level: i32) { _.ribbon_bloom_equivalent_bits = bits; _.ribbon_bloom_before_level = bloom_before_level; }
    pub fn setCacheIndexAndFilterBlocks(*_, v: bool) { _.cache_index_and_filter_blocks = v; }
    pub fn setCacheIndexAndFilterBlocksWithHighPriority(*_, v: bool) { _.cache_index_and_filter_blocks_with_high_priority = v; }
    pub fn setIndexType(*_, t: BlockBasedIndexType) { _.index_type = t; }
    pub fn setPinL0FilterAndIndexBlocksInCache(*_, v: bool) { _.pin_l0_filter_and_index_blocks_in_cache = v; }
    pub fn setPinTopLevelIndexAndFilter(*_, v: bool) { _.pin_top_level_index_and_filter = v; }
    pub fn setFormatVersion(*_, ver: i32) { _.format_version = ver; }
    pub fn setBlockRestartInterval(*_, interval: i32) { _.block_restart_interval = interval; }
    pub fn setIndexBlockRestartInterval(*_, interval: i32) { _.index_block_restart_interval = interval; }
    pub fn setDataBlockIndexType(*_, t: DataBlockIndexType) { _.data_block_index_type = t; }
    pub fn setDataBlockHashRatio(*_, ratio: f64) { _.data_block_hash_ratio = ratio; }
    pub fn setWholeKeyFiltering(*_, v: bool) { _.whole_key_filtering = v; }
    pub fn setChecksumType(*_, t: ChecksumType) { _.checksum_type = t; }
    pub fn setOptimizeFiltersForMemory(*_, v: bool) { _.optimize_filters_for_memory = v; }
    pub fn setTopLevelIndexPinningTier(*_, tier: BlockBasedTablePinningTier) { _.metadata_cache_top_level = tier; }
    pub fn setPartitionPinningTier(*_, tier: BlockBasedTablePinningTier) { _.metadata_cache_partition = tier; }
    pub fn setUnpartitionedPinningTier(*_, tier: BlockBasedTablePinningTier) { _.metadata_cache_unpartitioned = tier; }
}

pub struct CuckooTableOptions {
    pub hash_ratio: f64;
    pub max_search_depth: u32;
    pub cuckoo_block_size: u32;
    pub identity_as_first_hash: bool;
    pub use_module_hash: bool;

    pub static fn init(): CuckooTableOptions {
        return CuckooTableOptions {
            hash_ratio: 0.9,
            max_search_depth: 100,
            cuckoo_block_size: 5,
            identity_as_first_hash: false,
            use_module_hash: true,
        };
    }

    pub fn setHashRatio(*_, r: f64) { _.hash_ratio = r; }
    pub fn setMaxSearchDepth(*_, d: u32) { _.max_search_depth = d; }
    pub fn setCuckooBlockSize(*_, s: u32) { _.cuckoo_block_size = s; }
    pub fn setIdentityAsFirstHash(*_, v: bool) { _.identity_as_first_hash = v; }
    pub fn setUseModuleHash(*_, v: bool) { _.use_module_hash = v; }
}

pub struct PlainTableFactoryOptions {
    pub user_key_length: u32;
    pub bloom_bits_per_key: i32;
    pub hash_table_ratio: f64;
    pub index_sparseness: usize;
    pub huge_page_tlb_size: usize;
    pub encoding_type: KeyEncodingType;
    pub full_scan_mode: bool;
    pub store_index_in_file: bool;

    pub static fn init(): PlainTableFactoryOptions {
        return PlainTableFactoryOptions {
            user_key_length: 0,
            bloom_bits_per_key: 10,
            hash_table_ratio: 0.75,
            index_sparseness: 16,
            huge_page_tlb_size: 0,
            encoding_type: KeyEncodingType.Plain,
            full_scan_mode: false,
            store_index_in_file: false,
        };
    }
}

pub struct FifoCompactOptions {
    pub max_table_files_size: u64;
    pub allow_compaction: bool;

    pub static fn init(): FifoCompactOptions {
        return FifoCompactOptions { max_table_files_size: 1024 * 1024 * 1024, allow_compaction: false };
    }
    pub fn setMaxTableFilesSize(*_, s: u64) { _.max_table_files_size = s; }
    pub fn setAllowCompaction(*_, v: bool) { _.allow_compaction = v; }
}

pub struct UniversalCompactOptions {
    pub size_ratio: i32;
    pub min_merge_width: i32;
    pub max_merge_width: i32;
    pub max_size_amplification_percent: i32;
    pub compression_size_percent: i32;
    pub stop_style: UniversalCompactionStopStyle;

    pub static fn init(): UniversalCompactOptions {
        return UniversalCompactOptions {
            size_ratio: 1,
            min_merge_width: 2,
            max_merge_width: 2147483647,
            max_size_amplification_percent: 200,
            compression_size_percent: -1,
            stop_style: UniversalCompactionStopStyle.Total,
        };
    }
    pub fn setSizeRatio(*_, r: i32) { _.size_ratio = r; }
    pub fn setMinMergeWidth(*_, w: i32) { _.min_merge_width = w; }
    pub fn setMaxMergeWidth(*_, w: i32) { _.max_merge_width = w; }
    pub fn setMaxSizeAmplificationPercent(*_, p: i32) { _.max_size_amplification_percent = p; }
    pub fn setCompressionSizePercent(*_, p: i32) { _.compression_size_percent = p; }
    pub fn setStopStyle(*_, s: UniversalCompactionStopStyle) { _.stop_style = s; }
}

pub struct CompactOptions {
    pub exclusive_manual_compaction: bool;
    pub bottommost_level_compaction: BottommostLevelCompaction;
    pub change_level: bool;
    pub target_level: i32;

    pub static fn init(): CompactOptions {
        return CompactOptions {
            exclusive_manual_compaction: true,
            bottommost_level_compaction: BottommostLevelCompaction.IfHaveCompactionFilter,
            change_level: false,
            target_level: -1,
        };
    }
    pub fn setExclusiveManualCompaction(*_, v: bool) { _.exclusive_manual_compaction = v; }
    pub fn setBottommostLevelCompaction(*_, b: BottommostLevelCompaction) { _.bottommost_level_compaction = b; }
    pub fn setChangeLevel(*_, v: bool) { _.change_level = v; }
    pub fn setTargetLevel(*_, lvl: i32) { _.target_level = lvl; }
}

pub struct FlushOptions {
    pub wait: bool;
    pub allow_write_stall: bool;

    pub static fn init(): FlushOptions { return FlushOptions { wait: true, allow_write_stall: false }; }
    pub fn setWait(*_, v: bool) { _.wait = v; }
    pub fn setAllowWriteStall(*_, v: bool) { _.allow_write_stall = v; }
}

pub struct WaitForCompactOptions {
    pub abort_on_pause: bool;
    pub flush: bool;
    pub close_db: bool;
    pub timeout_us: u64;

    pub static fn init(): WaitForCompactOptions {
        return WaitForCompactOptions { abort_on_pause: false, flush: false, close_db: false, timeout_us: 0 };
    }
    pub fn setAbortOnPause(*_, v: bool) { _.abort_on_pause = v; }
    pub fn setFlush(*_, v: bool) { _.flush = v; }
    pub fn setCloseDb(*_, v: bool) { _.close_db = v; }
    pub fn setTimeout(*_, us: u64) { _.timeout_us = us; }
}

pub struct IngestExternalFileOptions {
    pub move_files: bool;
    pub snapshot_consistency: bool;
    pub allow_global_seqno: bool;
    pub allow_blocking_flush: bool;
    pub ingest_behind: bool;
    pub fail_if_not_bottommost_level: bool;

    pub static fn init(): IngestExternalFileOptions {
        return IngestExternalFileOptions {
            move_files: false,
            snapshot_consistency: true,
            allow_global_seqno: true,
            allow_blocking_flush: true,
            ingest_behind: false,
            fail_if_not_bottommost_level: false,
        };
    }
    pub fn setMoveFiles(*_, v: bool) { _.move_files = v; }
    pub fn setSnapshotConsistency(*_, v: bool) { _.snapshot_consistency = v; }
    pub fn setAllowGlobalSeqno(*_, v: bool) { _.allow_global_seqno = v; }
    pub fn setAllowBlockingFlush(*_, v: bool) { _.allow_blocking_flush = v; }
    pub fn setIngestBehind(*_, v: bool) { _.ingest_behind = v; }
    pub fn setFailIfNotBottommostLevel(*_, v: bool) { _.fail_if_not_bottommost_level = v; }
}

pub struct ReadOptions {
    pub fill_cache: bool;
    pub verify_checksums: bool;
    pub total_order_seek: bool;
    pub prefix_same_as_start: bool;
    pub ignore_range_deletions: bool;
    pub tailing: bool;
    pub pin_data: bool;
    pub background_purge_on_iterator_cleanup: bool;
    pub readahead_size: usize;
    pub max_skippable_internal_keys: u64;
    pub read_tier: ReadTier;
    pub snapshot_seq: (u64)?;
    pub iterate_lower_bound: ([]const u8)?;
    pub iterate_upper_bound: ([]const u8)?;
    pub timestamp: ([]const u8)?;
    pub iter_start_ts: ([]const u8)?;
    pub async_io: bool;
    pub auto_prefix_mode: bool;

    pub static fn init(): ReadOptions {
        let r = std.mem.zeroes(ReadOptions);
        r.fill_cache = true;
        r.verify_checksums = true;
        r.read_tier = ReadTier.All;
        return r;
    }

    pub fn fillCache(*_, v: bool) { _.fill_cache = v; }
    pub fn setVerifyChecksums(*_, v: bool) { _.verify_checksums = v; }
    pub fn setTotalOrderSeek(*_, v: bool) { _.total_order_seek = v; }
    pub fn setPrefixSameAsStart(*_, v: bool) { _.prefix_same_as_start = v; }
    pub fn setIgnoreRangeDeletions(*_, v: bool) { _.ignore_range_deletions = v; }
    pub fn setTailing(*_, v: bool) { _.tailing = v; }
    pub fn setPinData(*_, v: bool) { _.pin_data = v; }
    pub fn setBackgroundPurgeOnIteratorCleanup(*_, v: bool) { _.background_purge_on_iterator_cleanup = v; }
    pub fn setReadaheadSize(*_, size: usize) { _.readahead_size = size; }
    pub fn setMaxSkippableInternalKeys(*_, num: u64) { _.max_skippable_internal_keys = num; }
    pub fn setReadTier(*_, tier: ReadTier) { _.read_tier = tier; }
    pub fn setSnapshotSeq(*_, seq: u64) { _.snapshot_seq = seq; }
    pub fn setIterateLowerBound(*_, key: []const u8) { _.iterate_lower_bound = key; }
    pub fn setIterateUpperBound(*_, key: []const u8) { _.iterate_upper_bound = key; }
    pub fn setTimestamp(*_, ts: []const u8) { _.timestamp = ts; }
    pub fn setIterStartTs(*_, ts: []const u8) { _.iter_start_ts = ts; }
    pub fn setAsyncIo(*_, v: bool) { _.async_io = v; }
    pub fn setAutoPrefixMode(*_, v: bool) { _.auto_prefix_mode = v; }
}

pub struct WriteOptions {
    pub sync: bool;
    pub disable_wal: bool;
    pub ignore_missing_column_families: bool;
    pub no_slowdown: bool;
    pub low_pri: bool;
    pub memtable_insert_hint_per_batch: bool;

    pub static fn init(): WriteOptions {
        return std.mem.zeroes(WriteOptions);
    }

    pub fn setSync(*_, v: bool) { _.sync = v; }
    pub fn disableWal(*_, v: bool) { _.disable_wal = v; }
    pub fn setIgnoreMissingColumnFamilies(*_, v: bool) { _.ignore_missing_column_families = v; }
    pub fn setNoSlowdown(*_, v: bool) { _.no_slowdown = v; }
    pub fn setLowPri(*_, v: bool) { _.low_pri = v; }
    pub fn setMemtableInsertHintPerBatch(*_, v: bool) { _.memtable_insert_hint_per_batch = v; }
}
