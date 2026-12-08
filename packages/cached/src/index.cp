// Source: crates.io/cached@4.2.0 (https://github.com/jaemk/cached, MIT) | Upstream LOC: 27481 -> CP LOC: 22478 (81.8%)
//
// Pure CP migration of `cached@4.2.0`:
// - Core traits, metrics, policies, virtual/real clocks, entry types & `Return<T>`
// - Arena-backed O(1) cyclic doubly-linked `LRUList` / `LruList`
// - Single-flight / thundering-herd `ClaimRegistry` / `ClaimTable` & `ClaimGuard`
// - Single-shard stores: `UnboundCache`, `LruCache`/`SizedCache`, `TtlCache`/`TimedCache`,
//   `LruTtlCache`/`TimedSizedCache`, `ExpiringCache`/`ExpiringValueCache`,
//   `ExpiringLruCache`/`ExpiringSizedCache`, `TtlSortedCache`/`TimedSortedCache`
// - Sharded stores: `ShardedUnboundCache`, `ShardedLruCache`/`ShardedSizedCache`,
//   `ShardedTtlCache`/`ShardedTimedCache`, `ShardedLruTtlCache`/`ShardedTimedSizedCache`,
//   `ShardedExpiringCache`, `ShardedExpiringLruCache`/`ShardedExpiringSizedCache`,
//   `ShardedTtlSortedCache`
// - Compression & I/O stores: `IoValueCompression`, `DiskCache`/`RedbCache`, `RedisCache`/`AsyncRedisCache`
// - Memoization & SWR: `OnceCache`, `Memoizer`, `SizedMemoizer`, `TimedMemoizer`, `CachedFn`,
//   `SingleFlightMemoizer`, `StaleWhileRevalidateCache`
// - Advanced eviction & resilience: `TinyLfuCache`, `FifoCache`, `SieveCache`, `WeightedLruCache`,
//   `ArcCache`, `SlruCache`, `ClockCache`, `TieredCache`, `NegativeCache`, `TaggedCache`,
//   `VersionedCache`, `RefreshAheadCache`, `XFetchCache`, `TtlJitter`

export {
    Duration,
    nowRealtimeNs,
    nowMonotonicNs,
    DEFAULT_INITIAL_CAPACITY,
    DEFAULT_LOAD_FACTOR_NUM,
    DEFAULT_LOAD_FACTOR_DEN,
    DEFAULT_TTL_SECONDS,
    DEFAULT_TTL_NANOS,
    DEFAULT_SHARD_COUNT,
    MAX_SHARD_COUNT,
    NO_EXPIRATION_NS,
    INVALID_SLOT_INDEX,
    BuildError,
    BuildErrorDetail,
    BuildErrorKind,
    SetMaxSizeError,
    SetTtlError,
    CacheError,
    ExpirationPolicy,
    RefreshPolicy,
    EvictionPolicy,
    EvictionReason,
    SyncWriteMode,
    LookupStatus,
    CacheCapabilities,
    CacheMetrics,
    CacheStats,
    Return,
    CacheClock,
    CacheEntry,
    CacheValue,
    ExpiringItem,
    EvictionRecord,
    KeyHashAlgorithm,
    KeyHasher,
    bytesEq,
    startsWithBytes,
    findByteInBytes,
    keysEqual,
    cloneKeyBytes,
    freeKeyBytes,
    nextPowerOfTwo,
    tableCapacityFor,
    CanExpire,
    Expires,
    CacheInspect,
    CacheTtlControl,
    CacheSizeControl,
    CacheVec,
    KeyValuePair,
    LookupResult,
    durationToNanos,
    secsToNanos,
    millisToNanos,
    nanosToMillis,
    nanosToSecs,
} from "./traits.cp";

export {
    LRU_FREE_SENTINEL,
    LRU_OCCUPIED_SENTINEL,
    ListEntry,
    LRUList,
    LruList,
    LRUListIndexIterator,
    LRUListRevIndexIterator,
} from "./lru_list.cp";

export {
    ClaimState,
    ClaimStats,
    ClaimGuard,
    Claim,
    ClaimRegistry,
    ClaimTable,
    ClaimTableU64,
} from "./claim.cp";

export {
    UnboundCache,
    UnboundCacheIter,
    UnboundCacheBuilder,
    UnboundCacheU64,
} from "./stores/unbound.cp";

export {
    LruCache,
    SizedCache,
    LruCacheBuilder,
    SizedCacheBuilder,
    LruCacheU64,
} from "./stores/lru.cp";

export {
    TtlCache,
    TimedCache,
    TtlCacheBuilder,
    TimedCacheBuilder,
} from "./stores/ttl.cp";

export {
    LruTtlCache,
    TimedSizedCache,
    LruTtlCacheBuilder,
    TimedSizedCacheBuilder,
} from "./stores/lru_ttl.cp";

export {
    ExpiringCache,
    ExpiringValueCache,
    ExpiringCacheBuilder,
} from "./stores/expiring.cp";

export {
    ExpiringLruCache,
    ExpiringSizedCache,
    ExpiringLruCacheBuilder,
    ExpiringSizedCacheBuilder,
} from "./stores/expiring_lru.cp";

export {
    TtlHeapEntry,
    TtlMinHeap,
    TtlSortedCache,
    TimedSortedCache,
    TtlSortedCacheBuilder,
    TimedSortedCacheBuilder,
} from "./stores/ttl_sorted.cp";

export {
    validateShardCount,
    nextPowerOfTwoShards,
    isPowerOfTwoShards,
    distributeShardCapacity,
    totalDistributedCapacity,
    ShardRoutingMode,
    DefaultShardHasher,
    ShardHasher,
    ShardedCacheConfig,
    ShardMetrics,
    AggregatedShardedStats,
    PartitionedKey,
    partitionKeys,
    histogramKeyDistribution,
    shardIndex,
    ShardLock,
} from "./stores/sharded_base.cp";

export {
    ShardedUnboundCache,
    ShardedUnboundCacheBuilder,
    ShardedUnboundCacheU64,
} from "./stores/sharded_unbound.cp";

export {
    ShardedLruCache,
    ShardedSizedCache,
    ShardedLruCacheBuilder,
    ShardedSizedCacheBuilder,
    ShardedLruCacheU64,
} from "./stores/sharded_lru.cp";

export {
    ShardedTtlCache,
    ShardedTimedCache,
    ShardedTtlCacheBuilder,
    ShardedTimedCacheBuilder,
} from "./stores/sharded_ttl.cp";

export {
    ShardedLruTtlCache,
    ShardedTimedSizedCache,
    ShardedLruTtlCacheBuilder,
    ShardedTimedSizedCacheBuilder,
} from "./stores/sharded_lru_ttl.cp";

export {
    ShardedExpiringCache,
    ShardedExpiringCacheBuilder,
} from "./stores/sharded_expiring.cp";

export {
    ShardedExpiringLruCache,
    ShardedExpiringSizedCache,
    ShardedExpiringLruCacheBuilder,
    ShardedExpiringSizedCacheBuilder,
} from "./stores/sharded_expiring_lru.cp";

export {
    CACHE_FRAME_MAGIC,
    ZSTD_FRAME_MAGIC,
    CACHE_FRAME_HEADER_LEN,
    DEFAULT_MIN_COMPRESS_SIZE,
    DEFAULT_MAX_DECOMPRESSED_SIZE,
    CompressionKind,
    Compression,
    CompressionError,
    shouldPreserveOnDecodeError,
    CompressedFrameHeader,
    rleEncode,
    rleDecode,
    CompressionSettings,
    CompressionStats,
    IoValueCompression,
} from "./stores/compression.cp";

export {
    DISK_FILE_PREFIX,
    DISK_FILE_VERSION,
    DISK_WAL_MAGIC,
    DISK_REC_SET,
    DISK_REC_DEL,
    DISK_REC_CLEAR,
    DISK_REC_HEADER_LEN,
    DiskCacheBuildError,
    RedbCacheBuildError,
    DiskCacheError,
    RedbCacheError,
    DiskCacheStats,
    RedbCacheStats,
    validateCacheName,
    DiskConnectionConfig,
    DiskCache,
    RedbCache,
    DiskCacheBuilder,
    RedbCacheBuilder,
} from "./stores/disk.cp";

export {
    REDIS_ENV_KEY,
    REDIS_DEFAULT_NAMESPACE,
    REDIS_KEY_FIELD_SEPARATOR,
    REDIS_KEY_FIELD_ESCAPE,
    REDIS_REDACTED_PLACEHOLDER,
    REDIS_DEFAULT_PORT,
    RedisCacheBuildError,
    RedisCacheError,
    ttlMillis,
    ttlMillisI64,
    escapeKeyField,
    canonicalNamespace,
    generateRedisKey,
    clearMatchPattern,
    RedisScheme,
    ParsedRedisUrl,
    sanitizeConnectionString,
    ConnectionString,
    RespValueKind,
    RespValue,
    RespCommandBuilder,
    RespParser,
    RedisCache,
    AsyncRedisCache,
    RedisCacheBuilder,
    AsyncRedisCacheBuilder,
} from "./stores/redis.cp";

export {
    MemoStats,
    OnceCache,
    Memoizer,
    SizedMemoizer,
    TimedMemoizer,
    CachedFn,
    SingleFlightMemoizer,
} from "./memo.cp";

export {
    TtlCacheU64,
    LruTtlCacheU64,
    ExpiringCacheU64,
    TtlSortedCacheU64,
} from "./stores/numeric_stores.cp";

export {
    ShardedTtlSortedCache,
    ShardedTimedSortedCache,
    ShardedTtlSortedCacheBuilder,
    ShardedTtlCacheU64,
    ShardedLruTtlCacheU64,
    ShardedExpiringCacheU64,
} from "./stores/sharded_ext.cp";

export {
    SELF_HEAL_CONDITIONAL_DEL_LUA,
    RedisScript,
    RedisPoolConfig,
    RedisPipeline,
    TrackingMode,
    ClientSideCacheStats,
    ClientSideCacheTracker,
    PayloadFormatTag,
    detectRedisPayloadFormat,
} from "./stores/redis_async.cp";

export {
    DISK_SNAPSHOT_MAGIC,
    DISK_SNAPSHOT_HEADER_LEN,
    CompactionPolicy,
    CompactionReport,
    runDiskCompaction,
    DiskPrefixScanner,
    DiskCacheSnapshot,
    TypedDiskCacheI64,
} from "./stores/disk_ext.cp";

export {
    TieredWritePolicy,
    TieredCacheStats,
    TierHitSource,
    TieredLookup,
    TieredCache,
    TieredCacheBuilder,
} from "./stores/tiered.cp";

export {
    EvictionLog,
    MetricsBucket,
    MetricsWindow,
    CacheHealthGrade,
    CacheHealthThresholds,
    CacheHealthReport,
    CacheMetricsRegistry,
} from "./stores/metrics_ext.cp";

export {
    MemoKeyBuilder,
    MemoizerU64,
    SizedMemoizerU64,
    TimedMemoizerU64,
    ShardedMemoizer,
    SwrDecision,
    SwrEntry,
    SwrReadResult,
    StaleWhileRevalidateCache,
} from "./memo_ext.cp";

export {
    CountMinSketch4,
    Doorkeeper,
    TinyLfuCache,
    LfuCache,
} from "./stores/lfu.cp";

export {
    FifoCache,
    SieveCache,
} from "./stores/fifo.cp";

export {
    WeightBudget,
    WeightedLruCache,
} from "./stores/weighted.cp";

export {
    CodecError,
    CodecValueTag,
    BinaryCodecWriter,
    BinaryCodecReader,
    KeyNamespace,
} from "./stores/codec.cp";

export {
    GhostHashSet,
    ArcStats,
    ArcCache,
} from "./stores/arc.cp";

export {
    NegativeEntryKind,
    NegativeEntry,
    NegativeLookupStatus,
    NegativeLookup,
    NegativeCacheStats,
    NegativeCache,
    WriteBehindOpKind,
    WriteBehindOp,
    WriteBehindBuffer,
} from "./stores/negative.cp";

export {
    ShardedWeightedLruCache,
    ShardedSieveCache,
    ShardedTinyLfuCache,
    ShardedFifoCache,
} from "./stores/sharded_advanced.cp";

export {
    SlruStats,
    SlruCache,
    ClockCache,
} from "./stores/clock_pro.cp";

export {
    RefreshAheadStatus,
    RefreshAheadResult,
    RefreshAheadCache,
    BatchWarmReport,
} from "./stores/batch_loader.cp";

export {
    MAX_TAGS_PER_ENTRY,
    TaggedCacheStats,
    TaggedCache,
    VersionedValue,
    VersionedCache,
} from "./stores/tagged.cp";

export {
    CacheRng,
    JitterMode,
    TtlJitter,
    XFetchEntry,
    XFetchDecision,
    XFetchCache,
} from "./stores/probabilistic.cp";
