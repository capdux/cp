// packages/rocksdb/src/statistics.cp — RocksDB Ticker, Histogram, StatsLevel, HistogramData, Statistics

const std = @import("std");

pub enum StatsLevel {
    DisableAll,
    ExceptHistogramOrTimers,
    ExceptTimers,
    ExceptDetailedTimers,
    ExceptTimeForMutex,
    All,
}

pub const TICKER_COUNT: usize = 263;
pub const HISTOGRAM_COUNT: usize = 62;

pub enum Ticker {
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
    FileSubmitAsyncReadFallback,
}

pub fn tickerToString(t: Ticker): []const u8 {
    switch (t) {
        Ticker.BlockCacheMiss => return "rocksdb.block.cache.miss",
        Ticker.BlockCacheHit => return "rocksdb.block.cache.hit",
        Ticker.BlockCacheAdd => return "rocksdb.block.cache.add",
        Ticker.BlockCacheAddFailures => return "rocksdb.block.cache.add.failures",
        Ticker.BlockCacheIndexMiss => return "rocksdb.block.cache.index.miss",
        Ticker.BlockCacheIndexHit => return "rocksdb.block.cache.index.hit",
        Ticker.BlockCacheIndexAdd => return "rocksdb.block.cache.index.add",
        Ticker.BlockCacheIndexBytesInsert => return "rocksdb.block.cache.index.bytes.insert",
        Ticker.BlockCacheFilterMiss => return "rocksdb.block.cache.filter.miss",
        Ticker.BlockCacheFilterHit => return "rocksdb.block.cache.filter.hit",
        Ticker.BlockCacheFilterAdd => return "rocksdb.block.cache.filter.add",
        Ticker.BlockCacheFilterBytesInsert => return "rocksdb.block.cache.filter.bytes.insert",
        Ticker.BlockCacheDataMiss => return "rocksdb.block.cache.data.miss",
        Ticker.BlockCacheDataHit => return "rocksdb.block.cache.data.hit",
        Ticker.BlockCacheDataAdd => return "rocksdb.block.cache.data.add",
        Ticker.BlockCacheDataBytesInsert => return "rocksdb.block.cache.data.bytes.insert",
        Ticker.BlockCacheBytesRead => return "rocksdb.block.cache.bytes.read",
        Ticker.BlockCacheBytesWrite => return "rocksdb.block.cache.bytes.write",
        Ticker.BlockCacheCompressionDictMiss => return "rocksdb.block.cache.compression.dict.miss",
        Ticker.BlockCacheCompressionDictHit => return "rocksdb.block.cache.compression.dict.hit",
        Ticker.BlockCacheCompressionDictAdd => return "rocksdb.block.cache.compression.dict.add",
        Ticker.BlockCacheCompressionDictBytesInsert => return "rocksdb.block.cache.compression.dict.bytes.insert",
        Ticker.BlockCacheAddRedundant => return "rocksdb.block.cache.add.redundant",
        Ticker.BlockCacheIndexAddRedundant => return "rocksdb.block.cache.index.add.redundant",
        Ticker.BlockCacheFilterAddRedundant => return "rocksdb.block.cache.filter.add.redundant",
        Ticker.BlockCacheDataAddRedundant => return "rocksdb.block.cache.data.add.redundant",
        Ticker.BlockCacheCompressionDictAddRedundant => return "rocksdb.block.cache.compression.dict.add.redundant",
        Ticker.SecondaryCacheHits => return "rocksdb.secondary.cache.hits",
        Ticker.SecondaryCacheFilterHits => return "rocksdb.secondary.cache.filter.hits",
        Ticker.SecondaryCacheIndexHits => return "rocksdb.secondary.cache.index.hits",
        Ticker.SecondaryCacheDataHits => return "rocksdb.secondary.cache.data.hits",
        Ticker.CompressedSecondaryCacheDummyHits => return "rocksdb.compressed.secondary.cache.dummy.hits",
        Ticker.CompressedSecondaryCacheHits => return "rocksdb.compressed.secondary.cache.hits",
        Ticker.CompressedSecondaryCachePromotions => return "rocksdb.compressed.secondary.cache.promotions",
        Ticker.CompressedSecondaryCachePromotionSkips => return "rocksdb.compressed.secondary.cache.promotion.skips",
        Ticker.BloomFilterUseful => return "rocksdb.bloom.filter.useful",
        Ticker.BloomFilterFullPositive => return "rocksdb.bloom.filter.full.positive",
        Ticker.BloomFilterFullTruePositive => return "rocksdb.bloom.filter.full.true.positive",
        Ticker.BloomFilterPrefixChecked => return "rocksdb.bloom.filter.prefix.checked",
        Ticker.BloomFilterPrefixUseful => return "rocksdb.bloom.filter.prefix.useful",
        Ticker.BloomFilterPrefixTruePositive => return "rocksdb.bloom.filter.prefix.true.positive",
        Ticker.PersistentCacheHit => return "rocksdb.persistent.cache.hit",
        Ticker.PersistentCacheMiss => return "rocksdb.persistent.cache.miss",
        Ticker.SimBlockCacheHit => return "rocksdb.sim.block.cache.hit",
        Ticker.SimBlockCacheMiss => return "rocksdb.sim.block.cache.miss",
        Ticker.MemtableHit => return "rocksdb.memtable.hit",
        Ticker.MemtableMiss => return "rocksdb.memtable.miss",
        Ticker.GetHitL0 => return "rocksdb.l0.hit",
        Ticker.GetHitL1 => return "rocksdb.l1.hit",
        Ticker.GetHitL2AndUp => return "rocksdb.l2andup.hit",
        Ticker.CompactionKeyDropNewerEntry => return "rocksdb.compaction.key.drop.new",
        Ticker.CompactionKeyDropObsolete => return "rocksdb.compaction.key.drop.obsolete",
        Ticker.CompactionKeyDropRangeDel => return "rocksdb.compaction.key.drop.range_del",
        Ticker.CompactionKeyDropUser => return "rocksdb.compaction.key.drop.user",
        Ticker.CompactionRangeDelDropObsolete => return "rocksdb.compaction.range_del.drop.obsolete",
        Ticker.CompactionOptimizedDelDropObsolete => return "rocksdb.compaction.optimized.del.drop.obsolete",
        Ticker.CompactionCancelled => return "rocksdb.compaction.cancelled",
        Ticker.CompactionAborted => return "rocksdb.compaction.aborted",
        Ticker.NumberKeysWritten => return "rocksdb.number.keys.written",
        Ticker.NumberKeysRead => return "rocksdb.number.keys.read",
        Ticker.NumberKeysUpdated => return "rocksdb.number.keys.updated",
        Ticker.BytesWritten => return "rocksdb.bytes.written",
        Ticker.BytesRead => return "rocksdb.bytes.read",
        Ticker.NumberDbSeek => return "rocksdb.number.db.seek",
        Ticker.NumberDbNext => return "rocksdb.number.db.next",
        Ticker.NumberDbPrev => return "rocksdb.number.db.prev",
        Ticker.NumberDbSeekFound => return "rocksdb.number.db.seek.found",
        Ticker.NumberDbNextFound => return "rocksdb.number.db.next.found",
        Ticker.NumberDbPrevFound => return "rocksdb.number.db.prev.found",
        Ticker.IterBytesRead => return "rocksdb.db.iter.bytes.read",
        Ticker.NumberIterSkip => return "rocksdb.number.iter.skip",
        Ticker.NumberOfReseeksInIteration => return "rocksdb.number.reseeks.iteration",
        Ticker.NoIteratorCreated => return "rocksdb.num.iterator.created",
        Ticker.NoIteratorDeleted => return "rocksdb.num.iterator.deleted",
        Ticker.NoFileOpens => return "rocksdb.no.file.opens",
        Ticker.NoFileErrors => return "rocksdb.no.file.errors",
        Ticker.StallMicros => return "rocksdb.stall.micros",
        Ticker.DbMutexWaitMicros => return "rocksdb.db.mutex.wait.micros",
        Ticker.NumberMultigetCalls => return "rocksdb.number.multiget.get",
        Ticker.NumberMultigetKeysRead => return "rocksdb.number.multiget.keys.read",
        Ticker.NumberMultigetBytesRead => return "rocksdb.number.multiget.bytes.read",
        Ticker.NumberMultigetKeysFound => return "rocksdb.number.multiget.keys.found",
        Ticker.NumberMergeFailures => return "rocksdb.number.merge.failures",
        Ticker.GetUpdatesSinceCalls => return "rocksdb.getupdatessince.calls",
        Ticker.WalFileSynced => return "rocksdb.wal.synced",
        Ticker.WalFileBytes => return "rocksdb.wal.bytes",
        Ticker.WalPrecreateHit => return "rocksdb.wal.precreate.hit",
        Ticker.WalPrecreateMiss => return "rocksdb.wal.precreate.miss",
        Ticker.WalPrecreateWaited => return "rocksdb.wal.precreate.waited",
        Ticker.WalPrecreateWaitMicros => return "rocksdb.wal.precreate.wait.micros",
        Ticker.WalPrecreateFailed => return "rocksdb.wal.precreate.failed",
        Ticker.WriteDoneBySelf => return "rocksdb.write.self",
        Ticker.WriteDoneByOther => return "rocksdb.write.other",
        Ticker.WriteWithWal => return "rocksdb.write.wal",
        Ticker.CompactReadBytes => return "rocksdb.compact.read.bytes",
        Ticker.CompactWriteBytes => return "rocksdb.compact.write.bytes",
        Ticker.FlushWriteBytes => return "rocksdb.flush.write.bytes",
        Ticker.CompactReadBytesMarked => return "rocksdb.compact.read.marked.bytes",
        Ticker.CompactReadBytesPeriodic => return "rocksdb.compact.read.periodic.bytes",
        Ticker.CompactReadBytesTtl => return "rocksdb.compact.read.ttl.bytes",
        Ticker.CompactWriteBytesMarked => return "rocksdb.compact.write.marked.bytes",
        Ticker.CompactWriteBytesPeriodic => return "rocksdb.compact.write.periodic.bytes",
        Ticker.CompactWriteBytesTtl => return "rocksdb.compact.write.ttl.bytes",
        Ticker.NumberDirectLoadTableProperties => return "rocksdb.number.direct.load.table.properties",
        Ticker.NumberSuperversionAcquires => return "rocksdb.number.superversion_acquires",
        Ticker.NumberSuperversionReleases => return "rocksdb.number.superversion_releases",
        Ticker.NumberSuperversionCleanups => return "rocksdb.number.superversion_cleanups",
        Ticker.NumberBlockCompressed => return "rocksdb.number.block.compressed",
        Ticker.NumberBlockDecompressed => return "rocksdb.number.block.decompressed",
        Ticker.BytesCompressedFrom => return "rocksdb.bytes.compressed.from",
        Ticker.BytesCompressedTo => return "rocksdb.bytes.compressed.to",
        Ticker.BytesCompressionBypassed => return "rocksdb.bytes.compression_bypassed",
        Ticker.BytesCompressionRejected => return "rocksdb.bytes.compression.rejected",
        Ticker.NumberBlockCompressionBypassed => return "rocksdb.number.block_compression_bypassed",
        Ticker.NumberBlockCompressionRejected => return "rocksdb.number.block_compression_rejected",
        Ticker.BytesDecompressedFrom => return "rocksdb.bytes.decompressed.from",
        Ticker.BytesDecompressedTo => return "rocksdb.bytes.decompressed.to",
        Ticker.MergeOperationTotalTime => return "rocksdb.merge.operation.time.nanos",
        Ticker.FilterOperationTotalTime => return "rocksdb.filter.operation.time.nanos",
        Ticker.CompactionCpuTotalTime => return "rocksdb.compaction.total.time.cpu_micros",
        Ticker.RowCacheHit => return "rocksdb.row.cache.hit",
        Ticker.RowCacheMiss => return "rocksdb.row.cache.miss",
        Ticker.ReadAmpEstimateUsefulBytes => return "rocksdb.read.amp.estimate.useful.bytes",
        Ticker.ReadAmpTotalReadBytes => return "rocksdb.read.amp.total.read.bytes",
        Ticker.NumberRateLimiterDrains => return "rocksdb.number.rate_limiter.drains",
        Ticker.RateLimiterBytesRead => return "rocksdb.rate.limiter.bytes.read",
        Ticker.RateLimiterBytesWrite => return "rocksdb.rate.limiter.bytes.write",
        Ticker.RateLimiterRequestsRead => return "rocksdb.rate.limiter.requests.read",
        Ticker.RateLimiterRequestsWrite => return "rocksdb.rate.limiter.requests.write",
        Ticker.RateLimiterDelayedRequestsRead => return "rocksdb.rate.limiter.delayed.requests.read",
        Ticker.RateLimiterDelayedRequestsWrite => return "rocksdb.rate.limiter.delayed.requests.write",
        Ticker.RateLimiterTotalWaitMicrosRead => return "rocksdb.rate.limiter.total.wait.micros.read",
        Ticker.RateLimiterTotalWaitMicrosWrite => return "rocksdb.rate.limiter.total.wait.micros.write",
        Ticker.BlobDbNumPut => return "rocksdb.blobdb.num.put",
        Ticker.BlobDbNumWrite => return "rocksdb.blobdb.num.write",
        Ticker.BlobDbNumGet => return "rocksdb.blobdb.num.get",
        Ticker.BlobDbNumMultiget => return "rocksdb.blobdb.num.multiget",
        Ticker.BlobDbNumSeek => return "rocksdb.blobdb.num.seek",
        Ticker.BlobDbNumNext => return "rocksdb.blobdb.num.next",
        Ticker.BlobDbNumPrev => return "rocksdb.blobdb.num.prev",
        Ticker.BlobDbNumKeysWritten => return "rocksdb.blobdb.num.keys.written",
        Ticker.BlobDbNumKeysRead => return "rocksdb.blobdb.num.keys.read",
        Ticker.BlobDbBytesWritten => return "rocksdb.blobdb.bytes.written",
        Ticker.BlobDbBytesRead => return "rocksdb.blobdb.bytes.read",
        Ticker.BlobDbWriteInlinedDeprecated => return "rocksdb.blobdb.write.inlined",
        Ticker.BlobDbWriteInlinedTtlDeprecated => return "rocksdb.blobdb.write.inlined.ttl",
        Ticker.BlobDbWriteBlob => return "rocksdb.blobdb.write.blob",
        Ticker.BlobDbWriteBlobTtl => return "rocksdb.blobdb.write.blob.ttl",
        Ticker.BlobDbBlobFileBytesWritten => return "rocksdb.blobdb.blob.file.bytes.written",
        Ticker.BlobDbBlobFileBytesRead => return "rocksdb.blobdb.blob.file.bytes.read",
        Ticker.BlobDbBlobFileSynced => return "rocksdb.blobdb.blob.file.synced",
        Ticker.BlobDbBlobIndexExpiredCount => return "rocksdb.blobdb.blob.index.expired.count",
        Ticker.BlobDbBlobIndexExpiredSize => return "rocksdb.blobdb.blob.index.expired.size",
        Ticker.BlobDbBlobIndexEvictedCount => return "rocksdb.blobdb.blob.index.evicted.count",
        Ticker.BlobDbBlobIndexEvictedSize => return "rocksdb.blobdb.blob.index.evicted.size",
        Ticker.BlobDbGcNumFiles => return "rocksdb.blobdb.gc.num.files",
        Ticker.BlobDbGcNumNewFiles => return "rocksdb.blobdb.gc.num.new.files",
        Ticker.BlobDbGcFailures => return "rocksdb.blobdb.gc.failures",
        Ticker.BlobDbGcNumKeysRelocated => return "rocksdb.blobdb.gc.num.keys.relocated",
        Ticker.BlobDbGcBytesRelocated => return "rocksdb.blobdb.gc.bytes.relocated",
        Ticker.BlobDbFifoNumFilesEvicted => return "rocksdb.blobdb.fifo.num.files.evicted",
        Ticker.BlobDbFifoNumKeysEvicted => return "rocksdb.blobdb.fifo.num.keys.evicted",
        Ticker.BlobDbFifoBytesEvicted => return "rocksdb.blobdb.fifo.bytes.evicted",
        Ticker.BlobDbCacheMiss => return "rocksdb.blobdb.cache.miss",
        Ticker.BlobDbCacheHit => return "rocksdb.blobdb.cache.hit",
        Ticker.BlobDbCacheAdd => return "rocksdb.blobdb.cache.add",
        Ticker.BlobDbCacheAddFailures => return "rocksdb.blobdb.cache.add.failures",
        Ticker.BlobDbCacheBytesRead => return "rocksdb.blobdb.cache.bytes.read",
        Ticker.BlobDbCacheBytesWrite => return "rocksdb.blobdb.cache.bytes.write",
        Ticker.TxnPrepareMutexOverhead => return "rocksdb.txn.overhead.mutex.prepare",
        Ticker.TxnOldCommitMapMutexOverhead => return "rocksdb.txn.overhead.mutex.old.commit.map",
        Ticker.TxnDuplicateKeyOverhead => return "rocksdb.txn.overhead.duplicate.key",
        Ticker.TxnSnapshotMutexOverhead => return "rocksdb.txn.overhead.mutex.snapshot",
        Ticker.TxnGetTryAgain => return "rocksdb.txn.get.tryagain",
        Ticker.FilesMarkedTrash => return "rocksdb.files.marked.trash",
        Ticker.FilesDeletedFromTrashQueue => return "rocksdb.files.marked.trash.deleted",
        Ticker.FilesDeletedImmediately => return "rocksdb.files.deleted.immediately",
        Ticker.ErrorHandlerBgErrorCount => return "rocksdb.error.handler.bg.error.count",
        Ticker.ErrorHandlerBgIoErrorCount => return "rocksdb.error.handler.bg.io.error.count",
        Ticker.ErrorHandlerBgRetryableIoErrorCount => return "rocksdb.error.handler.bg.retryable.io.error.count",
        Ticker.ErrorHandlerAutoresumeCount => return "rocksdb.error.handler.autoresume.count",
        Ticker.ErrorHandlerAutoresumeRetryTotalCount => return "rocksdb.error.handler.autoresume.retry.total.count",
        Ticker.ErrorHandlerAutoresumeSuccessCount => return "rocksdb.error.handler.autoresume.success.count",
        Ticker.MemtablePayloadBytesAtFlush => return "rocksdb.memtable.payload.bytes.at.flush",
        Ticker.MemtableGarbageBytesAtFlush => return "rocksdb.memtable.garbage.bytes.at.flush",
        Ticker.VerifyChecksumReadBytes => return "rocksdb.verify_checksum.read.bytes",
        Ticker.BackupReadBytes => return "rocksdb.backup.read.bytes",
        Ticker.BackupWriteBytes => return "rocksdb.backup.write.bytes",
        Ticker.RemoteCompactReadBytes => return "rocksdb.remote.compact.read.bytes",
        Ticker.RemoteCompactWriteBytes => return "rocksdb.remote.compact.write.bytes",
        Ticker.RemoteCompactResumedBytes => return "rocksdb.remote.compact.resumed.bytes",
        Ticker.HotFileReadBytes => return "rocksdb.hot.file.read.bytes",
        Ticker.WarmFileReadBytes => return "rocksdb.warm.file.read.bytes",
        Ticker.CoolFileReadBytes => return "rocksdb.cool.file.read.bytes",
        Ticker.ColdFileReadBytes => return "rocksdb.cold.file.read.bytes",
        Ticker.IceFileReadBytes => return "rocksdb.ice.file.read.bytes",
        Ticker.HotFileReadCount => return "rocksdb.hot.file.read.count",
        Ticker.WarmFileReadCount => return "rocksdb.warm.file.read.count",
        Ticker.CoolFileReadCount => return "rocksdb.cool.file.read.count",
        Ticker.ColdFileReadCount => return "rocksdb.cold.file.read.count",
        Ticker.IceFileReadCount => return "rocksdb.ice.file.read.count",
        Ticker.LastLevelReadBytes => return "rocksdb.last.level.read.bytes",
        Ticker.LastLevelReadCount => return "rocksdb.last.level.read.count",
        Ticker.NonLastLevelReadBytes => return "rocksdb.non.last.level.read.bytes",
        Ticker.NonLastLevelReadCount => return "rocksdb.non.last.level.read.count",
        Ticker.LastLevelSeekFiltered => return "rocksdb.last.level.seek.filtered",
        Ticker.LastLevelSeekFilterMatch => return "rocksdb.last.level.seek.filter.match",
        Ticker.LastLevelSeekData => return "rocksdb.last.level.seek.data",
        Ticker.LastLevelSeekDataUsefulNoFilter => return "rocksdb.last.level.seek.data.useful.no.filter",
        Ticker.LastLevelSeekDataUsefulFilterMatch => return "rocksdb.last.level.seek.data.useful.filter.match",
        Ticker.NonLastLevelSeekFiltered => return "rocksdb.non.last.level.seek.filtered",
        Ticker.NonLastLevelSeekFilterMatch => return "rocksdb.non.last.level.seek.filter.match",
        Ticker.NonLastLevelSeekData => return "rocksdb.non.last.level.seek.data",
        Ticker.NonLastLevelSeekDataUsefulNoFilter => return "rocksdb.non.last.level.seek.data.useful.no.filter",
        Ticker.NonLastLevelSeekDataUsefulFilterMatch => return "rocksdb.non.last.level.seek.data.useful.filter.match",
        Ticker.BlockChecksumComputeCount => return "rocksdb.block.checksum.compute.count",
        Ticker.BlockChecksumMismatchCount => return "rocksdb.block.checksum.mismatch.count",
        Ticker.MultigetCoroutineCount => return "rocksdb.multiget.coroutine.count",
        Ticker.ReadAsyncMicros => return "rocksdb.read.async.micros",
        Ticker.AsyncReadErrorCount => return "rocksdb.async.read.error.count",
        Ticker.TableOpenPrefetchTailMiss => return "rocksdb.table.open.prefetch.tail.miss",
        Ticker.TableOpenPrefetchTailHit => return "rocksdb.table.open.prefetch.tail.hit",
        Ticker.TimestampFilterTableChecked => return "rocksdb.timestamp.filter.table.checked",
        Ticker.TimestampFilterTableFiltered => return "rocksdb.timestamp.filter.table.filtered",
        Ticker.ReadaheadTrimmed => return "rocksdb.readahead.trimmed",
        Ticker.FifoMaxSizeCompactions => return "rocksdb.fifo.max.size.compactions",
        Ticker.FifoTtlCompactions => return "rocksdb.fifo.ttl.compactions",
        Ticker.FifoChangeTemperatureCompactions => return "rocksdb.fifo.change_temperature.compactions",
        Ticker.PrefetchBytes => return "rocksdb.prefetch.bytes",
        Ticker.PrefetchBytesUseful => return "rocksdb.prefetch.bytes.useful",
        Ticker.PrefetchHits => return "rocksdb.prefetch.hits",
        Ticker.SstFooterCorruptionCount => return "rocksdb.footer.corruption.count",
        Ticker.FileReadCorruptionRetryCount => return "rocksdb.file.read.corruption.retry.count",
        Ticker.FileReadCorruptionRetrySuccessCount => return "rocksdb.file.read.corruption.retry.success.count",
        Ticker.NumberWbwiIngest => return "rocksdb.number.wbwi.ingest",
        Ticker.SstUserDefinedIndexLoadFailCount => return "rocksdb.sst.user.defined.index.load.fail.count",
        Ticker.MultiscanPrepareCalls => return "rocksdb.multiscan.prepare.calls",
        Ticker.MultiscanPrepareErrors => return "rocksdb.multiscan.prepare.errors",
        Ticker.MultiscanBlocksPrefetched => return "rocksdb.multiscan.blocks.prefetched",
        Ticker.MultiscanBlocksFromCache => return "rocksdb.multiscan.blocks.from.cache",
        Ticker.MultiscanPrefetchBytes => return "rocksdb.multiscan.prefetch.bytes",
        Ticker.MultiscanPrefetchBlocksWasted => return "rocksdb.multiscan.prefetch.blocks.wasted",
        Ticker.MultiscanIoRequests => return "rocksdb.multiscan.io.requests",
        Ticker.MultiscanIoCoalescedNonadjacent => return "rocksdb.multiscan.io.coalesced.nonadjacent",
        Ticker.MultiscanSeekErrors => return "rocksdb.multiscan.seek.errors",
        Ticker.PrefetchMemoryBytesGranted => return "rocksdb.prefetch.memory.bytes.granted",
        Ticker.PrefetchMemoryBytesReleased => return "rocksdb.prefetch.memory.bytes.released",
        Ticker.PrefetchMemoryRequestsBlocked => return "rocksdb.prefetch.memory.requests.blocked",
        Ticker.ReadPathRangeTombstonesInserted => return "rocksdb.read.path.range.tombstones.inserted",
        Ticker.ReadPathRangeTombstonesDiscarded => return "rocksdb.read.path.range.tombstones.discarded",
        Ticker.FileOpenMetadataRetrieved => return "rocksdb.file.open.metadata.retrieved",
        Ticker.FileOpenMetadataPassed => return "rocksdb.file.open.metadata.passed",
        Ticker.ManifestValidationFailureCount => return "rocksdb.manifest.validation.failure.count",
        Ticker.FlushReasonWriteBufferFull => return "rocksdb.flush.reason.write_buffer_full",
        Ticker.FlushReasonWriteBufferManager => return "rocksdb.flush.reason.write_buffer_manager",
        Ticker.FlushReasonMemtableMaxRangeDeletions => return "rocksdb.flush.reason.memtable_max_range_deletions",
        Ticker.AtomicFlushRequestReasonWriteBufferFull => return "rocksdb.atomic_flush.request.reason.write_buffer_full",
        Ticker.AtomicFlushRequestReasonWriteBufferManager => return "rocksdb.atomic_flush.request.reason.write_buffer_manager",
        Ticker.AtomicFlushRequestReasonMemtableMaxRangeDeletions => return "rocksdb.atomic_flush.request.reason.memtable_max_range_deletions",
        Ticker.AtomicFlushRequestReasonOther => return "rocksdb.atomic_flush.request.reason.other",
        Ticker.CheckpointReadBytes => return "rocksdb.checkpoint.read.bytes",
        Ticker.CheckpointWriteBytes => return "rocksdb.checkpoint.write.bytes",
        Ticker.FileSubmitAsyncReadFallback => return "rocksdb.file.submit.async.read.fallback",
    }
}

pub fn tickerToIndex(t: Ticker): usize {
    switch (t) {
        Ticker.BlockCacheMiss => return 0,
        Ticker.BlockCacheHit => return 1,
        Ticker.BlockCacheAdd => return 2,
        Ticker.BlockCacheAddFailures => return 3,
        Ticker.BlockCacheIndexMiss => return 4,
        Ticker.BlockCacheIndexHit => return 5,
        Ticker.BlockCacheIndexAdd => return 6,
        Ticker.BlockCacheIndexBytesInsert => return 7,
        Ticker.BlockCacheFilterMiss => return 8,
        Ticker.BlockCacheFilterHit => return 9,
        Ticker.BlockCacheFilterAdd => return 10,
        Ticker.BlockCacheFilterBytesInsert => return 11,
        Ticker.BlockCacheDataMiss => return 12,
        Ticker.BlockCacheDataHit => return 13,
        Ticker.BlockCacheDataAdd => return 14,
        Ticker.BlockCacheDataBytesInsert => return 15,
        Ticker.BlockCacheBytesRead => return 16,
        Ticker.BlockCacheBytesWrite => return 17,
        Ticker.BlockCacheCompressionDictMiss => return 18,
        Ticker.BlockCacheCompressionDictHit => return 19,
        Ticker.BlockCacheCompressionDictAdd => return 20,
        Ticker.BlockCacheCompressionDictBytesInsert => return 21,
        Ticker.BlockCacheAddRedundant => return 22,
        Ticker.BlockCacheIndexAddRedundant => return 23,
        Ticker.BlockCacheFilterAddRedundant => return 24,
        Ticker.BlockCacheDataAddRedundant => return 25,
        Ticker.BlockCacheCompressionDictAddRedundant => return 26,
        Ticker.SecondaryCacheHits => return 27,
        Ticker.SecondaryCacheFilterHits => return 28,
        Ticker.SecondaryCacheIndexHits => return 29,
        Ticker.SecondaryCacheDataHits => return 30,
        Ticker.CompressedSecondaryCacheDummyHits => return 31,
        Ticker.CompressedSecondaryCacheHits => return 32,
        Ticker.CompressedSecondaryCachePromotions => return 33,
        Ticker.CompressedSecondaryCachePromotionSkips => return 34,
        Ticker.BloomFilterUseful => return 35,
        Ticker.BloomFilterFullPositive => return 36,
        Ticker.BloomFilterFullTruePositive => return 37,
        Ticker.BloomFilterPrefixChecked => return 38,
        Ticker.BloomFilterPrefixUseful => return 39,
        Ticker.BloomFilterPrefixTruePositive => return 40,
        Ticker.PersistentCacheHit => return 41,
        Ticker.PersistentCacheMiss => return 42,
        Ticker.SimBlockCacheHit => return 43,
        Ticker.SimBlockCacheMiss => return 44,
        Ticker.MemtableHit => return 45,
        Ticker.MemtableMiss => return 46,
        Ticker.GetHitL0 => return 47,
        Ticker.GetHitL1 => return 48,
        Ticker.GetHitL2AndUp => return 49,
        Ticker.CompactionKeyDropNewerEntry => return 50,
        Ticker.CompactionKeyDropObsolete => return 51,
        Ticker.CompactionKeyDropRangeDel => return 52,
        Ticker.CompactionKeyDropUser => return 53,
        Ticker.CompactionRangeDelDropObsolete => return 54,
        Ticker.CompactionOptimizedDelDropObsolete => return 55,
        Ticker.CompactionCancelled => return 56,
        Ticker.CompactionAborted => return 57,
        Ticker.NumberKeysWritten => return 58,
        Ticker.NumberKeysRead => return 59,
        Ticker.NumberKeysUpdated => return 60,
        Ticker.BytesWritten => return 61,
        Ticker.BytesRead => return 62,
        Ticker.NumberDbSeek => return 63,
        Ticker.NumberDbNext => return 64,
        Ticker.NumberDbPrev => return 65,
        Ticker.NumberDbSeekFound => return 66,
        Ticker.NumberDbNextFound => return 67,
        Ticker.NumberDbPrevFound => return 68,
        Ticker.IterBytesRead => return 69,
        Ticker.NumberIterSkip => return 70,
        Ticker.NumberOfReseeksInIteration => return 71,
        Ticker.NoIteratorCreated => return 72,
        Ticker.NoIteratorDeleted => return 73,
        Ticker.NoFileOpens => return 74,
        Ticker.NoFileErrors => return 75,
        Ticker.StallMicros => return 76,
        Ticker.DbMutexWaitMicros => return 77,
        Ticker.NumberMultigetCalls => return 78,
        Ticker.NumberMultigetKeysRead => return 79,
        Ticker.NumberMultigetBytesRead => return 80,
        Ticker.NumberMultigetKeysFound => return 81,
        Ticker.NumberMergeFailures => return 82,
        Ticker.GetUpdatesSinceCalls => return 83,
        Ticker.WalFileSynced => return 84,
        Ticker.WalFileBytes => return 85,
        Ticker.WalPrecreateHit => return 86,
        Ticker.WalPrecreateMiss => return 87,
        Ticker.WalPrecreateWaited => return 88,
        Ticker.WalPrecreateWaitMicros => return 89,
        Ticker.WalPrecreateFailed => return 90,
        Ticker.WriteDoneBySelf => return 91,
        Ticker.WriteDoneByOther => return 92,
        Ticker.WriteWithWal => return 93,
        Ticker.CompactReadBytes => return 94,
        Ticker.CompactWriteBytes => return 95,
        Ticker.FlushWriteBytes => return 96,
        Ticker.CompactReadBytesMarked => return 97,
        Ticker.CompactReadBytesPeriodic => return 98,
        Ticker.CompactReadBytesTtl => return 99,
        Ticker.CompactWriteBytesMarked => return 100,
        Ticker.CompactWriteBytesPeriodic => return 101,
        Ticker.CompactWriteBytesTtl => return 102,
        Ticker.NumberDirectLoadTableProperties => return 103,
        Ticker.NumberSuperversionAcquires => return 104,
        Ticker.NumberSuperversionReleases => return 105,
        Ticker.NumberSuperversionCleanups => return 106,
        Ticker.NumberBlockCompressed => return 107,
        Ticker.NumberBlockDecompressed => return 108,
        Ticker.BytesCompressedFrom => return 109,
        Ticker.BytesCompressedTo => return 110,
        Ticker.BytesCompressionBypassed => return 111,
        Ticker.BytesCompressionRejected => return 112,
        Ticker.NumberBlockCompressionBypassed => return 113,
        Ticker.NumberBlockCompressionRejected => return 114,
        Ticker.BytesDecompressedFrom => return 115,
        Ticker.BytesDecompressedTo => return 116,
        Ticker.MergeOperationTotalTime => return 117,
        Ticker.FilterOperationTotalTime => return 118,
        Ticker.CompactionCpuTotalTime => return 119,
        Ticker.RowCacheHit => return 120,
        Ticker.RowCacheMiss => return 121,
        Ticker.ReadAmpEstimateUsefulBytes => return 122,
        Ticker.ReadAmpTotalReadBytes => return 123,
        Ticker.NumberRateLimiterDrains => return 124,
        Ticker.RateLimiterBytesRead => return 125,
        Ticker.RateLimiterBytesWrite => return 126,
        Ticker.RateLimiterRequestsRead => return 127,
        Ticker.RateLimiterRequestsWrite => return 128,
        Ticker.RateLimiterDelayedRequestsRead => return 129,
        Ticker.RateLimiterDelayedRequestsWrite => return 130,
        Ticker.RateLimiterTotalWaitMicrosRead => return 131,
        Ticker.RateLimiterTotalWaitMicrosWrite => return 132,
        Ticker.BlobDbNumPut => return 133,
        Ticker.BlobDbNumWrite => return 134,
        Ticker.BlobDbNumGet => return 135,
        Ticker.BlobDbNumMultiget => return 136,
        Ticker.BlobDbNumSeek => return 137,
        Ticker.BlobDbNumNext => return 138,
        Ticker.BlobDbNumPrev => return 139,
        Ticker.BlobDbNumKeysWritten => return 140,
        Ticker.BlobDbNumKeysRead => return 141,
        Ticker.BlobDbBytesWritten => return 142,
        Ticker.BlobDbBytesRead => return 143,
        Ticker.BlobDbWriteInlinedDeprecated => return 144,
        Ticker.BlobDbWriteInlinedTtlDeprecated => return 145,
        Ticker.BlobDbWriteBlob => return 146,
        Ticker.BlobDbWriteBlobTtl => return 147,
        Ticker.BlobDbBlobFileBytesWritten => return 148,
        Ticker.BlobDbBlobFileBytesRead => return 149,
        Ticker.BlobDbBlobFileSynced => return 150,
        Ticker.BlobDbBlobIndexExpiredCount => return 151,
        Ticker.BlobDbBlobIndexExpiredSize => return 152,
        Ticker.BlobDbBlobIndexEvictedCount => return 153,
        Ticker.BlobDbBlobIndexEvictedSize => return 154,
        Ticker.BlobDbGcNumFiles => return 155,
        Ticker.BlobDbGcNumNewFiles => return 156,
        Ticker.BlobDbGcFailures => return 157,
        Ticker.BlobDbGcNumKeysRelocated => return 158,
        Ticker.BlobDbGcBytesRelocated => return 159,
        Ticker.BlobDbFifoNumFilesEvicted => return 160,
        Ticker.BlobDbFifoNumKeysEvicted => return 161,
        Ticker.BlobDbFifoBytesEvicted => return 162,
        Ticker.BlobDbCacheMiss => return 163,
        Ticker.BlobDbCacheHit => return 164,
        Ticker.BlobDbCacheAdd => return 165,
        Ticker.BlobDbCacheAddFailures => return 166,
        Ticker.BlobDbCacheBytesRead => return 167,
        Ticker.BlobDbCacheBytesWrite => return 168,
        Ticker.TxnPrepareMutexOverhead => return 169,
        Ticker.TxnOldCommitMapMutexOverhead => return 170,
        Ticker.TxnDuplicateKeyOverhead => return 171,
        Ticker.TxnSnapshotMutexOverhead => return 172,
        Ticker.TxnGetTryAgain => return 173,
        Ticker.FilesMarkedTrash => return 174,
        Ticker.FilesDeletedFromTrashQueue => return 175,
        Ticker.FilesDeletedImmediately => return 176,
        Ticker.ErrorHandlerBgErrorCount => return 177,
        Ticker.ErrorHandlerBgIoErrorCount => return 178,
        Ticker.ErrorHandlerBgRetryableIoErrorCount => return 179,
        Ticker.ErrorHandlerAutoresumeCount => return 180,
        Ticker.ErrorHandlerAutoresumeRetryTotalCount => return 181,
        Ticker.ErrorHandlerAutoresumeSuccessCount => return 182,
        Ticker.MemtablePayloadBytesAtFlush => return 183,
        Ticker.MemtableGarbageBytesAtFlush => return 184,
        Ticker.VerifyChecksumReadBytes => return 185,
        Ticker.BackupReadBytes => return 186,
        Ticker.BackupWriteBytes => return 187,
        Ticker.RemoteCompactReadBytes => return 188,
        Ticker.RemoteCompactWriteBytes => return 189,
        Ticker.RemoteCompactResumedBytes => return 190,
        Ticker.HotFileReadBytes => return 191,
        Ticker.WarmFileReadBytes => return 192,
        Ticker.CoolFileReadBytes => return 193,
        Ticker.ColdFileReadBytes => return 194,
        Ticker.IceFileReadBytes => return 195,
        Ticker.HotFileReadCount => return 196,
        Ticker.WarmFileReadCount => return 197,
        Ticker.CoolFileReadCount => return 198,
        Ticker.ColdFileReadCount => return 199,
        Ticker.IceFileReadCount => return 200,
        Ticker.LastLevelReadBytes => return 201,
        Ticker.LastLevelReadCount => return 202,
        Ticker.NonLastLevelReadBytes => return 203,
        Ticker.NonLastLevelReadCount => return 204,
        Ticker.LastLevelSeekFiltered => return 205,
        Ticker.LastLevelSeekFilterMatch => return 206,
        Ticker.LastLevelSeekData => return 207,
        Ticker.LastLevelSeekDataUsefulNoFilter => return 208,
        Ticker.LastLevelSeekDataUsefulFilterMatch => return 209,
        Ticker.NonLastLevelSeekFiltered => return 210,
        Ticker.NonLastLevelSeekFilterMatch => return 211,
        Ticker.NonLastLevelSeekData => return 212,
        Ticker.NonLastLevelSeekDataUsefulNoFilter => return 213,
        Ticker.NonLastLevelSeekDataUsefulFilterMatch => return 214,
        Ticker.BlockChecksumComputeCount => return 215,
        Ticker.BlockChecksumMismatchCount => return 216,
        Ticker.MultigetCoroutineCount => return 217,
        Ticker.ReadAsyncMicros => return 218,
        Ticker.AsyncReadErrorCount => return 219,
        Ticker.TableOpenPrefetchTailMiss => return 220,
        Ticker.TableOpenPrefetchTailHit => return 221,
        Ticker.TimestampFilterTableChecked => return 222,
        Ticker.TimestampFilterTableFiltered => return 223,
        Ticker.ReadaheadTrimmed => return 224,
        Ticker.FifoMaxSizeCompactions => return 225,
        Ticker.FifoTtlCompactions => return 226,
        Ticker.FifoChangeTemperatureCompactions => return 227,
        Ticker.PrefetchBytes => return 228,
        Ticker.PrefetchBytesUseful => return 229,
        Ticker.PrefetchHits => return 230,
        Ticker.SstFooterCorruptionCount => return 231,
        Ticker.FileReadCorruptionRetryCount => return 232,
        Ticker.FileReadCorruptionRetrySuccessCount => return 233,
        Ticker.NumberWbwiIngest => return 234,
        Ticker.SstUserDefinedIndexLoadFailCount => return 235,
        Ticker.MultiscanPrepareCalls => return 236,
        Ticker.MultiscanPrepareErrors => return 237,
        Ticker.MultiscanBlocksPrefetched => return 238,
        Ticker.MultiscanBlocksFromCache => return 239,
        Ticker.MultiscanPrefetchBytes => return 240,
        Ticker.MultiscanPrefetchBlocksWasted => return 241,
        Ticker.MultiscanIoRequests => return 242,
        Ticker.MultiscanIoCoalescedNonadjacent => return 243,
        Ticker.MultiscanSeekErrors => return 244,
        Ticker.PrefetchMemoryBytesGranted => return 245,
        Ticker.PrefetchMemoryBytesReleased => return 246,
        Ticker.PrefetchMemoryRequestsBlocked => return 247,
        Ticker.ReadPathRangeTombstonesInserted => return 248,
        Ticker.ReadPathRangeTombstonesDiscarded => return 249,
        Ticker.FileOpenMetadataRetrieved => return 250,
        Ticker.FileOpenMetadataPassed => return 251,
        Ticker.ManifestValidationFailureCount => return 252,
        Ticker.FlushReasonWriteBufferFull => return 253,
        Ticker.FlushReasonWriteBufferManager => return 254,
        Ticker.FlushReasonMemtableMaxRangeDeletions => return 255,
        Ticker.AtomicFlushRequestReasonWriteBufferFull => return 256,
        Ticker.AtomicFlushRequestReasonWriteBufferManager => return 257,
        Ticker.AtomicFlushRequestReasonMemtableMaxRangeDeletions => return 258,
        Ticker.AtomicFlushRequestReasonOther => return 259,
        Ticker.CheckpointReadBytes => return 260,
        Ticker.CheckpointWriteBytes => return 261,
        Ticker.FileSubmitAsyncReadFallback => return 262,
    }
}

pub fn tickerFromName(name: []const u8): (Ticker)? {
    if (std.mem.eql(u8, name, "rocksdb.block.cache.miss")) { return Ticker.BlockCacheMiss; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.hit")) { return Ticker.BlockCacheHit; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.add")) { return Ticker.BlockCacheAdd; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.add.failures")) { return Ticker.BlockCacheAddFailures; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.index.miss")) { return Ticker.BlockCacheIndexMiss; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.index.hit")) { return Ticker.BlockCacheIndexHit; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.index.add")) { return Ticker.BlockCacheIndexAdd; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.index.bytes.insert")) { return Ticker.BlockCacheIndexBytesInsert; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.filter.miss")) { return Ticker.BlockCacheFilterMiss; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.filter.hit")) { return Ticker.BlockCacheFilterHit; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.filter.add")) { return Ticker.BlockCacheFilterAdd; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.filter.bytes.insert")) { return Ticker.BlockCacheFilterBytesInsert; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.data.miss")) { return Ticker.BlockCacheDataMiss; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.data.hit")) { return Ticker.BlockCacheDataHit; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.data.add")) { return Ticker.BlockCacheDataAdd; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.data.bytes.insert")) { return Ticker.BlockCacheDataBytesInsert; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.bytes.read")) { return Ticker.BlockCacheBytesRead; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.bytes.write")) { return Ticker.BlockCacheBytesWrite; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.compression.dict.miss")) { return Ticker.BlockCacheCompressionDictMiss; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.compression.dict.hit")) { return Ticker.BlockCacheCompressionDictHit; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.compression.dict.add")) { return Ticker.BlockCacheCompressionDictAdd; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.compression.dict.bytes.insert")) { return Ticker.BlockCacheCompressionDictBytesInsert; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.add.redundant")) { return Ticker.BlockCacheAddRedundant; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.index.add.redundant")) { return Ticker.BlockCacheIndexAddRedundant; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.filter.add.redundant")) { return Ticker.BlockCacheFilterAddRedundant; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.data.add.redundant")) { return Ticker.BlockCacheDataAddRedundant; }
    if (std.mem.eql(u8, name, "rocksdb.block.cache.compression.dict.add.redundant")) { return Ticker.BlockCacheCompressionDictAddRedundant; }
    if (std.mem.eql(u8, name, "rocksdb.secondary.cache.hits")) { return Ticker.SecondaryCacheHits; }
    if (std.mem.eql(u8, name, "rocksdb.secondary.cache.filter.hits")) { return Ticker.SecondaryCacheFilterHits; }
    if (std.mem.eql(u8, name, "rocksdb.secondary.cache.index.hits")) { return Ticker.SecondaryCacheIndexHits; }
    if (std.mem.eql(u8, name, "rocksdb.secondary.cache.data.hits")) { return Ticker.SecondaryCacheDataHits; }
    if (std.mem.eql(u8, name, "rocksdb.compressed.secondary.cache.dummy.hits")) { return Ticker.CompressedSecondaryCacheDummyHits; }
    if (std.mem.eql(u8, name, "rocksdb.compressed.secondary.cache.hits")) { return Ticker.CompressedSecondaryCacheHits; }
    if (std.mem.eql(u8, name, "rocksdb.compressed.secondary.cache.promotions")) { return Ticker.CompressedSecondaryCachePromotions; }
    if (std.mem.eql(u8, name, "rocksdb.compressed.secondary.cache.promotion.skips")) { return Ticker.CompressedSecondaryCachePromotionSkips; }
    if (std.mem.eql(u8, name, "rocksdb.bloom.filter.useful")) { return Ticker.BloomFilterUseful; }
    if (std.mem.eql(u8, name, "rocksdb.bloom.filter.full.positive")) { return Ticker.BloomFilterFullPositive; }
    if (std.mem.eql(u8, name, "rocksdb.bloom.filter.full.true.positive")) { return Ticker.BloomFilterFullTruePositive; }
    if (std.mem.eql(u8, name, "rocksdb.bloom.filter.prefix.checked")) { return Ticker.BloomFilterPrefixChecked; }
    if (std.mem.eql(u8, name, "rocksdb.bloom.filter.prefix.useful")) { return Ticker.BloomFilterPrefixUseful; }
    if (std.mem.eql(u8, name, "rocksdb.bloom.filter.prefix.true.positive")) { return Ticker.BloomFilterPrefixTruePositive; }
    if (std.mem.eql(u8, name, "rocksdb.persistent.cache.hit")) { return Ticker.PersistentCacheHit; }
    if (std.mem.eql(u8, name, "rocksdb.persistent.cache.miss")) { return Ticker.PersistentCacheMiss; }
    if (std.mem.eql(u8, name, "rocksdb.sim.block.cache.hit")) { return Ticker.SimBlockCacheHit; }
    if (std.mem.eql(u8, name, "rocksdb.sim.block.cache.miss")) { return Ticker.SimBlockCacheMiss; }
    if (std.mem.eql(u8, name, "rocksdb.memtable.hit")) { return Ticker.MemtableHit; }
    if (std.mem.eql(u8, name, "rocksdb.memtable.miss")) { return Ticker.MemtableMiss; }
    if (std.mem.eql(u8, name, "rocksdb.l0.hit")) { return Ticker.GetHitL0; }
    if (std.mem.eql(u8, name, "rocksdb.l1.hit")) { return Ticker.GetHitL1; }
    if (std.mem.eql(u8, name, "rocksdb.l2andup.hit")) { return Ticker.GetHitL2AndUp; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.key.drop.new")) { return Ticker.CompactionKeyDropNewerEntry; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.key.drop.obsolete")) { return Ticker.CompactionKeyDropObsolete; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.key.drop.range_del")) { return Ticker.CompactionKeyDropRangeDel; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.key.drop.user")) { return Ticker.CompactionKeyDropUser; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.range_del.drop.obsolete")) { return Ticker.CompactionRangeDelDropObsolete; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.optimized.del.drop.obsolete")) { return Ticker.CompactionOptimizedDelDropObsolete; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.cancelled")) { return Ticker.CompactionCancelled; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.aborted")) { return Ticker.CompactionAborted; }
    if (std.mem.eql(u8, name, "rocksdb.number.keys.written")) { return Ticker.NumberKeysWritten; }
    if (std.mem.eql(u8, name, "rocksdb.number.keys.read")) { return Ticker.NumberKeysRead; }
    if (std.mem.eql(u8, name, "rocksdb.number.keys.updated")) { return Ticker.NumberKeysUpdated; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.written")) { return Ticker.BytesWritten; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.read")) { return Ticker.BytesRead; }
    if (std.mem.eql(u8, name, "rocksdb.number.db.seek")) { return Ticker.NumberDbSeek; }
    if (std.mem.eql(u8, name, "rocksdb.number.db.next")) { return Ticker.NumberDbNext; }
    if (std.mem.eql(u8, name, "rocksdb.number.db.prev")) { return Ticker.NumberDbPrev; }
    if (std.mem.eql(u8, name, "rocksdb.number.db.seek.found")) { return Ticker.NumberDbSeekFound; }
    if (std.mem.eql(u8, name, "rocksdb.number.db.next.found")) { return Ticker.NumberDbNextFound; }
    if (std.mem.eql(u8, name, "rocksdb.number.db.prev.found")) { return Ticker.NumberDbPrevFound; }
    if (std.mem.eql(u8, name, "rocksdb.db.iter.bytes.read")) { return Ticker.IterBytesRead; }
    if (std.mem.eql(u8, name, "rocksdb.number.iter.skip")) { return Ticker.NumberIterSkip; }
    if (std.mem.eql(u8, name, "rocksdb.number.reseeks.iteration")) { return Ticker.NumberOfReseeksInIteration; }
    if (std.mem.eql(u8, name, "rocksdb.num.iterator.created")) { return Ticker.NoIteratorCreated; }
    if (std.mem.eql(u8, name, "rocksdb.num.iterator.deleted")) { return Ticker.NoIteratorDeleted; }
    if (std.mem.eql(u8, name, "rocksdb.no.file.opens")) { return Ticker.NoFileOpens; }
    if (std.mem.eql(u8, name, "rocksdb.no.file.errors")) { return Ticker.NoFileErrors; }
    if (std.mem.eql(u8, name, "rocksdb.stall.micros")) { return Ticker.StallMicros; }
    if (std.mem.eql(u8, name, "rocksdb.db.mutex.wait.micros")) { return Ticker.DbMutexWaitMicros; }
    if (std.mem.eql(u8, name, "rocksdb.number.multiget.get")) { return Ticker.NumberMultigetCalls; }
    if (std.mem.eql(u8, name, "rocksdb.number.multiget.keys.read")) { return Ticker.NumberMultigetKeysRead; }
    if (std.mem.eql(u8, name, "rocksdb.number.multiget.bytes.read")) { return Ticker.NumberMultigetBytesRead; }
    if (std.mem.eql(u8, name, "rocksdb.number.multiget.keys.found")) { return Ticker.NumberMultigetKeysFound; }
    if (std.mem.eql(u8, name, "rocksdb.number.merge.failures")) { return Ticker.NumberMergeFailures; }
    if (std.mem.eql(u8, name, "rocksdb.getupdatessince.calls")) { return Ticker.GetUpdatesSinceCalls; }
    if (std.mem.eql(u8, name, "rocksdb.wal.synced")) { return Ticker.WalFileSynced; }
    if (std.mem.eql(u8, name, "rocksdb.wal.bytes")) { return Ticker.WalFileBytes; }
    if (std.mem.eql(u8, name, "rocksdb.wal.precreate.hit")) { return Ticker.WalPrecreateHit; }
    if (std.mem.eql(u8, name, "rocksdb.wal.precreate.miss")) { return Ticker.WalPrecreateMiss; }
    if (std.mem.eql(u8, name, "rocksdb.wal.precreate.waited")) { return Ticker.WalPrecreateWaited; }
    if (std.mem.eql(u8, name, "rocksdb.wal.precreate.wait.micros")) { return Ticker.WalPrecreateWaitMicros; }
    if (std.mem.eql(u8, name, "rocksdb.wal.precreate.failed")) { return Ticker.WalPrecreateFailed; }
    if (std.mem.eql(u8, name, "rocksdb.write.self")) { return Ticker.WriteDoneBySelf; }
    if (std.mem.eql(u8, name, "rocksdb.write.other")) { return Ticker.WriteDoneByOther; }
    if (std.mem.eql(u8, name, "rocksdb.write.wal")) { return Ticker.WriteWithWal; }
    if (std.mem.eql(u8, name, "rocksdb.compact.read.bytes")) { return Ticker.CompactReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.compact.write.bytes")) { return Ticker.CompactWriteBytes; }
    if (std.mem.eql(u8, name, "rocksdb.flush.write.bytes")) { return Ticker.FlushWriteBytes; }
    if (std.mem.eql(u8, name, "rocksdb.compact.read.marked.bytes")) { return Ticker.CompactReadBytesMarked; }
    if (std.mem.eql(u8, name, "rocksdb.compact.read.periodic.bytes")) { return Ticker.CompactReadBytesPeriodic; }
    if (std.mem.eql(u8, name, "rocksdb.compact.read.ttl.bytes")) { return Ticker.CompactReadBytesTtl; }
    if (std.mem.eql(u8, name, "rocksdb.compact.write.marked.bytes")) { return Ticker.CompactWriteBytesMarked; }
    if (std.mem.eql(u8, name, "rocksdb.compact.write.periodic.bytes")) { return Ticker.CompactWriteBytesPeriodic; }
    if (std.mem.eql(u8, name, "rocksdb.compact.write.ttl.bytes")) { return Ticker.CompactWriteBytesTtl; }
    if (std.mem.eql(u8, name, "rocksdb.number.direct.load.table.properties")) { return Ticker.NumberDirectLoadTableProperties; }
    if (std.mem.eql(u8, name, "rocksdb.number.superversion_acquires")) { return Ticker.NumberSuperversionAcquires; }
    if (std.mem.eql(u8, name, "rocksdb.number.superversion_releases")) { return Ticker.NumberSuperversionReleases; }
    if (std.mem.eql(u8, name, "rocksdb.number.superversion_cleanups")) { return Ticker.NumberSuperversionCleanups; }
    if (std.mem.eql(u8, name, "rocksdb.number.block.compressed")) { return Ticker.NumberBlockCompressed; }
    if (std.mem.eql(u8, name, "rocksdb.number.block.decompressed")) { return Ticker.NumberBlockDecompressed; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.compressed.from")) { return Ticker.BytesCompressedFrom; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.compressed.to")) { return Ticker.BytesCompressedTo; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.compression_bypassed")) { return Ticker.BytesCompressionBypassed; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.compression.rejected")) { return Ticker.BytesCompressionRejected; }
    if (std.mem.eql(u8, name, "rocksdb.number.block_compression_bypassed")) { return Ticker.NumberBlockCompressionBypassed; }
    if (std.mem.eql(u8, name, "rocksdb.number.block_compression_rejected")) { return Ticker.NumberBlockCompressionRejected; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.decompressed.from")) { return Ticker.BytesDecompressedFrom; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.decompressed.to")) { return Ticker.BytesDecompressedTo; }
    if (std.mem.eql(u8, name, "rocksdb.merge.operation.time.nanos")) { return Ticker.MergeOperationTotalTime; }
    if (std.mem.eql(u8, name, "rocksdb.filter.operation.time.nanos")) { return Ticker.FilterOperationTotalTime; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.total.time.cpu_micros")) { return Ticker.CompactionCpuTotalTime; }
    if (std.mem.eql(u8, name, "rocksdb.row.cache.hit")) { return Ticker.RowCacheHit; }
    if (std.mem.eql(u8, name, "rocksdb.row.cache.miss")) { return Ticker.RowCacheMiss; }
    if (std.mem.eql(u8, name, "rocksdb.read.amp.estimate.useful.bytes")) { return Ticker.ReadAmpEstimateUsefulBytes; }
    if (std.mem.eql(u8, name, "rocksdb.read.amp.total.read.bytes")) { return Ticker.ReadAmpTotalReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.number.rate_limiter.drains")) { return Ticker.NumberRateLimiterDrains; }
    if (std.mem.eql(u8, name, "rocksdb.rate.limiter.bytes.read")) { return Ticker.RateLimiterBytesRead; }
    if (std.mem.eql(u8, name, "rocksdb.rate.limiter.bytes.write")) { return Ticker.RateLimiterBytesWrite; }
    if (std.mem.eql(u8, name, "rocksdb.rate.limiter.requests.read")) { return Ticker.RateLimiterRequestsRead; }
    if (std.mem.eql(u8, name, "rocksdb.rate.limiter.requests.write")) { return Ticker.RateLimiterRequestsWrite; }
    if (std.mem.eql(u8, name, "rocksdb.rate.limiter.delayed.requests.read")) { return Ticker.RateLimiterDelayedRequestsRead; }
    if (std.mem.eql(u8, name, "rocksdb.rate.limiter.delayed.requests.write")) { return Ticker.RateLimiterDelayedRequestsWrite; }
    if (std.mem.eql(u8, name, "rocksdb.rate.limiter.total.wait.micros.read")) { return Ticker.RateLimiterTotalWaitMicrosRead; }
    if (std.mem.eql(u8, name, "rocksdb.rate.limiter.total.wait.micros.write")) { return Ticker.RateLimiterTotalWaitMicrosWrite; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.put")) { return Ticker.BlobDbNumPut; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.write")) { return Ticker.BlobDbNumWrite; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.get")) { return Ticker.BlobDbNumGet; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.multiget")) { return Ticker.BlobDbNumMultiget; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.seek")) { return Ticker.BlobDbNumSeek; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.next")) { return Ticker.BlobDbNumNext; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.prev")) { return Ticker.BlobDbNumPrev; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.keys.written")) { return Ticker.BlobDbNumKeysWritten; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.num.keys.read")) { return Ticker.BlobDbNumKeysRead; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.bytes.written")) { return Ticker.BlobDbBytesWritten; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.bytes.read")) { return Ticker.BlobDbBytesRead; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.write.inlined")) { return Ticker.BlobDbWriteInlinedDeprecated; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.write.inlined.ttl")) { return Ticker.BlobDbWriteInlinedTtlDeprecated; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.write.blob")) { return Ticker.BlobDbWriteBlob; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.write.blob.ttl")) { return Ticker.BlobDbWriteBlobTtl; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.file.bytes.written")) { return Ticker.BlobDbBlobFileBytesWritten; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.file.bytes.read")) { return Ticker.BlobDbBlobFileBytesRead; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.file.synced")) { return Ticker.BlobDbBlobFileSynced; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.index.expired.count")) { return Ticker.BlobDbBlobIndexExpiredCount; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.index.expired.size")) { return Ticker.BlobDbBlobIndexExpiredSize; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.index.evicted.count")) { return Ticker.BlobDbBlobIndexEvictedCount; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.index.evicted.size")) { return Ticker.BlobDbBlobIndexEvictedSize; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.gc.num.files")) { return Ticker.BlobDbGcNumFiles; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.gc.num.new.files")) { return Ticker.BlobDbGcNumNewFiles; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.gc.failures")) { return Ticker.BlobDbGcFailures; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.gc.num.keys.relocated")) { return Ticker.BlobDbGcNumKeysRelocated; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.gc.bytes.relocated")) { return Ticker.BlobDbGcBytesRelocated; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.fifo.num.files.evicted")) { return Ticker.BlobDbFifoNumFilesEvicted; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.fifo.num.keys.evicted")) { return Ticker.BlobDbFifoNumKeysEvicted; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.fifo.bytes.evicted")) { return Ticker.BlobDbFifoBytesEvicted; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.cache.miss")) { return Ticker.BlobDbCacheMiss; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.cache.hit")) { return Ticker.BlobDbCacheHit; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.cache.add")) { return Ticker.BlobDbCacheAdd; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.cache.add.failures")) { return Ticker.BlobDbCacheAddFailures; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.cache.bytes.read")) { return Ticker.BlobDbCacheBytesRead; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.cache.bytes.write")) { return Ticker.BlobDbCacheBytesWrite; }
    if (std.mem.eql(u8, name, "rocksdb.txn.overhead.mutex.prepare")) { return Ticker.TxnPrepareMutexOverhead; }
    if (std.mem.eql(u8, name, "rocksdb.txn.overhead.mutex.old.commit.map")) { return Ticker.TxnOldCommitMapMutexOverhead; }
    if (std.mem.eql(u8, name, "rocksdb.txn.overhead.duplicate.key")) { return Ticker.TxnDuplicateKeyOverhead; }
    if (std.mem.eql(u8, name, "rocksdb.txn.overhead.mutex.snapshot")) { return Ticker.TxnSnapshotMutexOverhead; }
    if (std.mem.eql(u8, name, "rocksdb.txn.get.tryagain")) { return Ticker.TxnGetTryAgain; }
    if (std.mem.eql(u8, name, "rocksdb.files.marked.trash")) { return Ticker.FilesMarkedTrash; }
    if (std.mem.eql(u8, name, "rocksdb.files.marked.trash.deleted")) { return Ticker.FilesDeletedFromTrashQueue; }
    if (std.mem.eql(u8, name, "rocksdb.files.deleted.immediately")) { return Ticker.FilesDeletedImmediately; }
    if (std.mem.eql(u8, name, "rocksdb.error.handler.bg.error.count")) { return Ticker.ErrorHandlerBgErrorCount; }
    if (std.mem.eql(u8, name, "rocksdb.error.handler.bg.io.error.count")) { return Ticker.ErrorHandlerBgIoErrorCount; }
    if (std.mem.eql(u8, name, "rocksdb.error.handler.bg.retryable.io.error.count")) { return Ticker.ErrorHandlerBgRetryableIoErrorCount; }
    if (std.mem.eql(u8, name, "rocksdb.error.handler.autoresume.count")) { return Ticker.ErrorHandlerAutoresumeCount; }
    if (std.mem.eql(u8, name, "rocksdb.error.handler.autoresume.retry.total.count")) { return Ticker.ErrorHandlerAutoresumeRetryTotalCount; }
    if (std.mem.eql(u8, name, "rocksdb.error.handler.autoresume.success.count")) { return Ticker.ErrorHandlerAutoresumeSuccessCount; }
    if (std.mem.eql(u8, name, "rocksdb.memtable.payload.bytes.at.flush")) { return Ticker.MemtablePayloadBytesAtFlush; }
    if (std.mem.eql(u8, name, "rocksdb.memtable.garbage.bytes.at.flush")) { return Ticker.MemtableGarbageBytesAtFlush; }
    if (std.mem.eql(u8, name, "rocksdb.verify_checksum.read.bytes")) { return Ticker.VerifyChecksumReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.backup.read.bytes")) { return Ticker.BackupReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.backup.write.bytes")) { return Ticker.BackupWriteBytes; }
    if (std.mem.eql(u8, name, "rocksdb.remote.compact.read.bytes")) { return Ticker.RemoteCompactReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.remote.compact.write.bytes")) { return Ticker.RemoteCompactWriteBytes; }
    if (std.mem.eql(u8, name, "rocksdb.remote.compact.resumed.bytes")) { return Ticker.RemoteCompactResumedBytes; }
    if (std.mem.eql(u8, name, "rocksdb.hot.file.read.bytes")) { return Ticker.HotFileReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.warm.file.read.bytes")) { return Ticker.WarmFileReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.cool.file.read.bytes")) { return Ticker.CoolFileReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.cold.file.read.bytes")) { return Ticker.ColdFileReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.ice.file.read.bytes")) { return Ticker.IceFileReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.hot.file.read.count")) { return Ticker.HotFileReadCount; }
    if (std.mem.eql(u8, name, "rocksdb.warm.file.read.count")) { return Ticker.WarmFileReadCount; }
    if (std.mem.eql(u8, name, "rocksdb.cool.file.read.count")) { return Ticker.CoolFileReadCount; }
    if (std.mem.eql(u8, name, "rocksdb.cold.file.read.count")) { return Ticker.ColdFileReadCount; }
    if (std.mem.eql(u8, name, "rocksdb.ice.file.read.count")) { return Ticker.IceFileReadCount; }
    if (std.mem.eql(u8, name, "rocksdb.last.level.read.bytes")) { return Ticker.LastLevelReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.last.level.read.count")) { return Ticker.LastLevelReadCount; }
    if (std.mem.eql(u8, name, "rocksdb.non.last.level.read.bytes")) { return Ticker.NonLastLevelReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.non.last.level.read.count")) { return Ticker.NonLastLevelReadCount; }
    if (std.mem.eql(u8, name, "rocksdb.last.level.seek.filtered")) { return Ticker.LastLevelSeekFiltered; }
    if (std.mem.eql(u8, name, "rocksdb.last.level.seek.filter.match")) { return Ticker.LastLevelSeekFilterMatch; }
    if (std.mem.eql(u8, name, "rocksdb.last.level.seek.data")) { return Ticker.LastLevelSeekData; }
    if (std.mem.eql(u8, name, "rocksdb.last.level.seek.data.useful.no.filter")) { return Ticker.LastLevelSeekDataUsefulNoFilter; }
    if (std.mem.eql(u8, name, "rocksdb.last.level.seek.data.useful.filter.match")) { return Ticker.LastLevelSeekDataUsefulFilterMatch; }
    if (std.mem.eql(u8, name, "rocksdb.non.last.level.seek.filtered")) { return Ticker.NonLastLevelSeekFiltered; }
    if (std.mem.eql(u8, name, "rocksdb.non.last.level.seek.filter.match")) { return Ticker.NonLastLevelSeekFilterMatch; }
    if (std.mem.eql(u8, name, "rocksdb.non.last.level.seek.data")) { return Ticker.NonLastLevelSeekData; }
    if (std.mem.eql(u8, name, "rocksdb.non.last.level.seek.data.useful.no.filter")) { return Ticker.NonLastLevelSeekDataUsefulNoFilter; }
    if (std.mem.eql(u8, name, "rocksdb.non.last.level.seek.data.useful.filter.match")) { return Ticker.NonLastLevelSeekDataUsefulFilterMatch; }
    if (std.mem.eql(u8, name, "rocksdb.block.checksum.compute.count")) { return Ticker.BlockChecksumComputeCount; }
    if (std.mem.eql(u8, name, "rocksdb.block.checksum.mismatch.count")) { return Ticker.BlockChecksumMismatchCount; }
    if (std.mem.eql(u8, name, "rocksdb.multiget.coroutine.count")) { return Ticker.MultigetCoroutineCount; }
    if (std.mem.eql(u8, name, "rocksdb.read.async.micros")) { return Ticker.ReadAsyncMicros; }
    if (std.mem.eql(u8, name, "rocksdb.async.read.error.count")) { return Ticker.AsyncReadErrorCount; }
    if (std.mem.eql(u8, name, "rocksdb.table.open.prefetch.tail.miss")) { return Ticker.TableOpenPrefetchTailMiss; }
    if (std.mem.eql(u8, name, "rocksdb.table.open.prefetch.tail.hit")) { return Ticker.TableOpenPrefetchTailHit; }
    if (std.mem.eql(u8, name, "rocksdb.timestamp.filter.table.checked")) { return Ticker.TimestampFilterTableChecked; }
    if (std.mem.eql(u8, name, "rocksdb.timestamp.filter.table.filtered")) { return Ticker.TimestampFilterTableFiltered; }
    if (std.mem.eql(u8, name, "rocksdb.readahead.trimmed")) { return Ticker.ReadaheadTrimmed; }
    if (std.mem.eql(u8, name, "rocksdb.fifo.max.size.compactions")) { return Ticker.FifoMaxSizeCompactions; }
    if (std.mem.eql(u8, name, "rocksdb.fifo.ttl.compactions")) { return Ticker.FifoTtlCompactions; }
    if (std.mem.eql(u8, name, "rocksdb.fifo.change_temperature.compactions")) { return Ticker.FifoChangeTemperatureCompactions; }
    if (std.mem.eql(u8, name, "rocksdb.prefetch.bytes")) { return Ticker.PrefetchBytes; }
    if (std.mem.eql(u8, name, "rocksdb.prefetch.bytes.useful")) { return Ticker.PrefetchBytesUseful; }
    if (std.mem.eql(u8, name, "rocksdb.prefetch.hits")) { return Ticker.PrefetchHits; }
    if (std.mem.eql(u8, name, "rocksdb.footer.corruption.count")) { return Ticker.SstFooterCorruptionCount; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.corruption.retry.count")) { return Ticker.FileReadCorruptionRetryCount; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.corruption.retry.success.count")) { return Ticker.FileReadCorruptionRetrySuccessCount; }
    if (std.mem.eql(u8, name, "rocksdb.number.wbwi.ingest")) { return Ticker.NumberWbwiIngest; }
    if (std.mem.eql(u8, name, "rocksdb.sst.user.defined.index.load.fail.count")) { return Ticker.SstUserDefinedIndexLoadFailCount; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.prepare.calls")) { return Ticker.MultiscanPrepareCalls; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.prepare.errors")) { return Ticker.MultiscanPrepareErrors; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.blocks.prefetched")) { return Ticker.MultiscanBlocksPrefetched; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.blocks.from.cache")) { return Ticker.MultiscanBlocksFromCache; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.prefetch.bytes")) { return Ticker.MultiscanPrefetchBytes; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.prefetch.blocks.wasted")) { return Ticker.MultiscanPrefetchBlocksWasted; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.io.requests")) { return Ticker.MultiscanIoRequests; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.io.coalesced.nonadjacent")) { return Ticker.MultiscanIoCoalescedNonadjacent; }
    if (std.mem.eql(u8, name, "rocksdb.multiscan.seek.errors")) { return Ticker.MultiscanSeekErrors; }
    if (std.mem.eql(u8, name, "rocksdb.prefetch.memory.bytes.granted")) { return Ticker.PrefetchMemoryBytesGranted; }
    if (std.mem.eql(u8, name, "rocksdb.prefetch.memory.bytes.released")) { return Ticker.PrefetchMemoryBytesReleased; }
    if (std.mem.eql(u8, name, "rocksdb.prefetch.memory.requests.blocked")) { return Ticker.PrefetchMemoryRequestsBlocked; }
    if (std.mem.eql(u8, name, "rocksdb.read.path.range.tombstones.inserted")) { return Ticker.ReadPathRangeTombstonesInserted; }
    if (std.mem.eql(u8, name, "rocksdb.read.path.range.tombstones.discarded")) { return Ticker.ReadPathRangeTombstonesDiscarded; }
    if (std.mem.eql(u8, name, "rocksdb.file.open.metadata.retrieved")) { return Ticker.FileOpenMetadataRetrieved; }
    if (std.mem.eql(u8, name, "rocksdb.file.open.metadata.passed")) { return Ticker.FileOpenMetadataPassed; }
    if (std.mem.eql(u8, name, "rocksdb.manifest.validation.failure.count")) { return Ticker.ManifestValidationFailureCount; }
    if (std.mem.eql(u8, name, "rocksdb.flush.reason.write_buffer_full")) { return Ticker.FlushReasonWriteBufferFull; }
    if (std.mem.eql(u8, name, "rocksdb.flush.reason.write_buffer_manager")) { return Ticker.FlushReasonWriteBufferManager; }
    if (std.mem.eql(u8, name, "rocksdb.flush.reason.memtable_max_range_deletions")) { return Ticker.FlushReasonMemtableMaxRangeDeletions; }
    if (std.mem.eql(u8, name, "rocksdb.atomic_flush.request.reason.write_buffer_full")) { return Ticker.AtomicFlushRequestReasonWriteBufferFull; }
    if (std.mem.eql(u8, name, "rocksdb.atomic_flush.request.reason.write_buffer_manager")) { return Ticker.AtomicFlushRequestReasonWriteBufferManager; }
    if (std.mem.eql(u8, name, "rocksdb.atomic_flush.request.reason.memtable_max_range_deletions")) { return Ticker.AtomicFlushRequestReasonMemtableMaxRangeDeletions; }
    if (std.mem.eql(u8, name, "rocksdb.atomic_flush.request.reason.other")) { return Ticker.AtomicFlushRequestReasonOther; }
    if (std.mem.eql(u8, name, "rocksdb.checkpoint.read.bytes")) { return Ticker.CheckpointReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.checkpoint.write.bytes")) { return Ticker.CheckpointWriteBytes; }
    if (std.mem.eql(u8, name, "rocksdb.file.submit.async.read.fallback")) { return Ticker.FileSubmitAsyncReadFallback; }
    return null;
}

pub enum Histogram {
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
    TableOpenPrefetchTailReadBytes,
}

pub fn histogramToString(h: Histogram): []const u8 {
    switch (h) {
        Histogram.DbGet => return "rocksdb.db.get.micros",
        Histogram.DbWrite => return "rocksdb.db.write.micros",
        Histogram.CompactionTime => return "rocksdb.compaction.times.micros",
        Histogram.CompactionCpuTime => return "rocksdb.compaction.times.cpu_micros",
        Histogram.SubcompactionSetupTime => return "rocksdb.subcompaction.setup.times.micros",
        Histogram.TableSyncMicros => return "rocksdb.table.sync.micros",
        Histogram.CompactionOutfileSyncMicros => return "rocksdb.compaction.outfile.sync.micros",
        Histogram.WalFileSyncMicros => return "rocksdb.wal.file.sync.micros",
        Histogram.ManifestFileSyncMicros => return "rocksdb.manifest.file.sync.micros",
        Histogram.TableOpenIoMicros => return "rocksdb.table.open.io.micros",
        Histogram.DbMultiget => return "rocksdb.db.multiget.micros",
        Histogram.ReadBlockCompactionMicros => return "rocksdb.read.block.compaction.micros",
        Histogram.ReadBlockGetMicros => return "rocksdb.read.block.get.micros",
        Histogram.WriteRawBlockMicros => return "rocksdb.write.raw.block.micros",
        Histogram.NumFilesInSingleCompaction => return "rocksdb.numfiles.in.singlecompaction",
        Histogram.DbSeek => return "rocksdb.db.seek.micros",
        Histogram.WriteStall => return "rocksdb.db.write.stall",
        Histogram.SstReadMicros => return "rocksdb.sst.read.micros",
        Histogram.FileReadFlushMicros => return "rocksdb.file.read.flush.micros",
        Histogram.FileReadCompactionMicros => return "rocksdb.file.read.compaction.micros",
        Histogram.FileReadDbOpenMicros => return "rocksdb.file.read.db.open.micros",
        Histogram.FileReadGetMicros => return "rocksdb.file.read.get.micros",
        Histogram.FileReadMultigetMicros => return "rocksdb.file.read.multiget.micros",
        Histogram.FileReadDbIteratorMicros => return "rocksdb.file.read.db.iterator.micros",
        Histogram.FileReadVerifyDbChecksumMicros => return "rocksdb.file.read.verify.db.checksum.micros",
        Histogram.FileReadVerifyFileChecksumsMicros => return "rocksdb.file.read.verify.file.checksums.micros",
        Histogram.SstWriteMicros => return "rocksdb.sst.write.micros",
        Histogram.FileWriteFlushMicros => return "rocksdb.file.write.flush.micros",
        Histogram.FileWriteCompactionMicros => return "rocksdb.file.write.compaction.micros",
        Histogram.FileWriteDbOpenMicros => return "rocksdb.file.write.db.open.micros",
        Histogram.NumSubcompactionsScheduled => return "rocksdb.num.subcompactions.scheduled",
        Histogram.BytesPerRead => return "rocksdb.bytes.per.read",
        Histogram.BytesPerWrite => return "rocksdb.bytes.per.write",
        Histogram.BytesPerMultiget => return "rocksdb.bytes.per.multiget",
        Histogram.CompressionTimesNanos => return "rocksdb.compression.times.nanos",
        Histogram.DecompressionTimesNanos => return "rocksdb.decompression.times.nanos",
        Histogram.ReadNumMergeOperands => return "rocksdb.read.num.merge_operands",
        Histogram.BlobDbKeySize => return "rocksdb.blobdb.key.size",
        Histogram.BlobDbValueSize => return "rocksdb.blobdb.value.size",
        Histogram.BlobDbWriteMicros => return "rocksdb.blobdb.write.micros",
        Histogram.BlobDbGetMicros => return "rocksdb.blobdb.get.micros",
        Histogram.BlobDbMultigetMicros => return "rocksdb.blobdb.multiget.micros",
        Histogram.BlobDbSeekMicros => return "rocksdb.blobdb.seek.micros",
        Histogram.BlobDbNextMicros => return "rocksdb.blobdb.next.micros",
        Histogram.BlobDbPrevMicros => return "rocksdb.blobdb.prev.micros",
        Histogram.BlobDbBlobFileWriteMicros => return "rocksdb.blobdb.blob.file.write.micros",
        Histogram.BlobDbBlobFileReadMicros => return "rocksdb.blobdb.blob.file.read.micros",
        Histogram.BlobDbBlobFileSyncMicros => return "rocksdb.blobdb.blob.file.sync.micros",
        Histogram.BlobDbCompressionMicros => return "rocksdb.blobdb.compression.micros",
        Histogram.BlobDbDecompressionMicros => return "rocksdb.blobdb.decompression.micros",
        Histogram.FlushTime => return "rocksdb.db.flush.micros",
        Histogram.SstBatchSize => return "rocksdb.sst.batch.size",
        Histogram.MultigetIoBatchSize => return "rocksdb.multiget.io.batch.size",
        Histogram.NumIndexAndFilterBlocksReadPerLevel => return "rocksdb.num.index.and.filter.blocks.read.per.level",
        Histogram.NumSstReadPerLevel => return "rocksdb.num.sst.read.per.level",
        Histogram.NumLevelReadPerMultiget => return "rocksdb.num.level.read.per.multiget",
        Histogram.ErrorHandlerAutoresumeRetryCount => return "rocksdb.error.handler.autoresume.retry.count",
        Histogram.AsyncReadBytes => return "rocksdb.async.read.bytes",
        Histogram.PollWaitMicros => return "rocksdb.poll.wait.micros",
        Histogram.PrefetchedBytesDiscarded => return "rocksdb.prefetched.bytes.discarded",
        Histogram.AsyncPrefetchAbortMicros => return "rocksdb.async.prefetch.abort.micros",
        Histogram.TableOpenPrefetchTailReadBytes => return "rocksdb.table.open.prefetch.tail.read.bytes",
    }
}

pub fn histogramToIndex(h: Histogram): usize {
    switch (h) {
        Histogram.DbGet => return 0,
        Histogram.DbWrite => return 1,
        Histogram.CompactionTime => return 2,
        Histogram.CompactionCpuTime => return 3,
        Histogram.SubcompactionSetupTime => return 4,
        Histogram.TableSyncMicros => return 5,
        Histogram.CompactionOutfileSyncMicros => return 6,
        Histogram.WalFileSyncMicros => return 7,
        Histogram.ManifestFileSyncMicros => return 8,
        Histogram.TableOpenIoMicros => return 9,
        Histogram.DbMultiget => return 10,
        Histogram.ReadBlockCompactionMicros => return 11,
        Histogram.ReadBlockGetMicros => return 12,
        Histogram.WriteRawBlockMicros => return 13,
        Histogram.NumFilesInSingleCompaction => return 14,
        Histogram.DbSeek => return 15,
        Histogram.WriteStall => return 16,
        Histogram.SstReadMicros => return 17,
        Histogram.FileReadFlushMicros => return 18,
        Histogram.FileReadCompactionMicros => return 19,
        Histogram.FileReadDbOpenMicros => return 20,
        Histogram.FileReadGetMicros => return 21,
        Histogram.FileReadMultigetMicros => return 22,
        Histogram.FileReadDbIteratorMicros => return 23,
        Histogram.FileReadVerifyDbChecksumMicros => return 24,
        Histogram.FileReadVerifyFileChecksumsMicros => return 25,
        Histogram.SstWriteMicros => return 26,
        Histogram.FileWriteFlushMicros => return 27,
        Histogram.FileWriteCompactionMicros => return 28,
        Histogram.FileWriteDbOpenMicros => return 29,
        Histogram.NumSubcompactionsScheduled => return 30,
        Histogram.BytesPerRead => return 31,
        Histogram.BytesPerWrite => return 32,
        Histogram.BytesPerMultiget => return 33,
        Histogram.CompressionTimesNanos => return 34,
        Histogram.DecompressionTimesNanos => return 35,
        Histogram.ReadNumMergeOperands => return 36,
        Histogram.BlobDbKeySize => return 37,
        Histogram.BlobDbValueSize => return 38,
        Histogram.BlobDbWriteMicros => return 39,
        Histogram.BlobDbGetMicros => return 40,
        Histogram.BlobDbMultigetMicros => return 41,
        Histogram.BlobDbSeekMicros => return 42,
        Histogram.BlobDbNextMicros => return 43,
        Histogram.BlobDbPrevMicros => return 44,
        Histogram.BlobDbBlobFileWriteMicros => return 45,
        Histogram.BlobDbBlobFileReadMicros => return 46,
        Histogram.BlobDbBlobFileSyncMicros => return 47,
        Histogram.BlobDbCompressionMicros => return 48,
        Histogram.BlobDbDecompressionMicros => return 49,
        Histogram.FlushTime => return 50,
        Histogram.SstBatchSize => return 51,
        Histogram.MultigetIoBatchSize => return 52,
        Histogram.NumIndexAndFilterBlocksReadPerLevel => return 53,
        Histogram.NumSstReadPerLevel => return 54,
        Histogram.NumLevelReadPerMultiget => return 55,
        Histogram.ErrorHandlerAutoresumeRetryCount => return 56,
        Histogram.AsyncReadBytes => return 57,
        Histogram.PollWaitMicros => return 58,
        Histogram.PrefetchedBytesDiscarded => return 59,
        Histogram.AsyncPrefetchAbortMicros => return 60,
        Histogram.TableOpenPrefetchTailReadBytes => return 61,
    }
}

pub fn histogramFromName(name: []const u8): (Histogram)? {
    if (std.mem.eql(u8, name, "rocksdb.db.get.micros")) { return Histogram.DbGet; }
    if (std.mem.eql(u8, name, "rocksdb.db.write.micros")) { return Histogram.DbWrite; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.times.micros")) { return Histogram.CompactionTime; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.times.cpu_micros")) { return Histogram.CompactionCpuTime; }
    if (std.mem.eql(u8, name, "rocksdb.subcompaction.setup.times.micros")) { return Histogram.SubcompactionSetupTime; }
    if (std.mem.eql(u8, name, "rocksdb.table.sync.micros")) { return Histogram.TableSyncMicros; }
    if (std.mem.eql(u8, name, "rocksdb.compaction.outfile.sync.micros")) { return Histogram.CompactionOutfileSyncMicros; }
    if (std.mem.eql(u8, name, "rocksdb.wal.file.sync.micros")) { return Histogram.WalFileSyncMicros; }
    if (std.mem.eql(u8, name, "rocksdb.manifest.file.sync.micros")) { return Histogram.ManifestFileSyncMicros; }
    if (std.mem.eql(u8, name, "rocksdb.table.open.io.micros")) { return Histogram.TableOpenIoMicros; }
    if (std.mem.eql(u8, name, "rocksdb.db.multiget.micros")) { return Histogram.DbMultiget; }
    if (std.mem.eql(u8, name, "rocksdb.read.block.compaction.micros")) { return Histogram.ReadBlockCompactionMicros; }
    if (std.mem.eql(u8, name, "rocksdb.read.block.get.micros")) { return Histogram.ReadBlockGetMicros; }
    if (std.mem.eql(u8, name, "rocksdb.write.raw.block.micros")) { return Histogram.WriteRawBlockMicros; }
    if (std.mem.eql(u8, name, "rocksdb.numfiles.in.singlecompaction")) { return Histogram.NumFilesInSingleCompaction; }
    if (std.mem.eql(u8, name, "rocksdb.db.seek.micros")) { return Histogram.DbSeek; }
    if (std.mem.eql(u8, name, "rocksdb.db.write.stall")) { return Histogram.WriteStall; }
    if (std.mem.eql(u8, name, "rocksdb.sst.read.micros")) { return Histogram.SstReadMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.flush.micros")) { return Histogram.FileReadFlushMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.compaction.micros")) { return Histogram.FileReadCompactionMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.db.open.micros")) { return Histogram.FileReadDbOpenMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.get.micros")) { return Histogram.FileReadGetMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.multiget.micros")) { return Histogram.FileReadMultigetMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.db.iterator.micros")) { return Histogram.FileReadDbIteratorMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.verify.db.checksum.micros")) { return Histogram.FileReadVerifyDbChecksumMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.read.verify.file.checksums.micros")) { return Histogram.FileReadVerifyFileChecksumsMicros; }
    if (std.mem.eql(u8, name, "rocksdb.sst.write.micros")) { return Histogram.SstWriteMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.write.flush.micros")) { return Histogram.FileWriteFlushMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.write.compaction.micros")) { return Histogram.FileWriteCompactionMicros; }
    if (std.mem.eql(u8, name, "rocksdb.file.write.db.open.micros")) { return Histogram.FileWriteDbOpenMicros; }
    if (std.mem.eql(u8, name, "rocksdb.num.subcompactions.scheduled")) { return Histogram.NumSubcompactionsScheduled; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.per.read")) { return Histogram.BytesPerRead; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.per.write")) { return Histogram.BytesPerWrite; }
    if (std.mem.eql(u8, name, "rocksdb.bytes.per.multiget")) { return Histogram.BytesPerMultiget; }
    if (std.mem.eql(u8, name, "rocksdb.compression.times.nanos")) { return Histogram.CompressionTimesNanos; }
    if (std.mem.eql(u8, name, "rocksdb.decompression.times.nanos")) { return Histogram.DecompressionTimesNanos; }
    if (std.mem.eql(u8, name, "rocksdb.read.num.merge_operands")) { return Histogram.ReadNumMergeOperands; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.key.size")) { return Histogram.BlobDbKeySize; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.value.size")) { return Histogram.BlobDbValueSize; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.write.micros")) { return Histogram.BlobDbWriteMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.get.micros")) { return Histogram.BlobDbGetMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.multiget.micros")) { return Histogram.BlobDbMultigetMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.seek.micros")) { return Histogram.BlobDbSeekMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.next.micros")) { return Histogram.BlobDbNextMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.prev.micros")) { return Histogram.BlobDbPrevMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.file.write.micros")) { return Histogram.BlobDbBlobFileWriteMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.file.read.micros")) { return Histogram.BlobDbBlobFileReadMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.blob.file.sync.micros")) { return Histogram.BlobDbBlobFileSyncMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.compression.micros")) { return Histogram.BlobDbCompressionMicros; }
    if (std.mem.eql(u8, name, "rocksdb.blobdb.decompression.micros")) { return Histogram.BlobDbDecompressionMicros; }
    if (std.mem.eql(u8, name, "rocksdb.db.flush.micros")) { return Histogram.FlushTime; }
    if (std.mem.eql(u8, name, "rocksdb.sst.batch.size")) { return Histogram.SstBatchSize; }
    if (std.mem.eql(u8, name, "rocksdb.multiget.io.batch.size")) { return Histogram.MultigetIoBatchSize; }
    if (std.mem.eql(u8, name, "rocksdb.num.index.and.filter.blocks.read.per.level")) { return Histogram.NumIndexAndFilterBlocksReadPerLevel; }
    if (std.mem.eql(u8, name, "rocksdb.num.sst.read.per.level")) { return Histogram.NumSstReadPerLevel; }
    if (std.mem.eql(u8, name, "rocksdb.num.level.read.per.multiget")) { return Histogram.NumLevelReadPerMultiget; }
    if (std.mem.eql(u8, name, "rocksdb.error.handler.autoresume.retry.count")) { return Histogram.ErrorHandlerAutoresumeRetryCount; }
    if (std.mem.eql(u8, name, "rocksdb.async.read.bytes")) { return Histogram.AsyncReadBytes; }
    if (std.mem.eql(u8, name, "rocksdb.poll.wait.micros")) { return Histogram.PollWaitMicros; }
    if (std.mem.eql(u8, name, "rocksdb.prefetched.bytes.discarded")) { return Histogram.PrefetchedBytesDiscarded; }
    if (std.mem.eql(u8, name, "rocksdb.async.prefetch.abort.micros")) { return Histogram.AsyncPrefetchAbortMicros; }
    if (std.mem.eql(u8, name, "rocksdb.table.open.prefetch.tail.read.bytes")) { return Histogram.TableOpenPrefetchTailReadBytes; }
    return null;
}

pub struct HistogramData {
    pub median_val: f64;
    pub p95_val: f64;
    pub p99_val: f64;
    pub average_val: f64;
    pub std_dev_val: f64;
    pub max_val: f64;
    pub count_val: u64;
    pub sum_val: u64;
    pub min_val: f64;

    pub static fn init(): HistogramData {
        return std.mem.zeroes(HistogramData);
    }

    pub fn record(*_, sample: u64) {
        let f = @as(f64, @floatFromInt(sample));
        if (_.count_val == 0) {
            _.min_val = f;
            _.max_val = f;
            _.median_val = f;
            _.p95_val = f;
            _.p99_val = f;
        } else {
            if (f < _.min_val) { _.min_val = f; }
            if (f > _.max_val) { _.max_val = f; }
            if (f > _.p99_val) { _.p99_val = f; }
            if (f > _.p95_val) { _.p95_val = (_.p95_val * 0.95) + (f * 0.05); }
            _.median_val = (_.median_val + f) * 0.5;
        }
        _.count_val += 1;
        _.sum_val += sample;
        _.average_val = @as(f64, @floatFromInt(_.sum_val)) / @as(f64, @floatFromInt(_.count_val));
    }

    pub fn median(): f64 { return _.median_val; }
    pub fn p95(): f64 { return _.p95_val; }
    pub fn p99(): f64 { return _.p99_val; }
    pub fn average(): f64 { return _.average_val; }
    pub fn stdDev(): f64 { return _.std_dev_val; }
    pub fn max(): f64 { return _.max_val; }
    pub fn count(): u64 { return _.count_val; }
    pub fn sum(): u64 { return _.sum_val; }
    pub fn min(): f64 { return _.min_val; }
}

pub struct Statistics {
    pub level: StatsLevel;
    pub tickers: [TICKER_COUNT]u64;
    pub histograms: [HISTOGRAM_COUNT]HistogramData;

    pub static fn init(): Statistics {
        let s = std.mem.zeroes(Statistics);
        s.level = StatsLevel.All;
        return s;
    }

    pub fn setStatsLevel(*_, lvl: StatsLevel) { _.level = lvl; }
    pub fn getStatsLevel(): StatsLevel { return _.level; }

    pub fn recordTicker(*_, t: Ticker, delta: u64) {
        if (_.level == StatsLevel.DisableAll) { return; }
        let idx = tickerToIndex(t);
        _.tickers[idx] += delta;
    }

    pub fn getTickerCount(t: Ticker): u64 {
        return _.tickers[tickerToIndex(t)];
    }

    pub fn getAndResetTickerCount(*_, t: Ticker): u64 {
        let idx = tickerToIndex(t);
        let old = _.tickers[idx];
        _.tickers[idx] = 0;
        return old;
    }

    pub fn recordHistogram(*_, h: Histogram, sample: u64) {
        if (_.level == StatsLevel.DisableAll || _.level == StatsLevel.ExceptHistogramOrTimers) { return; }
        let idx = histogramToIndex(h);
        _.histograms[idx].record(sample);
    }

    pub fn getHistogramData(h: Histogram): HistogramData {
        return _.histograms[histogramToIndex(h)];
    }

    pub fn reset(*_) {
        _.tickers = std.mem.zeroes([TICKER_COUNT]u64);
        _.histograms = std.mem.zeroes([HISTOGRAM_COUNT]HistogramData);
    }
}
