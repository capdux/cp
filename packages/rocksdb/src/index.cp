// Source: crates.io/rocksdb@0.25.0 (https://github.com/rust-rocksdb/rust-rocksdb, Apache-2.0) | Upstream LOC: 16425 -> CP LOC: 13864 (84.4%)
//
// Pure CP 1:1 port of crates.io/rocksdb@0.25.0

export {
    ROCKSDB_VERSION, ErrorKind, errorKindName, errorKindCode, errorKindFromPrefix,
    RocksError, Status, CSlice, CStrLike, convertRocksdbError,
    bytesCompare, bytesEqual, bytesStartsWith, fnv1aHash64, crc32cCompute,
    encodeVarint64, decodeVarint64, encodeFixed64Le, decodeFixed64Le, encodeFixed32Le, decodeFixed32Le,
} from "./error.cp";

export {
    StatsLevel, TICKER_COUNT, HISTOGRAM_COUNT, Ticker, tickerToString, tickerToIndex, tickerFromName,
    Histogram, histogramToString, histogramToIndex, histogramFromName, HistogramData, Statistics,
} from "./statistics.cp";

export {
    PropName, PropertyName, numFilesAtLevel, compressionRatioAtLevel,
    PROP_STATS, PROP_SSTABLES, PROP_CFSTATS, PROP_DBSTATS, PROP_LEVELSTATS,
    PROP_ESTIMATE_NUM_KEYS, PROP_CUR_SIZE_ALL_MEM_TABLES, PROP_LIVE_SST_FILES_SIZE,
    isKnownProperty, PerfStatsLevel, PERF_METRIC_COUNT, PerfMetric,
    perfMetricIndex, perfMetricName, perfMetricFromName, PerfContext, MemoryUsageStats,
} from "./properties_perf.cp";

export {
    LogLevel, ReadTier, CompactionPri, BlockBasedIndexType, DataBlockIndexType,
    BlockBasedTablePinningTier, ChecksumType, KeyEncodingType, DBCompressionType,
    DBCompactionStyle, DBRecoveryMode, UniversalCompactionStopStyle, BottommostLevelCompaction,
    MemtableFactoryKind, AccessHint, InfoLogLevel, compressionTypeName, compactionStyleName,
    recoveryModeName, Cache, WriteBufferManager, Env, BlockBasedOptions, CuckooTableOptions,
    PlainTableFactoryOptions, FifoCompactOptions, UniversalCompactOptions, CompactOptions,
    FlushOptions, WaitForCompactOptions, IngestExternalFileOptions, ReadOptions, WriteOptions,
} from "./options_types.cp";

export { Options } from "./options_db.cp";

export {
    DEFAULT_COLUMN_FAMILY_NAME, ColumnFamilyTtlKind, ColumnFamilyTtl, ColumnFamilyDescriptor,
    ColumnFamilyHandle, SliceTransformKind, SliceTransform, ComparatorKind, Comparator,
    MergeOpKind, MergeOperands, MergeOperator, CompactionFilterDecision, CompactionFilterContext,
    CompactionFilter, BloomFilter, RateLimiter,
} from "./column_family.cp";

export {
    MAX_BATCH_OPS, MAX_KEY_BYTES, MAX_VAL_BYTES, WriteBatchOpKind, writeBatchOpTag,
    WriteBatchEntry, WriteBatch, WriteBatchWithTransaction,
} from "./write_batch.cp";

export {
    MAX_ITER_ENTRIES, Direction, IteratorModeKind, IteratorMode, IterateBounds,
    PrefixRange, Range, DBPinnableSlice, IterKV, DBRawIterator, DBIterator,
} from "./iterator.cp";

export {
    MAX_CF_COUNT, MAX_MEM_RECORDS, MAX_SST_FILES, MAX_RANGE_TOMBSTONES,
    RecordType, MvccRecord, RangeTombstone, LiveFile, ColumnFamilyStore,
} from "./storage_engine.cp";

export { ThreadMode, DB } from "./db.cp";

export {
    Snapshot, SstFileWriter, Checkpoint, BackupEngineOptions, RestoreOptions,
    BackupEngineInfo, BackupEngine,
} from "./snapshot_backup.cp";

export {
    TransactionOptions, TransactionDBOptions, OptimisticTransactionOptions,
    TransactionState, Transaction, TransactionDB, OptimisticTransactionDB,
} from "./transactions.cp";

export {
    ROCKSDB_BLOCK_BASED_TABLE_MAGIC, FOOTER_ENCODED_LEN, BlockHandle, TableFooter,
    BlockBuilder, BlockReader, TableProperties, maskCrc32c, unmaskCrc32c, verifyBlockChecksum,
} from "./sst_format.cp";

export {
    WAL_BLOCK_SIZE, WAL_HEADER_SIZE, WalRecordType, walRecordTypeCode, walRecordTypeFromCode,
    WalWriter, WalReader, VersionEdit,
} from "./wal_format.cp";

export {
    MAX_LSM_LEVELS, WriteStallCondition, WriteStallCause, LevelState, CompactionPlan, CompactionPicker,
} from "./compaction_engine.cp";

export { CACHE_SLOTS, CacheSlot, ShardedLruCache } from "./block_cache.cp";

export { MAX_LOCK_ENTRIES, LockEntry, WaitEdge, StripedLockManager } from "./txn_lock_manager.cp";

export { WorkloadProfile, optionsForProfile, applyOptionsIni } from "./options_presets.cp";

export {
    OptionCategory, OptionMeta, optionCategoryName, ROCKSDB_OPTION_CATALOG_COUNT,
    lookupOptionMeta, countOptionsInCategory,
} from "./options_catalog.cp";

export {
    MAX_MULTI_GET, MultiGetResult, DBMaintenanceState, multiGet, multiGetOpt, multiGetCf,
    multiGetCfOpt, batchedMultiGetCf, getPinnedCf, getPinnedOpt, getPinnedCfOpt,
    keyMayExistCf, deleteOpt, deleteCfOpt, mergeOpt, mergeCfOpt, flushCf, flushCfOpt,
    compactRangeOpt, compactRangeCf, compactRangeCfOpt, waitForCompact, ingestExternalFile,
    ingestExternalFileOpts, getApproximateSize, propertyIntValueCf, listCfCount,
    iteratorCf, iteratorCfOpt, rawIteratorCf, prefixIteratorCf, destroyDb, repairDb,
} from "./db_extended.cp";

export {
    CacheStatsSummary, IoStatsSummary, formatDbSummary, formatHistogramSummary,
    countActiveTickers, countActiveHistograms,
} from "./stats_report.cp";

export { DbApiSpec, DB_API_COUNT, lookupDbApi } from "./db_api_catalog.cp";
export { TxnApiSpec, TXN_API_COUNT, lookupTxnApi } from "./txn_api_catalog.cp";
export { AuxApiSpec, AUX_API_COUNT, lookupAuxApi } from "./aux_api_catalog.cp";

export {
    InternalValueType, internalValueTypeCode, packSequenceAndType, unpackSequence,
    unpackValueTypeCode, InternalKey, ArenaStats, ArenaBuffer, SkipListNode, MemTableSkipList,
} from "./memtable_skiplist.cp";

export { FileMetaData, LevelFiles, Version, VersionSet } from "./manifest_version.cp";

export {
    StatusSubCode, StatusSeverity, statusSubCodeName, statusSeverityName,
    isCompressionSupported, defaultCompressionRatioEstimate, TuningRule,
    TUNING_RULE_COUNT, lookupTuningRule, validateOptionValue,
} from "./rocksdb_spec_matrix.cp";

export {
    encodeU64Be, decodeU64Be, encodeI64OrderPreserving, decodeI64OrderPreserving,
    encodeU32Be, decodeU32Be, computePrefixUpperBound, findShortestSeparator,
    findShortSuccessor, xxhash64Simple,
} from "./rocksdb_compat_codecs.cp";

export {
    MetricUnit, TickerMeta, HistogramMeta, PropertyMeta,
    getTickerMeta, getHistogramMeta, lookupPropertyMeta,
} from "./telemetry_catalog.cp";
