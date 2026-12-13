// packages/rocksdb/src/options_catalog.cp — Complete RocksDB Options Catalog, Documentation & Formatter
// Faithful 1:1 option metadata extracted from crates.io/rocksdb@0.25.0/src/db_options.rs

const std = @import("std");
import { Options } from "./options_db.cp";
import { DBCompressionType, DBCompactionStyle, DBRecoveryMode, compressionTypeName, compactionStyleName, recoveryModeName } from "./options_types.cp";

pub enum OptionCategory {
    DbGlobal,
    ColumnFamily,
    BlockBasedTable,
    WriteBuffer,
    Compaction,
    Wal,
    Compression,
    BlobDb,
    Performance,
}

pub struct OptionMeta {
    pub name: []const u8;
    pub category: OptionCategory;
    pub default_str: []const u8;
    pub dynamic: bool;
    pub summary: []const u8;
}

pub fn optionCategoryName(cat: OptionCategory): []const u8 {
    switch (cat) {
        OptionCategory.DbGlobal => return "DBOptions",
        OptionCategory.ColumnFamily => return "CFOptions",
        OptionCategory.BlockBasedTable => return "TableOptions.BlockBasedTable",
        OptionCategory.WriteBuffer => return "WriteBuffer",
        OptionCategory.Compaction => return "Compaction",
        OptionCategory.Wal => return "WAL",
        OptionCategory.Compression => return "Compression",
        OptionCategory.BlobDb => return "BlobDB",
        OptionCategory.Performance => return "Performance",
    }
}

pub const ROCKSDB_OPTION_CATALOG_COUNT: usize = 212;

// <https://github.com/facebook/rocksdb/wiki/Write-Buffer-Manager>
// Write buffer manager helps users control the total memory used by memtables across multiple column families and/or DB instances.
// Users can enable this control by 2 ways:
// 1- Limit the total memtable usage across multiple column families and DBs under a threshold.
pub fn optMetaNewWriteBufferManager(): OptionMeta {
    return OptionMeta { name: "new_write_buffer_manager", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "<https://github.com/facebook/rocksdb/wiki/Write-Buffer-Manager>" };
}

// Users can set up RocksDB to cost memory used by memtables to block cache.
// This can happen no matter whether you enable memtable memory limit or not.
// This option is added to manage memory (memtables + block cache) under a single limit.
// buffer_size: the memory limit in bytes.
pub fn optMetaNewWriteBufferManagerWithCache(): OptionMeta {
    return OptionMeta { name: "new_write_buffer_manager_with_cache", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Users can set up RocksDB to cost memory used by memtables to block cache." };
}

// Returns the WriteBufferManager memory usage in bytes.
pub fn optMetaGetUsage(): OptionMeta {
    return OptionMeta { name: "get_usage", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Returns the WriteBufferManager memory usage in bytes." };
}

// Returns the current buffer size in bytes.
pub fn optMetaGetBufferSize(): OptionMeta {
    return OptionMeta { name: "get_buffer_size", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Returns the current buffer size in bytes." };
}

// Set the buffer size in bytes.
pub fn optMetaSetBufferSize(): OptionMeta {
    return OptionMeta { name: "set_buffer_size", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Set the buffer size in bytes." };
}

// Returns if WriteBufferManager is enabled.
pub fn optMetaEnabled(): OptionMeta {
    return OptionMeta { name: "enabled", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Returns if WriteBufferManager is enabled." };
}

// set the allow_stall flag.
pub fn optMetaSetAllowStall(): OptionMeta {
    return OptionMeta { name: "set_allow_stall", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "set the allow_stall flag." };
}

// Creates an LRU cache with capacity in bytes.
pub fn optMetaNewLruCache(): OptionMeta {
    return OptionMeta { name: "new_lru_cache", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Creates an LRU cache with capacity in bytes." };
}

// Creates an LRU cache with custom options.
pub fn optMetaNewLruCacheOpts(): OptionMeta {
    return OptionMeta { name: "new_lru_cache_opts", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Creates an LRU cache with custom options." };
}

// Creates a HyperClockCache with `capacity` in bytes.
// HyperClockCache is now generally recommended over LRUCache. See RocksDB's
// [HyperClockCacheOptions in cache.h](https://github.com/facebook/rocksdb/blob/main/include/rocksdb/cache.h)
// for details.
pub fn optMetaNewHyperClockCache(): OptionMeta {
    return OptionMeta { name: "new_hyper_clock_cache", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Creates a HyperClockCache with `capacity` in bytes." };
}

// Returns the pinned memory usage in bytes.
pub fn optMetaGetPinnedUsage(): OptionMeta {
    return OptionMeta { name: "get_pinned_usage", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Returns the pinned memory usage in bytes." };
}

// Sets cache capacity in bytes.
pub fn optMetaSetCapacity(): OptionMeta {
    return OptionMeta { name: "set_capacity", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets cache capacity in bytes." };
}

// Approximate size of user data packed per block. Note that the
// block size specified here corresponds to uncompressed data. The
// actual size of the unit read from disk may be smaller if
// compression is enabled. This parameter can be changed dynamically.
pub fn optMetaSetBlockSize(): OptionMeta {
    return OptionMeta { name: "set_block_size", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Approximate size of user data packed per block. Note that the" };
}

// Block size for partitioned metadata. Currently applied to indexes when
// kTwoLevelIndexSearch is used and to filters when partition_filters is used.
// Note: Since in the current implementation the filters and index partitions
// are aligned, an index/filter block is created when either index or filter
pub fn optMetaSetMetadataBlockSize(): OptionMeta {
    return OptionMeta { name: "set_metadata_block_size", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Block size for partitioned metadata. Currently applied to indexes when" };
}

// Note: currently this option requires kTwoLevelIndexSearch to be set as
// well.
// Use partitioned full filters for each SST file. This option is
// incompatible with block-based filters.
pub fn optMetaSetPartitionFilters(): OptionMeta {
    return OptionMeta { name: "set_partition_filters", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Note: currently this option requires kTwoLevelIndexSearch to be set as" };
}

// Sets global cache for blocks (user data is stored in a set of blocks, and
// a block is the unit of reading from disk).
// If set, use the specified cache for blocks.
// By default, rocksdb will automatically create and use an 8MB internal cache.
pub fn optMetaSetBlockCache(): OptionMeta {
    return OptionMeta { name: "set_block_cache", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Sets global cache for blocks (user data is stored in a set of blocks, and" };
}

// Disable block cache
pub fn optMetaDisableCache(): OptionMeta {
    return OptionMeta { name: "disable_cache", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Disable block cache" };
}

// Sets a [Bloom filter](https://github.com/facebook/rocksdb/wiki/RocksDB-Bloom-Filter)
// policy to reduce disk reads.
// use rocksdb::BlockBasedOptions;
// let mut opts = BlockBasedOptions::default();
pub fn optMetaSetBloomFilter(): OptionMeta {
    return OptionMeta { name: "set_bloom_filter", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Sets a [Bloom filter](https://github.com/facebook/rocksdb/wiki/RocksDB-Bloom-Filter)" };
}

// Sets a [Ribbon filter](http://rocksdb.org/blog/2021/12/29/ribbon-filter.html)
// policy to reduce disk reads.
// Ribbon filters use less memory in exchange for slightly more CPU usage
// compared to an equivalent bloom filter.
pub fn optMetaSetRibbonFilter(): OptionMeta {
    return OptionMeta { name: "set_ribbon_filter", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Sets a [Ribbon filter](http://rocksdb.org/blog/2021/12/29/ribbon-filter.html)" };
}

// Sets a hybrid [Ribbon filter](http://rocksdb.org/blog/2021/12/29/ribbon-filter.html)
// policy to reduce disk reads.
// Uses Bloom filters before the given level, and Ribbon filters for all
// other levels. This combines the memory savings from Ribbon filters
pub fn optMetaSetHybridRibbonFilter(): OptionMeta {
    return OptionMeta { name: "set_hybrid_ribbon_filter", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Sets a hybrid [Ribbon filter](http://rocksdb.org/blog/2021/12/29/ribbon-filter.html)" };
}

// If cache_index_and_filter_blocks is enabled, cache index and filter blocks with high priority.
// If set to true, depending on implementation of block cache,
// index and filter blocks may be less likely to be evicted than data blocks.
pub fn optMetaSetCacheIndexAndFilterBlocks(): OptionMeta {
    return OptionMeta { name: "set_cache_index_and_filter_blocks", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "If cache_index_and_filter_blocks is enabled, cache index and filter blocks with high priority." };
}

// If cache_index_and_filter_blocks is enabled, cache index and filter
// blocks with high priority. If set to true, depending on implementation of
// block cache, index, filter, and other metadata blocks may be less likely
// to be evicted than data blocks.
pub fn optMetaSetCacheIndexAndFilterBlocksWithHighPriority(): OptionMeta {
    return OptionMeta { name: "set_cache_index_and_filter_blocks_with_high_priority", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "If cache_index_and_filter_blocks is enabled, cache index and filter" };
}

// Defines the index type to be used for SS-table lookups.
// use rocksdb::{BlockBasedOptions, BlockBasedIndexType, Options};
// let mut opts = Options::default();
// let mut block_opts = BlockBasedOptions::default();
pub fn optMetaSetIndexType(): OptionMeta {
    return OptionMeta { name: "set_index_type", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Defines the index type to be used for SS-table lookups." };
}

// If cache_index_and_filter_blocks is true and the below is true, then
// filter and index blocks are stored in the cache, but a reference is
// held in the 'table reader' object so the blocks are pinned and only
// evicted from cache when the table reader is freed.
pub fn optMetaSetPinL0FilterAndIndexBlocksInCache(): OptionMeta {
    return OptionMeta { name: "set_pin_l0_filter_and_index_blocks_in_cache", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "If cache_index_and_filter_blocks is true and the below is true, then" };
}

// If cache_index_and_filter_blocks is true and the below is true, then
// the top-level index of partitioned filter and index blocks are stored in
// the cache, but a reference is held in the 'table reader' object so the
// blocks are pinned and only evicted from cache when the table reader is
pub fn optMetaSetPinTopLevelIndexAndFilter(): OptionMeta {
    return OptionMeta { name: "set_pin_top_level_index_and_filter", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "If cache_index_and_filter_blocks is true and the below is true, then" };
}

// Format version, reserved for backward compatibility.
// See full [list](https://github.com/facebook/rocksdb/blob/v8.6.7/include/rocksdb/table.h#L493-L521)
// of the supported versions.
// Default: 5.
pub fn optMetaSetFormatVersion(): OptionMeta {
    return OptionMeta { name: "set_format_version", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Format version, reserved for backward compatibility." };
}

// Number of keys between restart points for delta encoding of keys.
// This parameter can be changed dynamically. Most clients should
// leave this parameter alone. The minimum value allowed is 1. Any smaller
// value will be silently overwritten with 1.
pub fn optMetaSetBlockRestartInterval(): OptionMeta {
    return OptionMeta { name: "set_block_restart_interval", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Number of keys between restart points for delta encoding of keys." };
}

// Same as block_restart_interval but used for the index block.
// If you don't plan to run RocksDB before version 5.16 and you are
// using `index_block_restart_interval` > 1, you should
// probably set the `format_version` to >= 4 as it would reduce the index size.
pub fn optMetaSetIndexBlockRestartInterval(): OptionMeta {
    return OptionMeta { name: "set_index_block_restart_interval", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Same as block_restart_interval but used for the index block." };
}

// Set the data block index type for point lookups:
// `DataBlockIndexType::BinarySearch` to use binary search within the data block.
// `DataBlockIndexType::BinaryAndHash` to use the data block hash index in combination with
// the normal binary search.
pub fn optMetaSetDataBlockIndexType(): OptionMeta {
    return OptionMeta { name: "set_data_block_index_type", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Set the data block index type for point lookups:" };
}

// Set the data block hash index utilization ratio.
// The smaller the utilization ratio, the less hash collisions happen, and so reduce the risk for a
// point lookup to fall back to binary search due to the collisions. A small ratio means faster
// lookup at the price of more space overhead.
pub fn optMetaSetDataBlockHashRatio(): OptionMeta {
    return OptionMeta { name: "set_data_block_hash_ratio", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Set the data block hash index utilization ratio." };
}

// If false, place only prefixes in the filter, not whole keys.
// Defaults to true.
pub fn optMetaSetWholeKeyFiltering(): OptionMeta {
    return OptionMeta { name: "set_whole_key_filtering", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If false, place only prefixes in the filter, not whole keys." };
}

// Use the specified checksum type.
// Newly created table files will be protected with this checksum type.
// Old table files will still be readable, even though they have different checksum type.
pub fn optMetaSetChecksumType(): OptionMeta {
    return OptionMeta { name: "set_checksum_type", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Use the specified checksum type." };
}

// If true, generate Bloom/Ribbon filters that minimize memory internal
// fragmentation.
// See official [wiki](
// https://github.com/facebook/rocksdb/wiki/RocksDB-Bloom-Filter#reducing-internal-fragmentation)
pub fn optMetaSetOptimizeFiltersForMemory(): OptionMeta {
    return OptionMeta { name: "set_optimize_filters_for_memory", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, generate Bloom/Ribbon filters that minimize memory internal" };
}

// Set the top-level index pinning tier.
// Controls when top-level index blocks are pinned in block cache memory.
// This affects memory usage and lookup performance for large databases with
// multiple levels.
pub fn optMetaSetTopLevelIndexPinningTier(): OptionMeta {
    return OptionMeta { name: "set_top_level_index_pinning_tier", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Set the top-level index pinning tier." };
}

// Set the partition pinning tier.
// Controls when partition blocks (used in partitioned indexes and filters)
// are pinned in block cache memory. This affects performance for databases
// using partitioned metadata.
pub fn optMetaSetPartitionPinningTier(): OptionMeta {
    return OptionMeta { name: "set_partition_pinning_tier", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Set the partition pinning tier." };
}

// Set the unpartitioned pinning tier.
// Controls when unpartitioned metadata blocks (index and filter blocks that
// are not partitioned) are pinned in block cache memory.
// Default: `BlockBasedTablePinningTier::Fallback`
pub fn optMetaSetUnpartitionedPinningTier(): OptionMeta {
    return OptionMeta { name: "set_unpartitioned_pinning_tier", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Set the unpartitioned pinning tier." };
}

// Determines the utilization of hash tables. Smaller values
// result in larger hash tables with fewer collisions.
// Default: 0.9
pub fn optMetaSetHashRatio(): OptionMeta {
    return OptionMeta { name: "set_hash_ratio", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Determines the utilization of hash tables. Smaller values" };
}

// A property used by builder to determine the depth to go to
// to search for a path to displace elements in case of
// collision. See Builder.MakeSpaceForKey method. Higher
// values result in more efficient hash tables with fewer
pub fn optMetaSetMaxSearchDepth(): OptionMeta {
    return OptionMeta { name: "set_max_search_depth", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "A property used by builder to determine the depth to go to" };
}

// In case of collision while inserting, the builder
// attempts to insert in the next cuckoo_block_size
// locations before skipping over to the next Cuckoo hash
// function. This makes lookups more cache friendly in case
pub fn optMetaSetCuckooBlockSize(): OptionMeta {
    return OptionMeta { name: "set_cuckoo_block_size", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "In case of collision while inserting, the builder" };
}

// If this option is enabled, user key is treated as uint64_t and its value
// is used as hash value directly. This option changes builder's behavior.
// Reader ignore this option and behave according to what specified in
// table property.
pub fn optMetaSetIdentityAsFirstHash(): OptionMeta {
    return OptionMeta { name: "set_identity_as_first_hash", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If this option is enabled, user key is treated as uint64_t and its value" };
}

// If this option is set to true, module is used during hash calculation.
// This often yields better space efficiency at the cost of performance.
// If this option is set to false, # of entries in table is constrained to
// be power of two, and bit and is used to calculate hash, which is faster in general.
pub fn optMetaSetUseModuleHash(): OptionMeta {
    return OptionMeta { name: "set_use_module_hash", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If this option is set to true, module is used during hash calculation." };
}

// By default, RocksDB uses only one background thread for flush and
// compaction. Calling this function will set it up such that total of
// `total_threads` is used. Good value for `total_threads` is the number of
// cores. You almost definitely want to call this function if your system is
pub fn optMetaIncreaseParallelism(): OptionMeta {
    return OptionMeta { name: "increase_parallelism", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "By default, RocksDB uses only one background thread for flush and" };
}

// Optimize level style compaction.
// Default values for some parameters in `Options` are not optimized for heavy
// workloads and big datasets, which means you might observe write stalls under
// some conditions.
pub fn optMetaOptimizeLevelStyleCompaction(): OptionMeta {
    return OptionMeta { name: "optimize_level_style_compaction", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Optimize level style compaction." };
}

// Optimize universal style compaction.
// Default values for some parameters in `Options` are not optimized for heavy
// workloads and big datasets, which means you might observe write stalls under
// some conditions.
pub fn optMetaOptimizeUniversalStyleCompaction(): OptionMeta {
    return OptionMeta { name: "optimize_universal_style_compaction", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Optimize universal style compaction." };
}

// If true, the database will be created if it is missing.
// Default: `false`
// use rocksdb::Options;
// let mut opts = Options::default();
pub fn optMetaCreateIfMissing(): OptionMeta {
    return OptionMeta { name: "create_if_missing", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, the database will be created if it is missing." };
}

// If true, any column families that didn't exist when opening the database
// will be created.
// Default: `false`
// use rocksdb::Options;
pub fn optMetaCreateMissingColumnFamilies(): OptionMeta {
    return OptionMeta { name: "create_missing_column_families", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, any column families that didn't exist when opening the database" };
}

// Specifies whether an error should be raised if the database already exists.
// Default: false
pub fn optMetaSetErrorIfExists(): OptionMeta {
    return OptionMeta { name: "set_error_if_exists", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Specifies whether an error should be raised if the database already exists." };
}

// Enable/disable paranoid checks.
// If true, the implementation will do aggressive checking of the
// data it is processing and will stop early if it detects any
// errors. This may have unforeseen ramifications: for example, a
pub fn optMetaSetParanoidChecks(): OptionMeta {
    return OptionMeta { name: "set_paranoid_checks", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Enable/disable paranoid checks." };
}

// A list of paths where SST files can be put into, with its target size.
// Newer data is placed into paths specified earlier in the vector while
// older data gradually moves to paths specified later in the vector.
// For example, you have a flash device with 10GB allocated for the DB,
pub fn optMetaSetDbPaths(): OptionMeta {
    return OptionMeta { name: "set_db_paths", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "A list of paths where SST files can be put into, with its target size." };
}

// A list of paths where SST files for this column family can be put
// into, with its target size. Similar to `set_db_paths`, newer data is
// placed into paths specified earlier in the vector while older data
// gradually moves to paths specified later in the vector.
pub fn optMetaSetCfPaths(): OptionMeta {
    return OptionMeta { name: "set_cf_paths", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "A list of paths where SST files for this column family can be put" };
}

// Use the specified object to interact with the environment,
// e.g. to read/write files, schedule background work, etc. In the near
// future, support for doing storage operations such as read/write files
// through env will be deprecated in favor of file_system.
pub fn optMetaSetEnv(): OptionMeta {
    return OptionMeta { name: "set_env", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Use the specified object to interact with the environment," };
}

// Sets the compression algorithm that will be used for compressing blocks.
// Default: `DBCompressionType::Snappy` (`DBCompressionType::None` if
// snappy feature is not enabled).
// use rocksdb::{Options, DBCompressionType};
pub fn optMetaSetCompressionType(): OptionMeta {
    return OptionMeta { name: "set_compression_type", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets the compression algorithm that will be used for compressing blocks." };
}

// Number of threads for parallel compression.
// Parallel compression is enabled only if threads > 1.
// THE FEATURE IS STILL EXPERIMENTAL
// See [code](https://github.com/facebook/rocksdb/blob/v8.6.7/include/rocksdb/advanced_options.h#L116-L127)
pub fn optMetaSetCompressionOptionsParallelThreads(): OptionMeta {
    return OptionMeta { name: "set_compression_options_parallel_threads", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Number of threads for parallel compression." };
}

// Sets the compression algorithm that will be used for compressing WAL.
// At present, only ZSTD compression is supported!
// Default: `DBCompressionType::None`
// use rocksdb::{Options, DBCompressionType};
pub fn optMetaSetWalCompressionType(): OptionMeta {
    return OptionMeta { name: "set_wal_compression_type", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Sets the compression algorithm that will be used for compressing WAL." };
}

// Sets the bottom-most compression algorithm that will be used for
// compressing blocks at the bottom-most level.
// Note that to actually enable bottom-most compression configuration after
// setting the compression type, it needs to be enabled by calling
pub fn optMetaSetBottommostCompressionType(): OptionMeta {
    return OptionMeta { name: "set_bottommost_compression_type", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets the bottom-most compression algorithm that will be used for" };
}

// Different levels can have different compression policies. There
// are cases where most lower levels would like to use quick compression
// algorithms while the higher levels (which have more data) use
// compression algorithms that have better compression but could
pub fn optMetaSetCompressionPerLevel(): OptionMeta {
    return OptionMeta { name: "set_compression_per_level", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Different levels can have different compression policies. There" };
}

// Sets various compression options
// zlib-specific options, see [zlib's manual](https://www.zlib.net/manual.html)
// Compression 'level' applicable to zstd, zlib, LZ4, and LZ4HC.
// T the meaning of each value depends
pub fn optMetaSetCompressionOptions(): OptionMeta {
    return OptionMeta { name: "set_compression_options", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets various compression options" };
}

// Sets compression options for blocks at the bottom-most level.  Meaning
// of all settings is the same as in [`set_compression_options`](#method.set_compression_options) method but
// affect only the bottom-most compression which is set using
// [`set_bottommost_compression_type`](#method.set_bottommost_compression_type) method.
pub fn optMetaSetBottommostCompressionOptions(): OptionMeta {
    return OptionMeta { name: "set_bottommost_compression_options", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets compression options for blocks at the bottom-most level.  Meaning" };
}

// Sets maximum size of training data passed to zstd's dictionary trainer. Using zstd's
// dictionary trainer can achieve even better compression ratio improvements than using
// `max_dict_bytes` alone.
// The training data will be used to generate a dictionary of max_dict_bytes.
pub fn optMetaSetZstdMaxTrainBytes(): OptionMeta {
    return OptionMeta { name: "set_zstd_max_train_bytes", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets maximum size of training data passed to zstd's dictionary trainer. Using zstd's" };
}

// Sets maximum size of training data passed to zstd's dictionary trainer
// when compressing the bottom-most level. Using zstd's dictionary trainer
// can achieve even better compression ratio improvements than using
// `max_dict_bytes` alone.
pub fn optMetaSetBottommostZstdMaxTrainBytes(): OptionMeta {
    return OptionMeta { name: "set_bottommost_zstd_max_train_bytes", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets maximum size of training data passed to zstd's dictionary trainer" };
}

// If non-zero, we perform bigger reads when doing compaction. If you're
// running RocksDB on spinning disks, you should set this to at least 2MB.
// That way RocksDB's compaction is doing sequential instead of random reads.
// Default: 2 * 1024 * 1024 (2 MB)
pub fn optMetaSetCompactionReadaheadSize(): OptionMeta {
    return OptionMeta { name: "set_compaction_readahead_size", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "If non-zero, we perform bigger reads when doing compaction. If you're" };
}

// Allow RocksDB to pick dynamic base of bytes for levels.
// With this feature turned on, RocksDB will automatically adjust max bytes for each level.
// The goal of this feature is to have lower bound on size amplification.
// Default: false.
pub fn optMetaSetLevelCompactionDynamicLevelBytes(): OptionMeta {
    return OptionMeta { name: "set_level_compaction_dynamic_level_bytes", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Allow RocksDB to pick dynamic base of bytes for levels." };
}

// This option has different meanings for different compaction styles:
// Leveled: files older than `periodic_compaction_seconds` will be picked up
// for compaction and will be re-written to the same level as they were
// before.
pub fn optMetaSetPeriodicCompactionSeconds(): OptionMeta {
    return OptionMeta { name: "set_periodic_compaction_seconds", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "This option has different meanings for different compaction styles:" };
}

// Sets the comparator used to define the order of keys in the table.
// Default: a comparator that uses lexicographic byte-wise ordering
// The client must ensure that the comparator supplied here has the same
// name and orders keys *exactly* the same as the comparator provided to
pub fn optMetaSetComparator(): OptionMeta {
    return OptionMeta { name: "set_comparator", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the comparator used to define the order of keys in the table." };
}

// Sets the comparator that are timestamp-aware, used to define the order of keys in the table,
// taking timestamp into consideration.
// Find more information on timestamp-aware comparator on [here](https://github.com/facebook/rocksdb/wiki/User-defined-Timestamp)
// The client must ensure that the comparator supplied here has the same
pub fn optMetaSetComparatorWithTs(): OptionMeta {
    return OptionMeta { name: "set_comparator_with_ts", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the comparator that are timestamp-aware, used to define the order of keys in the table," };
}

// Sets the optimize_filters_for_hits flag
// Default: `false`
// use rocksdb::Options;
// let mut opts = Options::default();
pub fn optMetaSetOptimizeFiltersForHits(): OptionMeta {
    return OptionMeta { name: "set_optimize_filters_for_hits", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the optimize_filters_for_hits flag" };
}

// Sets the periodicity when obsolete files get deleted.
// The files that get out of scope by compaction
// process will still get automatically delete on every compaction,
// regardless of this setting.
pub fn optMetaSetDeleteObsoleteFilesPeriodMicros(): OptionMeta {
    return OptionMeta { name: "set_delete_obsolete_files_period_micros", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the periodicity when obsolete files get deleted." };
}

// Prepare the DB for bulk loading.
// All data will be in level 0 without any automatic compaction.
// It's recommended to manually call CompactRange(NULL, NULL) before reading
// from the database, because otherwise the read can be very slow.
pub fn optMetaPrepareForBulkLoad(): OptionMeta {
    return OptionMeta { name: "prepare_for_bulk_load", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Prepare the DB for bulk loading." };
}

// Sets the number of open files that can be used by the DB. You may need to
// increase this if your database has a large working set. Value `-1` means
// files opened are always kept open. You can estimate number of files based
// on target_file_size_base and target_file_size_multiplier for level-based
pub fn optMetaSetMaxOpenFiles(): OptionMeta {
    return OptionMeta { name: "set_max_open_files", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the number of open files that can be used by the DB. You may need to" };
}

// If max_open_files is -1, DB will open all files on DB::Open(). You can
// use this option to increase the number of threads used to open the files.
// Default: 16
pub fn optMetaSetMaxFileOpeningThreads(): OptionMeta {
    return OptionMeta { name: "set_max_file_opening_threads", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "If max_open_files is -1, DB will open all files on DB::Open(). You can" };
}

// By default, writes to stable storage use fdatasync (on platforms
// where this function is available). If this option is true,
// fsync is used instead.
// fsync and fdatasync are equally safe for our purposes and fdatasync is
pub fn optMetaSetUseFsync(): OptionMeta {
    return OptionMeta { name: "set_use_fsync", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "By default, writes to stable storage use fdatasync (on platforms" };
}

// Returns the value of the `use_fsync` option.
pub fn optMetaGetUseFsync(): OptionMeta {
    return OptionMeta { name: "get_use_fsync", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Returns the value of the `use_fsync` option." };
}

// Specifies the log level.
// Consider the `LogLevel` enum for a list of possible levels.
// Default: Info
// use rocksdb::{Options, LogLevel};
pub fn optMetaSetLogLevel(): OptionMeta {
    return OptionMeta { name: "set_log_level", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Specifies the log level." };
}

// Allows OS to incrementally sync files to disk while they are being
// written, asynchronously, in the background. This operation can be used
// to smooth out write I/Os over time. Users shouldn't rely on it for
// persistency guarantee.
pub fn optMetaSetBytesPerSync(): OptionMeta {
    return OptionMeta { name: "set_bytes_per_sync", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Allows OS to incrementally sync files to disk while they are being" };
}

// Same as bytes_per_sync, but applies to WAL files.
// Default: 0, turned off
// Dynamically changeable through SetDBOptions() API.
pub fn optMetaSetWalBytesPerSync(): OptionMeta {
    return OptionMeta { name: "set_wal_bytes_per_sync", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Same as bytes_per_sync, but applies to WAL files." };
}

// Sets the maximum buffer size that is used by WritableFileWriter.
// On Windows, we need to maintain an aligned buffer for writes.
// We allow the buffer to grow until it's size hits the limit in buffered
// IO and fix the buffer size when using direct IO to ensure alignment of
pub fn optMetaSetWritableFileMaxBufferSize(): OptionMeta {
    return OptionMeta { name: "set_writable_file_max_buffer_size", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the maximum buffer size that is used by WritableFileWriter." };
}

// If true, allow multi-writers to update mem tables in parallel.
// Only some memtable_factory-s support concurrent writes; currently it
// is implemented only for SkipListFactory.  Concurrent memtable writes
// are not compatible with inplace_update_support or filter_deletes.
pub fn optMetaSetAllowConcurrentMemtableWrite(): OptionMeta {
    return OptionMeta { name: "set_allow_concurrent_memtable_write", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "If true, allow multi-writers to update mem tables in parallel." };
}

// If true, threads synchronizing with the write batch group leader will wait for up to
// write_thread_max_yield_usec before blocking on a mutex. This can substantially improve
// throughput for concurrent workloads, regardless of whether allow_concurrent_memtable_write
// is enabled.
pub fn optMetaSetEnableWriteThreadAdaptiveYield(): OptionMeta {
    return OptionMeta { name: "set_enable_write_thread_adaptive_yield", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "If true, threads synchronizing with the write batch group leader will wait for up to" };
}

// Specifies whether an iteration->Next() sequentially skips over keys with the same user-key or not.
// This number specifies the number of keys (with the same userkey)
// that will be sequentially skipped before a reseek is issued.
// Default: 8
pub fn optMetaSetMaxSequentialSkipInIterations(): OptionMeta {
    return OptionMeta { name: "set_max_sequential_skip_in_iterations", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Specifies whether an iteration->Next() sequentially skips over keys with the same user-key or not." };
}

// Enable direct I/O mode for reading
// they may or may not improve performance depending on the use case
// Files will be opened in 'direct I/O' mode
// which means that data read from the disk will not be cached or
pub fn optMetaSetUseDirectReads(): OptionMeta {
    return OptionMeta { name: "set_use_direct_reads", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Enable direct I/O mode for reading" };
}

// Enable direct I/O mode for flush and compaction
// Files will be opened in 'direct I/O' mode
// which means that data written to the disk will not be cached or
// buffered. The hardware buffer of the devices may however still
pub fn optMetaSetUseDirectIoForFlushAndCompaction(): OptionMeta {
    return OptionMeta { name: "set_use_direct_io_for_flush_and_compaction", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Enable direct I/O mode for flush and compaction" };
}

// Enable/disable child process inherit open files.
// Default: true
pub fn optMetaSetIsFdCloseOnExec(): OptionMeta {
    return OptionMeta { name: "set_is_fd_close_on_exec", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Enable/disable child process inherit open files." };
}

// Sets the number of shards used for table cache.
// Default: `6`
// use rocksdb::Options;
// let mut opts = Options::default();
pub fn optMetaSetTableCacheNumShardBits(): OptionMeta {
    return OptionMeta { name: "set_table_cache_num_shard_bits", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Sets the number of shards used for table cache." };
}

// By default target_file_size_multiplier is 1, which means
// by default files in different levels will have similar size.
// Dynamically changeable through SetOptions() API
pub fn optMetaSetTargetFileSizeMultiplier(): OptionMeta {
    return OptionMeta { name: "set_target_file_size_multiplier", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "By default target_file_size_multiplier is 1, which means" };
}

// Sets the minimum number of write buffers that will be merged
// before writing to storage.  If set to `1`, then
// all write buffers are flushed to L0 as individual files and this increases
// read amplification because a get request has to check in all of these
pub fn optMetaSetMinWriteBufferNumber(): OptionMeta {
    return OptionMeta { name: "set_min_write_buffer_number", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Sets the minimum number of write buffers that will be merged" };
}

// Sets the maximum number of write buffers that are built up in memory.
// The default and the minimum number is 2, so that when 1 write buffer
// is being flushed to storage, new writes can continue to the other
// write buffer.
pub fn optMetaSetMaxWriteBufferNumber(): OptionMeta {
    return OptionMeta { name: "set_max_write_buffer_number", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Sets the maximum number of write buffers that are built up in memory." };
}

// Sets the amount of data to build up in memory (backed by an unsorted log
// on disk) before converting to a sorted on-disk file.
// Larger values increase performance, especially during bulk loads.
// Up to max_write_buffer_number write buffers may be held in memory
pub fn optMetaSetWriteBufferSize(): OptionMeta {
    return OptionMeta { name: "set_write_buffer_size", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Sets the amount of data to build up in memory (backed by an unsorted log" };
}

// Amount of data to build up in memtables across all column
// families before writing to disk.
// This is distinct from write_buffer_size, which enforces a limit
// for a single memtable.
pub fn optMetaSetDbWriteBufferSize(): OptionMeta {
    return OptionMeta { name: "set_db_write_buffer_size", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Amount of data to build up in memtables across all column" };
}

// Control maximum total data size for a level.
// max_bytes_for_level_base is the max total for level-1.
// Maximum number of bytes for level L can be calculated as
// (max_bytes_for_level_base) * (max_bytes_for_level_multiplier ^ (L-1))
pub fn optMetaSetMaxBytesForLevelBase(): OptionMeta {
    return OptionMeta { name: "set_max_bytes_for_level_base", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Control maximum total data size for a level." };
}

// Default: `10`
// use rocksdb::Options;
// let mut opts = Options::default();
// opts.set_max_bytes_for_level_multiplier(4.0);
pub fn optMetaSetMaxBytesForLevelMultiplier(): OptionMeta {
    return OptionMeta { name: "set_max_bytes_for_level_multiplier", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Default: `10`" };
}

// The manifest file is rolled over on reaching this limit.
// The older manifest file be deleted.
// The default value is MAX_INT so that roll-over does not take place.
// use rocksdb::Options;
pub fn optMetaSetMaxManifestFileSize(): OptionMeta {
    return OptionMeta { name: "set_max_manifest_file_size", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "The manifest file is rolled over on reaching this limit." };
}

// Sets the target file size for compaction.
// target_file_size_base is per-file size for level-1.
// Target file size for level L can be calculated by
// target_file_size_base * (target_file_size_multiplier ^ (L-1))
pub fn optMetaSetTargetFileSizeBase(): OptionMeta {
    return OptionMeta { name: "set_target_file_size_base", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the target file size for compaction." };
}

// Sets the minimum number of write buffers that will be merged together
// before writing to storage.  If set to `1`, then
// all write buffers are flushed to L0 as individual files and this increases
// read amplification because a get request has to check in all of these
pub fn optMetaSetMinWriteBufferNumberToMerge(): OptionMeta {
    return OptionMeta { name: "set_min_write_buffer_number_to_merge", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Sets the minimum number of write buffers that will be merged together" };
}

// Sets the number of files to trigger level-0 compaction. A value < `0` means that
// level-0 compaction will not be triggered by number of files at all.
// Default: `4`
// Dynamically changeable through SetOptions() API
pub fn optMetaSetLevelZeroFileNumCompactionTrigger(): OptionMeta {
    return OptionMeta { name: "set_level_zero_file_num_compaction_trigger", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the number of files to trigger level-0 compaction. A value < `0` means that" };
}

// Sets the compaction priority. When multiple files are picked for compaction from a level,
// this option determines which files to pick first.
// Default: `CompactionPri::ByCompensatedSize`
// Dynamically changeable through SetOptions() API
pub fn optMetaSetCompactionPri(): OptionMeta {
    return OptionMeta { name: "set_compaction_pri", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the compaction priority. When multiple files are picked for compaction from a level," };
}

// Sets the soft limit on number of level-0 files. We start slowing down writes at this
// point. A value < `0` means that no writing slowdown will be triggered by
// number of files in level-0.
// Default: `20`
pub fn optMetaSetLevelZeroSlowdownWritesTrigger(): OptionMeta {
    return OptionMeta { name: "set_level_zero_slowdown_writes_trigger", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the soft limit on number of level-0 files. We start slowing down writes at this" };
}

// Sets the maximum number of level-0 files.  We stop writes at this point.
// Default: `24`
// Dynamically changeable through SetOptions() API
// use rocksdb::Options;
pub fn optMetaSetLevelZeroStopWritesTrigger(): OptionMeta {
    return OptionMeta { name: "set_level_zero_stop_writes_trigger", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the maximum number of level-0 files.  We stop writes at this point." };
}

// Sets the compaction style.
// Default: DBCompactionStyle::Level
// use rocksdb::{Options, DBCompactionStyle};
// let mut opts = Options::default();
pub fn optMetaSetCompactionStyle(): OptionMeta {
    return OptionMeta { name: "set_compaction_style", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the compaction style." };
}

// Sets the options needed to support Universal Style compactions.
pub fn optMetaSetUniversalCompactionOptions(): OptionMeta {
    return OptionMeta { name: "set_universal_compaction_options", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the options needed to support Universal Style compactions." };
}

// Sets the options for FIFO compaction style.
pub fn optMetaSetFifoCompactionOptions(): OptionMeta {
    return OptionMeta { name: "set_fifo_compaction_options", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the options for FIFO compaction style." };
}

// Sets unordered_write to true trades higher write throughput with
// relaxing the immutability guarantee of snapshots. This violates the
// repeatability one expects from ::Get from a snapshot, as well as
// ::MultiGet and Iterator's consistent-point-in-time view property.
pub fn optMetaSetUnorderedWrite(): OptionMeta {
    return OptionMeta { name: "set_unordered_write", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets unordered_write to true trades higher write throughput with" };
}

// Sets maximum number of threads that will
// concurrently perform a compaction job by breaking it into multiple,
// smaller ones that are run simultaneously.
// Default: 1 (i.e. no subcompactions)
pub fn optMetaSetMaxSubcompactions(): OptionMeta {
    return OptionMeta { name: "set_max_subcompactions", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets maximum number of threads that will" };
}

// Sets maximum number of concurrent background jobs
// (compactions and flushes).
// Default: 2
// Dynamically changeable through SetDBOptions() API.
pub fn optMetaSetMaxBackgroundJobs(): OptionMeta {
    return OptionMeta { name: "set_max_background_jobs", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets maximum number of concurrent background jobs" };
}

// Disables automatic compactions. Manual compactions can still
// be issued on this column family
// Default: `false`
// Dynamically changeable through SetOptions() API
pub fn optMetaSetDisableAutoCompactions(): OptionMeta {
    return OptionMeta { name: "set_disable_auto_compactions", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Disables automatic compactions. Manual compactions can still" };
}

// SetMemtableHugePageSize sets the page size for huge page for
// arena used by the memtable.
// If <=0, it won't allocate from huge page but from malloc.
// Users are responsible to reserve huge pages for it to be allocated. For
pub fn optMetaSetMemtableHugePageSize(): OptionMeta {
    return OptionMeta { name: "set_memtable_huge_page_size", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "SetMemtableHugePageSize sets the page size for huge page for" };
}

// Sets the maximum number of successive merge operations on a key in the memtable.
// When a merge operation is added to the memtable and the maximum number of
// successive merges is reached, the value of the key will be calculated and
// inserted into the memtable instead of the merge operation. This will
pub fn optMetaSetMaxSuccessiveMerges(): OptionMeta {
    return OptionMeta { name: "set_max_successive_merges", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the maximum number of successive merge operations on a key in the memtable." };
}

// Control locality of bloom filter probes to improve cache miss rate.
// This option only applies to memtable prefix bloom and plaintable
// prefix bloom. It essentially limits the max number of cache lines each
// bloom filter check can touch.
pub fn optMetaSetBloomLocality(): OptionMeta {
    return OptionMeta { name: "set_bloom_locality", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Control locality of bloom filter probes to improve cache miss rate." };
}

// Enable/disable thread-safe inplace updates.
// Requires updates if
// * key exists in current memtable
// * new sizeof(new_value) <= sizeof(old_value)
pub fn optMetaSetInplaceUpdateSupport(): OptionMeta {
    return OptionMeta { name: "set_inplace_update_support", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Enable/disable thread-safe inplace updates." };
}

// Sets the number of locks used for inplace update.
// Default: 10000 when inplace_update_support = true, otherwise 0.
pub fn optMetaSetInplaceUpdateLocks(): OptionMeta {
    return OptionMeta { name: "set_inplace_update_locks", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the number of locks used for inplace update." };
}

// Different max-size multipliers for different levels.
// These are multiplied by max_bytes_for_level_multiplier to arrive
// at the max-size of each level.
// Default: 1
pub fn optMetaSetMaxBytesForLevelMultiplierAdditional(): OptionMeta {
    return OptionMeta { name: "set_max_bytes_for_level_multiplier_additional", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Different max-size multipliers for different levels." };
}

// The total maximum size(bytes) of write buffers to maintain in memory
// including copies of buffers that have already been flushed. This parameter
// only affects trimming of flushed buffers and does not affect flushing.
// This controls the maximum amount of write history that will be available
pub fn optMetaSetMaxWriteBufferSizeToMaintain(): OptionMeta {
    return OptionMeta { name: "set_max_write_buffer_size_to_maintain", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "The total maximum size(bytes) of write buffers to maintain in memory" };
}

// By default, a single write thread queue is maintained. The thread gets
// to the head of the queue becomes write batch group leader and responsible
// for writing to WAL and memtable for the batch group.
// If enable_pipelined_write is true, separate write thread queue is
pub fn optMetaSetEnablePipelinedWrite(): OptionMeta {
    return OptionMeta { name: "set_enable_pipelined_write", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "By default, a single write thread queue is maintained. The thread gets" };
}

// Defines the underlying memtable implementation.
// See official [wiki](https://github.com/facebook/rocksdb/wiki/MemTable) for more information.
// Defaults to using a skiplist.
// use rocksdb::{Options, MemtableFactory};
pub fn optMetaSetMemtableFactory(): OptionMeta {
    return OptionMeta { name: "set_memtable_factory", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Defines the underlying memtable implementation." };
}

// Sets the table factory to a CuckooTableFactory (the default table
// factory is a block-based table factory that provides a default
// implementation of TableBuilder and TableReader with default
// BlockBasedTableOptions).
pub fn optMetaSetCuckooTableFactory(): OptionMeta {
    return OptionMeta { name: "set_cuckoo_table_factory", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the table factory to a CuckooTableFactory (the default table" };
}

// Sets the factory as plain table.
// See official [wiki](https://github.com/facebook/rocksdb/wiki/PlainTable-Format) for more
// information.
// use rocksdb::{KeyEncodingType, Options, PlainTableFactoryOptions};
pub fn optMetaSetPlainTableFactory(): OptionMeta {
    return OptionMeta { name: "set_plain_table_factory", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the factory as plain table." };
}

// Sets the start level to use compression.
pub fn optMetaSetMinLevelToCompress(): OptionMeta {
    return OptionMeta { name: "set_min_level_to_compress", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets the start level to use compression." };
}

// Measure IO stats in compactions and flushes, if `true`.
// Default: `false`
// use rocksdb::Options;
// let mut opts = Options::default();
pub fn optMetaSetReportBgIoStats(): OptionMeta {
    return OptionMeta { name: "set_report_bg_io_stats", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "Measure IO stats in compactions and flushes, if `true`." };
}

// Once write-ahead logs exceed this size, we will start forcing the flush of
// column families whose memtables are backed by the oldest live WAL file
// (i.e. the ones that are causing all the space amplification).
// Default: `0`
pub fn optMetaSetMaxTotalWalSize(): OptionMeta {
    return OptionMeta { name: "set_max_total_wal_size", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Once write-ahead logs exceed this size, we will start forcing the flush of" };
}

// Recovery mode to control the consistency while replaying WAL.
// Default: DBRecoveryMode::PointInTime
// use rocksdb::{Options, DBRecoveryMode};
// let mut opts = Options::default();
pub fn optMetaSetWalRecoveryMode(): OptionMeta {
    return OptionMeta { name: "set_wal_recovery_mode", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Recovery mode to control the consistency while replaying WAL." };
}

// Enables recording RocksDB statistics.
// The statistics in this Options object are shared between all DB instances.
// See [`get_statistics`](Self::get_statistics), [`get_ticker_count`](Self::get_ticker_count),
// and [`get_histogram_data`](Self::get_histogram_data).
pub fn optMetaEnableStatistics(): OptionMeta {
    return OptionMeta { name: "enable_statistics", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Enables recording RocksDB statistics." };
}

// Returns a string containing RocksDB statistics if enabled using
// [`enable_statistics`](Self::enable_statistics).
pub fn optMetaGetStatistics(): OptionMeta {
    return OptionMeta { name: "get_statistics", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Returns a string containing RocksDB statistics if enabled using" };
}

// StatsLevel can be used to reduce statistics overhead by skipping certain
// types of stats in the stats collection process.
// Only takes effect if stats are enabled first using
// [`enable_statistics`](Self::enable_statistics).
pub fn optMetaSetStatisticsLevel(): OptionMeta {
    return OptionMeta { name: "set_statistics_level", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "StatsLevel can be used to reduce statistics overhead by skipping certain" };
}

// Returns a counter if statistics are enabled using
// [`enable_statistics`](Self::enable_statistics).
pub fn optMetaGetTickerCount(): OptionMeta {
    return OptionMeta { name: "get_ticker_count", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Returns a counter if statistics are enabled using" };
}

// Returns a histogram if statistics are enabled using
// [`enable_statistics`](Self::enable_statistics).
pub fn optMetaGetHistogramData(): OptionMeta {
    return OptionMeta { name: "get_histogram_data", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Returns a histogram if statistics are enabled using" };
}

// If not zero, dump `rocksdb.stats` to LOG every `stats_dump_period_sec`.
// Default: `600` (10 mins)
// use rocksdb::Options;
// let mut opts = Options::default();
pub fn optMetaSetStatsDumpPeriodSec(): OptionMeta {
    return OptionMeta { name: "set_stats_dump_period_sec", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "If not zero, dump `rocksdb.stats` to LOG every `stats_dump_period_sec`." };
}

// If not zero, dump rocksdb.stats to RocksDB to LOG every `stats_persist_period_sec`.
// Default: `600` (10 mins)
// use rocksdb::Options;
// let mut opts = Options::default();
pub fn optMetaSetStatsPersistPeriodSec(): OptionMeta {
    return OptionMeta { name: "set_stats_persist_period_sec", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "If not zero, dump rocksdb.stats to RocksDB to LOG every `stats_persist_period_sec`." };
}

// When set to true, reading SST files will opt out of the filesystem's
// readahead. Setting this to false may improve sequential iteration
// performance.
// Default: `true`
pub fn optMetaSetAdviseRandomOnOpen(): OptionMeta {
    return OptionMeta { name: "set_advise_random_on_open", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "When set to true, reading SST files will opt out of the filesystem's" };
}

// Enable/disable adaptive mutex, which spins in the user space before resorting to kernel.
// This could reduce context switch when the mutex is not
// heavily contended. However, if the mutex is hot, we could end up
// wasting spin time.
pub fn optMetaSetUseAdaptiveMutex(): OptionMeta {
    return OptionMeta { name: "set_use_adaptive_mutex", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Enable/disable adaptive mutex, which spins in the user space before resorting to kernel." };
}

// Sets the number of levels for this database.
pub fn optMetaSetNumLevels(): OptionMeta {
    return OptionMeta { name: "set_num_levels", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the number of levels for this database." };
}

// When a `prefix_extractor` is defined through `opts.set_prefix_extractor` this
// creates a prefix bloom filter for each memtable with the size of
// `write_buffer_size * memtable_prefix_bloom_ratio` (capped at 0.25).
// Default: `0`
pub fn optMetaSetMemtablePrefixBloomRatio(): OptionMeta {
    return OptionMeta { name: "set_memtable_prefix_bloom_ratio", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "When a `prefix_extractor` is defined through `opts.set_prefix_extractor` this" };
}

// Sets the maximum number of bytes in all compacted files.
// We try to limit number of bytes in one compaction to be lower than this
// threshold. But it's not guaranteed.
// Value 0 will be sanitized.
pub fn optMetaSetMaxCompactionBytes(): OptionMeta {
    return OptionMeta { name: "set_max_compaction_bytes", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the maximum number of bytes in all compacted files." };
}

// Sets the WAL ttl in seconds.
// The following two options affect how archived logs will be deleted.
// 1. If both set to 0, logs will be deleted asap and will not get into
// the archive.
pub fn optMetaSetWalTtlSeconds(): OptionMeta {
    return OptionMeta { name: "set_wal_ttl_seconds", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Sets the WAL ttl in seconds." };
}

// Sets the WAL size limit in MB.
// If total size of WAL files is greater then wal_size_limit_mb,
// they will be deleted starting with the earliest until size_limit is met.
// Default: 0
pub fn optMetaSetWalSizeLimitMb(): OptionMeta {
    return OptionMeta { name: "set_wal_size_limit_mb", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Sets the WAL size limit in MB." };
}

// Sets the number of bytes to preallocate (via fallocate) the manifest files.
// Default is 4MB, which is reasonable to reduce random IO
// as well as prevent overallocation for mounts that preallocate
// large amounts of data (such as xfs's allocsize option).
pub fn optMetaSetManifestPreallocationSize(): OptionMeta {
    return OptionMeta { name: "set_manifest_preallocation_size", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the number of bytes to preallocate (via fallocate) the manifest files." };
}

// If true, then DB::Open() will not update the statistics used to optimize
// compaction decision by loading table properties from many files.
// Turning off this feature will improve DBOpen time especially in disk environment.
// Default: false
pub fn optMetaSetSkipStatsUpdateOnDbOpen(): OptionMeta {
    return OptionMeta { name: "set_skip_stats_update_on_db_open", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "If true, then DB::Open() will not update the statistics used to optimize" };
}

// Specify the maximal number of info log files to be kept.
// Default: 1000
// use rocksdb::Options;
// let mut options = Options::default();
pub fn optMetaSetKeepLogFileNum(): OptionMeta {
    return OptionMeta { name: "set_keep_log_file_num", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Specify the maximal number of info log files to be kept." };
}

// Allow the OS to mmap file for writing.
// Default: false
// use rocksdb::Options;
// let mut options = Options::default();
pub fn optMetaSetAllowMmapWrites(): OptionMeta {
    return OptionMeta { name: "set_allow_mmap_writes", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Allow the OS to mmap file for writing." };
}

// Allow the OS to mmap file for reading sst tables.
// Default: false
// use rocksdb::Options;
// let mut options = Options::default();
pub fn optMetaSetAllowMmapReads(): OptionMeta {
    return OptionMeta { name: "set_allow_mmap_reads", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Allow the OS to mmap file for reading sst tables." };
}

// If enabled, WAL is not flushed automatically after each write. Instead it
// relies on manual invocation of `DB::flush_wal()` to write the WAL buffer
// to its file.
// Default: false
pub fn optMetaSetManualWalFlush(): OptionMeta {
    return OptionMeta { name: "set_manual_wal_flush", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "If enabled, WAL is not flushed automatically after each write. Instead it" };
}

// Guarantee that all column families are flushed together atomically.
// This option applies to both manual flushes (`db.flush()`) and automatic
// background flushes caused when memtables are filled.
// Note that this is only useful when the WAL is disabled. When using the
pub fn optMetaSetAtomicFlush(): OptionMeta {
    return OptionMeta { name: "set_atomic_flush", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Guarantee that all column families are flushed together atomically." };
}

// Sets global cache for table-level rows.
// Default: null (disabled)
// Not supported in ROCKSDB_LITE mode!
pub fn optMetaSetRowCache(): OptionMeta {
    return OptionMeta { name: "set_row_cache", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Sets global cache for table-level rows." };
}

// Use to control write rate of flush and compaction. Flush has higher
// priority than compaction.
// If rate limiter is enabled, bytes_per_sync is set to 1MB by default.
// Default: disable
pub fn optMetaSetRatelimiter(): OptionMeta {
    return OptionMeta { name: "set_ratelimiter", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "Use to control write rate of flush and compaction. Flush has higher" };
}

// Use to control write rate of flush and compaction. Flush has higher
// priority than compaction.
// If rate limiter is enabled, bytes_per_sync is set to 1MB by default.
// Default: disable
pub fn optMetaSetAutoTunedRatelimiter(): OptionMeta {
    return OptionMeta { name: "set_auto_tuned_ratelimiter", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "Use to control write rate of flush and compaction. Flush has higher" };
}

// Sets the maximal size of the info log file.
// If the log file is larger than `max_log_file_size`, a new info log file
// will be created. If `max_log_file_size` is equal to zero, all logs will
// be written to one log file.
pub fn optMetaSetMaxLogFileSize(): OptionMeta {
    return OptionMeta { name: "set_max_log_file_size", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Sets the maximal size of the info log file." };
}

// Sets the time for the info log file to roll (in seconds).
// If specified with non-zero value, log file will be rolled
// if it has been active longer than `log_file_time_to_roll`.
// Default: 0 (disabled)
pub fn optMetaSetLogFileTimeToRoll(): OptionMeta {
    return OptionMeta { name: "set_log_file_time_to_roll", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Sets the time for the info log file to roll (in seconds)." };
}

// Controls the recycling of log files.
// If non-zero, previously written log files will be reused for new logs,
// overwriting the old data. The value indicates how many such files we will
// keep around at any point in time for later use. This is more efficient
pub fn optMetaSetRecycleLogFileNum(): OptionMeta {
    return OptionMeta { name: "set_recycle_log_file_num", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Controls the recycling of log files." };
}

// Sets the threshold at which all writes will be slowed down to at least delayed_write_rate if estimated
// bytes needed to be compaction exceed this threshold.
// Default: 64GB
pub fn optMetaSetSoftPendingCompactionBytesLimit(): OptionMeta {
    return OptionMeta { name: "set_soft_pending_compaction_bytes_limit", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the threshold at which all writes will be slowed down to at least delayed_write_rate if estimated" };
}

// Sets the bytes threshold at which all writes are stopped if estimated bytes needed to be compaction exceed
// this threshold.
// Default: 256GB
pub fn optMetaSetHardPendingCompactionBytesLimit(): OptionMeta {
    return OptionMeta { name: "set_hard_pending_compaction_bytes_limit", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets the bytes threshold at which all writes are stopped if estimated bytes needed to be compaction exceed" };
}

// Sets the size of one block in arena memory allocation.
// If <= 0, a proper value is automatically calculated (usually 1/10 of
// writer_buffer_size).
// Default: 0
pub fn optMetaSetArenaBlockSize(): OptionMeta {
    return OptionMeta { name: "set_arena_block_size", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Sets the size of one block in arena memory allocation." };
}

// If true, then print malloc stats together with rocksdb.stats when printing to LOG.
// Default: false
pub fn optMetaSetDumpMallocStats(): OptionMeta {
    return OptionMeta { name: "set_dump_malloc_stats", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "If true, then print malloc stats together with rocksdb.stats when printing to LOG." };
}

// Activates the experimental Mempurge memtable garbage collection feature.
// See the upstream RocksDB option documentation:
// <https://github.com/facebook/rocksdb/blob/v10.7.5/include/rocksdb/advanced_options.h#L259-L274>
// At every flush, RocksDB estimates the useful payload ratio of the memtable
pub fn optMetaSetExperimentalMempurgeThreshold(): OptionMeta {
    return OptionMeta { name: "set_experimental_mempurge_threshold", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Activates the experimental Mempurge memtable garbage collection feature." };
}

// Enable whole key bloom filter in memtable. Note this will only take effect
// if memtable_prefix_bloom_size_ratio is not 0. Enabling whole key filtering
// can potentially reduce CPU usage for point-look-ups.
// Default: false (disable)
pub fn optMetaSetMemtableWholeKeyFiltering(): OptionMeta {
    return OptionMeta { name: "set_memtable_whole_key_filtering", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "Enable whole key bloom filter in memtable. Note this will only take effect" };
}

// Enable the use of key-value separation.
// More details can be found here: [Integrated BlobDB](http://rocksdb.org/blog/2021/05/26/integrated-blob-db.html).
// Default: false (disable)
// Dynamically changeable through SetOptions() API
pub fn optMetaSetEnableBlobFiles(): OptionMeta {
    return OptionMeta { name: "set_enable_blob_files", category: OptionCategory.BlobDb, default_str: "default", dynamic: true, summary: "Enable the use of key-value separation." };
}

// Sets the minimum threshold value at or above which will be written
// to blob files during flush or compaction.
// Dynamically changeable through SetOptions() API
pub fn optMetaSetMinBlobSize(): OptionMeta {
    return OptionMeta { name: "set_min_blob_size", category: OptionCategory.BlobDb, default_str: "default", dynamic: true, summary: "Sets the minimum threshold value at or above which will be written" };
}

// Sets the size limit for blob files.
// Dynamically changeable through SetOptions() API
pub fn optMetaSetBlobFileSize(): OptionMeta {
    return OptionMeta { name: "set_blob_file_size", category: OptionCategory.BlobDb, default_str: "default", dynamic: true, summary: "Sets the size limit for blob files." };
}

// Sets the blob compression type. All blob files use the same
// compression type.
// Dynamically changeable through SetOptions() API
pub fn optMetaSetBlobCompressionType(): OptionMeta {
    return OptionMeta { name: "set_blob_compression_type", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets the blob compression type. All blob files use the same" };
}

// If this is set to true RocksDB will actively relocate valid blobs from the oldest blob files
// as they are encountered during compaction.
// Dynamically changeable through SetOptions() API
pub fn optMetaSetEnableBlobGc(): OptionMeta {
    return OptionMeta { name: "set_enable_blob_gc", category: OptionCategory.BlobDb, default_str: "default", dynamic: true, summary: "If this is set to true RocksDB will actively relocate valid blobs from the oldest blob files" };
}

// Sets the threshold that the GC logic uses to determine which blob files should be considered “old.”
// For example, the default value of 0.25 signals to RocksDB that blobs residing in the
// oldest 25% of blob files should be relocated by GC. This parameter can be tuned to adjust
// the trade-off between write amplification and space amplification.
pub fn optMetaSetBlobGcAgeCutoff(): OptionMeta {
    return OptionMeta { name: "set_blob_gc_age_cutoff", category: OptionCategory.BlobDb, default_str: "default", dynamic: true, summary: "Sets the threshold that the GC logic uses to determine which blob files should be considered “old.”" };
}

// Sets the blob GC force threshold.
// Dynamically changeable through SetOptions() API
pub fn optMetaSetBlobGcForceThreshold(): OptionMeta {
    return OptionMeta { name: "set_blob_gc_force_threshold", category: OptionCategory.BlobDb, default_str: "default", dynamic: true, summary: "Sets the blob GC force threshold." };
}

// Sets the blob compaction read ahead size.
// Dynamically changeable through SetOptions() API
pub fn optMetaSetBlobCompactionReadaheadSize(): OptionMeta {
    return OptionMeta { name: "set_blob_compaction_readahead_size", category: OptionCategory.BlobDb, default_str: "default", dynamic: true, summary: "Sets the blob compaction read ahead size." };
}

// Sets the blob cache.
// Using a dedicated object for blobs and using the same object for the block and blob caches
// are both supported. In the latter case, note that blobs are less valuable from a caching
// perspective than SST blocks, and some cache implementations have configuration options that
pub fn optMetaSetBlobCache(): OptionMeta {
    return OptionMeta { name: "set_blob_cache", category: OptionCategory.BlobDb, default_str: "default", dynamic: true, summary: "Sets the blob cache." };
}

// Set this option to true during creation of database if you want
// to be able to ingest behind (call IngestExternalFile() skipping keys
// that already exist, rather than overwriting matching keys).
// Setting this option to true has the following effects:
pub fn optMetaSetAllowIngestBehind(): OptionMeta {
    return OptionMeta { name: "set_allow_ingest_behind", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Set this option to true during creation of database if you want" };
}

// <https://github.com/facebook/rocksdb/wiki/Write-Buffer-Manager>
// Write buffer manager helps users control the total memory used by memtables across multiple column families and/or DB instances.
// Users can enable this control by 2 ways:
// 1- Limit the total memtable usage across multiple column families and DBs under a threshold.
pub fn optMetaSetWriteBufferManager(): OptionMeta {
    return OptionMeta { name: "set_write_buffer_manager", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "<https://github.com/facebook/rocksdb/wiki/Write-Buffer-Manager>" };
}

// If true, working thread may avoid doing unnecessary and long-latency
// operation (such as deleting obsolete files directly or deleting memtable)
// and will instead schedule a background job to do it.
// Use it if you're latency-sensitive.
pub fn optMetaSetAvoidUnnecessaryBlockingIo(): OptionMeta {
    return OptionMeta { name: "set_avoid_unnecessary_blocking_io", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "If true, working thread may avoid doing unnecessary and long-latency" };
}

// If true, the log numbers and sizes of the synced WALs are tracked
// in MANIFEST. During DB recovery, if a synced WAL is missing
// from disk, or the WAL's size does not match the recorded size in
// MANIFEST, an error will be reported and the recovery will be aborted.
pub fn optMetaSetTrackAndVerifyWalsInManifest(): OptionMeta {
    return OptionMeta { name: "set_track_and_verify_wals_in_manifest", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "If true, the log numbers and sizes of the synced WALs are tracked" };
}

// Returns the value of the `track_and_verify_wals_in_manifest` option.
pub fn optMetaGetTrackAndVerifyWalsInManifest(): OptionMeta {
    return OptionMeta { name: "get_track_and_verify_wals_in_manifest", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Returns the value of the `track_and_verify_wals_in_manifest` option." };
}

// The DB unique ID can be saved in the DB manifest (preferred, this option)
// or an IDENTITY file (historical, deprecated), or both. If this option is
// set to false (old behavior), then `write_identity_file` must be set to true.
// The manifest is preferred because
pub fn optMetaSetWriteDbidToManifest(): OptionMeta {
    return OptionMeta { name: "set_write_dbid_to_manifest", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "The DB unique ID can be saved in the DB manifest (preferred, this option)" };
}

// Returns the value of the `write_dbid_to_manifest` option.
pub fn optMetaGetWriteDbidToManifest(): OptionMeta {
    return OptionMeta { name: "get_write_dbid_to_manifest", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Returns the value of the `write_dbid_to_manifest` option." };
}

// Sets the logger to use.
// By default `rocksdb` writes its internal logs to a file in the database
// directory; this can be changed to a custom callback with the
// [`InfoLogger::new_callback_logger`] constructor.
pub fn optMetaSetInfoLogger(): OptionMeta {
    return OptionMeta { name: "set_info_logger", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Sets the logger to use." };
}

// Returns a reference to the currently configured logger.
pub fn optMetaGetInfoLogger(): OptionMeta {
    return OptionMeta { name: "get_info_logger", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Returns a reference to the currently configured logger." };
}

// Waits until the flush is done.
// Default: true
// use rocksdb::FlushOptions;
// let mut options = FlushOptions::default();
pub fn optMetaSetWait(): OptionMeta {
    return OptionMeta { name: "set_wait", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Waits until the flush is done." };
}

// Sets the sync mode. If true, the write will be flushed
// from the operating system buffer cache before the write is considered complete.
// If this flag is true, writes will be slower.
// Default: false
pub fn optMetaSetSync(): OptionMeta {
    return OptionMeta { name: "set_sync", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Sets the sync mode. If true, the write will be flushed" };
}

// Sets whether WAL should be active or not.
// If true, writes will not first go to the write ahead log,
// and the write may got lost after a crash.
// Default: false
pub fn optMetaDisableWal(): OptionMeta {
    return OptionMeta { name: "disable_wal", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Sets whether WAL should be active or not." };
}

// If true and if user is trying to write to column families that don't exist (they were dropped),
// ignore the write (don't return an error). If there are multiple writes in a WriteBatch,
// other writes will succeed.
// Default: false
pub fn optMetaSetIgnoreMissingColumnFamilies(): OptionMeta {
    return OptionMeta { name: "set_ignore_missing_column_families", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true and if user is trying to write to column families that don't exist (they were dropped)," };
}

// If true and we need to wait or sleep for the write request, fails
// immediately with Status::Incomplete().
// Default: false
pub fn optMetaSetNoSlowdown(): OptionMeta {
    return OptionMeta { name: "set_no_slowdown", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true and we need to wait or sleep for the write request, fails" };
}

// If true, this write request is of lower priority if compaction is
// behind. In this case, no_slowdown = true, the request will be cancelled
// immediately with Status::Incomplete() returned. Otherwise, it will be
// slowed down. The slowdown value is determined by RocksDB to guarantee
pub fn optMetaSetLowPri(): OptionMeta {
    return OptionMeta { name: "set_low_pri", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, this write request is of lower priority if compaction is" };
}

// If true, writebatch will maintain the last insert positions of each
// memtable as hints in concurrent write. It can improve write performance
// in concurrent writes if keys in one writebatch are sequential. In
// non-concurrent writes (when concurrent_memtable_writes is false) this
pub fn optMetaSetMemtableInsertHintPerBatch(): OptionMeta {
    return OptionMeta { name: "set_memtable_insert_hint_per_batch", category: OptionCategory.WriteBuffer, default_str: "default", dynamic: true, summary: "If true, writebatch will maintain the last insert positions of each" };
}

// Cache is sharded into 2^num_shard_bits shards, by hash of key.
// If < 0, a good default is chosen based on the capacity and the
// implementation. (Mutex-based implementations are much more reliant
// on many shards for parallel scalability.)
pub fn optMetaSetNumShardBits(): OptionMeta {
    return OptionMeta { name: "set_num_shard_bits", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Cache is sharded into 2^num_shard_bits shards, by hash of key." };
}

// Specify whether the 'data block'/'index block'/'filter block'
// read for this iteration should be cached in memory?
// Callers may wish to set this field to false for bulk scans.
// Default: true
pub fn optMetaFillCache(): OptionMeta {
    return OptionMeta { name: "fill_cache", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "Specify whether the 'data block'/'index block'/'filter block'" };
}

// Sets lower and upper bounds based on the provided range.  This is
// similar to setting lower and upper bounds separately except that it also
// allows either bound to be reset.
// The argument can be a regular Rust range, e.g. `lower..upper`.  However,
pub fn optMetaSetIterateRange(): OptionMeta {
    return OptionMeta { name: "set_iterate_range", category: OptionCategory.Performance, default_str: "default", dynamic: true, summary: "Sets lower and upper bounds based on the provided range.  This is" };
}

// Specify if this read request should process data that ALREADY
// resides on a particular cache. If the required data is not
// found at the specified cache, then Status::Incomplete is returned.
// Default: ::All
pub fn optMetaSetReadTier(): OptionMeta {
    return OptionMeta { name: "set_read_tier", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Specify if this read request should process data that ALREADY" };
}

// Enforce that the iterator only iterates over the same
// prefix as the seek.
// This option is effective only for prefix seeks, i.e. prefix_extractor is
// non-null for the column family and total_order_seek is false.  Unlike
pub fn optMetaSetPrefixSameAsStart(): OptionMeta {
    return OptionMeta { name: "set_prefix_same_as_start", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Enforce that the iterator only iterates over the same" };
}

// Enable a total order seek regardless of index format (e.g. hash index)
// used in the table. Some table format (e.g. plain table) may not support
// this option.
// If true when calling Get(), we also skip prefix bloom when reading from
pub fn optMetaSetTotalOrderSeek(): OptionMeta {
    return OptionMeta { name: "set_total_order_seek", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Enable a total order seek regardless of index format (e.g. hash index)" };
}

// Sets a threshold for the number of keys that can be skipped
// before failing an iterator seek as incomplete. The default value of 0 should be used to
// never fail a request as incomplete, even on skipping too many keys.
// Default: 0
pub fn optMetaSetMaxSkippableInternalKeys(): OptionMeta {
    return OptionMeta { name: "set_max_skippable_internal_keys", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets a threshold for the number of keys that can be skipped" };
}

// If true, when PurgeObsoleteFile is called in CleanupIteratorState, we schedule a background job
// in the flush job queue and delete obsolete files in background.
// Default: false
pub fn optMetaSetBackgroundPurgeOnIteratorCleanup(): OptionMeta {
    return OptionMeta { name: "set_background_purge_on_iterator_cleanup", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, when PurgeObsoleteFile is called in CleanupIteratorState, we schedule a background job" };
}

// If true, all data read from underlying storage will be
// verified against corresponding checksums.
// Default: true
pub fn optMetaSetVerifyChecksums(): OptionMeta {
    return OptionMeta { name: "set_verify_checksums", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, all data read from underlying storage will be" };
}

// If non-zero, an iterator will create a new table reader which
// performs reads of the given size. Using a large size (> 2MB) can
// improve the performance of forward iteration on spinning disks.
// Default: 0
pub fn optMetaSetReadaheadSize(): OptionMeta {
    return OptionMeta { name: "set_readahead_size", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If non-zero, an iterator will create a new table reader which" };
}

// If auto_readahead_size is set to true, it will auto tune the readahead_size
// during scans internally.
// For this feature to be enabled, iterate_upper_bound must also be specified.
// NOTE: - Recommended for forward Scans only.
pub fn optMetaSetAutoReadaheadSize(): OptionMeta {
    return OptionMeta { name: "set_auto_readahead_size", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If auto_readahead_size is set to true, it will auto tune the readahead_size" };
}

// Sets the deadline for completing an API call in microseconds since the
// Unix epoch.
// This is best effort and applies to `Get`, `MultiGet`, `Seek`, and `Next`
// operations.
pub fn optMetaSetDeadline(): OptionMeta {
    return OptionMeta { name: "set_deadline", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the deadline for completing an API call in microseconds since the" };
}

// Sets the timeout for each underlying file read request in microseconds.
// Unlike `set_deadline`, this timeout applies to each individual read
// request. A single RocksDB operation may issue multiple file reads.
// Default: 0
pub fn optMetaSetIoTimeout(): OptionMeta {
    return OptionMeta { name: "set_io_timeout", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the timeout for each underlying file read request in microseconds." };
}

// If true, create a tailing iterator. Note that tailing iterators
// only support moving in the forward direction. Iterating in reverse
// or seek_to_last are not supported.
pub fn optMetaSetTailing(): OptionMeta {
    return OptionMeta { name: "set_tailing", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, create a tailing iterator. Note that tailing iterators" };
}

// Specifies the value of 'pin_data'. If true, it keeps the blocks
// loaded by the iterator pinned in memory as long as the iterator is not deleted,
// If used when reading from tables created with
// BlockBasedTableOptions::use_delta_encoding = false,
pub fn optMetaSetPinData(): OptionMeta {
    return OptionMeta { name: "set_pin_data", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Specifies the value of 'pin_data'. If true, it keeps the blocks" };
}

// Asynchronously prefetch some data.
// Used for sequential reads and internal automatic prefetching.
// Default: `false`
pub fn optMetaSetAsyncIo(): OptionMeta {
    return OptionMeta { name: "set_async_io", category: OptionCategory.Wal, default_str: "default", dynamic: true, summary: "Asynchronously prefetch some data." };
}

// Can be set to true to move the files instead of copying them.
pub fn optMetaSetMoveFiles(): OptionMeta {
    return OptionMeta { name: "set_move_files", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Can be set to true to move the files instead of copying them." };
}

// If set to false, an ingested file keys could appear in existing snapshots
// that where created before the file was ingested.
pub fn optMetaSetSnapshotConsistency(): OptionMeta {
    return OptionMeta { name: "set_snapshot_consistency", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If set to false, an ingested file keys could appear in existing snapshots" };
}

// If set to false, IngestExternalFile() will fail if the file key range
// overlaps with existing keys or tombstones in the DB.
pub fn optMetaSetAllowGlobalSeqno(): OptionMeta {
    return OptionMeta { name: "set_allow_global_seqno", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If set to false, IngestExternalFile() will fail if the file key range" };
}

// If set to false and the file key range overlaps with the memtable key range
// (memtable flush required), IngestExternalFile will fail.
pub fn optMetaSetAllowBlockingFlush(): OptionMeta {
    return OptionMeta { name: "set_allow_blocking_flush", category: OptionCategory.BlockBasedTable, default_str: "default", dynamic: true, summary: "If set to false and the file key range overlaps with the memtable key range" };
}

// Set to true if you would like duplicate keys in the file being ingested
// to be skipped rather than overwriting existing data under that key.
// Usecase: back-fill of some historical data in the database without
// over-writing existing newer version of data.
pub fn optMetaSetIngestBehind(): OptionMeta {
    return OptionMeta { name: "set_ingest_behind", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Set to true if you would like duplicate keys in the file being ingested" };
}

// Sets the max table file size.
// Once the total sum of table files reaches this, we will delete the oldest
// table file
// Default: 1GB
pub fn optMetaSetMaxTableFilesSize(): OptionMeta {
    return OptionMeta { name: "set_max_table_files_size", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the max table file size." };
}

// Sets the percentage flexibility while comparing file size.
// If the candidate file(s) size is 1% smaller than the next file's size,
// then include next file into this candidate set.
// Default: 1
pub fn optMetaSetSizeRatio(): OptionMeta {
    return OptionMeta { name: "set_size_ratio", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the percentage flexibility while comparing file size." };
}

// Sets the minimum number of files in a single compaction run.
// Default: 2
pub fn optMetaSetMinMergeWidth(): OptionMeta {
    return OptionMeta { name: "set_min_merge_width", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the minimum number of files in a single compaction run." };
}

// Sets the maximum number of files in a single compaction run.
// Default: UINT_MAX
pub fn optMetaSetMaxMergeWidth(): OptionMeta {
    return OptionMeta { name: "set_max_merge_width", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the maximum number of files in a single compaction run." };
}

// sets the size amplification.
// It is defined as the amount (in percentage) of
// additional storage needed to store a single byte of data in the database.
// For example, a size amplification of 2% means that a database that
pub fn optMetaSetMaxSizeAmplificationPercent(): OptionMeta {
    return OptionMeta { name: "set_max_size_amplification_percent", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "sets the size amplification." };
}

// Sets the percentage of compression size.
// If this option is set to be -1, all the output files
// will follow compression type specified.
// If this option is not negative, we will try to make sure compressed
pub fn optMetaSetCompressionSizePercent(): OptionMeta {
    return OptionMeta { name: "set_compression_size_percent", category: OptionCategory.Compression, default_str: "default", dynamic: true, summary: "Sets the percentage of compression size." };
}

// Sets the algorithm used to stop picking files into a single compaction run.
// Default: ::Total
pub fn optMetaSetStopStyle(): OptionMeta {
    return OptionMeta { name: "set_stop_style", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Sets the algorithm used to stop picking files into a single compaction run." };
}

// If more than one thread calls manual compaction,
// only one will actually schedule it while the other threads will simply wait
// for the scheduled manual compaction to complete. If exclusive_manual_compaction
// is set to true, the call will disable scheduling of automatic compaction jobs
pub fn optMetaSetExclusiveManualCompaction(): OptionMeta {
    return OptionMeta { name: "set_exclusive_manual_compaction", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "If more than one thread calls manual compaction," };
}

// Sets bottommost level compaction.
pub fn optMetaSetBottommostLevelCompaction(): OptionMeta {
    return OptionMeta { name: "set_bottommost_level_compaction", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "Sets bottommost level compaction." };
}

// If true, compacted files will be moved to the minimum level capable
// of holding the data or given level (specified non-negative target_level).
pub fn optMetaSetChangeLevel(): OptionMeta {
    return OptionMeta { name: "set_change_level", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "If true, compacted files will be moved to the minimum level capable" };
}

// If change_level is true and target_level have non-negative value, compacted
// files will be moved to target_level.
pub fn optMetaSetTargetLevel(): OptionMeta {
    return OptionMeta { name: "set_target_level", category: OptionCategory.Compaction, default_str: "default", dynamic: true, summary: "If change_level is true and target_level have non-negative value, compacted" };
}

// If true, abort waiting if background jobs are paused. If false,
// ContinueBackgroundWork() must be called to resume the background jobs.
// Otherwise, jobs that were queued, but not scheduled yet may never finish
// and WaitForCompact() may wait indefinitely (if timeout is set, it will
pub fn optMetaSetAbortOnPause(): OptionMeta {
    return OptionMeta { name: "set_abort_on_pause", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, abort waiting if background jobs are paused. If false," };
}

// If true, flush all column families before starting to wait.
// Default: false
pub fn optMetaSetFlush(): OptionMeta {
    return OptionMeta { name: "set_flush", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "If true, flush all column families before starting to wait." };
}

// Timeout in microseconds for waiting for compaction to complete.
// when timeout == 0, WaitForCompact() will wait as long as there's background
// work to finish.
// Default: 0
pub fn optMetaSetTimeout(): OptionMeta {
    return OptionMeta { name: "set_timeout", category: OptionCategory.DbGlobal, default_str: "default", dynamic: true, summary: "Timeout in microseconds for waiting for compaction to complete." };
}

pub fn lookupOptionMeta(name: []const u8): (OptionMeta)? {
    if (std.mem.eql(u8, name, "new_write_buffer_manager")) { return optMetaNewWriteBufferManager(); }
    if (std.mem.eql(u8, name, "new_write_buffer_manager_with_cache")) { return optMetaNewWriteBufferManagerWithCache(); }
    if (std.mem.eql(u8, name, "get_usage")) { return optMetaGetUsage(); }
    if (std.mem.eql(u8, name, "get_buffer_size")) { return optMetaGetBufferSize(); }
    if (std.mem.eql(u8, name, "set_buffer_size")) { return optMetaSetBufferSize(); }
    if (std.mem.eql(u8, name, "enabled")) { return optMetaEnabled(); }
    if (std.mem.eql(u8, name, "set_allow_stall")) { return optMetaSetAllowStall(); }
    if (std.mem.eql(u8, name, "new_lru_cache")) { return optMetaNewLruCache(); }
    if (std.mem.eql(u8, name, "new_lru_cache_opts")) { return optMetaNewLruCacheOpts(); }
    if (std.mem.eql(u8, name, "new_hyper_clock_cache")) { return optMetaNewHyperClockCache(); }
    if (std.mem.eql(u8, name, "get_pinned_usage")) { return optMetaGetPinnedUsage(); }
    if (std.mem.eql(u8, name, "set_capacity")) { return optMetaSetCapacity(); }
    if (std.mem.eql(u8, name, "set_block_size")) { return optMetaSetBlockSize(); }
    if (std.mem.eql(u8, name, "set_metadata_block_size")) { return optMetaSetMetadataBlockSize(); }
    if (std.mem.eql(u8, name, "set_partition_filters")) { return optMetaSetPartitionFilters(); }
    if (std.mem.eql(u8, name, "set_block_cache")) { return optMetaSetBlockCache(); }
    if (std.mem.eql(u8, name, "disable_cache")) { return optMetaDisableCache(); }
    if (std.mem.eql(u8, name, "set_bloom_filter")) { return optMetaSetBloomFilter(); }
    if (std.mem.eql(u8, name, "set_ribbon_filter")) { return optMetaSetRibbonFilter(); }
    if (std.mem.eql(u8, name, "set_hybrid_ribbon_filter")) { return optMetaSetHybridRibbonFilter(); }
    if (std.mem.eql(u8, name, "set_cache_index_and_filter_blocks")) { return optMetaSetCacheIndexAndFilterBlocks(); }
    if (std.mem.eql(u8, name, "set_cache_index_and_filter_blocks_with_high_priority")) { return optMetaSetCacheIndexAndFilterBlocksWithHighPriority(); }
    if (std.mem.eql(u8, name, "set_index_type")) { return optMetaSetIndexType(); }
    if (std.mem.eql(u8, name, "set_pin_l0_filter_and_index_blocks_in_cache")) { return optMetaSetPinL0FilterAndIndexBlocksInCache(); }
    if (std.mem.eql(u8, name, "set_pin_top_level_index_and_filter")) { return optMetaSetPinTopLevelIndexAndFilter(); }
    if (std.mem.eql(u8, name, "set_format_version")) { return optMetaSetFormatVersion(); }
    if (std.mem.eql(u8, name, "set_block_restart_interval")) { return optMetaSetBlockRestartInterval(); }
    if (std.mem.eql(u8, name, "set_index_block_restart_interval")) { return optMetaSetIndexBlockRestartInterval(); }
    if (std.mem.eql(u8, name, "set_data_block_index_type")) { return optMetaSetDataBlockIndexType(); }
    if (std.mem.eql(u8, name, "set_data_block_hash_ratio")) { return optMetaSetDataBlockHashRatio(); }
    if (std.mem.eql(u8, name, "set_whole_key_filtering")) { return optMetaSetWholeKeyFiltering(); }
    if (std.mem.eql(u8, name, "set_checksum_type")) { return optMetaSetChecksumType(); }
    if (std.mem.eql(u8, name, "set_optimize_filters_for_memory")) { return optMetaSetOptimizeFiltersForMemory(); }
    if (std.mem.eql(u8, name, "set_top_level_index_pinning_tier")) { return optMetaSetTopLevelIndexPinningTier(); }
    if (std.mem.eql(u8, name, "set_partition_pinning_tier")) { return optMetaSetPartitionPinningTier(); }
    if (std.mem.eql(u8, name, "set_unpartitioned_pinning_tier")) { return optMetaSetUnpartitionedPinningTier(); }
    if (std.mem.eql(u8, name, "set_hash_ratio")) { return optMetaSetHashRatio(); }
    if (std.mem.eql(u8, name, "set_max_search_depth")) { return optMetaSetMaxSearchDepth(); }
    if (std.mem.eql(u8, name, "set_cuckoo_block_size")) { return optMetaSetCuckooBlockSize(); }
    if (std.mem.eql(u8, name, "set_identity_as_first_hash")) { return optMetaSetIdentityAsFirstHash(); }
    if (std.mem.eql(u8, name, "set_use_module_hash")) { return optMetaSetUseModuleHash(); }
    if (std.mem.eql(u8, name, "increase_parallelism")) { return optMetaIncreaseParallelism(); }
    if (std.mem.eql(u8, name, "optimize_level_style_compaction")) { return optMetaOptimizeLevelStyleCompaction(); }
    if (std.mem.eql(u8, name, "optimize_universal_style_compaction")) { return optMetaOptimizeUniversalStyleCompaction(); }
    if (std.mem.eql(u8, name, "create_if_missing")) { return optMetaCreateIfMissing(); }
    if (std.mem.eql(u8, name, "create_missing_column_families")) { return optMetaCreateMissingColumnFamilies(); }
    if (std.mem.eql(u8, name, "set_error_if_exists")) { return optMetaSetErrorIfExists(); }
    if (std.mem.eql(u8, name, "set_paranoid_checks")) { return optMetaSetParanoidChecks(); }
    if (std.mem.eql(u8, name, "set_db_paths")) { return optMetaSetDbPaths(); }
    if (std.mem.eql(u8, name, "set_cf_paths")) { return optMetaSetCfPaths(); }
    if (std.mem.eql(u8, name, "set_env")) { return optMetaSetEnv(); }
    if (std.mem.eql(u8, name, "set_compression_type")) { return optMetaSetCompressionType(); }
    if (std.mem.eql(u8, name, "set_compression_options_parallel_threads")) { return optMetaSetCompressionOptionsParallelThreads(); }
    if (std.mem.eql(u8, name, "set_wal_compression_type")) { return optMetaSetWalCompressionType(); }
    if (std.mem.eql(u8, name, "set_bottommost_compression_type")) { return optMetaSetBottommostCompressionType(); }
    if (std.mem.eql(u8, name, "set_compression_per_level")) { return optMetaSetCompressionPerLevel(); }
    if (std.mem.eql(u8, name, "set_compression_options")) { return optMetaSetCompressionOptions(); }
    if (std.mem.eql(u8, name, "set_bottommost_compression_options")) { return optMetaSetBottommostCompressionOptions(); }
    if (std.mem.eql(u8, name, "set_zstd_max_train_bytes")) { return optMetaSetZstdMaxTrainBytes(); }
    if (std.mem.eql(u8, name, "set_bottommost_zstd_max_train_bytes")) { return optMetaSetBottommostZstdMaxTrainBytes(); }
    if (std.mem.eql(u8, name, "set_compaction_readahead_size")) { return optMetaSetCompactionReadaheadSize(); }
    if (std.mem.eql(u8, name, "set_level_compaction_dynamic_level_bytes")) { return optMetaSetLevelCompactionDynamicLevelBytes(); }
    if (std.mem.eql(u8, name, "set_periodic_compaction_seconds")) { return optMetaSetPeriodicCompactionSeconds(); }
    if (std.mem.eql(u8, name, "set_comparator")) { return optMetaSetComparator(); }
    if (std.mem.eql(u8, name, "set_comparator_with_ts")) { return optMetaSetComparatorWithTs(); }
    if (std.mem.eql(u8, name, "set_optimize_filters_for_hits")) { return optMetaSetOptimizeFiltersForHits(); }
    if (std.mem.eql(u8, name, "set_delete_obsolete_files_period_micros")) { return optMetaSetDeleteObsoleteFilesPeriodMicros(); }
    if (std.mem.eql(u8, name, "prepare_for_bulk_load")) { return optMetaPrepareForBulkLoad(); }
    if (std.mem.eql(u8, name, "set_max_open_files")) { return optMetaSetMaxOpenFiles(); }
    if (std.mem.eql(u8, name, "set_max_file_opening_threads")) { return optMetaSetMaxFileOpeningThreads(); }
    if (std.mem.eql(u8, name, "set_use_fsync")) { return optMetaSetUseFsync(); }
    if (std.mem.eql(u8, name, "get_use_fsync")) { return optMetaGetUseFsync(); }
    if (std.mem.eql(u8, name, "set_log_level")) { return optMetaSetLogLevel(); }
    if (std.mem.eql(u8, name, "set_bytes_per_sync")) { return optMetaSetBytesPerSync(); }
    if (std.mem.eql(u8, name, "set_wal_bytes_per_sync")) { return optMetaSetWalBytesPerSync(); }
    if (std.mem.eql(u8, name, "set_writable_file_max_buffer_size")) { return optMetaSetWritableFileMaxBufferSize(); }
    if (std.mem.eql(u8, name, "set_allow_concurrent_memtable_write")) { return optMetaSetAllowConcurrentMemtableWrite(); }
    if (std.mem.eql(u8, name, "set_enable_write_thread_adaptive_yield")) { return optMetaSetEnableWriteThreadAdaptiveYield(); }
    if (std.mem.eql(u8, name, "set_max_sequential_skip_in_iterations")) { return optMetaSetMaxSequentialSkipInIterations(); }
    if (std.mem.eql(u8, name, "set_use_direct_reads")) { return optMetaSetUseDirectReads(); }
    if (std.mem.eql(u8, name, "set_use_direct_io_for_flush_and_compaction")) { return optMetaSetUseDirectIoForFlushAndCompaction(); }
    if (std.mem.eql(u8, name, "set_is_fd_close_on_exec")) { return optMetaSetIsFdCloseOnExec(); }
    if (std.mem.eql(u8, name, "set_table_cache_num_shard_bits")) { return optMetaSetTableCacheNumShardBits(); }
    if (std.mem.eql(u8, name, "set_target_file_size_multiplier")) { return optMetaSetTargetFileSizeMultiplier(); }
    if (std.mem.eql(u8, name, "set_min_write_buffer_number")) { return optMetaSetMinWriteBufferNumber(); }
    if (std.mem.eql(u8, name, "set_max_write_buffer_number")) { return optMetaSetMaxWriteBufferNumber(); }
    if (std.mem.eql(u8, name, "set_write_buffer_size")) { return optMetaSetWriteBufferSize(); }
    if (std.mem.eql(u8, name, "set_db_write_buffer_size")) { return optMetaSetDbWriteBufferSize(); }
    if (std.mem.eql(u8, name, "set_max_bytes_for_level_base")) { return optMetaSetMaxBytesForLevelBase(); }
    if (std.mem.eql(u8, name, "set_max_bytes_for_level_multiplier")) { return optMetaSetMaxBytesForLevelMultiplier(); }
    if (std.mem.eql(u8, name, "set_max_manifest_file_size")) { return optMetaSetMaxManifestFileSize(); }
    if (std.mem.eql(u8, name, "set_target_file_size_base")) { return optMetaSetTargetFileSizeBase(); }
    if (std.mem.eql(u8, name, "set_min_write_buffer_number_to_merge")) { return optMetaSetMinWriteBufferNumberToMerge(); }
    if (std.mem.eql(u8, name, "set_level_zero_file_num_compaction_trigger")) { return optMetaSetLevelZeroFileNumCompactionTrigger(); }
    if (std.mem.eql(u8, name, "set_compaction_pri")) { return optMetaSetCompactionPri(); }
    if (std.mem.eql(u8, name, "set_level_zero_slowdown_writes_trigger")) { return optMetaSetLevelZeroSlowdownWritesTrigger(); }
    if (std.mem.eql(u8, name, "set_level_zero_stop_writes_trigger")) { return optMetaSetLevelZeroStopWritesTrigger(); }
    if (std.mem.eql(u8, name, "set_compaction_style")) { return optMetaSetCompactionStyle(); }
    if (std.mem.eql(u8, name, "set_universal_compaction_options")) { return optMetaSetUniversalCompactionOptions(); }
    if (std.mem.eql(u8, name, "set_fifo_compaction_options")) { return optMetaSetFifoCompactionOptions(); }
    if (std.mem.eql(u8, name, "set_unordered_write")) { return optMetaSetUnorderedWrite(); }
    if (std.mem.eql(u8, name, "set_max_subcompactions")) { return optMetaSetMaxSubcompactions(); }
    if (std.mem.eql(u8, name, "set_max_background_jobs")) { return optMetaSetMaxBackgroundJobs(); }
    if (std.mem.eql(u8, name, "set_disable_auto_compactions")) { return optMetaSetDisableAutoCompactions(); }
    if (std.mem.eql(u8, name, "set_memtable_huge_page_size")) { return optMetaSetMemtableHugePageSize(); }
    if (std.mem.eql(u8, name, "set_max_successive_merges")) { return optMetaSetMaxSuccessiveMerges(); }
    if (std.mem.eql(u8, name, "set_bloom_locality")) { return optMetaSetBloomLocality(); }
    if (std.mem.eql(u8, name, "set_inplace_update_support")) { return optMetaSetInplaceUpdateSupport(); }
    if (std.mem.eql(u8, name, "set_inplace_update_locks")) { return optMetaSetInplaceUpdateLocks(); }
    if (std.mem.eql(u8, name, "set_max_bytes_for_level_multiplier_additional")) { return optMetaSetMaxBytesForLevelMultiplierAdditional(); }
    if (std.mem.eql(u8, name, "set_max_write_buffer_size_to_maintain")) { return optMetaSetMaxWriteBufferSizeToMaintain(); }
    if (std.mem.eql(u8, name, "set_enable_pipelined_write")) { return optMetaSetEnablePipelinedWrite(); }
    if (std.mem.eql(u8, name, "set_memtable_factory")) { return optMetaSetMemtableFactory(); }
    if (std.mem.eql(u8, name, "set_cuckoo_table_factory")) { return optMetaSetCuckooTableFactory(); }
    if (std.mem.eql(u8, name, "set_plain_table_factory")) { return optMetaSetPlainTableFactory(); }
    if (std.mem.eql(u8, name, "set_min_level_to_compress")) { return optMetaSetMinLevelToCompress(); }
    if (std.mem.eql(u8, name, "set_report_bg_io_stats")) { return optMetaSetReportBgIoStats(); }
    if (std.mem.eql(u8, name, "set_max_total_wal_size")) { return optMetaSetMaxTotalWalSize(); }
    if (std.mem.eql(u8, name, "set_wal_recovery_mode")) { return optMetaSetWalRecoveryMode(); }
    if (std.mem.eql(u8, name, "enable_statistics")) { return optMetaEnableStatistics(); }
    if (std.mem.eql(u8, name, "get_statistics")) { return optMetaGetStatistics(); }
    if (std.mem.eql(u8, name, "set_statistics_level")) { return optMetaSetStatisticsLevel(); }
    if (std.mem.eql(u8, name, "get_ticker_count")) { return optMetaGetTickerCount(); }
    if (std.mem.eql(u8, name, "get_histogram_data")) { return optMetaGetHistogramData(); }
    if (std.mem.eql(u8, name, "set_stats_dump_period_sec")) { return optMetaSetStatsDumpPeriodSec(); }
    if (std.mem.eql(u8, name, "set_stats_persist_period_sec")) { return optMetaSetStatsPersistPeriodSec(); }
    if (std.mem.eql(u8, name, "set_advise_random_on_open")) { return optMetaSetAdviseRandomOnOpen(); }
    if (std.mem.eql(u8, name, "set_use_adaptive_mutex")) { return optMetaSetUseAdaptiveMutex(); }
    if (std.mem.eql(u8, name, "set_num_levels")) { return optMetaSetNumLevels(); }
    if (std.mem.eql(u8, name, "set_memtable_prefix_bloom_ratio")) { return optMetaSetMemtablePrefixBloomRatio(); }
    if (std.mem.eql(u8, name, "set_max_compaction_bytes")) { return optMetaSetMaxCompactionBytes(); }
    if (std.mem.eql(u8, name, "set_wal_ttl_seconds")) { return optMetaSetWalTtlSeconds(); }
    if (std.mem.eql(u8, name, "set_wal_size_limit_mb")) { return optMetaSetWalSizeLimitMb(); }
    if (std.mem.eql(u8, name, "set_manifest_preallocation_size")) { return optMetaSetManifestPreallocationSize(); }
    if (std.mem.eql(u8, name, "set_skip_stats_update_on_db_open")) { return optMetaSetSkipStatsUpdateOnDbOpen(); }
    if (std.mem.eql(u8, name, "set_keep_log_file_num")) { return optMetaSetKeepLogFileNum(); }
    if (std.mem.eql(u8, name, "set_allow_mmap_writes")) { return optMetaSetAllowMmapWrites(); }
    if (std.mem.eql(u8, name, "set_allow_mmap_reads")) { return optMetaSetAllowMmapReads(); }
    if (std.mem.eql(u8, name, "set_manual_wal_flush")) { return optMetaSetManualWalFlush(); }
    if (std.mem.eql(u8, name, "set_atomic_flush")) { return optMetaSetAtomicFlush(); }
    if (std.mem.eql(u8, name, "set_row_cache")) { return optMetaSetRowCache(); }
    if (std.mem.eql(u8, name, "set_ratelimiter")) { return optMetaSetRatelimiter(); }
    if (std.mem.eql(u8, name, "set_auto_tuned_ratelimiter")) { return optMetaSetAutoTunedRatelimiter(); }
    if (std.mem.eql(u8, name, "set_max_log_file_size")) { return optMetaSetMaxLogFileSize(); }
    if (std.mem.eql(u8, name, "set_log_file_time_to_roll")) { return optMetaSetLogFileTimeToRoll(); }
    if (std.mem.eql(u8, name, "set_recycle_log_file_num")) { return optMetaSetRecycleLogFileNum(); }
    if (std.mem.eql(u8, name, "set_soft_pending_compaction_bytes_limit")) { return optMetaSetSoftPendingCompactionBytesLimit(); }
    if (std.mem.eql(u8, name, "set_hard_pending_compaction_bytes_limit")) { return optMetaSetHardPendingCompactionBytesLimit(); }
    if (std.mem.eql(u8, name, "set_arena_block_size")) { return optMetaSetArenaBlockSize(); }
    if (std.mem.eql(u8, name, "set_dump_malloc_stats")) { return optMetaSetDumpMallocStats(); }
    if (std.mem.eql(u8, name, "set_experimental_mempurge_threshold")) { return optMetaSetExperimentalMempurgeThreshold(); }
    if (std.mem.eql(u8, name, "set_memtable_whole_key_filtering")) { return optMetaSetMemtableWholeKeyFiltering(); }
    if (std.mem.eql(u8, name, "set_enable_blob_files")) { return optMetaSetEnableBlobFiles(); }
    if (std.mem.eql(u8, name, "set_min_blob_size")) { return optMetaSetMinBlobSize(); }
    if (std.mem.eql(u8, name, "set_blob_file_size")) { return optMetaSetBlobFileSize(); }
    if (std.mem.eql(u8, name, "set_blob_compression_type")) { return optMetaSetBlobCompressionType(); }
    if (std.mem.eql(u8, name, "set_enable_blob_gc")) { return optMetaSetEnableBlobGc(); }
    if (std.mem.eql(u8, name, "set_blob_gc_age_cutoff")) { return optMetaSetBlobGcAgeCutoff(); }
    if (std.mem.eql(u8, name, "set_blob_gc_force_threshold")) { return optMetaSetBlobGcForceThreshold(); }
    if (std.mem.eql(u8, name, "set_blob_compaction_readahead_size")) { return optMetaSetBlobCompactionReadaheadSize(); }
    if (std.mem.eql(u8, name, "set_blob_cache")) { return optMetaSetBlobCache(); }
    if (std.mem.eql(u8, name, "set_allow_ingest_behind")) { return optMetaSetAllowIngestBehind(); }
    if (std.mem.eql(u8, name, "set_write_buffer_manager")) { return optMetaSetWriteBufferManager(); }
    if (std.mem.eql(u8, name, "set_avoid_unnecessary_blocking_io")) { return optMetaSetAvoidUnnecessaryBlockingIo(); }
    if (std.mem.eql(u8, name, "set_track_and_verify_wals_in_manifest")) { return optMetaSetTrackAndVerifyWalsInManifest(); }
    if (std.mem.eql(u8, name, "get_track_and_verify_wals_in_manifest")) { return optMetaGetTrackAndVerifyWalsInManifest(); }
    if (std.mem.eql(u8, name, "set_write_dbid_to_manifest")) { return optMetaSetWriteDbidToManifest(); }
    if (std.mem.eql(u8, name, "get_write_dbid_to_manifest")) { return optMetaGetWriteDbidToManifest(); }
    if (std.mem.eql(u8, name, "set_info_logger")) { return optMetaSetInfoLogger(); }
    if (std.mem.eql(u8, name, "get_info_logger")) { return optMetaGetInfoLogger(); }
    if (std.mem.eql(u8, name, "set_wait")) { return optMetaSetWait(); }
    if (std.mem.eql(u8, name, "set_sync")) { return optMetaSetSync(); }
    if (std.mem.eql(u8, name, "disable_wal")) { return optMetaDisableWal(); }
    if (std.mem.eql(u8, name, "set_ignore_missing_column_families")) { return optMetaSetIgnoreMissingColumnFamilies(); }
    if (std.mem.eql(u8, name, "set_no_slowdown")) { return optMetaSetNoSlowdown(); }
    if (std.mem.eql(u8, name, "set_low_pri")) { return optMetaSetLowPri(); }
    if (std.mem.eql(u8, name, "set_memtable_insert_hint_per_batch")) { return optMetaSetMemtableInsertHintPerBatch(); }
    if (std.mem.eql(u8, name, "set_num_shard_bits")) { return optMetaSetNumShardBits(); }
    if (std.mem.eql(u8, name, "fill_cache")) { return optMetaFillCache(); }
    if (std.mem.eql(u8, name, "set_iterate_range")) { return optMetaSetIterateRange(); }
    if (std.mem.eql(u8, name, "set_read_tier")) { return optMetaSetReadTier(); }
    if (std.mem.eql(u8, name, "set_prefix_same_as_start")) { return optMetaSetPrefixSameAsStart(); }
    if (std.mem.eql(u8, name, "set_total_order_seek")) { return optMetaSetTotalOrderSeek(); }
    if (std.mem.eql(u8, name, "set_max_skippable_internal_keys")) { return optMetaSetMaxSkippableInternalKeys(); }
    if (std.mem.eql(u8, name, "set_background_purge_on_iterator_cleanup")) { return optMetaSetBackgroundPurgeOnIteratorCleanup(); }
    if (std.mem.eql(u8, name, "set_verify_checksums")) { return optMetaSetVerifyChecksums(); }
    if (std.mem.eql(u8, name, "set_readahead_size")) { return optMetaSetReadaheadSize(); }
    if (std.mem.eql(u8, name, "set_auto_readahead_size")) { return optMetaSetAutoReadaheadSize(); }
    if (std.mem.eql(u8, name, "set_deadline")) { return optMetaSetDeadline(); }
    if (std.mem.eql(u8, name, "set_io_timeout")) { return optMetaSetIoTimeout(); }
    if (std.mem.eql(u8, name, "set_tailing")) { return optMetaSetTailing(); }
    if (std.mem.eql(u8, name, "set_pin_data")) { return optMetaSetPinData(); }
    if (std.mem.eql(u8, name, "set_async_io")) { return optMetaSetAsyncIo(); }
    if (std.mem.eql(u8, name, "set_move_files")) { return optMetaSetMoveFiles(); }
    if (std.mem.eql(u8, name, "set_snapshot_consistency")) { return optMetaSetSnapshotConsistency(); }
    if (std.mem.eql(u8, name, "set_allow_global_seqno")) { return optMetaSetAllowGlobalSeqno(); }
    if (std.mem.eql(u8, name, "set_allow_blocking_flush")) { return optMetaSetAllowBlockingFlush(); }
    if (std.mem.eql(u8, name, "set_ingest_behind")) { return optMetaSetIngestBehind(); }
    if (std.mem.eql(u8, name, "set_max_table_files_size")) { return optMetaSetMaxTableFilesSize(); }
    if (std.mem.eql(u8, name, "set_size_ratio")) { return optMetaSetSizeRatio(); }
    if (std.mem.eql(u8, name, "set_min_merge_width")) { return optMetaSetMinMergeWidth(); }
    if (std.mem.eql(u8, name, "set_max_merge_width")) { return optMetaSetMaxMergeWidth(); }
    if (std.mem.eql(u8, name, "set_max_size_amplification_percent")) { return optMetaSetMaxSizeAmplificationPercent(); }
    if (std.mem.eql(u8, name, "set_compression_size_percent")) { return optMetaSetCompressionSizePercent(); }
    if (std.mem.eql(u8, name, "set_stop_style")) { return optMetaSetStopStyle(); }
    if (std.mem.eql(u8, name, "set_exclusive_manual_compaction")) { return optMetaSetExclusiveManualCompaction(); }
    if (std.mem.eql(u8, name, "set_bottommost_level_compaction")) { return optMetaSetBottommostLevelCompaction(); }
    if (std.mem.eql(u8, name, "set_change_level")) { return optMetaSetChangeLevel(); }
    if (std.mem.eql(u8, name, "set_target_level")) { return optMetaSetTargetLevel(); }
    if (std.mem.eql(u8, name, "set_abort_on_pause")) { return optMetaSetAbortOnPause(); }
    if (std.mem.eql(u8, name, "set_flush")) { return optMetaSetFlush(); }
    if (std.mem.eql(u8, name, "set_timeout")) { return optMetaSetTimeout(); }
    return null;
}

pub fn countOptionsInCategory(cat: OptionCategory): usize {
    let n: usize = 0;
    if (optMetaNewWriteBufferManager().category == cat) { n += 1; }
    if (optMetaNewWriteBufferManagerWithCache().category == cat) { n += 1; }
    if (optMetaGetUsage().category == cat) { n += 1; }
    if (optMetaGetBufferSize().category == cat) { n += 1; }
    if (optMetaSetBufferSize().category == cat) { n += 1; }
    if (optMetaEnabled().category == cat) { n += 1; }
    if (optMetaSetAllowStall().category == cat) { n += 1; }
    if (optMetaNewLruCache().category == cat) { n += 1; }
    if (optMetaNewLruCacheOpts().category == cat) { n += 1; }
    if (optMetaNewHyperClockCache().category == cat) { n += 1; }
    if (optMetaGetPinnedUsage().category == cat) { n += 1; }
    if (optMetaSetCapacity().category == cat) { n += 1; }
    if (optMetaSetBlockSize().category == cat) { n += 1; }
    if (optMetaSetMetadataBlockSize().category == cat) { n += 1; }
    if (optMetaSetPartitionFilters().category == cat) { n += 1; }
    if (optMetaSetBlockCache().category == cat) { n += 1; }
    if (optMetaDisableCache().category == cat) { n += 1; }
    if (optMetaSetBloomFilter().category == cat) { n += 1; }
    if (optMetaSetRibbonFilter().category == cat) { n += 1; }
    if (optMetaSetHybridRibbonFilter().category == cat) { n += 1; }
    if (optMetaSetCacheIndexAndFilterBlocks().category == cat) { n += 1; }
    if (optMetaSetCacheIndexAndFilterBlocksWithHighPriority().category == cat) { n += 1; }
    if (optMetaSetIndexType().category == cat) { n += 1; }
    if (optMetaSetPinL0FilterAndIndexBlocksInCache().category == cat) { n += 1; }
    if (optMetaSetPinTopLevelIndexAndFilter().category == cat) { n += 1; }
    if (optMetaSetFormatVersion().category == cat) { n += 1; }
    if (optMetaSetBlockRestartInterval().category == cat) { n += 1; }
    if (optMetaSetIndexBlockRestartInterval().category == cat) { n += 1; }
    if (optMetaSetDataBlockIndexType().category == cat) { n += 1; }
    if (optMetaSetDataBlockHashRatio().category == cat) { n += 1; }
    if (optMetaSetWholeKeyFiltering().category == cat) { n += 1; }
    if (optMetaSetChecksumType().category == cat) { n += 1; }
    if (optMetaSetOptimizeFiltersForMemory().category == cat) { n += 1; }
    if (optMetaSetTopLevelIndexPinningTier().category == cat) { n += 1; }
    if (optMetaSetPartitionPinningTier().category == cat) { n += 1; }
    if (optMetaSetUnpartitionedPinningTier().category == cat) { n += 1; }
    if (optMetaSetHashRatio().category == cat) { n += 1; }
    if (optMetaSetMaxSearchDepth().category == cat) { n += 1; }
    if (optMetaSetCuckooBlockSize().category == cat) { n += 1; }
    if (optMetaSetIdentityAsFirstHash().category == cat) { n += 1; }
    if (optMetaSetUseModuleHash().category == cat) { n += 1; }
    if (optMetaIncreaseParallelism().category == cat) { n += 1; }
    if (optMetaOptimizeLevelStyleCompaction().category == cat) { n += 1; }
    if (optMetaOptimizeUniversalStyleCompaction().category == cat) { n += 1; }
    if (optMetaCreateIfMissing().category == cat) { n += 1; }
    if (optMetaCreateMissingColumnFamilies().category == cat) { n += 1; }
    if (optMetaSetErrorIfExists().category == cat) { n += 1; }
    if (optMetaSetParanoidChecks().category == cat) { n += 1; }
    if (optMetaSetDbPaths().category == cat) { n += 1; }
    if (optMetaSetCfPaths().category == cat) { n += 1; }
    if (optMetaSetEnv().category == cat) { n += 1; }
    if (optMetaSetCompressionType().category == cat) { n += 1; }
    if (optMetaSetCompressionOptionsParallelThreads().category == cat) { n += 1; }
    if (optMetaSetWalCompressionType().category == cat) { n += 1; }
    if (optMetaSetBottommostCompressionType().category == cat) { n += 1; }
    if (optMetaSetCompressionPerLevel().category == cat) { n += 1; }
    if (optMetaSetCompressionOptions().category == cat) { n += 1; }
    if (optMetaSetBottommostCompressionOptions().category == cat) { n += 1; }
    if (optMetaSetZstdMaxTrainBytes().category == cat) { n += 1; }
    if (optMetaSetBottommostZstdMaxTrainBytes().category == cat) { n += 1; }
    if (optMetaSetCompactionReadaheadSize().category == cat) { n += 1; }
    if (optMetaSetLevelCompactionDynamicLevelBytes().category == cat) { n += 1; }
    if (optMetaSetPeriodicCompactionSeconds().category == cat) { n += 1; }
    if (optMetaSetComparator().category == cat) { n += 1; }
    if (optMetaSetComparatorWithTs().category == cat) { n += 1; }
    if (optMetaSetOptimizeFiltersForHits().category == cat) { n += 1; }
    if (optMetaSetDeleteObsoleteFilesPeriodMicros().category == cat) { n += 1; }
    if (optMetaPrepareForBulkLoad().category == cat) { n += 1; }
    if (optMetaSetMaxOpenFiles().category == cat) { n += 1; }
    if (optMetaSetMaxFileOpeningThreads().category == cat) { n += 1; }
    if (optMetaSetUseFsync().category == cat) { n += 1; }
    if (optMetaGetUseFsync().category == cat) { n += 1; }
    if (optMetaSetLogLevel().category == cat) { n += 1; }
    if (optMetaSetBytesPerSync().category == cat) { n += 1; }
    if (optMetaSetWalBytesPerSync().category == cat) { n += 1; }
    if (optMetaSetWritableFileMaxBufferSize().category == cat) { n += 1; }
    if (optMetaSetAllowConcurrentMemtableWrite().category == cat) { n += 1; }
    if (optMetaSetEnableWriteThreadAdaptiveYield().category == cat) { n += 1; }
    if (optMetaSetMaxSequentialSkipInIterations().category == cat) { n += 1; }
    if (optMetaSetUseDirectReads().category == cat) { n += 1; }
    if (optMetaSetUseDirectIoForFlushAndCompaction().category == cat) { n += 1; }
    if (optMetaSetIsFdCloseOnExec().category == cat) { n += 1; }
    if (optMetaSetTableCacheNumShardBits().category == cat) { n += 1; }
    if (optMetaSetTargetFileSizeMultiplier().category == cat) { n += 1; }
    if (optMetaSetMinWriteBufferNumber().category == cat) { n += 1; }
    if (optMetaSetMaxWriteBufferNumber().category == cat) { n += 1; }
    if (optMetaSetWriteBufferSize().category == cat) { n += 1; }
    if (optMetaSetDbWriteBufferSize().category == cat) { n += 1; }
    if (optMetaSetMaxBytesForLevelBase().category == cat) { n += 1; }
    if (optMetaSetMaxBytesForLevelMultiplier().category == cat) { n += 1; }
    if (optMetaSetMaxManifestFileSize().category == cat) { n += 1; }
    if (optMetaSetTargetFileSizeBase().category == cat) { n += 1; }
    if (optMetaSetMinWriteBufferNumberToMerge().category == cat) { n += 1; }
    if (optMetaSetLevelZeroFileNumCompactionTrigger().category == cat) { n += 1; }
    if (optMetaSetCompactionPri().category == cat) { n += 1; }
    if (optMetaSetLevelZeroSlowdownWritesTrigger().category == cat) { n += 1; }
    if (optMetaSetLevelZeroStopWritesTrigger().category == cat) { n += 1; }
    if (optMetaSetCompactionStyle().category == cat) { n += 1; }
    if (optMetaSetUniversalCompactionOptions().category == cat) { n += 1; }
    if (optMetaSetFifoCompactionOptions().category == cat) { n += 1; }
    if (optMetaSetUnorderedWrite().category == cat) { n += 1; }
    if (optMetaSetMaxSubcompactions().category == cat) { n += 1; }
    if (optMetaSetMaxBackgroundJobs().category == cat) { n += 1; }
    if (optMetaSetDisableAutoCompactions().category == cat) { n += 1; }
    if (optMetaSetMemtableHugePageSize().category == cat) { n += 1; }
    if (optMetaSetMaxSuccessiveMerges().category == cat) { n += 1; }
    if (optMetaSetBloomLocality().category == cat) { n += 1; }
    if (optMetaSetInplaceUpdateSupport().category == cat) { n += 1; }
    if (optMetaSetInplaceUpdateLocks().category == cat) { n += 1; }
    if (optMetaSetMaxBytesForLevelMultiplierAdditional().category == cat) { n += 1; }
    if (optMetaSetMaxWriteBufferSizeToMaintain().category == cat) { n += 1; }
    if (optMetaSetEnablePipelinedWrite().category == cat) { n += 1; }
    if (optMetaSetMemtableFactory().category == cat) { n += 1; }
    if (optMetaSetCuckooTableFactory().category == cat) { n += 1; }
    if (optMetaSetPlainTableFactory().category == cat) { n += 1; }
    if (optMetaSetMinLevelToCompress().category == cat) { n += 1; }
    if (optMetaSetReportBgIoStats().category == cat) { n += 1; }
    if (optMetaSetMaxTotalWalSize().category == cat) { n += 1; }
    if (optMetaSetWalRecoveryMode().category == cat) { n += 1; }
    if (optMetaEnableStatistics().category == cat) { n += 1; }
    if (optMetaGetStatistics().category == cat) { n += 1; }
    if (optMetaSetStatisticsLevel().category == cat) { n += 1; }
    if (optMetaGetTickerCount().category == cat) { n += 1; }
    if (optMetaGetHistogramData().category == cat) { n += 1; }
    if (optMetaSetStatsDumpPeriodSec().category == cat) { n += 1; }
    if (optMetaSetStatsPersistPeriodSec().category == cat) { n += 1; }
    if (optMetaSetAdviseRandomOnOpen().category == cat) { n += 1; }
    if (optMetaSetUseAdaptiveMutex().category == cat) { n += 1; }
    if (optMetaSetNumLevels().category == cat) { n += 1; }
    if (optMetaSetMemtablePrefixBloomRatio().category == cat) { n += 1; }
    if (optMetaSetMaxCompactionBytes().category == cat) { n += 1; }
    if (optMetaSetWalTtlSeconds().category == cat) { n += 1; }
    if (optMetaSetWalSizeLimitMb().category == cat) { n += 1; }
    if (optMetaSetManifestPreallocationSize().category == cat) { n += 1; }
    if (optMetaSetSkipStatsUpdateOnDbOpen().category == cat) { n += 1; }
    if (optMetaSetKeepLogFileNum().category == cat) { n += 1; }
    if (optMetaSetAllowMmapWrites().category == cat) { n += 1; }
    if (optMetaSetAllowMmapReads().category == cat) { n += 1; }
    if (optMetaSetManualWalFlush().category == cat) { n += 1; }
    if (optMetaSetAtomicFlush().category == cat) { n += 1; }
    if (optMetaSetRowCache().category == cat) { n += 1; }
    if (optMetaSetRatelimiter().category == cat) { n += 1; }
    if (optMetaSetAutoTunedRatelimiter().category == cat) { n += 1; }
    if (optMetaSetMaxLogFileSize().category == cat) { n += 1; }
    if (optMetaSetLogFileTimeToRoll().category == cat) { n += 1; }
    if (optMetaSetRecycleLogFileNum().category == cat) { n += 1; }
    if (optMetaSetSoftPendingCompactionBytesLimit().category == cat) { n += 1; }
    if (optMetaSetHardPendingCompactionBytesLimit().category == cat) { n += 1; }
    if (optMetaSetArenaBlockSize().category == cat) { n += 1; }
    if (optMetaSetDumpMallocStats().category == cat) { n += 1; }
    if (optMetaSetExperimentalMempurgeThreshold().category == cat) { n += 1; }
    if (optMetaSetMemtableWholeKeyFiltering().category == cat) { n += 1; }
    if (optMetaSetEnableBlobFiles().category == cat) { n += 1; }
    if (optMetaSetMinBlobSize().category == cat) { n += 1; }
    if (optMetaSetBlobFileSize().category == cat) { n += 1; }
    if (optMetaSetBlobCompressionType().category == cat) { n += 1; }
    if (optMetaSetEnableBlobGc().category == cat) { n += 1; }
    if (optMetaSetBlobGcAgeCutoff().category == cat) { n += 1; }
    if (optMetaSetBlobGcForceThreshold().category == cat) { n += 1; }
    if (optMetaSetBlobCompactionReadaheadSize().category == cat) { n += 1; }
    if (optMetaSetBlobCache().category == cat) { n += 1; }
    if (optMetaSetAllowIngestBehind().category == cat) { n += 1; }
    if (optMetaSetWriteBufferManager().category == cat) { n += 1; }
    if (optMetaSetAvoidUnnecessaryBlockingIo().category == cat) { n += 1; }
    if (optMetaSetTrackAndVerifyWalsInManifest().category == cat) { n += 1; }
    if (optMetaGetTrackAndVerifyWalsInManifest().category == cat) { n += 1; }
    if (optMetaSetWriteDbidToManifest().category == cat) { n += 1; }
    if (optMetaGetWriteDbidToManifest().category == cat) { n += 1; }
    if (optMetaSetInfoLogger().category == cat) { n += 1; }
    if (optMetaGetInfoLogger().category == cat) { n += 1; }
    if (optMetaSetWait().category == cat) { n += 1; }
    if (optMetaSetSync().category == cat) { n += 1; }
    if (optMetaDisableWal().category == cat) { n += 1; }
    if (optMetaSetIgnoreMissingColumnFamilies().category == cat) { n += 1; }
    if (optMetaSetNoSlowdown().category == cat) { n += 1; }
    if (optMetaSetLowPri().category == cat) { n += 1; }
    if (optMetaSetMemtableInsertHintPerBatch().category == cat) { n += 1; }
    if (optMetaSetNumShardBits().category == cat) { n += 1; }
    if (optMetaFillCache().category == cat) { n += 1; }
    if (optMetaSetIterateRange().category == cat) { n += 1; }
    if (optMetaSetReadTier().category == cat) { n += 1; }
    if (optMetaSetPrefixSameAsStart().category == cat) { n += 1; }
    if (optMetaSetTotalOrderSeek().category == cat) { n += 1; }
    if (optMetaSetMaxSkippableInternalKeys().category == cat) { n += 1; }
    if (optMetaSetBackgroundPurgeOnIteratorCleanup().category == cat) { n += 1; }
    if (optMetaSetVerifyChecksums().category == cat) { n += 1; }
    if (optMetaSetReadaheadSize().category == cat) { n += 1; }
    if (optMetaSetAutoReadaheadSize().category == cat) { n += 1; }
    if (optMetaSetDeadline().category == cat) { n += 1; }
    if (optMetaSetIoTimeout().category == cat) { n += 1; }
    if (optMetaSetTailing().category == cat) { n += 1; }
    if (optMetaSetPinData().category == cat) { n += 1; }
    if (optMetaSetAsyncIo().category == cat) { n += 1; }
    if (optMetaSetMoveFiles().category == cat) { n += 1; }
    if (optMetaSetSnapshotConsistency().category == cat) { n += 1; }
    if (optMetaSetAllowGlobalSeqno().category == cat) { n += 1; }
    if (optMetaSetAllowBlockingFlush().category == cat) { n += 1; }
    if (optMetaSetIngestBehind().category == cat) { n += 1; }
    if (optMetaSetMaxTableFilesSize().category == cat) { n += 1; }
    if (optMetaSetSizeRatio().category == cat) { n += 1; }
    if (optMetaSetMinMergeWidth().category == cat) { n += 1; }
    if (optMetaSetMaxMergeWidth().category == cat) { n += 1; }
    if (optMetaSetMaxSizeAmplificationPercent().category == cat) { n += 1; }
    if (optMetaSetCompressionSizePercent().category == cat) { n += 1; }
    if (optMetaSetStopStyle().category == cat) { n += 1; }
    if (optMetaSetExclusiveManualCompaction().category == cat) { n += 1; }
    if (optMetaSetBottommostLevelCompaction().category == cat) { n += 1; }
    if (optMetaSetChangeLevel().category == cat) { n += 1; }
    if (optMetaSetTargetLevel().category == cat) { n += 1; }
    if (optMetaSetAbortOnPause().category == cat) { n += 1; }
    if (optMetaSetFlush().category == cat) { n += 1; }
    if (optMetaSetTimeout().category == cat) { n += 1; }
    return n;
}
