// Type definitions for CP

export enum ErrorKind {
    NotFound,
    Corruption,
    NotSupported,
    InvalidArgument,
    IOError,
    MergeInProgress,
    Incomplete,
    ShutdownInProgress,
    TimedOut,
    Aborted,
    Busy,
    Expired,
    TryAgain,
    CompactionTooLarge,
    ColumnFamilyDropped,
    Unknown
}

export fn errorKindName(kind: ErrorKind): &[]u8;
export fn errorKindCode(kind: ErrorKind): u8;
export fn errorKindFromPrefix(msg: &[]u8): ErrorKind;
export class RocksError {
    kind_val: ErrorKind,
    message: &[]u8,
    subcode: u16,
    severity: u8,
    fn init(msg: &[]u8): RocksError;
    fn withKind(k: ErrorKind, msg: &[]u8): RocksError;
    fn notFound(msg: &[]u8): RocksError;
    fn corruption(msg: &[]u8): RocksError;
    fn notSupported(msg: &[]u8): RocksError;
    fn invalidArgument(msg: &[]u8): RocksError;
    fn ioError(msg: &[]u8): RocksError;
    fn busy(msg: &[]u8): RocksError;
    fn timedOut(msg: &[]u8): RocksError;
    fn aborted(msg: &[]u8): RocksError;
    fn expired(msg: &[]u8): RocksError;
    fn tryAgain(msg: &[]u8): RocksError;
    fn cfDropped(msg: &[]u8): RocksError;
    fn kind(): ErrorKind;
    fn intoString(): &[]u8;
    fn asStr(): &[]u8;
    fn isNotFound(): bool;
    fn isBusy(): bool;
    fn isTimedOut(): bool;
    fn isCorruption(): bool;
    fn isIoError(): bool;
    fn isRetryable(): bool;
}

export class Status {
    ok_flag: bool,
    err_val: RocksError?,
    fn ok(): Status;
    fn fail(e: RocksError): Status;
    fn isOk(): bool;
    fn isErr(): bool;
    fn errorKind(): ErrorKind?;
}

export class CSlice {
    data: &[]u8,
    fn fromBytes(b: &[]u8): CSlice;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asBytes(): &[]u8;
}

export class CStrLike {
    raw: &[]u8,
    has_nul: bool,
    fn fromStr(s: &[]u8): CStrLike;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn convertRocksdbError(raw_msg: (&[]u8)?): Status;
export fn bytesCompare(a: &[]u8, b: &[]u8): i32;
export fn bytesEqual(a: &[]u8, b: &[]u8): bool;
export fn bytesStartsWith(haystack: &[]u8, prefix: &[]u8): bool;
export fn fnv1aHash64(data: &[]u8): u64;
export fn crc32cCompute(data: &[]u8): u32;
export fn encodeVarint64(val: u64, out: &mut [10]u8): usize;
export fn decodeVarint64(buf: &[]u8, consumed: &mut usize): u64;
export fn encodeFixed64Le(val: u64, out: &mut [8]u8);
export fn decodeFixed64Le(buf: &[]u8): u64;
export fn encodeFixed32Le(val: u32, out: &mut [4]u8);
export fn decodeFixed32Le(buf: &[]u8): u32;
export enum StatsLevel {
    DisableAll,
    ExceptHistogramOrTimers,
    ExceptTimers,
    ExceptDetailedTimers,
    ExceptTimeForMutex,
    All
}

export enum Ticker {
    BlockCacheMiss,
    BlockCacheHit,
    BlockCacheAdd,
    BlockCacheAddFailures,
    BlockCacheIndexMiss,
    BlockCacheIndexHit,
    BlockCacheIndexAdd,
    BlockCacheIndexBytesInsert,
    BlockCacheFilterMiss,
    BlockCacheFilterHit,
    BlockCacheFilterAdd,
    BlockCacheFilterBytesInsert,
    BlockCacheDataMiss,
    BlockCacheDataHit,
    BlockCacheDataAdd,
    BlockCacheDataBytesInsert,
    BlockCacheBytesRead,
    BlockCacheBytesWrite,
    BlockCacheCompressionDictMiss,
    BlockCacheCompressionDictHit,
    BlockCacheCompressionDictAdd,
    BlockCacheCompressionDictBytesInsert,
    BlockCacheAddRedundant,
    BlockCacheIndexAddRedundant,
    BlockCacheFilterAddRedundant,
    BlockCacheDataAddRedundant,
    BlockCacheCompressionDictAddRedundant,
    SecondaryCacheHits,
    SecondaryCacheFilterHits,
    SecondaryCacheIndexHits,
    SecondaryCacheDataHits,
    CompressedSecondaryCacheDummyHits,
    CompressedSecondaryCacheHits,
    CompressedSecondaryCachePromotions,
    CompressedSecondaryCachePromotionSkips,
    BloomFilterUseful,
    BloomFilterFullPositive,
    BloomFilterFullTruePositive,
    BloomFilterPrefixChecked,
    BloomFilterPrefixUseful,
    BloomFilterPrefixTruePositive,
    PersistentCacheHit,
    PersistentCacheMiss,
    SimBlockCacheHit,
    SimBlockCacheMiss,
    MemtableHit,
    MemtableMiss,
    GetHitL0,
    GetHitL1,
    GetHitL2AndUp,
    CompactionKeyDropNewerEntry,
    CompactionKeyDropObsolete,
    CompactionKeyDropRangeDel,
    CompactionKeyDropUser,
    CompactionRangeDelDropObsolete,
    CompactionOptimizedDelDropObsolete,
    CompactionCancelled,
    CompactionAborted,
    NumberKeysWritten,
    NumberKeysRead,
    NumberKeysUpdated,
    BytesWritten,
    BytesRead,
    NumberDbSeek,
    NumberDbNext,
    NumberDbPrev,
    NumberDbSeekFound,
    NumberDbNextFound,
    NumberDbPrevFound,
    IterBytesRead,
    NumberIterSkip,
    NumberOfReseeksInIteration,
    NoIteratorCreated,
    NoIteratorDeleted,
    NoFileOpens,
    NoFileErrors,
    StallMicros,
    DbMutexWaitMicros,
    NumberMultigetCalls,
    NumberMultigetKeysRead,
    NumberMultigetBytesRead,
    NumberMultigetKeysFound,
    NumberMergeFailures,
    GetUpdatesSinceCalls,
    WalFileSynced,
    WalFileBytes,
    WalPrecreateHit,
    WalPrecreateMiss,
    WalPrecreateWaited,
    WalPrecreateWaitMicros,
    WalPrecreateFailed,
    WriteDoneBySelf,
    WriteDoneByOther,
    WriteWithWal,
    CompactReadBytes,
    CompactWriteBytes,
    FlushWriteBytes,
    CompactReadBytesMarked,
    CompactReadBytesPeriodic,
    CompactReadBytesTtl,
    CompactWriteBytesMarked,
    CompactWriteBytesPeriodic,
    CompactWriteBytesTtl,
    NumberDirectLoadTableProperties,
    NumberSuperversionAcquires,
    NumberSuperversionReleases,
    NumberSuperversionCleanups,
    NumberBlockCompressed,
    NumberBlockDecompressed,
    BytesCompressedFrom,
    BytesCompressedTo,
    BytesCompressionBypassed,
    BytesCompressionRejected,
    NumberBlockCompressionBypassed,
    NumberBlockCompressionRejected,
    BytesDecompressedFrom,
    BytesDecompressedTo,
    MergeOperationTotalTime,
    FilterOperationTotalTime,
    CompactionCpuTotalTime,
    RowCacheHit,
    RowCacheMiss,
    ReadAmpEstimateUsefulBytes,
    ReadAmpTotalReadBytes,
    NumberRateLimiterDrains,
    RateLimiterBytesRead,
    RateLimiterBytesWrite,
    RateLimiterRequestsRead,
    RateLimiterRequestsWrite,
    RateLimiterDelayedRequestsRead,
    RateLimiterDelayedRequestsWrite,
    RateLimiterTotalWaitMicrosRead,
    RateLimiterTotalWaitMicrosWrite,
    BlobDbNumPut,
    BlobDbNumWrite,
    BlobDbNumGet,
    BlobDbNumMultiget,
    BlobDbNumSeek,
    BlobDbNumNext,
    BlobDbNumPrev,
    BlobDbNumKeysWritten,
    BlobDbNumKeysRead,
    BlobDbBytesWritten,
    BlobDbBytesRead,
    BlobDbWriteInlinedDeprecated,
    BlobDbWriteInlinedTtlDeprecated,
    BlobDbWriteBlob,
    BlobDbWriteBlobTtl,
    BlobDbBlobFileBytesWritten,
    BlobDbBlobFileBytesRead,
    BlobDbBlobFileSynced,
    BlobDbBlobIndexExpiredCount,
    BlobDbBlobIndexExpiredSize,
    BlobDbBlobIndexEvictedCount,
    BlobDbBlobIndexEvictedSize,
    BlobDbGcNumFiles,
    BlobDbGcNumNewFiles,
    BlobDbGcFailures,
    BlobDbGcNumKeysRelocated,
    BlobDbGcBytesRelocated,
    BlobDbFifoNumFilesEvicted,
    BlobDbFifoNumKeysEvicted,
    BlobDbFifoBytesEvicted,
    BlobDbCacheMiss,
    BlobDbCacheHit,
    BlobDbCacheAdd,
    BlobDbCacheAddFailures,
    BlobDbCacheBytesRead,
    BlobDbCacheBytesWrite,
    TxnPrepareMutexOverhead,
    TxnOldCommitMapMutexOverhead,
    TxnDuplicateKeyOverhead,
    TxnSnapshotMutexOverhead,
    TxnGetTryAgain,
    FilesMarkedTrash,
    FilesDeletedFromTrashQueue,
    FilesDeletedImmediately,
    ErrorHandlerBgErrorCount,
    ErrorHandlerBgIoErrorCount,
    ErrorHandlerBgRetryableIoErrorCount,
    ErrorHandlerAutoresumeCount,
    ErrorHandlerAutoresumeRetryTotalCount,
    ErrorHandlerAutoresumeSuccessCount,
    MemtablePayloadBytesAtFlush,
    MemtableGarbageBytesAtFlush,
    VerifyChecksumReadBytes,
    BackupReadBytes,
    BackupWriteBytes,
    RemoteCompactReadBytes,
    RemoteCompactWriteBytes,
    RemoteCompactResumedBytes,
    HotFileReadBytes,
    WarmFileReadBytes,
    CoolFileReadBytes,
    ColdFileReadBytes,
    IceFileReadBytes,
    HotFileReadCount,
    WarmFileReadCount,
    CoolFileReadCount,
    ColdFileReadCount,
    IceFileReadCount,
    LastLevelReadBytes,
    LastLevelReadCount,
    NonLastLevelReadBytes,
    NonLastLevelReadCount,
    LastLevelSeekFiltered,
    LastLevelSeekFilterMatch,
    LastLevelSeekData,
    LastLevelSeekDataUsefulNoFilter,
    LastLevelSeekDataUsefulFilterMatch,
    NonLastLevelSeekFiltered,
    NonLastLevelSeekFilterMatch,
    NonLastLevelSeekData,
    NonLastLevelSeekDataUsefulNoFilter,
    NonLastLevelSeekDataUsefulFilterMatch,
    BlockChecksumComputeCount,
    BlockChecksumMismatchCount,
    MultigetCoroutineCount,
    ReadAsyncMicros,
    AsyncReadErrorCount,
    TableOpenPrefetchTailMiss,
    TableOpenPrefetchTailHit,
    TimestampFilterTableChecked,
    TimestampFilterTableFiltered,
    ReadaheadTrimmed,
    FifoMaxSizeCompactions,
    FifoTtlCompactions,
    FifoChangeTemperatureCompactions,
    PrefetchBytes,
    PrefetchBytesUseful,
    PrefetchHits,
    SstFooterCorruptionCount,
    FileReadCorruptionRetryCount,
    FileReadCorruptionRetrySuccessCount,
    NumberWbwiIngest,
    SstUserDefinedIndexLoadFailCount,
    MultiscanPrepareCalls,
    MultiscanPrepareErrors,
    MultiscanBlocksPrefetched,
    MultiscanBlocksFromCache,
    MultiscanPrefetchBytes,
    MultiscanPrefetchBlocksWasted,
    MultiscanIoRequests,
    MultiscanIoCoalescedNonadjacent,
    MultiscanSeekErrors,
    PrefetchMemoryBytesGranted,
    PrefetchMemoryBytesReleased,
    PrefetchMemoryRequestsBlocked,
    ReadPathRangeTombstonesInserted,
    ReadPathRangeTombstonesDiscarded,
    FileOpenMetadataRetrieved,
    FileOpenMetadataPassed,
    ManifestValidationFailureCount,
    FlushReasonWriteBufferFull,
    FlushReasonWriteBufferManager,
    FlushReasonMemtableMaxRangeDeletions,
    AtomicFlushRequestReasonWriteBufferFull,
    AtomicFlushRequestReasonWriteBufferManager,
    AtomicFlushRequestReasonMemtableMaxRangeDeletions,
    AtomicFlushRequestReasonOther,
    CheckpointReadBytes,
    CheckpointWriteBytes,
    FileSubmitAsyncReadFallback
}

export fn tickerToString(t: Ticker): &[]u8;
export fn tickerToIndex(t: Ticker): usize;
export fn tickerFromName(name: &[]u8): Ticker?;
export enum Histogram {
    DbGet,
    DbWrite,
    CompactionTime,
    CompactionCpuTime,
    SubcompactionSetupTime,
    TableSyncMicros,
    CompactionOutfileSyncMicros,
    WalFileSyncMicros,
    ManifestFileSyncMicros,
    TableOpenIoMicros,
    DbMultiget,
    ReadBlockCompactionMicros,
    ReadBlockGetMicros,
    WriteRawBlockMicros,
    NumFilesInSingleCompaction,
    DbSeek,
    WriteStall,
    SstReadMicros,
    FileReadFlushMicros,
    FileReadCompactionMicros,
    FileReadDbOpenMicros,
    FileReadGetMicros,
    FileReadMultigetMicros,
    FileReadDbIteratorMicros,
    FileReadVerifyDbChecksumMicros,
    FileReadVerifyFileChecksumsMicros,
    SstWriteMicros,
    FileWriteFlushMicros,
    FileWriteCompactionMicros,
    FileWriteDbOpenMicros,
    NumSubcompactionsScheduled,
    BytesPerRead,
    BytesPerWrite,
    BytesPerMultiget,
    CompressionTimesNanos,
    DecompressionTimesNanos,
    ReadNumMergeOperands,
    BlobDbKeySize,
    BlobDbValueSize,
    BlobDbWriteMicros,
    BlobDbGetMicros,
    BlobDbMultigetMicros,
    BlobDbSeekMicros,
    BlobDbNextMicros,
    BlobDbPrevMicros,
    BlobDbBlobFileWriteMicros,
    BlobDbBlobFileReadMicros,
    BlobDbBlobFileSyncMicros,
    BlobDbCompressionMicros,
    BlobDbDecompressionMicros,
    FlushTime,
    SstBatchSize,
    MultigetIoBatchSize,
    NumIndexAndFilterBlocksReadPerLevel,
    NumSstReadPerLevel,
    NumLevelReadPerMultiget,
    ErrorHandlerAutoresumeRetryCount,
    AsyncReadBytes,
    PollWaitMicros,
    PrefetchedBytesDiscarded,
    AsyncPrefetchAbortMicros,
    TableOpenPrefetchTailReadBytes
}

export fn histogramToString(h: Histogram): &[]u8;
export fn histogramToIndex(h: Histogram): usize;
export fn histogramFromName(name: &[]u8): Histogram?;
export class HistogramData {
    median_val: f64,
    p95_val: f64,
    p99_val: f64,
    average_val: f64,
    std_dev_val: f64,
    max_val: f64,
    count_val: u64,
    sum_val: u64,
    min_val: f64,
    fn init(): HistogramData;
    fn record(_: auto, sample: u64);
    fn median(): f64;
    fn p95(): f64;
    fn p99(): f64;
    fn average(): f64;
    fn stdDev(): f64;
    fn max(): f64;
    fn count(): u64;
    fn sum(): u64;
    fn min(): f64;
}

export class Statistics {
    level: StatsLevel,
    tickers: [TICKER_COUNT]u64,
    histograms: [HISTOGRAM_COUNT]HistogramData,
    fn init(): Statistics;
    fn setStatsLevel(_: auto, lvl: StatsLevel);
    fn getStatsLevel(): StatsLevel;
    fn recordTicker(_: auto, t: Ticker, delta: u64);
    fn getTickerCount(t: Ticker): u64;
    fn getAndResetTickerCount(_: auto, t: Ticker): u64;
    fn recordHistogram(_: auto, h: Histogram, sample: u64);
    fn getHistogramData(h: Histogram): HistogramData;
    fn reset(_: auto);
}

export class PropName {
    raw: &[]u8,
    fn new(s: &[]u8): PropName;
    fn asStr(): &[]u8;
    fn len(): usize;
}

export class PropertyName {
    buf: [96]u8,
    len_val: usize,
    fn fromSlice(s: &[]u8): PropertyName;
    fn asStr(_: auto): &[]u8;
}

export fn numFilesAtLevel(level: usize): PropertyName;
export fn compressionRatioAtLevel(level: usize): PropertyName;
export fn isKnownProperty(name: &[]u8): bool;
export enum PerfStatsLevel {
    Uninitialized,
    Disable,
    EnableCount,
    EnableTimeExceptForMutex,
    EnableTimeAndCPUTimeExceptForMutex,
    EnableTime,
    OutOfBound
}

export enum PerfMetric {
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
    TotalMetricCount
}

export fn perfMetricIndex(m: PerfMetric): usize;
export fn perfMetricName(m: PerfMetric): &[]u8;
export fn perfMetricFromName(name: &[]u8): PerfMetric?;
export class PerfContext {
    level: PerfStatsLevel,
    metrics: [PERF_METRIC_COUNT]u64,
    fn init(): PerfContext;
    fn setPerfStats(_: auto, lvl: PerfStatsLevel);
    fn getPerfStats(): PerfStatsLevel;
    fn reset(_: auto);
    fn addMetric(_: auto, m: PerfMetric, delta: u64);
    fn metric(m: PerfMetric): u64;
    fn totalNonZeroMetrics(): usize;
}

export class MemoryUsageStats {
    mem_table_total: u64,
    mem_table_unflushed: u64,
    mem_table_readers_total: u64,
    cache_total: u64,
    fn init(): MemoryUsageStats;
    fn approximateMemTableTotal(): u64;
    fn approximateMemTableUnflushed(): u64;
    fn approximateMemTableReadersTotal(): u64;
    fn approximateCacheTotal(): u64;
    fn totalBytes(): u64;
}

export enum LogLevel {
    Debug,
    Info,
    Warn,
    Error,
    Fatal,
    Header
}

export enum ReadTier {
    All,
    BlockCache,
    Persisted,
    Memtable
}

export enum CompactionPri {
    ByCompensatedSize,
    OldestLargestSeqFirst,
    OldestSmallestSeqFirst,
    MinOverlappingRatio,
    RoundRobin
}

export enum BlockBasedIndexType {
    BinarySearch,
    HashSearch,
    TwoLevelIndexSearch
}

export enum DataBlockIndexType {
    BinarySearch,
    BinaryAndHash
}

export enum BlockBasedTablePinningTier {
    Fallback,
    None,
    FlushAndSimilar,
    All
}

export enum ChecksumType {
    NoChecksum,
    CRC32c,
    XXHash,
    XXHash64,
    XXH3
}

export enum KeyEncodingType {
    Plain,
    Prefix
}

export enum DBCompressionType {
    None,
    Snappy,
    Zlib,
    Bz2,
    Lz4,
    Lz4hc,
    Zstd
}

export enum DBCompactionStyle {
    Level,
    Universal,
    Fifo
}

export enum DBRecoveryMode {
    TolerateCorruptedTailRecords,
    AbsoluteConsistency,
    PointInTime,
    SkipAnyCorruptedRecord
}

export enum UniversalCompactionStopStyle {
    Similar,
    Total
}

export enum BottommostLevelCompaction {
    Skip,
    IfHaveCompactionFilter,
    Force,
    ForceOptimized
}

export enum MemtableFactoryKind {
    SkipList,
    Vector,
    HashSkipList,
    HashLinkList
}

export enum AccessHint {
    None,
    Normal,
    Sequential,
    WillNeed
}

export enum InfoLogLevel {
    Debug,
    Info,
    Warn,
    Error,
    Fatal,
    Header
}

export fn compressionTypeName(c: DBCompressionType): &[]u8;
export fn compactionStyleName(s: DBCompactionStyle): &[]u8;
export fn recoveryModeName(m: DBRecoveryMode): &[]u8;
export class Cache {
    capacity: usize,
    usage: usize,
    pinned_usage: usize,
    num_shard_bits: i32,
    strict_capacity_limit: bool,
    high_pri_pool_ratio: f64,
    low_pri_pool_ratio: f64,
    is_hyper_clock: bool,
    hits: u64,
    misses: u64,
    fn newLruCache(capacity: usize): Cache;
    fn newHyperClockCache(capacity: usize, estimated_entry_charge: usize): Cache;
    fn setCapacity(_: auto, cap: usize);
    fn getCapacity(): usize;
    fn getUsage(): usize;
    fn getPinnedUsage(): usize;
    fn charge(_: auto, bytes: usize): bool;
    fn release(_: auto, bytes: usize);
    fn pin(_: auto, bytes: usize);
    fn unpin(_: auto, bytes: usize);
    fn recordHit(_: auto);
    fn recordMiss(_: auto);
    fn hitRate(): f64;
}

export class WriteBufferManager {
    buffer_size: usize,
    usage: usize,
    allow_stall: bool,
    enabled_flag: bool,
    has_cache: bool,
    fn newWriteBufferManager(flush_size: usize, allow_stall: bool): WriteBufferManager;
    fn newWriteBufferManagerWithCache(flush_size: usize, allow_stall: bool): WriteBufferManager;
    fn getUsage(): usize;
    fn getBufferSize(): usize;
    fn setBufferSize(_: auto, new_size: usize);
    fn enabled(): bool;
    fn setAllowStall(_: auto, allow: bool);
    fn reserveMem(_: auto, mem: usize);
    fn freeMem(_: auto, mem: usize);
    fn shouldFlush(): bool;
}

export class Env {
    is_mem_env: bool,
    bg_threads: i32,
    high_pri_threads: i32,
    low_pri_threads: i32,
    bottom_pri_threads: i32,
    io_priority_lowered: bool,
    high_pri_io_lowered: bool,
    cpu_priority_lowered: bool,
    high_pri_cpu_lowered: bool,
    fn new(): Env;
    fn memEnv(): Env;
    fn setBackgroundThreads(_: auto, n: i32);
    fn setHighPriorityBackgroundThreads(_: auto, n: i32);
    fn setLowPriorityBackgroundThreads(_: auto, n: i32);
    fn setBottomPriorityBackgroundThreads(_: auto, n: i32);
    fn joinAllThreads(_: auto);
    fn lowerThreadPoolIoPriority(_: auto);
    fn lowerHighPriorityThreadPoolIoPriority(_: auto);
    fn lowerThreadPoolCpuPriority(_: auto);
    fn lowerHighPriorityThreadPoolCpuPriority(_: auto);
}

export class BlockBasedOptions {
    block_size: usize,
    block_size_deviation: i32,
    metadata_block_size: u64,
    partition_filters: bool,
    has_block_cache: bool,
    block_cache_capacity: usize,
    disable_cache: bool,
    bloom_bits_per_key: f64,
    bloom_block_based: bool,
    ribbon_bloom_equivalent_bits: f64,
    ribbon_bloom_before_level: i32,
    cache_index_and_filter_blocks: bool,
    cache_index_and_filter_blocks_with_high_priority: bool,
    index_type: BlockBasedIndexType,
    pin_l0_filter_and_index_blocks_in_cache: bool,
    pin_top_level_index_and_filter: bool,
    format_version: i32,
    block_restart_interval: i32,
    index_block_restart_interval: i32,
    data_block_index_type: DataBlockIndexType,
    data_block_hash_ratio: f64,
    whole_key_filtering: bool,
    checksum_type: ChecksumType,
    index_shortening_mode: u8,
    flush_block_policy_size: usize,
    optimize_filters_for_memory: bool,
    metadata_cache_top_level: BlockBasedTablePinningTier,
    metadata_cache_partition: BlockBasedTablePinningTier,
    metadata_cache_unpartitioned: BlockBasedTablePinningTier,
    fn init(): BlockBasedOptions;
    fn setBlockSize(_: auto, size: usize);
    fn setBlockSizeDeviation(_: auto, dev: i32);
    fn setMetadataBlockSize(_: auto, size: u64);
    fn setPartitionFilters(_: auto, v: bool);
    fn setBlockCache(_: auto, cache: Cache);
    fn disableCache(_: auto);
    fn setBloomFilter(_: auto, bits_per_key: f64, block_based: bool);
    fn setRibbonFilter(_: auto, bits: f64);
    fn setHybridRibbonFilter(_: auto, bits: f64, bloom_before_level: i32);
    fn setCacheIndexAndFilterBlocks(_: auto, v: bool);
    fn setCacheIndexAndFilterBlocksWithHighPriority(_: auto, v: bool);
    fn setIndexType(_: auto, t: BlockBasedIndexType);
    fn setPinL0FilterAndIndexBlocksInCache(_: auto, v: bool);
    fn setPinTopLevelIndexAndFilter(_: auto, v: bool);
    fn setFormatVersion(_: auto, ver: i32);
    fn setBlockRestartInterval(_: auto, interval: i32);
    fn setIndexBlockRestartInterval(_: auto, interval: i32);
    fn setDataBlockIndexType(_: auto, t: DataBlockIndexType);
    fn setDataBlockHashRatio(_: auto, ratio: f64);
    fn setWholeKeyFiltering(_: auto, v: bool);
    fn setChecksumType(_: auto, t: ChecksumType);
    fn setOptimizeFiltersForMemory(_: auto, v: bool);
    fn setTopLevelIndexPinningTier(_: auto, tier: BlockBasedTablePinningTier);
    fn setPartitionPinningTier(_: auto, tier: BlockBasedTablePinningTier);
    fn setUnpartitionedPinningTier(_: auto, tier: BlockBasedTablePinningTier);
}

export class CuckooTableOptions {
    hash_ratio: f64,
    max_search_depth: u32,
    cuckoo_block_size: u32,
    identity_as_first_hash: bool,
    use_module_hash: bool,
    fn init(): CuckooTableOptions;
    fn setHashRatio(_: auto, r: f64);
    fn setMaxSearchDepth(_: auto, d: u32);
    fn setCuckooBlockSize(_: auto, s: u32);
    fn setIdentityAsFirstHash(_: auto, v: bool);
    fn setUseModuleHash(_: auto, v: bool);
}

export class PlainTableFactoryOptions {
    user_key_length: u32,
    bloom_bits_per_key: i32,
    hash_table_ratio: f64,
    index_sparseness: usize,
    huge_page_tlb_size: usize,
    encoding_type: KeyEncodingType,
    full_scan_mode: bool,
    store_index_in_file: bool,
    fn init(): PlainTableFactoryOptions;
}

export class FifoCompactOptions {
    max_table_files_size: u64,
    allow_compaction: bool,
    fn init(): FifoCompactOptions;
    fn setMaxTableFilesSize(_: auto, s: u64);
    fn setAllowCompaction(_: auto, v: bool);
}

export class UniversalCompactOptions {
    size_ratio: i32,
    min_merge_width: i32,
    max_merge_width: i32,
    max_size_amplification_percent: i32,
    compression_size_percent: i32,
    stop_style: UniversalCompactionStopStyle,
    fn init(): UniversalCompactOptions;
    fn setSizeRatio(_: auto, r: i32);
    fn setMinMergeWidth(_: auto, w: i32);
    fn setMaxMergeWidth(_: auto, w: i32);
    fn setMaxSizeAmplificationPercent(_: auto, p: i32);
    fn setCompressionSizePercent(_: auto, p: i32);
    fn setStopStyle(_: auto, s: UniversalCompactionStopStyle);
}

export class CompactOptions {
    exclusive_manual_compaction: bool,
    bottommost_level_compaction: BottommostLevelCompaction,
    change_level: bool,
    target_level: i32,
    fn init(): CompactOptions;
    fn setExclusiveManualCompaction(_: auto, v: bool);
    fn setBottommostLevelCompaction(_: auto, b: BottommostLevelCompaction);
    fn setChangeLevel(_: auto, v: bool);
    fn setTargetLevel(_: auto, lvl: i32);
}

export class FlushOptions {
    wait: bool,
    allow_write_stall: bool,
    fn init(): FlushOptions;
    fn setWait(_: auto, v: bool);
    fn setAllowWriteStall(_: auto, v: bool);
}

export class WaitForCompactOptions {
    abort_on_pause: bool,
    flush: bool,
    close_db: bool,
    timeout_us: u64,
    fn init(): WaitForCompactOptions;
    fn setAbortOnPause(_: auto, v: bool);
    fn setFlush(_: auto, v: bool);
    fn setCloseDb(_: auto, v: bool);
    fn setTimeout(_: auto, us: u64);
}

export class IngestExternalFileOptions {
    move_files: bool,
    snapshot_consistency: bool,
    allow_global_seqno: bool,
    allow_blocking_flush: bool,
    ingest_behind: bool,
    fail_if_not_bottommost_level: bool,
    fn init(): IngestExternalFileOptions;
    fn setMoveFiles(_: auto, v: bool);
    fn setSnapshotConsistency(_: auto, v: bool);
    fn setAllowGlobalSeqno(_: auto, v: bool);
    fn setAllowBlockingFlush(_: auto, v: bool);
    fn setIngestBehind(_: auto, v: bool);
    fn setFailIfNotBottommostLevel(_: auto, v: bool);
}

export class ReadOptions {
    fill_cache: bool,
    verify_checksums: bool,
    total_order_seek: bool,
    prefix_same_as_start: bool,
    ignore_range_deletions: bool,
    tailing: bool,
    pin_data: bool,
    background_purge_on_iterator_cleanup: bool,
    readahead_size: usize,
    max_skippable_internal_keys: u64,
    read_tier: ReadTier,
    snapshot_seq: u64?,
    iterate_lower_bound: (&[]u8)?,
    iterate_upper_bound: (&[]u8)?,
    timestamp: (&[]u8)?,
    iter_start_ts: (&[]u8)?,
    async_io: bool,
    auto_prefix_mode: bool,
    fn init(): ReadOptions;
    fn fillCache(_: auto, v: bool);
    fn setVerifyChecksums(_: auto, v: bool);
    fn setTotalOrderSeek(_: auto, v: bool);
    fn setPrefixSameAsStart(_: auto, v: bool);
    fn setIgnoreRangeDeletions(_: auto, v: bool);
    fn setTailing(_: auto, v: bool);
    fn setPinData(_: auto, v: bool);
    fn setBackgroundPurgeOnIteratorCleanup(_: auto, v: bool);
    fn setReadaheadSize(_: auto, size: usize);
    fn setMaxSkippableInternalKeys(_: auto, num: u64);
    fn setReadTier(_: auto, tier: ReadTier);
    fn setSnapshotSeq(_: auto, seq: u64);
    fn setIterateLowerBound(_: auto, key: &[]u8);
    fn setIterateUpperBound(_: auto, key: &[]u8);
    fn setTimestamp(_: auto, ts: &[]u8);
    fn setIterStartTs(_: auto, ts: &[]u8);
    fn setAsyncIo(_: auto, v: bool);
    fn setAutoPrefixMode(_: auto, v: bool);
}

export class WriteOptions {
    sync: bool,
    disable_wal: bool,
    ignore_missing_column_families: bool,
    no_slowdown: bool,
    low_pri: bool,
    memtable_insert_hint_per_batch: bool,
    fn init(): WriteOptions;
    fn setSync(_: auto, v: bool);
    fn disableWal(_: auto, v: bool);
    fn setIgnoreMissingColumnFamilies(_: auto, v: bool);
    fn setNoSlowdown(_: auto, v: bool);
    fn setLowPri(_: auto, v: bool);
    fn setMemtableInsertHintPerBatch(_: auto, v: bool);
}

export class Options {
    create_if_missing: bool,
    create_missing_column_families: bool,
    error_if_exists: bool,
    paranoid_checks: bool,
    use_fsync: bool,
    allow_mmap_reads: bool,
    allow_mmap_writes: bool,
    use_direct_reads: bool,
    use_direct_io_for_flush_and_compaction: bool,
    is_fd_close_on_exec: bool,
    skip_stats_update_on_db_open: bool,
    skip_checking_sst_file_sizes_on_db_open: bool,
    enable_pipelined_write: bool,
    unordered_write: bool,
    allow_concurrent_memtable_write: bool,
    enable_write_thread_adaptive_yield: bool,
    use_adaptive_mutex: bool,
    manual_wal_flush: bool,
    atomic_flush: bool,
    avoid_flush_during_recovery: bool,
    avoid_flush_during_shutdown: bool,
    avoid_unnecessary_blocking_io: bool,
    advise_random_on_open: bool,
    optimize_filters_for_hits: bool,
    level_compaction_dynamic_level_bytes: bool,
    disable_auto_compactions: bool,
    force_consistency_checks: bool,
    report_bg_io_stats: bool,
    enable_blob_files: bool,
    enable_blob_gc: bool,
    allow_ingest_behind: bool,
    dump_malloc_stats: bool,
    memtable_whole_key_filtering: bool,
    inplace_update_support: bool,
    enable_statistics: bool,
    best_efforts_recovery: bool,
    track_and_verify_wals_in_manifest: bool,
    fail_if_options_file_error: bool,
    allow_2pc: bool,
    recycle_log_file_num_enabled: bool,
    preserve_internal_time_seconds_enabled: bool,
    prepopulate_blob_cache: bool,
    check_flush_compaction_key_order: bool,
    paranoid_file_checks: bool,
    verify_sst_unique_id_in_manifest: bool,
    flush_verify_memtable_count: bool,
    compaction_verify_record_count: bool,
    max_total_wal_size: u64,
    wal_ttl_seconds: u64,
    wal_size_limit_mb: u64,
    target_file_size_base: u64,
    max_bytes_for_level_base: u64,
    max_compaction_bytes: u64,
    bytes_per_sync: u64,
    wal_bytes_per_sync: u64,
    writable_file_max_buffer_size: u64,
    delayed_write_rate: u64,
    delete_obsolete_files_period_micros: u64,
    max_manifest_file_size: u64,
    max_log_file_size: u64,
    log_file_time_to_roll: u64,
    keep_log_file_num: u64,
    recycle_log_file_num: u64,
    manifest_preallocation_size: u64,
    max_sequential_skip_in_iterations: u64,
    periodic_compaction_seconds: u64,
    ttl_seconds: u64,
    min_blob_size: u64,
    blob_file_size: u64,
    blob_file_starting_level: u64,
    compaction_readahead_size: u64,
    max_write_buffer_size_to_maintain: u64,
    soft_pending_compaction_bytes_limit: u64,
    hard_pending_compaction_bytes_limit: u64,
    rate_limiter_bytes_per_sec: u64,
    max_subcompactions: u64,
    stats_dump_period_sec: u64,
    stats_persist_period_sec: u64,
    max_file_opening_threads: u64,
    db_write_buffer_size: u64,
    write_buffer_size: u64,
    arena_block_size: u64,
    memtable_huge_page_size: u64,
    inplace_update_locks: u64,
    max_successive_merges: u64,
    bloom_locality: u64,
    memtable_max_range_deletions: u64,
    preclude_last_level_data_seconds: u64,
    preserve_internal_time_seconds: u64,
    max_open_files: i32,
    max_write_buffer_number: i32,
    min_write_buffer_number_to_merge: i32,
    max_write_buffer_number_to_maintain: i32,
    num_levels: i32,
    level0_file_num_compaction_trigger: i32,
    level0_slowdown_writes_trigger: i32,
    level0_stop_writes_trigger: i32,
    target_file_size_multiplier: i32,
    max_background_jobs: i32,
    max_background_compactions: i32,
    max_background_flushes: i32,
    table_cache_num_shard_bits: i32,
    compression_window_bits: i32,
    compression_level: i32,
    compression_strategy: i32,
    compression_max_dict_bytes: i32,
    zstd_max_train_bytes: i32,
    bottommost_compression_level: i32,
    bottommost_compression_max_dict_bytes: i32,
    min_level_to_compress: i32,
    increase_parallelism_threads: i32,
    max_compaction_threads: i32,
    max_flush_threads: i32,
    write_thread_max_yield_usec: i32,
    write_thread_slow_yield_usec: i32,
    max_bytes_for_level_multiplier: f64,
    memtable_prefix_bloom_ratio: f64,
    blob_garbage_collection_age_cutoff: f64,
    blob_garbage_collection_force_threshold: f64,
    sample_for_compression: f64,
    experimental_mempurge_threshold: f64,
    compression_type: DBCompressionType,
    bottommost_compression_type: DBCompressionType,
    blob_compression_type: DBCompressionType,
    compression_per_level: [7]DBCompressionType,
    compression_per_level_count: usize,
    compaction_style: DBCompactionStyle,
    compaction_pri: CompactionPri,
    wal_recovery_mode: DBRecoveryMode,
    log_level: LogLevel,
    stats_level: StatsLevel,
    memtable_factory: MemtableFactoryKind,
    access_hint_on_compaction_start: AccessHint,
    block_based_options: BlockBasedOptions,
    cuckoo_options: CuckooTableOptions,
    plain_table_options: PlainTableFactoryOptions,
    fifo_compaction_options: FifoCompactOptions,
    universal_compaction_options: UniversalCompactOptions,
    has_row_cache: bool,
    row_cache_capacity: usize,
    has_write_buffer_manager: bool,
    write_buffer_manager_size: usize,
    db_log_dir: (&[]u8)?,
    wal_dir: (&[]u8)?,
    comparator_name: (&[]u8)?,
    merge_operator_name: (&[]u8)?,
    compaction_filter_name: (&[]u8)?,
    prefix_extractor_len: usize,
    max_bytes_for_level_multiplier_additional: [7]i32,
    fn init(): Options;
    fn createIfMissing(_: auto, v: bool);
    fn getCreateIfMissing(): bool;
    fn createMissingColumnFamilies(_: auto, v: bool);
    fn getCreateMissingColumnFamilies(): bool;
    fn setErrorIfExists(_: auto, v: bool);
    fn getErrorIfExists(): bool;
    fn setParanoidChecks(_: auto, v: bool);
    fn getParanoidChecks(): bool;
    fn setUseFsync(_: auto, v: bool);
    fn getUseFsync(): bool;
    fn setAllowMmapReads(_: auto, v: bool);
    fn getAllowMmapReads(): bool;
    fn setAllowMmapWrites(_: auto, v: bool);
    fn getAllowMmapWrites(): bool;
    fn setUseDirectReads(_: auto, v: bool);
    fn getUseDirectReads(): bool;
    fn setUseDirectIoForFlushAndCompaction(_: auto, v: bool);
    fn getUseDirectIoForFlushAndCompaction(): bool;
    fn setIsFdCloseOnExec(_: auto, v: bool);
    fn getIsFdCloseOnExec(): bool;
    fn setSkipStatsUpdateOnDbOpen(_: auto, v: bool);
    fn getSkipStatsUpdateOnDbOpen(): bool;
    fn setSkipCheckingSstFileSizesOnDbOpen(_: auto, v: bool);
    fn getSkipCheckingSstFileSizesOnDbOpen(): bool;
    fn setEnablePipelinedWrite(_: auto, v: bool);
    fn getEnablePipelinedWrite(): bool;
    fn setUnorderedWrite(_: auto, v: bool);
    fn getUnorderedWrite(): bool;
    fn setAllowConcurrentMemtableWrite(_: auto, v: bool);
    fn getAllowConcurrentMemtableWrite(): bool;
    fn setEnableWriteThreadAdaptiveYield(_: auto, v: bool);
    fn getEnableWriteThreadAdaptiveYield(): bool;
    fn setUseAdaptiveMutex(_: auto, v: bool);
    fn getUseAdaptiveMutex(): bool;
    fn setManualWalFlush(_: auto, v: bool);
    fn getManualWalFlush(): bool;
    fn setAtomicFlush(_: auto, v: bool);
    fn getAtomicFlush(): bool;
    fn setAvoidFlushDuringRecovery(_: auto, v: bool);
    fn getAvoidFlushDuringRecovery(): bool;
    fn setAvoidFlushDuringShutdown(_: auto, v: bool);
    fn getAvoidFlushDuringShutdown(): bool;
    fn setAvoidUnnecessaryBlockingIo(_: auto, v: bool);
    fn getAvoidUnnecessaryBlockingIo(): bool;
    fn setAdviseRandomOnOpen(_: auto, v: bool);
    fn getAdviseRandomOnOpen(): bool;
    fn setOptimizeFiltersForHits(_: auto, v: bool);
    fn getOptimizeFiltersForHits(): bool;
    fn setLevelCompactionDynamicLevelBytes(_: auto, v: bool);
    fn getLevelCompactionDynamicLevelBytes(): bool;
    fn setDisableAutoCompactions(_: auto, v: bool);
    fn getDisableAutoCompactions(): bool;
    fn setForceConsistencyChecks(_: auto, v: bool);
    fn getForceConsistencyChecks(): bool;
    fn setReportBgIoStats(_: auto, v: bool);
    fn getReportBgIoStats(): bool;
    fn setEnableBlobFiles(_: auto, v: bool);
    fn getEnableBlobFiles(): bool;
    fn setEnableBlobGc(_: auto, v: bool);
    fn getEnableBlobGc(): bool;
    fn setAllowIngestBehind(_: auto, v: bool);
    fn getAllowIngestBehind(): bool;
    fn setDumpMallocStats(_: auto, v: bool);
    fn getDumpMallocStats(): bool;
    fn setMemtableWholeKeyFiltering(_: auto, v: bool);
    fn getMemtableWholeKeyFiltering(): bool;
    fn setInplaceUpdateSupport(_: auto, v: bool);
    fn getInplaceUpdateSupport(): bool;
    fn enableStatistics(_: auto, v: bool);
    fn getEnableStatistics(): bool;
    fn setBestEffortsRecovery(_: auto, v: bool);
    fn getBestEffortsRecovery(): bool;
    fn setTrackAndVerifyWalsInManifest(_: auto, v: bool);
    fn getTrackAndVerifyWalsInManifest(): bool;
    fn setFailIfOptionsFileError(_: auto, v: bool);
    fn getFailIfOptionsFileError(): bool;
    fn setAllow2pc(_: auto, v: bool);
    fn getAllow2pc(): bool;
    fn setRecycleLogFileNumEnabled(_: auto, v: bool);
    fn getRecycleLogFileNumEnabled(): bool;
    fn setPreserveInternalTimeEnabled(_: auto, v: bool);
    fn getPreserveInternalTimeSecondsEnabled(): bool;
    fn setPrepopulateBlobCache(_: auto, v: bool);
    fn getPrepopulateBlobCache(): bool;
    fn setCheckFlushCompactionKeyOrder(_: auto, v: bool);
    fn getCheckFlushCompactionKeyOrder(): bool;
    fn setParanoidFileChecks(_: auto, v: bool);
    fn getParanoidFileChecks(): bool;
    fn setVerifySstUniqueIdInManifest(_: auto, v: bool);
    fn getVerifySstUniqueIdInManifest(): bool;
    fn setFlushVerifyMemtableCount(_: auto, v: bool);
    fn getFlushVerifyMemtableCount(): bool;
    fn setCompactionVerifyRecordCount(_: auto, v: bool);
    fn getCompactionVerifyRecordCount(): bool;
    fn setMaxTotalWalSize(_: auto, v: u64);
    fn getMaxTotalWalSize(): u64;
    fn setWalTtlSeconds(_: auto, v: u64);
    fn getWalTtlSeconds(): u64;
    fn setWalSizeLimitMb(_: auto, v: u64);
    fn getWalSizeLimitMb(): u64;
    fn setTargetFileSizeBase(_: auto, v: u64);
    fn getTargetFileSizeBase(): u64;
    fn setMaxBytesForLevelBase(_: auto, v: u64);
    fn getMaxBytesForLevelBase(): u64;
    fn setMaxCompactionBytes(_: auto, v: u64);
    fn getMaxCompactionBytes(): u64;
    fn setBytesPerSync(_: auto, v: u64);
    fn getBytesPerSync(): u64;
    fn setWalBytesPerSync(_: auto, v: u64);
    fn getWalBytesPerSync(): u64;
    fn setWritableFileMaxBufferSize(_: auto, v: u64);
    fn getWritableFileMaxBufferSize(): u64;
    fn setDelayedWriteRate(_: auto, v: u64);
    fn getDelayedWriteRate(): u64;
    fn setDeleteObsoleteFilesPeriodMicros(_: auto, v: u64);
    fn getDeleteObsoleteFilesPeriodMicros(): u64;
    fn setMaxManifestFileSize(_: auto, v: u64);
    fn getMaxManifestFileSize(): u64;
    fn setMaxLogFileSize(_: auto, v: u64);
    fn getMaxLogFileSize(): u64;
    fn setLogFileTimeToRoll(_: auto, v: u64);
    fn getLogFileTimeToRoll(): u64;
    fn setKeepLogFileNum(_: auto, v: u64);
    fn getKeepLogFileNum(): u64;
    fn setRecycleLogFileNum(_: auto, v: u64);
    fn getRecycleLogFileNum(): u64;
    fn setManifestPreallocationSize(_: auto, v: u64);
    fn getManifestPreallocationSize(): u64;
    fn setMaxSequentialSkipInIterations(_: auto, v: u64);
    fn getMaxSequentialSkipInIterations(): u64;
    fn setPeriodicCompactionSeconds(_: auto, v: u64);
    fn getPeriodicCompactionSeconds(): u64;
    fn setTtl(_: auto, v: u64);
    fn getTtlSeconds(): u64;
    fn setMinBlobSize(_: auto, v: u64);
    fn getMinBlobSize(): u64;
    fn setBlobFileSize(_: auto, v: u64);
    fn getBlobFileSize(): u64;
    fn setBlobFileStartingLevel(_: auto, v: u64);
    fn getBlobFileStartingLevel(): u64;
    fn setCompactionReadaheadSize(_: auto, v: u64);
    fn getCompactionReadaheadSize(): u64;
    fn setMaxWriteBufferSizeToMaintain(_: auto, v: u64);
    fn getMaxWriteBufferSizeToMaintain(): u64;
    fn setSoftPendingCompactionBytesLimit(_: auto, v: u64);
    fn getSoftPendingCompactionBytesLimit(): u64;
    fn setHardPendingCompactionBytesLimit(_: auto, v: u64);
    fn getHardPendingCompactionBytesLimit(): u64;
    fn setRatelimiter(_: auto, v: u64);
    fn getRateLimiterBytesPerSec(): u64;
    fn setMaxSubcompactions(_: auto, v: u64);
    fn getMaxSubcompactions(): u64;
    fn setStatsDumpPeriodSec(_: auto, v: u64);
    fn getStatsDumpPeriodSec(): u64;
    fn setStatsPersistPeriodSec(_: auto, v: u64);
    fn getStatsPersistPeriodSec(): u64;
    fn setMaxFileOpeningThreads(_: auto, v: u64);
    fn getMaxFileOpeningThreads(): u64;
    fn setDbWriteBufferSize(_: auto, v: u64);
    fn getDbWriteBufferSize(): u64;
    fn setWriteBufferSize(_: auto, v: u64);
    fn getWriteBufferSize(): u64;
    fn setArenaBlockSize(_: auto, v: u64);
    fn getArenaBlockSize(): u64;
    fn setMemtableHugePageSize(_: auto, v: u64);
    fn getMemtableHugePageSize(): u64;
    fn setInplaceUpdateLocks(_: auto, v: u64);
    fn getInplaceUpdateLocks(): u64;
    fn setMaxSuccessiveMerges(_: auto, v: u64);
    fn getMaxSuccessiveMerges(): u64;
    fn setBloomLocality(_: auto, v: u64);
    fn getBloomLocality(): u64;
    fn setMemtableMaxRangeDeletions(_: auto, v: u64);
    fn getMemtableMaxRangeDeletions(): u64;
    fn setPrecludeLastLevelDataSeconds(_: auto, v: u64);
    fn getPrecludeLastLevelDataSeconds(): u64;
    fn setPreserveInternalTimeSeconds(_: auto, v: u64);
    fn getPreserveInternalTimeSeconds(): u64;
    fn setMaxOpenFiles(_: auto, v: i32);
    fn getMaxOpenFiles(): i32;
    fn setMaxWriteBufferNumber(_: auto, v: i32);
    fn getMaxWriteBufferNumber(): i32;
    fn setMinWriteBufferNumberToMerge(_: auto, v: i32);
    fn getMinWriteBufferNumberToMerge(): i32;
    fn setMaxWriteBufferNumberToMaintain(_: auto, v: i32);
    fn getMaxWriteBufferNumberToMaintain(): i32;
    fn setNumLevels(_: auto, v: i32);
    fn getNumLevels(): i32;
    fn setLevelZeroFileNumCompactionTrigger(_: auto, v: i32);
    fn getLevel0FileNumCompactionTrigger(): i32;
    fn setLevelZeroSlowdownWritesTrigger(_: auto, v: i32);
    fn getLevel0SlowdownWritesTrigger(): i32;
    fn setLevelZeroStopWritesTrigger(_: auto, v: i32);
    fn getLevel0StopWritesTrigger(): i32;
    fn setTargetFileSizeMultiplier(_: auto, v: i32);
    fn getTargetFileSizeMultiplier(): i32;
    fn setMaxBackgroundJobs(_: auto, v: i32);
    fn getMaxBackgroundJobs(): i32;
    fn setMaxBackgroundCompactions(_: auto, v: i32);
    fn getMaxBackgroundCompactions(): i32;
    fn setMaxBackgroundFlushes(_: auto, v: i32);
    fn getMaxBackgroundFlushes(): i32;
    fn setTableCacheNumShardBits(_: auto, v: i32);
    fn getTableCacheNumShardBits(): i32;
    fn setCompressionWindowBits(_: auto, v: i32);
    fn getCompressionWindowBits(): i32;
    fn setCompressionLevel(_: auto, v: i32);
    fn getCompressionLevel(): i32;
    fn setCompressionStrategy(_: auto, v: i32);
    fn getCompressionStrategy(): i32;
    fn setCompressionMaxDictBytes(_: auto, v: i32);
    fn getCompressionMaxDictBytes(): i32;
    fn setZstdMaxTrainBytes(_: auto, v: i32);
    fn getZstdMaxTrainBytes(): i32;
    fn setBottommostCompressionLevel(_: auto, v: i32);
    fn getBottommostCompressionLevel(): i32;
    fn setBottommostCompressionMaxDictBytes(_: auto, v: i32);
    fn getBottommostCompressionMaxDictBytes(): i32;
    fn setMinLevelToCompress(_: auto, v: i32);
    fn getMinLevelToCompress(): i32;
    fn increaseParallelism(_: auto, v: i32);
    fn getIncreaseParallelismThreads(): i32;
    fn setMaxCompactionThreads(_: auto, v: i32);
    fn getMaxCompactionThreads(): i32;
    fn setMaxFlushThreads(_: auto, v: i32);
    fn getMaxFlushThreads(): i32;
    fn setWriteThreadMaxYieldUsec(_: auto, v: i32);
    fn getWriteThreadMaxYieldUsec(): i32;
    fn setWriteThreadSlowYieldUsec(_: auto, v: i32);
    fn getWriteThreadSlowYieldUsec(): i32;
    fn setMaxBytesForLevelMultiplier(_: auto, v: f64);
    fn getMaxBytesForLevelMultiplier(): f64;
    fn setMemtablePrefixBloomRatio(_: auto, v: f64);
    fn getMemtablePrefixBloomRatio(): f64;
    fn setBlobGarbageCollectionAgeCutoff(_: auto, v: f64);
    fn getBlobGarbageCollectionAgeCutoff(): f64;
    fn setBlobGarbageCollectionForceThreshold(_: auto, v: f64);
    fn getBlobGarbageCollectionForceThreshold(): f64;
    fn setSampleForCompression(_: auto, v: f64);
    fn getSampleForCompression(): f64;
    fn setExperimentalMempurgeThreshold(_: auto, v: f64);
    fn getExperimentalMempurgeThreshold(): f64;
    fn setCompressionType(_: auto, t: DBCompressionType);
    fn getCompressionType(): DBCompressionType;
    fn setBottommostCompressionType(_: auto, t: DBCompressionType);
    fn setBlobCompressionType(_: auto, t: DBCompressionType);
    fn setCompressionPerLevel(_: auto, levels: &[]DBCompressionType);
    fn setCompactionStyle(_: auto, s: DBCompactionStyle);
    fn getCompactionStyle(): DBCompactionStyle;
    fn setCompactionPri(_: auto, p: CompactionPri);
    fn setWalRecoveryMode(_: auto, m: DBRecoveryMode);
    fn setLogLevel(_: auto, lvl: LogLevel);
    fn setStatsLevel(_: auto, lvl: StatsLevel);
    fn setMemtableFactory(_: auto, kind: MemtableFactoryKind);
    fn setAccessHintOnCompactionStart(_: auto, hint: AccessHint);
    fn setBlockBasedTableFactory(_: auto, opts: BlockBasedOptions);
    fn setCuckooTableFactory(_: auto, opts: CuckooTableOptions);
    fn setPlainTableFactory(_: auto, opts: PlainTableFactoryOptions);
    fn setFifoCompactionOptions(_: auto, opts: FifoCompactOptions);
    fn setUniversalCompactionOptions(_: auto, opts: UniversalCompactOptions);
    fn setRowCache(_: auto, cache: Cache);
    fn setWriteBufferManager(_: auto, wbm: WriteBufferManager);
    fn setEnv(_: auto, env: Env);
    fn setDbLogDir(_: auto, path: &[]u8);
    fn setWalDir(_: auto, path: &[]u8);
    fn setComparatorName(_: auto, name: &[]u8);
    fn setMergeOperatorName(_: auto, name: &[]u8);
    fn setCompactionFilterName(_: auto, name: &[]u8);
    fn setFixedPrefixExtractor(_: auto, prefix_len: usize);
    fn optimizeLevelStyleCompaction(_: auto, memtable_memory_budget: usize);
    fn optimizeUniversalStyleCompaction(_: auto, memtable_memory_budget: usize);
    fn optimizeForPointLookup(_: auto, block_cache_size_mb: u64);
    fn prepareForBulkLoad(_: auto);
    fn setOptionByName(_: auto, key: &[]u8, val: &[]u8): bool;
    fn validate(): bool;
    fn estimatedLevelMaxBytes(level: usize): u64;
}

export enum ColumnFamilyTtlKind {
    Disabled,
    Same,
    Duration
}

export class ColumnFamilyTtl {
    kind: ColumnFamilyTtlKind,
    seconds: u64,
    fn disabled(): ColumnFamilyTtl;
    fn same(): ColumnFamilyTtl;
    fn duration(secs: u64): ColumnFamilyTtl;
    fn isEnabled(): bool;
    fn ttlSeconds(): u64;
}

export class ColumnFamilyDescriptor {
    cf_name: &[]u8,
    options: Options,
    ttl_val: ColumnFamilyTtl,
    fn new(cf_n: &[]u8, options: Options): ColumnFamilyDescriptor;
    fn newWithTtl(cf_n: &[]u8, options: Options, ttl_in: ColumnFamilyTtl): ColumnFamilyDescriptor;
    fn setTtl(_: auto, ttl_in: ColumnFamilyTtl);
    fn name(): &[]u8;
    fn ttl(): ColumnFamilyTtl;
}

export class ColumnFamilyHandle {
    id: u32,
    cf_name: &[]u8,
    active: bool,
    fn init(id: u32, cf_n: &[]u8): ColumnFamilyHandle;
    fn isDefault(): bool;
    fn name(): &[]u8;
    fn cfId(): u32;
}

export enum SliceTransformKind {
    Noop,
    FixedPrefix,
    CappedPrefix,
    Delimiter
}

export class SliceTransform {
    kind: SliceTransformKind,
    prefix_len: usize,
    delimiter: u8,
    name_str: &[]u8,
    fn createNoop(): SliceTransform;
    fn createFixedPrefix(len: usize): SliceTransform;
    fn createCappedPrefix(len: usize): SliceTransform;
    fn createDelimiter(delim: u8): SliceTransform;
    fn inDomain(key: &[]u8): bool;
    fn transform(key: &[]u8): &[]u8;
    fn sameResultWhenAppended(key: &[]u8): bool;
    fn name(): &[]u8;
}

export enum ComparatorKind {
    Bytewise,
    ReverseBytewise,
    LengthFirst,
    TimestampAware
}

export class Comparator {
    kind: ComparatorKind,
    ts_size: usize,
    name_str: &[]u8,
    fn bytewise(): Comparator;
    fn reverseBytewise(): Comparator;
    fn lengthFirst(): Comparator;
    fn withTimestamp(ts_size: usize): Comparator;
    fn compare(a: &[]u8, b: &[]u8): i32;
    fn compareWithoutTs(a: &[]u8, a_has_ts: bool, b: &[]u8, b_has_ts: bool): i32;
    fn equal(a: &[]u8, b: &[]u8): bool;
    fn name(): &[]u8;
    fn timestampSize(): usize;
}

export enum MergeOpKind {
    Concat,
    AddU64Le,
    MaxU64Le,
    OverwriteLast,
    CommaJoin
}

export class MergeOperands {
    items: [16](&[]u8)?,
    count: usize,
    fn init(): MergeOperands;
    fn push(_: auto, op: &[]u8): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): (&[]u8)?;
}

export class MergeOperator {
    kind: MergeOpKind,
    name_str: &[]u8,
    fn concat(): MergeOperator;
    fn addU64(): MergeOperator;
    fn maxU64(): MergeOperator;
    fn overwriteLast(): MergeOperator;
    fn commaJoin(): MergeOperator;
    fn fullMerge(existing: (&[]u8)?, operands: MergeOperands, out_buf: []u8): usize;
}

export enum CompactionFilterDecision {
    Keep,
    Remove,
    Change,
    RemoveAndSkipUntil
}

export class CompactionFilterContext {
    is_full_compaction: bool,
    is_manual_compaction: bool,
    fn init(full: bool, manual: bool): CompactionFilterContext;
}

export class CompactionFilter {
    name_str: &[]u8,
    drop_prefix: (&[]u8)?,
    min_value_len: usize,
    fn init(name: &[]u8): CompactionFilter;
    fn withDropPrefix(_: auto, prefix: &[]u8);
    fn withMinValueLen(_: auto, min_len: usize);
    fn filter(level: u32, key: &[]u8, value: &[]u8): CompactionFilterDecision;
}

export class BloomFilter {
    bits: [256]u8,
    num_probes: u8,
    key_count: usize,
    fn init(bits_per_key: usize): BloomFilter;
    fn add(_: auto, key: &[]u8);
    fn mayContain(key: &[]u8): bool;
    fn reset(_: auto);
}

export class RateLimiter {
    bytes_per_sec: i64,
    refill_period_us: i64,
    fairness: i32,
    total_bytes_through: u64,
    total_requests: u64,
    fn init(rate_bytes_per_sec: i64, refill_period_us: i64, fairness: i32): RateLimiter;
    fn request(_: auto, bytes: u64);
    fn setBytesPerSecond(_: auto, rate: i64);
    fn getBytesPerSecond(): i64;
    fn getTotalBytesThrough(): u64;
    fn getTotalRequests(): u64;
}

export enum WriteBatchOpKind {
    Put,
    Delete,
    SingleDelete,
    Merge,
    DeleteRange,
    LogData
}

export fn writeBatchOpTag(kind: WriteBatchOpKind, has_cf: bool): u8;
export class WriteBatchEntry {
    kind: WriteBatchOpKind,
    cf_id: u32,
    key_buf: [MAX_KEY_BYTES]u8,
    key_len: usize,
    val_buf: [MAX_VAL_BYTES]u8,
    val_len: usize,
    ts_buf: [16]u8,
    ts_len: usize,
    fn init(kind: WriteBatchOpKind, cf_id: u32, key_in: &[]u8, val_in: &[]u8): WriteBatchEntry;
    fn key(_: auto): &[]u8;
    fn value(_: auto): &[]u8;
    fn timestamp(_: auto): &[]u8;
    fn encodedSize(): usize;
}

export class WriteBatch {
    entries: [MAX_BATCH_OPS]WriteBatchEntry,
    count: usize,
    byte_size: usize,
    savepoints: [16]usize,
    savepoint_count: usize,
    sequence_number: u64,
    fn new(): WriteBatch;
    fn withCapacityBytes(cap: usize): WriteBatch;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeInBytes(): usize;
    fn clear(_: auto);
    fn put(_: auto, key: &[]u8, value: &[]u8);
    fn putCf(_: auto, cf: ColumnFamilyHandle, key: &[]u8, value: &[]u8);
    fn putWithTs(_: auto, key: &[]u8, ts: &[]u8, value: &[]u8);
    fn merge(_: auto, key: &[]u8, value: &[]u8);
    fn mergeCf(_: auto, cf: ColumnFamilyHandle, key: &[]u8, value: &[]u8);
    fn delete(_: auto, key: &[]u8);
    fn deleteCf(_: auto, cf: ColumnFamilyHandle, key: &[]u8);
    fn singleDelete(_: auto, key: &[]u8);
    fn deleteRange(_: auto, from_key: &[]u8, to_key: &[]u8);
    fn deleteRangeCf(_: auto, cf: ColumnFamilyHandle, from_key: &[]u8, to_key: &[]u8);
    fn putLogData(_: auto, blob: &[]u8);
    fn setSavePoint(_: auto);
    fn rollbackToSavePoint(_: auto): bool;
    fn popSavePoint(_: auto): bool;
    fn appendEntry(_: auto, entry: WriteBatchEntry);
    fn recomputeSize(_: auto);
    fn encodeHeader(out: &mut [12]u8);
    fn serialize(out: []u8): usize;
    fn fromData(data: &[]u8): WriteBatch;
}

export class WriteBatchWithTransaction {
    inner: WriteBatch,
    indexed: bool,
    fn new(indexed: bool): WriteBatchWithTransaction;
    fn put(_: auto, key: &[]u8, value: &[]u8);
    fn putCf(_: auto, cf: ColumnFamilyHandle, key: &[]u8, value: &[]u8);
    fn merge(_: auto, key: &[]u8, value: &[]u8);
    fn delete(_: auto, key: &[]u8);
    fn deleteRange(_: auto, from_key: &[]u8, to_key: &[]u8);
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeInBytes(): usize;
    fn clear(_: auto);
    fn setSavePoint(_: auto);
    fn rollbackToSavePoint(_: auto): bool;
}

export enum Direction {
    Forward,
    Reverse
}

export enum IteratorModeKind {
    Start,
    End,
    From
}

export class IteratorMode {
    kind: IteratorModeKind,
    from_key: (&[]u8)?,
    direction: Direction,
    fn start(): IteratorMode;
    fn end(): IteratorMode;
    fn from(key: &[]u8, dir: Direction): IteratorMode;
}

export class IterateBounds {
    lower: (&[]u8)?,
    upper: (&[]u8)?,
    fn unbounded(): IterateBounds;
    fn init(lower: (&[]u8)?, upper: (&[]u8)?): IterateBounds;
    fn contains(key: &[]u8): bool;
}

export class PrefixRange {
    prefix: &[]u8,
    fn init(prefix: &[]u8): PrefixRange;
    fn matches(key: &[]u8): bool;
}

export class Range {
    start: &[]u8,
    limit: &[]u8,
    fn new(start: &[]u8, limit: &[]u8): Range;
    fn contains(key: &[]u8): bool;
}

export class DBPinnableSlice {
    buf: [MAX_VAL_BYTES]u8,
    len_val: usize,
    fn fromSlice(s: &[]u8): DBPinnableSlice;
    fn asSlice(_: auto): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class IterKV {
    key_buf: [MAX_KEY_BYTES]u8,
    key_len: usize,
    val_buf: [MAX_VAL_BYTES]u8,
    val_len: usize,
    seq: u64,
    fn init(k: &[]u8, v: &[]u8, seq: u64): IterKV;
    fn key(_: auto): &[]u8;
    fn value(_: auto): &[]u8;
}

export class DBRawIterator {
    items: [MAX_ITER_ENTRIES]IterKV,
    count: usize,
    pos: i64,
    is_valid: bool,
    status_val: Status,
    bounds: IterateBounds,
    prefix_filter: (&[]u8)?,
    fn empty(): DBRawIterator;
    fn addItem(_: auto, k: &[]u8, v: &[]u8, seq: u64);
    fn sortItems(_: auto);
    fn valid(): bool;
    fn status(): Status;
    fn seekToFirst(_: auto);
    fn seekToLast(_: auto);
    fn seek(_: auto, target: &[]u8);
    fn seekForPrev(_: auto, target: &[]u8);
    fn next(_: auto);
    fn prev(_: auto);
    fn key(_: auto): (&[]u8)?;
    fn value(_: auto): (&[]u8)?;
    fn len(): usize;
}

export class DBIterator {
    raw: DBRawIterator,
    direction: Direction,
    just_seeked: bool,
    fn fromRaw(raw: DBRawIterator, mode: IteratorMode): DBIterator;
    fn setMode(_: auto, mode: IteratorMode);
    fn nextItem(_: auto): IterKV?;
    fn countRemaining(_: auto): usize;
}

export enum RecordType {
    Value,
    Deletion,
    Merge
}

export class MvccRecord {
    key_buf: [MAX_KEY_BYTES]u8,
    key_len: usize,
    val_buf: [MAX_VAL_BYTES]u8,
    val_len: usize,
    seq: u64,
    rec_type: RecordType,
    in_sst: bool,
    sst_level: u32,
    fn init(k: &[]u8, v: &[]u8, seq: u64, rtype: RecordType): MvccRecord;
    fn key(_: auto): &[]u8;
    fn value(_: auto): &[]u8;
}

export class RangeTombstone {
    start_buf: [MAX_KEY_BYTES]u8,
    start_len: usize,
    end_buf: [MAX_KEY_BYTES]u8,
    end_len: usize,
    seq: u64,
    fn init(start: &[]u8, end: &[]u8, seq: u64): RangeTombstone;
    fn covers(k: &[]u8, at_seq: u64): bool;
}

export class LiveFile {
    cf_name: &[]u8,
    file_number: u64,
    level: u32,
    size_bytes: u64,
    num_entries: u64,
    num_deletions: u64,
    start_key_buf: [MAX_KEY_BYTES]u8,
    start_key_len: usize,
    end_key_buf: [MAX_KEY_BYTES]u8,
    end_key_len: usize,
    fn startKey(_: auto): &[]u8;
    fn endKey(_: auto): &[]u8;
}

export class ColumnFamilyStore {
    id: u32,
    name_buf: [64]u8,
    name_len: usize,
    active: bool,
    options: Options,
    merge_op: MergeOperator,
    bloom: BloomFilter,
    records: [MAX_MEM_RECORDS]MvccRecord,
    record_count: usize,
    range_tombstones: [MAX_RANGE_TOMBSTONES]RangeTombstone,
    range_tombstone_count: usize,
    sst_files: [MAX_SST_FILES]LiveFile,
    sst_file_count: usize,
    memtable_bytes: u64,
    sst_bytes: u64,
    flush_count: u64,
    compaction_count: u64,
    fn init(id: u32, cf_name: &[]u8, opts: Options): ColumnFamilyStore;
    fn name(_: auto): &[]u8;
    fn handle(_: auto): ColumnFamilyHandle;
    fn appendRecord(_: auto, k: &[]u8, v: &[]u8, seq: u64, rtype: RecordType): Status;
    fn appendRangeDelete(_: auto, start: &[]u8, end: &[]u8, seq: u64): Status;
    fn isRangeDeleted(key: &[]u8, at_seq: u64, key_seq: u64): bool;
    fn getAtSeq(key: &[]u8, max_seq: u64, out_buf: []u8): usize?;
    fn flush(_: auto, next_file_num: &mut u64);
    fn compactInternal(_: auto, min_snapshot_seq: u64);
    fn buildRawIterator(max_seq: u64, bounds: IterateBounds, prefix: (&[]u8)?): DBRawIterator;
    fn estimateNumKeys(max_seq: u64): u64;
}

export enum ThreadMode {
    SingleThreaded,
    MultiThreaded
}

export class DB {
    path_buf: [256]u8,
    path_len: usize,
    thread_mode: ThreadMode,
    read_only: bool,
    options: Options,
    cfs: [MAX_CF_COUNT]ColumnFamilyStore,
    cf_count: usize,
    next_seq: u64,
    next_file_num: u64,
    wal_unflushed_bytes: u64,
    stats: Statistics,
    perf: PerfContext,
    active_snapshots: usize,
    is_open: bool,
    fn openDefault(db_path: &[]u8): DB;
    fn open(opts: Options, db_path: &[]u8): DB;
    fn openForReadOnly(opts: Options, db_path: &[]u8): DB;
    fn openCfDescriptors(opts: Options, db_path: &[]u8, descriptors: &[]ColumnFamilyDescriptor): DB;
    fn path(_: auto): &[]u8;
    fn latestSequenceNumber(): u64;
    fn createCf(_: auto, name: &[]u8, opts: Options): Status;
    fn dropCf(_: auto, name: &[]u8): Status;
    fn cfHandle(_: auto, name: &[]u8): ColumnFamilyHandle?;
    fn setMergeOperator(_: auto, cf_id: u32, op: MergeOperator);
    fn put(_: auto, key: &[]u8, value: &[]u8): Status;
    fn putOpt(_: auto, key: &[]u8, value: &[]u8, wopt: WriteOptions): Status;
    fn putCf(_: auto, cf: ColumnFamilyHandle, key: &[]u8, value: &[]u8): Status;
    fn putCfOpt(_: auto, cf_id: u32, key: &[]u8, value: &[]u8, wopt: WriteOptions): Status;
    fn merge(_: auto, key: &[]u8, value: &[]u8): Status;
    fn mergeCf(_: auto, cf: ColumnFamilyHandle, key: &[]u8, value: &[]u8): Status;
    fn delete(_: auto, key: &[]u8): Status;
    fn deleteCf(_: auto, cf: ColumnFamilyHandle, key: &[]u8): Status;
    fn deleteRangeCf(_: auto, cf: ColumnFamilyHandle, from_key: &[]u8, to_key: &[]u8): Status;
    fn write(_: auto, batch: WriteBatch): Status;
    fn writeWithoutWal(_: auto, batch: WriteBatch): Status;
    fn writeOpt(_: auto, batch: WriteBatch, wopt: WriteOptions): Status;
    fn get(_: auto, key: &[]u8, out_buf: []u8): usize?;
    fn getOpt(_: auto, key: &[]u8, ropt: ReadOptions, out_buf: []u8): usize?;
    fn getCf(_: auto, cf: ColumnFamilyHandle, key: &[]u8, out_buf: []u8): usize?;
    fn getCfOpt(_: auto, cf_id: u32, key: &[]u8, ropt: ReadOptions, out_buf: []u8): usize?;
    fn getPinned(_: auto, key: &[]u8): DBPinnableSlice?;
    fn keyMayExist(key: &[]u8): bool;
    fn flush(_: auto): Status;
    fn flushOpt(_: auto, fopt: FlushOptions): Status;
    fn flushWal(_: auto, sync: bool): Status;
    fn compactRange(_: auto, start: (&[]u8)?, end: (&[]u8)?);
    fn rawIterator(_: auto): DBRawIterator;
    fn rawIteratorOpt(_: auto, ropt: ReadOptions): DBRawIterator;
    fn rawIteratorCfOpt(_: auto, cf_id: u32, ropt: ReadOptions): DBRawIterator;
    fn iterator(_: auto, mode: IteratorMode): DBIterator;
    fn iteratorOpt(_: auto, mode: IteratorMode, ropt: ReadOptions): DBIterator;
    fn prefixIterator(_: auto, prefix: &[]u8): DBIterator;
    fn propertyIntValue(prop: &[]u8): u64?;
    fn setOptions(_: auto, key: &[]u8, val: &[]u8): Status;
    fn getMemoryUsage(): MemoryUsageStats;
    fn cancelAllBackgroundWork(_: auto, wait: bool);
}

export class Snapshot {
    seq: u64,
    fn create(db: &mut DB): Snapshot;
    fn release(_: auto, db: &mut DB);
    fn sequenceNumber(): u64;
    fn get(db: &mut DB, key: &[]u8, out_buf: []u8): usize?;
    fn iterator(db: &mut DB, mode: IteratorMode): DBIterator;
    fn rawIterator(db: &mut DB): DBRawIterator;
}

export class SstFileWriter {
    options: Options,
    path_buf: [256]u8,
    path_len: usize,
    is_open: bool,
    is_finished: bool,
    num_entries: u64,
    bytes_written: u64,
    last_key_buf: [MAX_KEY_BYTES]u8,
    last_key_len: usize,
    has_last_key: bool,
    fn create(opts: Options): SstFileWriter;
    fn open(_: auto, path: &[]u8): Status;
    fn put(_: auto, key: &[]u8, value: &[]u8): Status;
    fn merge(_: auto, key: &[]u8, value: &[]u8): Status;
    fn delete(_: auto, key: &[]u8): Status;
    fn finish(_: auto): Status;
    fn fileSize(): u64;
}

export class Checkpoint {
    db_seq: u64,
    created_count: u64,
    fn new(db: &mut DB): Checkpoint;
    fn createCheckpoint(_: auto, path: &[]u8): Status;
    fn createCheckpointWithLogSize(_: auto, path: &[]u8, log_size_for_flush: u64): Status;
}

export class BackupEngineOptions {
    backup_dir: &[]u8,
    share_table_files: bool,
    sync: bool,
    destroy_old_data: bool,
    backup_log_files: bool,
    max_background_operations: i32,
    fn new(dir: &[]u8): BackupEngineOptions;
    fn setShareTableFiles(_: auto, v: bool);
    fn setSync(_: auto, v: bool);
    fn setDestroyOldData(_: auto, v: bool);
    fn setBackupLogFiles(_: auto, v: bool);
    fn setMaxBackgroundOperations(_: auto, n: i32);
}

export class RestoreOptions {
    keep_log_files: bool,
    fn init(): RestoreOptions;
    fn setKeepLogFiles(_: auto, v: bool);
}

export class BackupEngineInfo {
    backup_id: u32,
    timestamp: i64,
    size: u64,
    num_files: u32,
    seq_number: u64,
}

export class BackupEngine {
    opts: BackupEngineOptions,
    backups: [32]BackupEngineInfo,
    backup_count: usize,
    next_backup_id: u32,
    fn open(opts: BackupEngineOptions): BackupEngine;
    fn createNewBackup(_: auto, db: &mut DB): Status;
    fn createNewBackupFlush(_: auto, db: &mut DB, flush_before_backup: bool): Status;
    fn purgeOldBackups(_: auto, num_backups_to_keep: usize): Status;
    fn verifyBackup(_: auto, backup_id: u32): Status;
    fn getBackupCount(): usize;
}

export class TransactionOptions {
    set_snapshot: bool,
    deadlock_detect: bool,
    lock_timeout: i64,
    expiration: i64,
    deadlock_detect_depth: i64,
    max_write_batch_size: usize,
    skip_prepare: bool,
    fn new(): TransactionOptions;
    fn setSnapshot(_: auto, v: bool);
    fn setDeadlockDetect(_: auto, v: bool);
    fn setLockTimeout(_: auto, ms: i64);
    fn setExpiration(_: auto, ms: i64);
    fn setDeadlockDetectDepth(_: auto, depth: i64);
    fn setMaxWriteBatchSize(_: auto, sz: usize);
    fn setSkipPrepare(_: auto, v: bool);
}

export class TransactionDBOptions {
    max_num_locks: i64,
    num_stripes: usize,
    transaction_lock_timeout: i64,
    default_lock_timeout: i64,
    fn new(): TransactionDBOptions;
    fn setMaxNumLocks(_: auto, n: i64);
    fn setNumStripes(_: auto, n: usize);
    fn setTxnLockTimeout(_: auto, ms: i64);
    fn setDefaultLockTimeout(_: auto, ms: i64);
}

export class OptimisticTransactionOptions {
    set_snapshot: bool,
    fn new(): OptimisticTransactionOptions;
    fn setSnapshot(_: auto, v: bool);
}

export enum TransactionState {
    Started,
    Prepared,
    Committed,
    RolledBack
}

export class Transaction {
    id: u64,
    name_buf: [64]u8,
    name_len: usize,
    state: TransactionState,
    batch: WriteBatch,
    snapshot_seq: u64?,
    write_opts: WriteOptions,
    txn_opts: TransactionOptions,
    fn begin(id: u64, db_seq: u64, wopt: WriteOptions, topt: TransactionOptions): Transaction;
    fn setName(_: auto, name: &[]u8): Status;
    fn getName(_: auto): &[]u8;
    fn put(_: auto, key: &[]u8, value: &[]u8): Status;
    fn merge(_: auto, key: &[]u8, value: &[]u8): Status;
    fn delete(_: auto, key: &[]u8): Status;
    fn setSavepoint(_: auto);
    fn rollbackToSavepoint(_: auto): Status;
    fn get(db: &mut DB, key: &[]u8, out_buf: []u8): usize?;
    fn prepare(_: auto): Status;
    fn commit(_: auto, db: &mut DB): Status;
    fn rollback(_: auto): Status;
}

export class TransactionDB {
    db: DB,
    txn_db_opts: TransactionDBOptions,
    next_txn_id: u64,
    fn openDefault(path: &[]u8): TransactionDB;
    fn open(opts: Options, txn_opts: TransactionDBOptions, path: &[]u8): TransactionDB;
    fn transaction(_: auto): Transaction;
    fn transactionOpt(_: auto, wopt: WriteOptions, topt: TransactionOptions): Transaction;
    fn put(_: auto, key: &[]u8, value: &[]u8): Status;
    fn get(_: auto, key: &[]u8, out_buf: []u8): usize?;
    fn delete(_: auto, key: &[]u8): Status;
}

export class OptimisticTransactionDB {
    db: DB,
    next_txn_id: u64,
    fn openDefault(path: &[]u8): OptimisticTransactionDB;
    fn open(opts: Options, path: &[]u8): OptimisticTransactionDB;
    fn transaction(_: auto): Transaction;
    fn put(_: auto, key: &[]u8, value: &[]u8): Status;
    fn get(_: auto, key: &[]u8, out_buf: []u8): usize?;
    fn delete(_: auto, key: &[]u8): Status;
}

export class BlockHandle {
    offset: u64,
    size: u64,
    fn init(offset: u64, size: u64): BlockHandle;
    fn nullHandle(): BlockHandle;
    fn isNull(): bool;
    fn encode(out: &mut [20]u8): usize;
    fn decode(buf: &[]u8, consumed: &mut usize): BlockHandle;
}

export class TableFooter {
    format_version: u32,
    checksum_type: ChecksumType,
    metaindex_handle: BlockHandle,
    index_handle: BlockHandle,
    magic: u64,
    fn init(meta: BlockHandle, index: BlockHandle, version: u32): TableFooter;
    fn isValidMagic(): bool;
    fn encode(out: &mut [FOOTER_ENCODED_LEN]u8): usize;
    fn decode(buf: &[]u8): TableFooter?;
}

export class BlockBuilder {
    buf: [MAX_BLOCK_BYTES]u8,
    len_val: usize,
    restarts: [MAX_RESTART_POINTS]u32,
    restart_count: usize,
    restart_interval: usize,
    counter: usize,
    last_key_buf: [64]u8,
    last_key_len: usize,
    entry_count: usize,
    finished: bool,
    fn init(restart_interval: usize): BlockBuilder;
    fn reset(_: auto);
    fn add(_: auto, key: &[]u8, value: &[]u8): bool;
    fn finish(_: auto): &[]u8;
    fn currentSizeEstimate(): usize;
    fn isEmpty(): bool;
}

export class BlockReader {
    data: &[]u8,
    num_restarts: usize,
    restart_offset: usize,
    fn init(raw: &[]u8): BlockReader?;
    fn findKey(target: &[]u8, out_val: []u8): usize?;
}

export class TableProperties {
    data_size: u64,
    index_size: u64,
    filter_size: u64,
    raw_key_size: u64,
    raw_value_size: u64,
    num_data_blocks: u64,
    num_entries: u64,
    num_deletions: u64,
    num_merge_operands: u64,
    num_range_deletions: u64,
    format_version: u64,
    fixed_key_len: u64,
    column_family_id: u32,
    compression_type: DBCompressionType,
    creation_time: u64,
    oldest_key_time: u64,
    fn init(): TableProperties;
    fn totalFileSize(): u64;
    fn compressionRatio(): f64;
}

export fn maskCrc32c(crc: u32): u32;
export fn unmaskCrc32c(masked: u32): u32;
export fn verifyBlockChecksum(block_data: &[]u8, compression_tag: u8, expected_masked_crc: u32): bool;
export enum WalRecordType {
    Zero,
    Full,
    First,
    Middle,
    Last,
    RecyclableFull,
    RecyclableFirst,
    RecyclableMiddle,
    RecyclableLast
}

export fn walRecordTypeCode(t: WalRecordType): u8;
export fn walRecordTypeFromCode(c: u8): WalRecordType;
export class WalWriter {
    buf: [MAX_WAL_BUF]u8,
    len_val: usize,
    block_offset: usize,
    log_number: u64,
    records_written: u64,
    recycle_mode: bool,
    fn init(log_number: u64): WalWriter;
    fn addRecord(_: auto, payload: &[]u8): Status;
    fn data(_: auto): &[]u8;
}

export class WalReader {
    data: &[]u8,
    pos: usize,
    recovery_mode: DBRecoveryMode,
    corrupted_records: u64,
    fn init(data: &[]u8, mode: DBRecoveryMode): WalReader;
    fn readNext(_: auto, out_buf: []u8): usize?;
}

export class VersionEdit {
    has_comparator: bool,
    comparator_name: &[]u8,
    has_log_number: bool,
    log_number: u64,
    has_next_file_number: bool,
    next_file_number: u64,
    has_last_sequence: bool,
    last_sequence: u64,
    has_max_column_family: bool,
    max_column_family: u32,
    column_family: u32,
    added_files: [16]u64,
    added_levels: [16]u32,
    added_count: usize,
    deleted_files: [16]u64,
    deleted_levels: [16]u32,
    deleted_count: usize,
    fn init(): VersionEdit;
    fn setLogNumber(_: auto, n: u64);
    fn setNextFile(_: auto, n: u64);
    fn setLastSequence(_: auto, s: u64);
    fn setColumnFamily(_: auto, cf: u32);
    fn addFile(_: auto, level: u32, file_number: u64);
    fn deleteFile(_: auto, level: u32, file_number: u64);
}

export enum WriteStallCondition {
    Normal,
    Delayed,
    Stopped
}

export enum WriteStallCause {
    None,
    MemtableLimit,
    L0FileCountLimit,
    PendingCompactionBytes
}

export class LevelState {
    level: u32,
    num_files: usize,
    total_bytes: u64,
    compensated_bytes: u64,
    score: f64,
    fn init(level: u32): LevelState;
}

export class CompactionPlan {
    needed: bool,
    input_level: u32,
    output_level: u32,
    score: f64,
    style: DBCompactionStyle,
    estimated_input_bytes: u64,
    is_trivial_move: bool,
    fn none(): CompactionPlan;
}

export class CompactionPicker {
    levels: [MAX_LSM_LEVELS]LevelState,
    num_levels: usize,
    pending_compaction_bytes: u64,
    immutable_memtables: usize,
    total_bytes_written: u64,
    total_bytes_compacted: u64,
    fn init(num_levels: usize): CompactionPicker;
    fn updateLevel(_: auto, level: usize, num_files: usize, total_bytes: u64);
    fn computeScores(_: auto, opts: Options);
    fn pickCompaction(_: auto, opts: Options): CompactionPlan;
    fn evaluateWriteStall(opts: Options): WriteStallCondition;
    fn writeAmplification(): f64;
    fn totalDbBytes(): u64;
}

export class CacheSlot {
    occupied: bool,
    pinned: bool,
    key_hash: u64,
    key_buf: [32]u8,
    key_len: usize,
    val_buf: [64]u8,
    val_len: usize,
    charge: usize,
    last_access: u64,
}

export class ShardedLruCache {
    capacity: usize,
    usage: usize,
    pinned_usage: usize,
    tick: u64,
    hits: u64,
    misses: u64,
    evictions: u64,
    slots: [CACHE_SLOTS]CacheSlot,
    fn init(capacity: usize): ShardedLruCache;
    fn insert(_: auto, key: &[]u8, val: &[]u8, charge: usize): bool;
    fn lookup(_: auto, key: &[]u8, out_val: []u8): usize?;
    fn evictOne(_: auto): bool;
    fn erase(_: auto, key: &[]u8): bool;
    fn hitRate(): f64;
}

export class LockEntry {
    occupied: bool,
    exclusive: bool,
    cf_id: u32,
    owner_txn: u64,
    key_hash: u64,
    key_buf: [64]u8,
    key_len: usize,
}

export class WaitEdge {
    waiter_txn: u64,
    holder_txn: u64,
}

export class StripedLockManager {
    entries: [MAX_LOCK_ENTRIES]LockEntry,
    lock_count: usize,
    wait_edges: [MAX_WAIT_EDGES]WaitEdge,
    wait_count: usize,
    max_locks: usize,
    deadlocks_detected: u64,
    fn init(max_locks: usize): StripedLockManager;
    fn tryLock(_: auto, txn_id: u64, cf_id: u32, key: &[]u8, exclusive: bool): Status;
    fn unlockTxn(_: auto, txn_id: u64);
    fn recordWait(_: auto, waiter: u64, holder: u64);
    fn wouldDeadlock(waiter: u64, holder: u64): bool;
}

export enum WorkloadProfile {
    Default,
    PointLookupHeavy,
    WriteHeavyUniversal,
    TimeSeriesFifo,
    BulkLoad,
    LowMemoryEmbedded,
    HighDurabilitySync
}

export fn optionsForProfile(profile: WorkloadProfile): Options;
export fn applyOptionsIni(opts: &mut Options, ini_text: &[]u8): usize;
export enum OptionCategory {
    DbGlobal,
    ColumnFamily,
    BlockBasedTable,
    WriteBuffer,
    Compaction,
    Wal,
    Compression,
    BlobDb,
    Performance
}

export class OptionMeta {
    name: &[]u8,
    category: OptionCategory,
    default_str: &[]u8,
    dynamic: bool,
    summary: &[]u8,
}

export fn optionCategoryName(cat: OptionCategory): &[]u8;
export fn lookupOptionMeta(name: &[]u8): OptionMeta?;
export fn countOptionsInCategory(cat: OptionCategory): usize;
export class MultiGetResult {
    found: [MAX_MULTI_GET]bool,
    values: [MAX_MULTI_GET]DBPinnableSlice,
    count: usize,
    fn init(count: usize): MultiGetResult;
    fn isFound(idx: usize): bool;
    fn getValue(_: auto, idx: usize): (&[]u8)?;
    fn foundCount(): usize;
}

export class DBMaintenanceState {
    file_deletions_disabled: bool,
    background_work_paused: bool,
    ingested_files_count: u64,
    manual_compactions_count: u64,
    manual_flushes_count: u64,
    wal_sync_count: u64,
    fn init(): DBMaintenanceState;
    fn disableFileDeletions(_: auto): Status;
    fn enableFileDeletions(_: auto): Status;
    fn pauseBackgroundWork(_: auto): Status;
    fn continueBackgroundWork(_: auto): Status;
}

export fn multiGet(db: &mut DB, keys: &[]&[]u8): MultiGetResult;
export fn multiGetOpt(db: &mut DB, keys: &[]&[]u8, ropt: ReadOptions): MultiGetResult;
export fn multiGetCf(db: &mut DB, cf: ColumnFamilyHandle, keys: &[]&[]u8): MultiGetResult;
export fn multiGetCfOpt(db: &mut DB, cf_id: u32, keys: &[]&[]u8, ropt: ReadOptions): MultiGetResult;
export fn batchedMultiGetCf(db: &mut DB, cf: ColumnFamilyHandle, keys: &[]&[]u8, sorted_input: bool): MultiGetResult;
export fn getPinnedCf(db: &mut DB, cf: ColumnFamilyHandle, key: &[]u8): DBPinnableSlice?;
export fn getPinnedOpt(db: &mut DB, key: &[]u8, ropt: ReadOptions): DBPinnableSlice?;
export fn getPinnedCfOpt(db: &mut DB, cf: ColumnFamilyHandle, key: &[]u8, ropt: ReadOptions): DBPinnableSlice?;
export fn keyMayExistCf(db: &mut DB, cf: ColumnFamilyHandle, key: &[]u8): bool;
export fn deleteOpt(db: &mut DB, key: &[]u8, wopt: WriteOptions): Status;
export fn deleteCfOpt(db: &mut DB, cf: ColumnFamilyHandle, key: &[]u8, wopt: WriteOptions): Status;
export fn mergeOpt(db: &mut DB, key: &[]u8, value: &[]u8, wopt: WriteOptions): Status;
export fn mergeCfOpt(db: &mut DB, cf: ColumnFamilyHandle, key: &[]u8, value: &[]u8, wopt: WriteOptions): Status;
export fn flushCf(db: &mut DB, cf: ColumnFamilyHandle): Status;
export fn flushCfOpt(db: &mut DB, cf: ColumnFamilyHandle, fopt: FlushOptions): Status;
export fn compactRangeOpt(db: &mut DB, start: (&[]u8)?, end: (&[]u8)?, copt: CompactOptions);
export fn compactRangeCf(db: &mut DB, cf: ColumnFamilyHandle, start: (&[]u8)?, end: (&[]u8)?);
export fn compactRangeCfOpt(db: &mut DB, cf: ColumnFamilyHandle, start: (&[]u8)?, end: (&[]u8)?, copt: CompactOptions);
export fn waitForCompact(db: &mut DB, wopt: WaitForCompactOptions): Status;
export fn ingestExternalFile(db: &mut DB, paths: &[]&[]u8): Status;
export fn ingestExternalFileOpts(db: &mut DB, opts: IngestExternalFileOptions, paths: &[]&[]u8): Status;
export fn getApproximateSize(db: &mut DB, cf_id: u32, r: Range): u64;
export fn propertyIntValueCf(db: &mut DB, cf: ColumnFamilyHandle, prop: &[]u8): u64?;
export fn listCfCount(db: &mut DB): usize;
export fn iteratorCf(db: &mut DB, cf: ColumnFamilyHandle, mode: IteratorMode): DBIterator;
export fn iteratorCfOpt(db: &mut DB, cf: ColumnFamilyHandle, ropt: ReadOptions, mode: IteratorMode): DBIterator;
export fn rawIteratorCf(db: &mut DB, cf: ColumnFamilyHandle): DBRawIterator;
export fn prefixIteratorCf(db: &mut DB, cf: ColumnFamilyHandle, prefix: &[]u8): DBIterator;
export fn destroyDb(opts: Options, path: &[]u8): Status;
export fn repairDb(opts: Options, path: &[]u8): Status;
export class CacheStatsSummary {
    total_hits: u64,
    total_misses: u64,
    data_hits: u64,
    data_misses: u64,
    index_hits: u64,
    index_misses: u64,
    filter_hits: u64,
    filter_misses: u64,
    fn fromStats(s: Statistics): CacheStatsSummary;
    fn hitRatio(): f64;
}

export class IoStatsSummary {
    bytes_written: u64,
    bytes_read: u64,
    keys_written: u64,
    keys_read: u64,
    keys_updated: u64,
    flush_write_bytes: u64,
    compact_read_bytes: u64,
    compact_write_bytes: u64,
    fn fromStats(s: Statistics): IoStatsSummary;
    fn writeAmplification(): f64;
}

export fn formatDbSummary(db: &mut DB, out_buf: []u8): usize;
export fn formatHistogramSummary(h: Histogram, data: HistogramData, out_buf: []u8): usize;
export fn countActiveTickers(s: Statistics): usize;
export fn countActiveHistograms(s: Statistics): usize;
export class DbApiSpec {
    method_name: &[]u8,
    module_group: &[]u8,
    doc_summary: &[]u8,
    requires_write: bool,
    cf_aware: bool,
}

export fn lookupDbApi(name: &[]u8): DbApiSpec?;
export class TxnApiSpec {
    method_name: &[]u8,
    module_group: &[]u8,
    doc_summary: &[]u8,
    requires_write: bool,
    cf_aware: bool,
}

export fn lookupTxnApi(name: &[]u8): TxnApiSpec?;
export class AuxApiSpec {
    method_name: &[]u8,
    module_group: &[]u8,
    doc_summary: &[]u8,
    requires_write: bool,
    cf_aware: bool,
}

export fn lookupAuxApi(name: &[]u8): AuxApiSpec?;
export enum InternalValueType {
    Deletion,
    Value,
    Merge,
    LogData,
    ColumnFamilyDeletion,
    ColumnFamilyValue,
    ColumnFamilyMerge,
    SingleDeletion,
    ColumnFamilySingleDeletion,
    RangeDeletion,
    ColumnFamilyRangeDeletion,
    BlobIndex,
    WideColumnEntity
}

export fn internalValueTypeCode(t: InternalValueType): u8;
export fn packSequenceAndType(seq: u64, vtype: InternalValueType): u64;
export fn unpackSequence(tag: u64): u64;
export fn unpackValueTypeCode(tag: u64): u8;
export class InternalKey {
    user_key_buf: [64]u8,
    user_key_len: usize,
    seq: u64,
    vtype: InternalValueType,
    fn init(uk: &[]u8, seq: u64, vt: InternalValueType): InternalKey;
    fn userKey(_: auto): &[]u8;
    fn encode(out: []u8): usize;
    fn compareInternal(a: InternalKey, b: InternalKey): i32;
}

export class ArenaStats {
    bytes_allocated: usize,
    block_count: usize,
    wasted_bytes: usize,
    allocation_count: u64,
}

export class ArenaBuffer {
    data: [ARENA_BLOCK_BYTES]u8,
    offset: usize,
    alloc_count: u64,
    fn init(): ArenaBuffer;
    fn allocate(_: auto, n: usize): usize?;
    fn bytesRemaining(): usize;
    fn memoryUsage(): usize;
    fn reset(_: auto);
    fn stats(): ArenaStats;
}

export class SkipListNode {
    in_use: bool,
    key: InternalKey,
    val_buf: [64]u8,
    val_len: usize,
    height: usize,
    next: [SKIPLIST_MAX_HEIGHT]i32,
}

export class MemTableSkipList {
    nodes: [SKIPLIST_MAX_NODES]SkipListNode,
    node_count: usize,
    head_next: [SKIPLIST_MAX_HEIGHT]i32,
    max_height: usize,
    rng_state: u64,
    bloom: BloomFilter,
    approximate_bytes: u64,
    num_entries: u64,
    num_deletes: u64,
    fn init(): MemTableSkipList;
    fn randomHeight(_: auto): usize;
    fn insert(_: auto, ikey: InternalKey, value: &[]u8): bool;
    fn lookup(user_key: &[]u8, max_seq: u64, out_val: []u8): usize?;
    fn count(): usize;
}

export class FileMetaData {
    file_number: u64,
    file_size: u64,
    smallest_key_buf: [64]u8,
    smallest_key_len: usize,
    largest_key_buf: [64]u8,
    largest_key_len: usize,
    smallest_seqno: u64,
    largest_seqno: u64,
    num_entries: u64,
    num_deletions: u64,
    being_compacted: bool,
    marked_for_compaction: bool,
    temperature: u8,
    fn init(file_num: u64, size: u64, smallest: &[]u8, largest: &[]u8): FileMetaData;
    fn smallestKey(_: auto): &[]u8;
    fn largestKey(_: auto): &[]u8;
    fn overlapsRange(start: &[]u8, end: &[]u8): bool;
    fn containsKey(key: &[]u8): bool;
}

export class LevelFiles {
    files: [MAX_FILES_PER_LEVEL]FileMetaData,
    count: usize,
    total_bytes: u64,
    fn init(): LevelFiles;
    fn addFile(_: auto, meta: FileMetaData): bool;
    fn removeFile(_: auto, file_number: u64): bool;
    fn overlappingCount(start: &[]u8, end: &[]u8): usize;
}

export class Version {
    version_number: u64,
    levels: [MAX_LEVELS_VERSION]LevelFiles,
    total_files: usize,
    total_bytes: u64,
    fn init(ver_num: u64): Version;
    fn addFileToLevel(_: auto, level: usize, meta: FileMetaData): bool;
    fn removeFileFromLevel(_: auto, level: usize, file_number: u64): bool;
    fn numFilesAtLevel(level: usize): usize;
    fn bytesAtLevel(level: usize): u64;
}

export class VersionSet {
    current: Version,
    next_file_number: u64,
    manifest_file_number: u64,
    last_sequence: u64,
    log_number: u64,
    edits_applied: u64,
    fn init(): VersionSet;
    fn newFileNumber(_: auto): u64;
    fn applyEdit(_: auto, edit: VersionEdit): Status;
}

export enum StatusSubCode {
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
    MergeOperandThresholdExceeded
}

export enum StatusSeverity {
    NoError,
    SoftError,
    HardError,
    FatalError,
    UnrecoverableError
}

export fn statusSubCodeName(sc: StatusSubCode): &[]u8;
export fn statusSeverityName(sev: StatusSeverity): &[]u8;
export fn isCompressionSupported(c: DBCompressionType): bool;
export fn defaultCompressionRatioEstimate(c: DBCompressionType): f64;
export class TuningRule {
    id: u32,
    option_name: &[]u8,
    scope: &[]u8,
    min_val: u64,
    max_val: u64,
    default_val: u64,
    guidance: &[]u8,
}

export fn lookupTuningRule(name: &[]u8): TuningRule?;
export fn validateOptionValue(name: &[]u8, val: u64): bool;
export fn encodeU64Be(val: u64, out: &mut [8]u8);
export fn decodeU64Be(buf: &[]u8): u64;
export fn encodeI64OrderPreserving(val: i64, out: &mut [8]u8);
export fn decodeI64OrderPreserving(buf: &[]u8): i64;
export fn encodeU32Be(val: u32, out: &mut [4]u8);
export fn decodeU32Be(buf: &[]u8): u32;
export fn computePrefixUpperBound(prefix: &[]u8, out: []u8): usize?;
export fn findShortestSeparator(start: &[]u8, limit: &[]u8, out: []u8): usize;
export fn findShortSuccessor(key: &[]u8, out: []u8): usize;
export fn xxhash64Simple(data: &[]u8, seed: u64): u64;
export enum MetricUnit {
    Count,
    Bytes,
    Microseconds,
    Nanoseconds,
    Ratio
}

export class TickerMeta {
    ticker: Ticker,
    key: &[]u8,
    unit: MetricUnit,
    subsystem: &[]u8,
}

export class HistogramMeta {
    histogram: Histogram,
    key: &[]u8,
    unit: MetricUnit,
    subsystem: &[]u8,
}

export class PropertyMeta {
    key: &[]u8,
    is_integer: bool,
    description: &[]u8,
}

export fn getTickerMeta(t: Ticker): TickerMeta;
export fn getHistogramMeta(h: Histogram): HistogramMeta;
export fn lookupPropertyMeta(key: &[]u8): PropertyMeta?;
