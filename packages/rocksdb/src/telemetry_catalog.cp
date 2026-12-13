// packages/rocksdb/src/telemetry_catalog.cp — Complete RocksDB Ticker, Histogram & Property Metadata Catalog

const std = @import("std");
import { Ticker, Histogram } from "./statistics.cp";

pub enum MetricUnit {
    Count,
    Bytes,
    Microseconds,
    Nanoseconds,
    Ratio,
}

pub struct TickerMeta {
    pub ticker: Ticker;
    pub key: []const u8;
    pub unit: MetricUnit;
    pub subsystem: []const u8;
}

pub struct HistogramMeta {
    pub histogram: Histogram;
    pub key: []const u8;
    pub unit: MetricUnit;
    pub subsystem: []const u8;
}

pub struct PropertyMeta {
    pub key: []const u8;
    pub is_integer: bool;
    pub description: []const u8;
}

// Ticker BlockCacheMiss: rocksdb.block.cache.miss (block_cache)
pub fn tickerMetaBlockCacheMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheMiss, key: "rocksdb.block.cache.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheHit: rocksdb.block.cache.hit (block_cache)
pub fn tickerMetaBlockCacheHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheHit, key: "rocksdb.block.cache.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheAdd: rocksdb.block.cache.add (block_cache)
pub fn tickerMetaBlockCacheAdd(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheAdd, key: "rocksdb.block.cache.add", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheAddFailures: rocksdb.block.cache.add.failures (block_cache)
pub fn tickerMetaBlockCacheAddFailures(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheAddFailures, key: "rocksdb.block.cache.add.failures", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheIndexMiss: rocksdb.block.cache.index.miss (block_cache)
pub fn tickerMetaBlockCacheIndexMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheIndexMiss, key: "rocksdb.block.cache.index.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheIndexHit: rocksdb.block.cache.index.hit (block_cache)
pub fn tickerMetaBlockCacheIndexHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheIndexHit, key: "rocksdb.block.cache.index.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheIndexAdd: rocksdb.block.cache.index.add (block_cache)
pub fn tickerMetaBlockCacheIndexAdd(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheIndexAdd, key: "rocksdb.block.cache.index.add", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheIndexBytesInsert: rocksdb.block.cache.index.bytes.insert (block_cache)
pub fn tickerMetaBlockCacheIndexBytesInsert(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheIndexBytesInsert, key: "rocksdb.block.cache.index.bytes.insert", unit: MetricUnit.Bytes, subsystem: "block_cache" };
}

// Ticker BlockCacheFilterMiss: rocksdb.block.cache.filter.miss (block_cache)
pub fn tickerMetaBlockCacheFilterMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheFilterMiss, key: "rocksdb.block.cache.filter.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheFilterHit: rocksdb.block.cache.filter.hit (block_cache)
pub fn tickerMetaBlockCacheFilterHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheFilterHit, key: "rocksdb.block.cache.filter.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheFilterAdd: rocksdb.block.cache.filter.add (block_cache)
pub fn tickerMetaBlockCacheFilterAdd(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheFilterAdd, key: "rocksdb.block.cache.filter.add", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheFilterBytesInsert: rocksdb.block.cache.filter.bytes.insert (block_cache)
pub fn tickerMetaBlockCacheFilterBytesInsert(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheFilterBytesInsert, key: "rocksdb.block.cache.filter.bytes.insert", unit: MetricUnit.Bytes, subsystem: "block_cache" };
}

// Ticker BlockCacheDataMiss: rocksdb.block.cache.data.miss (block_cache)
pub fn tickerMetaBlockCacheDataMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheDataMiss, key: "rocksdb.block.cache.data.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheDataHit: rocksdb.block.cache.data.hit (block_cache)
pub fn tickerMetaBlockCacheDataHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheDataHit, key: "rocksdb.block.cache.data.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheDataAdd: rocksdb.block.cache.data.add (block_cache)
pub fn tickerMetaBlockCacheDataAdd(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheDataAdd, key: "rocksdb.block.cache.data.add", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheDataBytesInsert: rocksdb.block.cache.data.bytes.insert (block_cache)
pub fn tickerMetaBlockCacheDataBytesInsert(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheDataBytesInsert, key: "rocksdb.block.cache.data.bytes.insert", unit: MetricUnit.Bytes, subsystem: "block_cache" };
}

// Ticker BlockCacheBytesRead: rocksdb.block.cache.bytes.read (block_cache)
pub fn tickerMetaBlockCacheBytesRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheBytesRead, key: "rocksdb.block.cache.bytes.read", unit: MetricUnit.Bytes, subsystem: "block_cache" };
}

// Ticker BlockCacheBytesWrite: rocksdb.block.cache.bytes.write (block_cache)
pub fn tickerMetaBlockCacheBytesWrite(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheBytesWrite, key: "rocksdb.block.cache.bytes.write", unit: MetricUnit.Bytes, subsystem: "block_cache" };
}

// Ticker BlockCacheCompressionDictMiss: rocksdb.block.cache.compression.dict.miss (block_cache)
pub fn tickerMetaBlockCacheCompressionDictMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheCompressionDictMiss, key: "rocksdb.block.cache.compression.dict.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheCompressionDictHit: rocksdb.block.cache.compression.dict.hit (block_cache)
pub fn tickerMetaBlockCacheCompressionDictHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheCompressionDictHit, key: "rocksdb.block.cache.compression.dict.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheCompressionDictAdd: rocksdb.block.cache.compression.dict.add (block_cache)
pub fn tickerMetaBlockCacheCompressionDictAdd(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheCompressionDictAdd, key: "rocksdb.block.cache.compression.dict.add", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheCompressionDictBytesInsert: rocksdb.block.cache.compression.dict.bytes.insert (block_cache)
pub fn tickerMetaBlockCacheCompressionDictBytesInsert(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheCompressionDictBytesInsert, key: "rocksdb.block.cache.compression.dict.bytes.insert", unit: MetricUnit.Bytes, subsystem: "block_cache" };
}

// Ticker BlockCacheAddRedundant: rocksdb.block.cache.add.redundant (block_cache)
pub fn tickerMetaBlockCacheAddRedundant(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheAddRedundant, key: "rocksdb.block.cache.add.redundant", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheIndexAddRedundant: rocksdb.block.cache.index.add.redundant (block_cache)
pub fn tickerMetaBlockCacheIndexAddRedundant(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheIndexAddRedundant, key: "rocksdb.block.cache.index.add.redundant", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheFilterAddRedundant: rocksdb.block.cache.filter.add.redundant (block_cache)
pub fn tickerMetaBlockCacheFilterAddRedundant(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheFilterAddRedundant, key: "rocksdb.block.cache.filter.add.redundant", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheDataAddRedundant: rocksdb.block.cache.data.add.redundant (block_cache)
pub fn tickerMetaBlockCacheDataAddRedundant(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheDataAddRedundant, key: "rocksdb.block.cache.data.add.redundant", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlockCacheCompressionDictAddRedundant: rocksdb.block.cache.compression.dict.add.redundant (block_cache)
pub fn tickerMetaBlockCacheCompressionDictAddRedundant(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockCacheCompressionDictAddRedundant, key: "rocksdb.block.cache.compression.dict.add.redundant", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker SecondaryCacheHits: rocksdb.secondary.cache.hits (block_cache)
pub fn tickerMetaSecondaryCacheHits(): TickerMeta {
    return TickerMeta { ticker: Ticker.SecondaryCacheHits, key: "rocksdb.secondary.cache.hits", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker SecondaryCacheFilterHits: rocksdb.secondary.cache.filter.hits (block_cache)
pub fn tickerMetaSecondaryCacheFilterHits(): TickerMeta {
    return TickerMeta { ticker: Ticker.SecondaryCacheFilterHits, key: "rocksdb.secondary.cache.filter.hits", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker SecondaryCacheIndexHits: rocksdb.secondary.cache.index.hits (block_cache)
pub fn tickerMetaSecondaryCacheIndexHits(): TickerMeta {
    return TickerMeta { ticker: Ticker.SecondaryCacheIndexHits, key: "rocksdb.secondary.cache.index.hits", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker SecondaryCacheDataHits: rocksdb.secondary.cache.data.hits (block_cache)
pub fn tickerMetaSecondaryCacheDataHits(): TickerMeta {
    return TickerMeta { ticker: Ticker.SecondaryCacheDataHits, key: "rocksdb.secondary.cache.data.hits", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker CompressedSecondaryCacheDummyHits: rocksdb.compressed.secondary.cache.dummy.hits (block_cache)
pub fn tickerMetaCompressedSecondaryCacheDummyHits(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompressedSecondaryCacheDummyHits, key: "rocksdb.compressed.secondary.cache.dummy.hits", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker CompressedSecondaryCacheHits: rocksdb.compressed.secondary.cache.hits (block_cache)
pub fn tickerMetaCompressedSecondaryCacheHits(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompressedSecondaryCacheHits, key: "rocksdb.compressed.secondary.cache.hits", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker CompressedSecondaryCachePromotions: rocksdb.compressed.secondary.cache.promotions (block_cache)
pub fn tickerMetaCompressedSecondaryCachePromotions(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompressedSecondaryCachePromotions, key: "rocksdb.compressed.secondary.cache.promotions", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker CompressedSecondaryCachePromotionSkips: rocksdb.compressed.secondary.cache.promotion.skips (block_cache)
pub fn tickerMetaCompressedSecondaryCachePromotionSkips(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompressedSecondaryCachePromotionSkips, key: "rocksdb.compressed.secondary.cache.promotion.skips", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BloomFilterUseful: rocksdb.bloom.filter.useful (filter)
pub fn tickerMetaBloomFilterUseful(): TickerMeta {
    return TickerMeta { ticker: Ticker.BloomFilterUseful, key: "rocksdb.bloom.filter.useful", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker BloomFilterFullPositive: rocksdb.bloom.filter.full.positive (filter)
pub fn tickerMetaBloomFilterFullPositive(): TickerMeta {
    return TickerMeta { ticker: Ticker.BloomFilterFullPositive, key: "rocksdb.bloom.filter.full.positive", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker BloomFilterFullTruePositive: rocksdb.bloom.filter.full.true.positive (filter)
pub fn tickerMetaBloomFilterFullTruePositive(): TickerMeta {
    return TickerMeta { ticker: Ticker.BloomFilterFullTruePositive, key: "rocksdb.bloom.filter.full.true.positive", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker BloomFilterPrefixChecked: rocksdb.bloom.filter.prefix.checked (filter)
pub fn tickerMetaBloomFilterPrefixChecked(): TickerMeta {
    return TickerMeta { ticker: Ticker.BloomFilterPrefixChecked, key: "rocksdb.bloom.filter.prefix.checked", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker BloomFilterPrefixUseful: rocksdb.bloom.filter.prefix.useful (filter)
pub fn tickerMetaBloomFilterPrefixUseful(): TickerMeta {
    return TickerMeta { ticker: Ticker.BloomFilterPrefixUseful, key: "rocksdb.bloom.filter.prefix.useful", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker BloomFilterPrefixTruePositive: rocksdb.bloom.filter.prefix.true.positive (filter)
pub fn tickerMetaBloomFilterPrefixTruePositive(): TickerMeta {
    return TickerMeta { ticker: Ticker.BloomFilterPrefixTruePositive, key: "rocksdb.bloom.filter.prefix.true.positive", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker PersistentCacheHit: rocksdb.persistent.cache.hit (block_cache)
pub fn tickerMetaPersistentCacheHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.PersistentCacheHit, key: "rocksdb.persistent.cache.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker PersistentCacheMiss: rocksdb.persistent.cache.miss (block_cache)
pub fn tickerMetaPersistentCacheMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.PersistentCacheMiss, key: "rocksdb.persistent.cache.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker SimBlockCacheHit: rocksdb.sim.block.cache.hit (block_cache)
pub fn tickerMetaSimBlockCacheHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.SimBlockCacheHit, key: "rocksdb.sim.block.cache.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker SimBlockCacheMiss: rocksdb.sim.block.cache.miss (block_cache)
pub fn tickerMetaSimBlockCacheMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.SimBlockCacheMiss, key: "rocksdb.sim.block.cache.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker MemtableHit: rocksdb.memtable.hit (memtable)
pub fn tickerMetaMemtableHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.MemtableHit, key: "rocksdb.memtable.hit", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker MemtableMiss: rocksdb.memtable.miss (memtable)
pub fn tickerMetaMemtableMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.MemtableMiss, key: "rocksdb.memtable.miss", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker GetHitL0: rocksdb.l0.hit (core)
pub fn tickerMetaGetHitL0(): TickerMeta {
    return TickerMeta { ticker: Ticker.GetHitL0, key: "rocksdb.l0.hit", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker GetHitL1: rocksdb.l1.hit (core)
pub fn tickerMetaGetHitL1(): TickerMeta {
    return TickerMeta { ticker: Ticker.GetHitL1, key: "rocksdb.l1.hit", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker GetHitL2AndUp: rocksdb.l2andup.hit (core)
pub fn tickerMetaGetHitL2AndUp(): TickerMeta {
    return TickerMeta { ticker: Ticker.GetHitL2AndUp, key: "rocksdb.l2andup.hit", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker CompactionKeyDropNewerEntry: rocksdb.compaction.key.drop.new (compaction)
pub fn tickerMetaCompactionKeyDropNewerEntry(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionKeyDropNewerEntry, key: "rocksdb.compaction.key.drop.new", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker CompactionKeyDropObsolete: rocksdb.compaction.key.drop.obsolete (compaction)
pub fn tickerMetaCompactionKeyDropObsolete(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionKeyDropObsolete, key: "rocksdb.compaction.key.drop.obsolete", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker CompactionKeyDropRangeDel: rocksdb.compaction.key.drop.range_del (compaction)
pub fn tickerMetaCompactionKeyDropRangeDel(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionKeyDropRangeDel, key: "rocksdb.compaction.key.drop.range_del", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker CompactionKeyDropUser: rocksdb.compaction.key.drop.user (compaction)
pub fn tickerMetaCompactionKeyDropUser(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionKeyDropUser, key: "rocksdb.compaction.key.drop.user", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker CompactionRangeDelDropObsolete: rocksdb.compaction.range_del.drop.obsolete (compaction)
pub fn tickerMetaCompactionRangeDelDropObsolete(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionRangeDelDropObsolete, key: "rocksdb.compaction.range_del.drop.obsolete", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker CompactionOptimizedDelDropObsolete: rocksdb.compaction.optimized.del.drop.obsolete (compaction)
pub fn tickerMetaCompactionOptimizedDelDropObsolete(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionOptimizedDelDropObsolete, key: "rocksdb.compaction.optimized.del.drop.obsolete", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker CompactionCancelled: rocksdb.compaction.cancelled (compaction)
pub fn tickerMetaCompactionCancelled(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionCancelled, key: "rocksdb.compaction.cancelled", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker CompactionAborted: rocksdb.compaction.aborted (compaction)
pub fn tickerMetaCompactionAborted(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionAborted, key: "rocksdb.compaction.aborted", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker NumberKeysWritten: rocksdb.number.keys.written (core)
pub fn tickerMetaNumberKeysWritten(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberKeysWritten, key: "rocksdb.number.keys.written", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberKeysRead: rocksdb.number.keys.read (core)
pub fn tickerMetaNumberKeysRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberKeysRead, key: "rocksdb.number.keys.read", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberKeysUpdated: rocksdb.number.keys.updated (core)
pub fn tickerMetaNumberKeysUpdated(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberKeysUpdated, key: "rocksdb.number.keys.updated", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker BytesWritten: rocksdb.bytes.written (core)
pub fn tickerMetaBytesWritten(): TickerMeta {
    return TickerMeta { ticker: Ticker.BytesWritten, key: "rocksdb.bytes.written", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker BytesRead: rocksdb.bytes.read (core)
pub fn tickerMetaBytesRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.BytesRead, key: "rocksdb.bytes.read", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker NumberDbSeek: rocksdb.number.db.seek (core)
pub fn tickerMetaNumberDbSeek(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberDbSeek, key: "rocksdb.number.db.seek", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberDbNext: rocksdb.number.db.next (core)
pub fn tickerMetaNumberDbNext(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberDbNext, key: "rocksdb.number.db.next", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberDbPrev: rocksdb.number.db.prev (core)
pub fn tickerMetaNumberDbPrev(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberDbPrev, key: "rocksdb.number.db.prev", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberDbSeekFound: rocksdb.number.db.seek.found (core)
pub fn tickerMetaNumberDbSeekFound(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberDbSeekFound, key: "rocksdb.number.db.seek.found", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberDbNextFound: rocksdb.number.db.next.found (core)
pub fn tickerMetaNumberDbNextFound(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberDbNextFound, key: "rocksdb.number.db.next.found", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberDbPrevFound: rocksdb.number.db.prev.found (core)
pub fn tickerMetaNumberDbPrevFound(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberDbPrevFound, key: "rocksdb.number.db.prev.found", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker IterBytesRead: rocksdb.db.iter.bytes.read (iterator)
pub fn tickerMetaIterBytesRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.IterBytesRead, key: "rocksdb.db.iter.bytes.read", unit: MetricUnit.Bytes, subsystem: "iterator" };
}

// Ticker NumberIterSkip: rocksdb.number.iter.skip (iterator)
pub fn tickerMetaNumberIterSkip(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberIterSkip, key: "rocksdb.number.iter.skip", unit: MetricUnit.Count, subsystem: "iterator" };
}

// Ticker NumberOfReseeksInIteration: rocksdb.number.reseeks.iteration (iterator)
pub fn tickerMetaNumberOfReseeksInIteration(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberOfReseeksInIteration, key: "rocksdb.number.reseeks.iteration", unit: MetricUnit.Ratio, subsystem: "iterator" };
}

// Ticker NoIteratorCreated: rocksdb.num.iterator.created (iterator)
pub fn tickerMetaNoIteratorCreated(): TickerMeta {
    return TickerMeta { ticker: Ticker.NoIteratorCreated, key: "rocksdb.num.iterator.created", unit: MetricUnit.Count, subsystem: "iterator" };
}

// Ticker NoIteratorDeleted: rocksdb.num.iterator.deleted (iterator)
pub fn tickerMetaNoIteratorDeleted(): TickerMeta {
    return TickerMeta { ticker: Ticker.NoIteratorDeleted, key: "rocksdb.num.iterator.deleted", unit: MetricUnit.Count, subsystem: "iterator" };
}

// Ticker NoFileOpens: rocksdb.no.file.opens (sst)
pub fn tickerMetaNoFileOpens(): TickerMeta {
    return TickerMeta { ticker: Ticker.NoFileOpens, key: "rocksdb.no.file.opens", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker NoFileErrors: rocksdb.no.file.errors (sst)
pub fn tickerMetaNoFileErrors(): TickerMeta {
    return TickerMeta { ticker: Ticker.NoFileErrors, key: "rocksdb.no.file.errors", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker StallMicros: rocksdb.stall.micros (core)
pub fn tickerMetaStallMicros(): TickerMeta {
    return TickerMeta { ticker: Ticker.StallMicros, key: "rocksdb.stall.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Ticker DbMutexWaitMicros: rocksdb.db.mutex.wait.micros (core)
pub fn tickerMetaDbMutexWaitMicros(): TickerMeta {
    return TickerMeta { ticker: Ticker.DbMutexWaitMicros, key: "rocksdb.db.mutex.wait.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Ticker NumberMultigetCalls: rocksdb.number.multiget.get (core)
pub fn tickerMetaNumberMultigetCalls(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberMultigetCalls, key: "rocksdb.number.multiget.get", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberMultigetKeysRead: rocksdb.number.multiget.keys.read (core)
pub fn tickerMetaNumberMultigetKeysRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberMultigetKeysRead, key: "rocksdb.number.multiget.keys.read", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberMultigetBytesRead: rocksdb.number.multiget.bytes.read (core)
pub fn tickerMetaNumberMultigetBytesRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberMultigetBytesRead, key: "rocksdb.number.multiget.bytes.read", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker NumberMultigetKeysFound: rocksdb.number.multiget.keys.found (core)
pub fn tickerMetaNumberMultigetKeysFound(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberMultigetKeysFound, key: "rocksdb.number.multiget.keys.found", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberMergeFailures: rocksdb.number.merge.failures (core)
pub fn tickerMetaNumberMergeFailures(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberMergeFailures, key: "rocksdb.number.merge.failures", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker GetUpdatesSinceCalls: rocksdb.getupdatessince.calls (core)
pub fn tickerMetaGetUpdatesSinceCalls(): TickerMeta {
    return TickerMeta { ticker: Ticker.GetUpdatesSinceCalls, key: "rocksdb.getupdatessince.calls", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker WalFileSynced: rocksdb.wal.synced (wal)
pub fn tickerMetaWalFileSynced(): TickerMeta {
    return TickerMeta { ticker: Ticker.WalFileSynced, key: "rocksdb.wal.synced", unit: MetricUnit.Count, subsystem: "wal" };
}

// Ticker WalFileBytes: rocksdb.wal.bytes (wal)
pub fn tickerMetaWalFileBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.WalFileBytes, key: "rocksdb.wal.bytes", unit: MetricUnit.Bytes, subsystem: "wal" };
}

// Ticker WalPrecreateHit: rocksdb.wal.precreate.hit (wal)
pub fn tickerMetaWalPrecreateHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.WalPrecreateHit, key: "rocksdb.wal.precreate.hit", unit: MetricUnit.Count, subsystem: "wal" };
}

// Ticker WalPrecreateMiss: rocksdb.wal.precreate.miss (wal)
pub fn tickerMetaWalPrecreateMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.WalPrecreateMiss, key: "rocksdb.wal.precreate.miss", unit: MetricUnit.Count, subsystem: "wal" };
}

// Ticker WalPrecreateWaited: rocksdb.wal.precreate.waited (wal)
pub fn tickerMetaWalPrecreateWaited(): TickerMeta {
    return TickerMeta { ticker: Ticker.WalPrecreateWaited, key: "rocksdb.wal.precreate.waited", unit: MetricUnit.Count, subsystem: "wal" };
}

// Ticker WalPrecreateWaitMicros: rocksdb.wal.precreate.wait.micros (wal)
pub fn tickerMetaWalPrecreateWaitMicros(): TickerMeta {
    return TickerMeta { ticker: Ticker.WalPrecreateWaitMicros, key: "rocksdb.wal.precreate.wait.micros", unit: MetricUnit.Microseconds, subsystem: "wal" };
}

// Ticker WalPrecreateFailed: rocksdb.wal.precreate.failed (wal)
pub fn tickerMetaWalPrecreateFailed(): TickerMeta {
    return TickerMeta { ticker: Ticker.WalPrecreateFailed, key: "rocksdb.wal.precreate.failed", unit: MetricUnit.Count, subsystem: "wal" };
}

// Ticker WriteDoneBySelf: rocksdb.write.self (core)
pub fn tickerMetaWriteDoneBySelf(): TickerMeta {
    return TickerMeta { ticker: Ticker.WriteDoneBySelf, key: "rocksdb.write.self", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker WriteDoneByOther: rocksdb.write.other (core)
pub fn tickerMetaWriteDoneByOther(): TickerMeta {
    return TickerMeta { ticker: Ticker.WriteDoneByOther, key: "rocksdb.write.other", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker WriteWithWal: rocksdb.write.wal (wal)
pub fn tickerMetaWriteWithWal(): TickerMeta {
    return TickerMeta { ticker: Ticker.WriteWithWal, key: "rocksdb.write.wal", unit: MetricUnit.Count, subsystem: "wal" };
}

// Ticker CompactReadBytes: rocksdb.compact.read.bytes (compaction)
pub fn tickerMetaCompactReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactReadBytes, key: "rocksdb.compact.read.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker CompactWriteBytes: rocksdb.compact.write.bytes (compaction)
pub fn tickerMetaCompactWriteBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactWriteBytes, key: "rocksdb.compact.write.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker FlushWriteBytes: rocksdb.flush.write.bytes (memtable)
pub fn tickerMetaFlushWriteBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.FlushWriteBytes, key: "rocksdb.flush.write.bytes", unit: MetricUnit.Bytes, subsystem: "memtable" };
}

// Ticker CompactReadBytesMarked: rocksdb.compact.read.marked.bytes (compaction)
pub fn tickerMetaCompactReadBytesMarked(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactReadBytesMarked, key: "rocksdb.compact.read.marked.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker CompactReadBytesPeriodic: rocksdb.compact.read.periodic.bytes (compaction)
pub fn tickerMetaCompactReadBytesPeriodic(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactReadBytesPeriodic, key: "rocksdb.compact.read.periodic.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker CompactReadBytesTtl: rocksdb.compact.read.ttl.bytes (compaction)
pub fn tickerMetaCompactReadBytesTtl(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactReadBytesTtl, key: "rocksdb.compact.read.ttl.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker CompactWriteBytesMarked: rocksdb.compact.write.marked.bytes (compaction)
pub fn tickerMetaCompactWriteBytesMarked(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactWriteBytesMarked, key: "rocksdb.compact.write.marked.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker CompactWriteBytesPeriodic: rocksdb.compact.write.periodic.bytes (compaction)
pub fn tickerMetaCompactWriteBytesPeriodic(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactWriteBytesPeriodic, key: "rocksdb.compact.write.periodic.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker CompactWriteBytesTtl: rocksdb.compact.write.ttl.bytes (compaction)
pub fn tickerMetaCompactWriteBytesTtl(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactWriteBytesTtl, key: "rocksdb.compact.write.ttl.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker NumberDirectLoadTableProperties: rocksdb.number.direct.load.table.properties (sst)
pub fn tickerMetaNumberDirectLoadTableProperties(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberDirectLoadTableProperties, key: "rocksdb.number.direct.load.table.properties", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker NumberSuperversionAcquires: rocksdb.number.superversion_acquires (core)
pub fn tickerMetaNumberSuperversionAcquires(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberSuperversionAcquires, key: "rocksdb.number.superversion_acquires", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberSuperversionReleases: rocksdb.number.superversion_releases (core)
pub fn tickerMetaNumberSuperversionReleases(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberSuperversionReleases, key: "rocksdb.number.superversion_releases", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberSuperversionCleanups: rocksdb.number.superversion_cleanups (core)
pub fn tickerMetaNumberSuperversionCleanups(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberSuperversionCleanups, key: "rocksdb.number.superversion_cleanups", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NumberBlockCompressed: rocksdb.number.block.compressed (transaction)
pub fn tickerMetaNumberBlockCompressed(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberBlockCompressed, key: "rocksdb.number.block.compressed", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker NumberBlockDecompressed: rocksdb.number.block.decompressed (transaction)
pub fn tickerMetaNumberBlockDecompressed(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberBlockDecompressed, key: "rocksdb.number.block.decompressed", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker BytesCompressedFrom: rocksdb.bytes.compressed.from (core)
pub fn tickerMetaBytesCompressedFrom(): TickerMeta {
    return TickerMeta { ticker: Ticker.BytesCompressedFrom, key: "rocksdb.bytes.compressed.from", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker BytesCompressedTo: rocksdb.bytes.compressed.to (core)
pub fn tickerMetaBytesCompressedTo(): TickerMeta {
    return TickerMeta { ticker: Ticker.BytesCompressedTo, key: "rocksdb.bytes.compressed.to", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker BytesCompressionBypassed: rocksdb.bytes.compression_bypassed (core)
pub fn tickerMetaBytesCompressionBypassed(): TickerMeta {
    return TickerMeta { ticker: Ticker.BytesCompressionBypassed, key: "rocksdb.bytes.compression_bypassed", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker BytesCompressionRejected: rocksdb.bytes.compression.rejected (core)
pub fn tickerMetaBytesCompressionRejected(): TickerMeta {
    return TickerMeta { ticker: Ticker.BytesCompressionRejected, key: "rocksdb.bytes.compression.rejected", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker NumberBlockCompressionBypassed: rocksdb.number.block_compression_bypassed (transaction)
pub fn tickerMetaNumberBlockCompressionBypassed(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberBlockCompressionBypassed, key: "rocksdb.number.block_compression_bypassed", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker NumberBlockCompressionRejected: rocksdb.number.block_compression_rejected (transaction)
pub fn tickerMetaNumberBlockCompressionRejected(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberBlockCompressionRejected, key: "rocksdb.number.block_compression_rejected", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker BytesDecompressedFrom: rocksdb.bytes.decompressed.from (core)
pub fn tickerMetaBytesDecompressedFrom(): TickerMeta {
    return TickerMeta { ticker: Ticker.BytesDecompressedFrom, key: "rocksdb.bytes.decompressed.from", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker BytesDecompressedTo: rocksdb.bytes.decompressed.to (core)
pub fn tickerMetaBytesDecompressedTo(): TickerMeta {
    return TickerMeta { ticker: Ticker.BytesDecompressedTo, key: "rocksdb.bytes.decompressed.to", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker MergeOperationTotalTime: rocksdb.merge.operation.time.nanos (core)
pub fn tickerMetaMergeOperationTotalTime(): TickerMeta {
    return TickerMeta { ticker: Ticker.MergeOperationTotalTime, key: "rocksdb.merge.operation.time.nanos", unit: MetricUnit.Nanoseconds, subsystem: "core" };
}

// Ticker FilterOperationTotalTime: rocksdb.filter.operation.time.nanos (filter)
pub fn tickerMetaFilterOperationTotalTime(): TickerMeta {
    return TickerMeta { ticker: Ticker.FilterOperationTotalTime, key: "rocksdb.filter.operation.time.nanos", unit: MetricUnit.Nanoseconds, subsystem: "filter" };
}

// Ticker CompactionCpuTotalTime: rocksdb.compaction.total.time.cpu_micros (compaction)
pub fn tickerMetaCompactionCpuTotalTime(): TickerMeta {
    return TickerMeta { ticker: Ticker.CompactionCpuTotalTime, key: "rocksdb.compaction.total.time.cpu_micros", unit: MetricUnit.Microseconds, subsystem: "compaction" };
}

// Ticker RowCacheHit: rocksdb.row.cache.hit (block_cache)
pub fn tickerMetaRowCacheHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.RowCacheHit, key: "rocksdb.row.cache.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker RowCacheMiss: rocksdb.row.cache.miss (block_cache)
pub fn tickerMetaRowCacheMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.RowCacheMiss, key: "rocksdb.row.cache.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker ReadAmpEstimateUsefulBytes: rocksdb.read.amp.estimate.useful.bytes (core)
pub fn tickerMetaReadAmpEstimateUsefulBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.ReadAmpEstimateUsefulBytes, key: "rocksdb.read.amp.estimate.useful.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker ReadAmpTotalReadBytes: rocksdb.read.amp.total.read.bytes (core)
pub fn tickerMetaReadAmpTotalReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.ReadAmpTotalReadBytes, key: "rocksdb.read.amp.total.read.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker NumberRateLimiterDrains: rocksdb.number.rate_limiter.drains (iterator)
pub fn tickerMetaNumberRateLimiterDrains(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberRateLimiterDrains, key: "rocksdb.number.rate_limiter.drains", unit: MetricUnit.Count, subsystem: "iterator" };
}

// Ticker RateLimiterBytesRead: rocksdb.rate.limiter.bytes.read (iterator)
pub fn tickerMetaRateLimiterBytesRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.RateLimiterBytesRead, key: "rocksdb.rate.limiter.bytes.read", unit: MetricUnit.Bytes, subsystem: "iterator" };
}

// Ticker RateLimiterBytesWrite: rocksdb.rate.limiter.bytes.write (iterator)
pub fn tickerMetaRateLimiterBytesWrite(): TickerMeta {
    return TickerMeta { ticker: Ticker.RateLimiterBytesWrite, key: "rocksdb.rate.limiter.bytes.write", unit: MetricUnit.Bytes, subsystem: "iterator" };
}

// Ticker RateLimiterRequestsRead: rocksdb.rate.limiter.requests.read (iterator)
pub fn tickerMetaRateLimiterRequestsRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.RateLimiterRequestsRead, key: "rocksdb.rate.limiter.requests.read", unit: MetricUnit.Count, subsystem: "iterator" };
}

// Ticker RateLimiterRequestsWrite: rocksdb.rate.limiter.requests.write (iterator)
pub fn tickerMetaRateLimiterRequestsWrite(): TickerMeta {
    return TickerMeta { ticker: Ticker.RateLimiterRequestsWrite, key: "rocksdb.rate.limiter.requests.write", unit: MetricUnit.Count, subsystem: "iterator" };
}

// Ticker RateLimiterDelayedRequestsRead: rocksdb.rate.limiter.delayed.requests.read (iterator)
pub fn tickerMetaRateLimiterDelayedRequestsRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.RateLimiterDelayedRequestsRead, key: "rocksdb.rate.limiter.delayed.requests.read", unit: MetricUnit.Count, subsystem: "iterator" };
}

// Ticker RateLimiterDelayedRequestsWrite: rocksdb.rate.limiter.delayed.requests.write (iterator)
pub fn tickerMetaRateLimiterDelayedRequestsWrite(): TickerMeta {
    return TickerMeta { ticker: Ticker.RateLimiterDelayedRequestsWrite, key: "rocksdb.rate.limiter.delayed.requests.write", unit: MetricUnit.Count, subsystem: "iterator" };
}

// Ticker RateLimiterTotalWaitMicrosRead: rocksdb.rate.limiter.total.wait.micros.read (iterator)
pub fn tickerMetaRateLimiterTotalWaitMicrosRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.RateLimiterTotalWaitMicrosRead, key: "rocksdb.rate.limiter.total.wait.micros.read", unit: MetricUnit.Microseconds, subsystem: "iterator" };
}

// Ticker RateLimiterTotalWaitMicrosWrite: rocksdb.rate.limiter.total.wait.micros.write (iterator)
pub fn tickerMetaRateLimiterTotalWaitMicrosWrite(): TickerMeta {
    return TickerMeta { ticker: Ticker.RateLimiterTotalWaitMicrosWrite, key: "rocksdb.rate.limiter.total.wait.micros.write", unit: MetricUnit.Microseconds, subsystem: "iterator" };
}

// Ticker BlobDbNumPut: rocksdb.blobdb.num.put (blobdb)
pub fn tickerMetaBlobDbNumPut(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumPut, key: "rocksdb.blobdb.num.put", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbNumWrite: rocksdb.blobdb.num.write (blobdb)
pub fn tickerMetaBlobDbNumWrite(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumWrite, key: "rocksdb.blobdb.num.write", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbNumGet: rocksdb.blobdb.num.get (blobdb)
pub fn tickerMetaBlobDbNumGet(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumGet, key: "rocksdb.blobdb.num.get", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbNumMultiget: rocksdb.blobdb.num.multiget (blobdb)
pub fn tickerMetaBlobDbNumMultiget(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumMultiget, key: "rocksdb.blobdb.num.multiget", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbNumSeek: rocksdb.blobdb.num.seek (blobdb)
pub fn tickerMetaBlobDbNumSeek(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumSeek, key: "rocksdb.blobdb.num.seek", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbNumNext: rocksdb.blobdb.num.next (blobdb)
pub fn tickerMetaBlobDbNumNext(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumNext, key: "rocksdb.blobdb.num.next", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbNumPrev: rocksdb.blobdb.num.prev (blobdb)
pub fn tickerMetaBlobDbNumPrev(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumPrev, key: "rocksdb.blobdb.num.prev", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbNumKeysWritten: rocksdb.blobdb.num.keys.written (blobdb)
pub fn tickerMetaBlobDbNumKeysWritten(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumKeysWritten, key: "rocksdb.blobdb.num.keys.written", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbNumKeysRead: rocksdb.blobdb.num.keys.read (blobdb)
pub fn tickerMetaBlobDbNumKeysRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbNumKeysRead, key: "rocksdb.blobdb.num.keys.read", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbBytesWritten: rocksdb.blobdb.bytes.written (blobdb)
pub fn tickerMetaBlobDbBytesWritten(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBytesWritten, key: "rocksdb.blobdb.bytes.written", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Ticker BlobDbBytesRead: rocksdb.blobdb.bytes.read (blobdb)
pub fn tickerMetaBlobDbBytesRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBytesRead, key: "rocksdb.blobdb.bytes.read", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Ticker BlobDbWriteInlinedDeprecated: rocksdb.blobdb.write.inlined (blobdb)
pub fn tickerMetaBlobDbWriteInlinedDeprecated(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbWriteInlinedDeprecated, key: "rocksdb.blobdb.write.inlined", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbWriteInlinedTtlDeprecated: rocksdb.blobdb.write.inlined.ttl (blobdb)
pub fn tickerMetaBlobDbWriteInlinedTtlDeprecated(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbWriteInlinedTtlDeprecated, key: "rocksdb.blobdb.write.inlined.ttl", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbWriteBlob: rocksdb.blobdb.write.blob (blobdb)
pub fn tickerMetaBlobDbWriteBlob(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbWriteBlob, key: "rocksdb.blobdb.write.blob", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbWriteBlobTtl: rocksdb.blobdb.write.blob.ttl (blobdb)
pub fn tickerMetaBlobDbWriteBlobTtl(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbWriteBlobTtl, key: "rocksdb.blobdb.write.blob.ttl", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbBlobFileBytesWritten: rocksdb.blobdb.blob.file.bytes.written (blobdb)
pub fn tickerMetaBlobDbBlobFileBytesWritten(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBlobFileBytesWritten, key: "rocksdb.blobdb.blob.file.bytes.written", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Ticker BlobDbBlobFileBytesRead: rocksdb.blobdb.blob.file.bytes.read (blobdb)
pub fn tickerMetaBlobDbBlobFileBytesRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBlobFileBytesRead, key: "rocksdb.blobdb.blob.file.bytes.read", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Ticker BlobDbBlobFileSynced: rocksdb.blobdb.blob.file.synced (blobdb)
pub fn tickerMetaBlobDbBlobFileSynced(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBlobFileSynced, key: "rocksdb.blobdb.blob.file.synced", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbBlobIndexExpiredCount: rocksdb.blobdb.blob.index.expired.count (blobdb)
pub fn tickerMetaBlobDbBlobIndexExpiredCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBlobIndexExpiredCount, key: "rocksdb.blobdb.blob.index.expired.count", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbBlobIndexExpiredSize: rocksdb.blobdb.blob.index.expired.size (blobdb)
pub fn tickerMetaBlobDbBlobIndexExpiredSize(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBlobIndexExpiredSize, key: "rocksdb.blobdb.blob.index.expired.size", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Ticker BlobDbBlobIndexEvictedCount: rocksdb.blobdb.blob.index.evicted.count (blobdb)
pub fn tickerMetaBlobDbBlobIndexEvictedCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBlobIndexEvictedCount, key: "rocksdb.blobdb.blob.index.evicted.count", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbBlobIndexEvictedSize: rocksdb.blobdb.blob.index.evicted.size (blobdb)
pub fn tickerMetaBlobDbBlobIndexEvictedSize(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbBlobIndexEvictedSize, key: "rocksdb.blobdb.blob.index.evicted.size", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Ticker BlobDbGcNumFiles: rocksdb.blobdb.gc.num.files (blobdb)
pub fn tickerMetaBlobDbGcNumFiles(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbGcNumFiles, key: "rocksdb.blobdb.gc.num.files", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbGcNumNewFiles: rocksdb.blobdb.gc.num.new.files (blobdb)
pub fn tickerMetaBlobDbGcNumNewFiles(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbGcNumNewFiles, key: "rocksdb.blobdb.gc.num.new.files", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbGcFailures: rocksdb.blobdb.gc.failures (blobdb)
pub fn tickerMetaBlobDbGcFailures(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbGcFailures, key: "rocksdb.blobdb.gc.failures", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbGcNumKeysRelocated: rocksdb.blobdb.gc.num.keys.relocated (blobdb)
pub fn tickerMetaBlobDbGcNumKeysRelocated(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbGcNumKeysRelocated, key: "rocksdb.blobdb.gc.num.keys.relocated", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbGcBytesRelocated: rocksdb.blobdb.gc.bytes.relocated (blobdb)
pub fn tickerMetaBlobDbGcBytesRelocated(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbGcBytesRelocated, key: "rocksdb.blobdb.gc.bytes.relocated", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Ticker BlobDbFifoNumFilesEvicted: rocksdb.blobdb.fifo.num.files.evicted (blobdb)
pub fn tickerMetaBlobDbFifoNumFilesEvicted(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbFifoNumFilesEvicted, key: "rocksdb.blobdb.fifo.num.files.evicted", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbFifoNumKeysEvicted: rocksdb.blobdb.fifo.num.keys.evicted (blobdb)
pub fn tickerMetaBlobDbFifoNumKeysEvicted(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbFifoNumKeysEvicted, key: "rocksdb.blobdb.fifo.num.keys.evicted", unit: MetricUnit.Count, subsystem: "blobdb" };
}

// Ticker BlobDbFifoBytesEvicted: rocksdb.blobdb.fifo.bytes.evicted (blobdb)
pub fn tickerMetaBlobDbFifoBytesEvicted(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbFifoBytesEvicted, key: "rocksdb.blobdb.fifo.bytes.evicted", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Ticker BlobDbCacheMiss: rocksdb.blobdb.cache.miss (block_cache)
pub fn tickerMetaBlobDbCacheMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbCacheMiss, key: "rocksdb.blobdb.cache.miss", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlobDbCacheHit: rocksdb.blobdb.cache.hit (block_cache)
pub fn tickerMetaBlobDbCacheHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbCacheHit, key: "rocksdb.blobdb.cache.hit", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlobDbCacheAdd: rocksdb.blobdb.cache.add (block_cache)
pub fn tickerMetaBlobDbCacheAdd(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbCacheAdd, key: "rocksdb.blobdb.cache.add", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlobDbCacheAddFailures: rocksdb.blobdb.cache.add.failures (block_cache)
pub fn tickerMetaBlobDbCacheAddFailures(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbCacheAddFailures, key: "rocksdb.blobdb.cache.add.failures", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker BlobDbCacheBytesRead: rocksdb.blobdb.cache.bytes.read (block_cache)
pub fn tickerMetaBlobDbCacheBytesRead(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbCacheBytesRead, key: "rocksdb.blobdb.cache.bytes.read", unit: MetricUnit.Bytes, subsystem: "block_cache" };
}

// Ticker BlobDbCacheBytesWrite: rocksdb.blobdb.cache.bytes.write (block_cache)
pub fn tickerMetaBlobDbCacheBytesWrite(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlobDbCacheBytesWrite, key: "rocksdb.blobdb.cache.bytes.write", unit: MetricUnit.Bytes, subsystem: "block_cache" };
}

// Ticker TxnPrepareMutexOverhead: rocksdb.txn.overhead.mutex.prepare (transaction)
pub fn tickerMetaTxnPrepareMutexOverhead(): TickerMeta {
    return TickerMeta { ticker: Ticker.TxnPrepareMutexOverhead, key: "rocksdb.txn.overhead.mutex.prepare", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker TxnOldCommitMapMutexOverhead: rocksdb.txn.overhead.mutex.old.commit.map (transaction)
pub fn tickerMetaTxnOldCommitMapMutexOverhead(): TickerMeta {
    return TickerMeta { ticker: Ticker.TxnOldCommitMapMutexOverhead, key: "rocksdb.txn.overhead.mutex.old.commit.map", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker TxnDuplicateKeyOverhead: rocksdb.txn.overhead.duplicate.key (transaction)
pub fn tickerMetaTxnDuplicateKeyOverhead(): TickerMeta {
    return TickerMeta { ticker: Ticker.TxnDuplicateKeyOverhead, key: "rocksdb.txn.overhead.duplicate.key", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker TxnSnapshotMutexOverhead: rocksdb.txn.overhead.mutex.snapshot (transaction)
pub fn tickerMetaTxnSnapshotMutexOverhead(): TickerMeta {
    return TickerMeta { ticker: Ticker.TxnSnapshotMutexOverhead, key: "rocksdb.txn.overhead.mutex.snapshot", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker TxnGetTryAgain: rocksdb.txn.get.tryagain (transaction)
pub fn tickerMetaTxnGetTryAgain(): TickerMeta {
    return TickerMeta { ticker: Ticker.TxnGetTryAgain, key: "rocksdb.txn.get.tryagain", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker FilesMarkedTrash: rocksdb.files.marked.trash (sst)
pub fn tickerMetaFilesMarkedTrash(): TickerMeta {
    return TickerMeta { ticker: Ticker.FilesMarkedTrash, key: "rocksdb.files.marked.trash", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker FilesDeletedFromTrashQueue: rocksdb.files.marked.trash.deleted (sst)
pub fn tickerMetaFilesDeletedFromTrashQueue(): TickerMeta {
    return TickerMeta { ticker: Ticker.FilesDeletedFromTrashQueue, key: "rocksdb.files.marked.trash.deleted", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker FilesDeletedImmediately: rocksdb.files.deleted.immediately (sst)
pub fn tickerMetaFilesDeletedImmediately(): TickerMeta {
    return TickerMeta { ticker: Ticker.FilesDeletedImmediately, key: "rocksdb.files.deleted.immediately", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker ErrorHandlerBgErrorCount: rocksdb.error.handler.bg.error.count (core)
pub fn tickerMetaErrorHandlerBgErrorCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.ErrorHandlerBgErrorCount, key: "rocksdb.error.handler.bg.error.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker ErrorHandlerBgIoErrorCount: rocksdb.error.handler.bg.io.error.count (core)
pub fn tickerMetaErrorHandlerBgIoErrorCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.ErrorHandlerBgIoErrorCount, key: "rocksdb.error.handler.bg.io.error.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker ErrorHandlerBgRetryableIoErrorCount: rocksdb.error.handler.bg.retryable.io.error.count (core)
pub fn tickerMetaErrorHandlerBgRetryableIoErrorCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.ErrorHandlerBgRetryableIoErrorCount, key: "rocksdb.error.handler.bg.retryable.io.error.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker ErrorHandlerAutoresumeCount: rocksdb.error.handler.autoresume.count (core)
pub fn tickerMetaErrorHandlerAutoresumeCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.ErrorHandlerAutoresumeCount, key: "rocksdb.error.handler.autoresume.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker ErrorHandlerAutoresumeRetryTotalCount: rocksdb.error.handler.autoresume.retry.total.count (core)
pub fn tickerMetaErrorHandlerAutoresumeRetryTotalCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.ErrorHandlerAutoresumeRetryTotalCount, key: "rocksdb.error.handler.autoresume.retry.total.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker ErrorHandlerAutoresumeSuccessCount: rocksdb.error.handler.autoresume.success.count (core)
pub fn tickerMetaErrorHandlerAutoresumeSuccessCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.ErrorHandlerAutoresumeSuccessCount, key: "rocksdb.error.handler.autoresume.success.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker MemtablePayloadBytesAtFlush: rocksdb.memtable.payload.bytes.at.flush (memtable)
pub fn tickerMetaMemtablePayloadBytesAtFlush(): TickerMeta {
    return TickerMeta { ticker: Ticker.MemtablePayloadBytesAtFlush, key: "rocksdb.memtable.payload.bytes.at.flush", unit: MetricUnit.Bytes, subsystem: "memtable" };
}

// Ticker MemtableGarbageBytesAtFlush: rocksdb.memtable.garbage.bytes.at.flush (memtable)
pub fn tickerMetaMemtableGarbageBytesAtFlush(): TickerMeta {
    return TickerMeta { ticker: Ticker.MemtableGarbageBytesAtFlush, key: "rocksdb.memtable.garbage.bytes.at.flush", unit: MetricUnit.Bytes, subsystem: "memtable" };
}

// Ticker VerifyChecksumReadBytes: rocksdb.verify_checksum.read.bytes (core)
pub fn tickerMetaVerifyChecksumReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.VerifyChecksumReadBytes, key: "rocksdb.verify_checksum.read.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker BackupReadBytes: rocksdb.backup.read.bytes (core)
pub fn tickerMetaBackupReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.BackupReadBytes, key: "rocksdb.backup.read.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker BackupWriteBytes: rocksdb.backup.write.bytes (core)
pub fn tickerMetaBackupWriteBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.BackupWriteBytes, key: "rocksdb.backup.write.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker RemoteCompactReadBytes: rocksdb.remote.compact.read.bytes (compaction)
pub fn tickerMetaRemoteCompactReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.RemoteCompactReadBytes, key: "rocksdb.remote.compact.read.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker RemoteCompactWriteBytes: rocksdb.remote.compact.write.bytes (compaction)
pub fn tickerMetaRemoteCompactWriteBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.RemoteCompactWriteBytes, key: "rocksdb.remote.compact.write.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker RemoteCompactResumedBytes: rocksdb.remote.compact.resumed.bytes (compaction)
pub fn tickerMetaRemoteCompactResumedBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.RemoteCompactResumedBytes, key: "rocksdb.remote.compact.resumed.bytes", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker HotFileReadBytes: rocksdb.hot.file.read.bytes (sst)
pub fn tickerMetaHotFileReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.HotFileReadBytes, key: "rocksdb.hot.file.read.bytes", unit: MetricUnit.Bytes, subsystem: "sst" };
}

// Ticker WarmFileReadBytes: rocksdb.warm.file.read.bytes (sst)
pub fn tickerMetaWarmFileReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.WarmFileReadBytes, key: "rocksdb.warm.file.read.bytes", unit: MetricUnit.Bytes, subsystem: "sst" };
}

// Ticker CoolFileReadBytes: rocksdb.cool.file.read.bytes (sst)
pub fn tickerMetaCoolFileReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.CoolFileReadBytes, key: "rocksdb.cool.file.read.bytes", unit: MetricUnit.Bytes, subsystem: "sst" };
}

// Ticker ColdFileReadBytes: rocksdb.cold.file.read.bytes (sst)
pub fn tickerMetaColdFileReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.ColdFileReadBytes, key: "rocksdb.cold.file.read.bytes", unit: MetricUnit.Bytes, subsystem: "sst" };
}

// Ticker IceFileReadBytes: rocksdb.ice.file.read.bytes (sst)
pub fn tickerMetaIceFileReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.IceFileReadBytes, key: "rocksdb.ice.file.read.bytes", unit: MetricUnit.Bytes, subsystem: "sst" };
}

// Ticker HotFileReadCount: rocksdb.hot.file.read.count (sst)
pub fn tickerMetaHotFileReadCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.HotFileReadCount, key: "rocksdb.hot.file.read.count", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker WarmFileReadCount: rocksdb.warm.file.read.count (sst)
pub fn tickerMetaWarmFileReadCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.WarmFileReadCount, key: "rocksdb.warm.file.read.count", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker CoolFileReadCount: rocksdb.cool.file.read.count (sst)
pub fn tickerMetaCoolFileReadCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.CoolFileReadCount, key: "rocksdb.cool.file.read.count", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker ColdFileReadCount: rocksdb.cold.file.read.count (sst)
pub fn tickerMetaColdFileReadCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.ColdFileReadCount, key: "rocksdb.cold.file.read.count", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker IceFileReadCount: rocksdb.ice.file.read.count (sst)
pub fn tickerMetaIceFileReadCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.IceFileReadCount, key: "rocksdb.ice.file.read.count", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker LastLevelReadBytes: rocksdb.last.level.read.bytes (core)
pub fn tickerMetaLastLevelReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.LastLevelReadBytes, key: "rocksdb.last.level.read.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker LastLevelReadCount: rocksdb.last.level.read.count (core)
pub fn tickerMetaLastLevelReadCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.LastLevelReadCount, key: "rocksdb.last.level.read.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NonLastLevelReadBytes: rocksdb.non.last.level.read.bytes (core)
pub fn tickerMetaNonLastLevelReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.NonLastLevelReadBytes, key: "rocksdb.non.last.level.read.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker NonLastLevelReadCount: rocksdb.non.last.level.read.count (core)
pub fn tickerMetaNonLastLevelReadCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.NonLastLevelReadCount, key: "rocksdb.non.last.level.read.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker LastLevelSeekFiltered: rocksdb.last.level.seek.filtered (filter)
pub fn tickerMetaLastLevelSeekFiltered(): TickerMeta {
    return TickerMeta { ticker: Ticker.LastLevelSeekFiltered, key: "rocksdb.last.level.seek.filtered", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker LastLevelSeekFilterMatch: rocksdb.last.level.seek.filter.match (filter)
pub fn tickerMetaLastLevelSeekFilterMatch(): TickerMeta {
    return TickerMeta { ticker: Ticker.LastLevelSeekFilterMatch, key: "rocksdb.last.level.seek.filter.match", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker LastLevelSeekData: rocksdb.last.level.seek.data (core)
pub fn tickerMetaLastLevelSeekData(): TickerMeta {
    return TickerMeta { ticker: Ticker.LastLevelSeekData, key: "rocksdb.last.level.seek.data", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker LastLevelSeekDataUsefulNoFilter: rocksdb.last.level.seek.data.useful.no.filter (filter)
pub fn tickerMetaLastLevelSeekDataUsefulNoFilter(): TickerMeta {
    return TickerMeta { ticker: Ticker.LastLevelSeekDataUsefulNoFilter, key: "rocksdb.last.level.seek.data.useful.no.filter", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker LastLevelSeekDataUsefulFilterMatch: rocksdb.last.level.seek.data.useful.filter.match (filter)
pub fn tickerMetaLastLevelSeekDataUsefulFilterMatch(): TickerMeta {
    return TickerMeta { ticker: Ticker.LastLevelSeekDataUsefulFilterMatch, key: "rocksdb.last.level.seek.data.useful.filter.match", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker NonLastLevelSeekFiltered: rocksdb.non.last.level.seek.filtered (filter)
pub fn tickerMetaNonLastLevelSeekFiltered(): TickerMeta {
    return TickerMeta { ticker: Ticker.NonLastLevelSeekFiltered, key: "rocksdb.non.last.level.seek.filtered", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker NonLastLevelSeekFilterMatch: rocksdb.non.last.level.seek.filter.match (filter)
pub fn tickerMetaNonLastLevelSeekFilterMatch(): TickerMeta {
    return TickerMeta { ticker: Ticker.NonLastLevelSeekFilterMatch, key: "rocksdb.non.last.level.seek.filter.match", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker NonLastLevelSeekData: rocksdb.non.last.level.seek.data (core)
pub fn tickerMetaNonLastLevelSeekData(): TickerMeta {
    return TickerMeta { ticker: Ticker.NonLastLevelSeekData, key: "rocksdb.non.last.level.seek.data", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker NonLastLevelSeekDataUsefulNoFilter: rocksdb.non.last.level.seek.data.useful.no.filter (filter)
pub fn tickerMetaNonLastLevelSeekDataUsefulNoFilter(): TickerMeta {
    return TickerMeta { ticker: Ticker.NonLastLevelSeekDataUsefulNoFilter, key: "rocksdb.non.last.level.seek.data.useful.no.filter", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker NonLastLevelSeekDataUsefulFilterMatch: rocksdb.non.last.level.seek.data.useful.filter.match (filter)
pub fn tickerMetaNonLastLevelSeekDataUsefulFilterMatch(): TickerMeta {
    return TickerMeta { ticker: Ticker.NonLastLevelSeekDataUsefulFilterMatch, key: "rocksdb.non.last.level.seek.data.useful.filter.match", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker BlockChecksumComputeCount: rocksdb.block.checksum.compute.count (transaction)
pub fn tickerMetaBlockChecksumComputeCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockChecksumComputeCount, key: "rocksdb.block.checksum.compute.count", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker BlockChecksumMismatchCount: rocksdb.block.checksum.mismatch.count (transaction)
pub fn tickerMetaBlockChecksumMismatchCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.BlockChecksumMismatchCount, key: "rocksdb.block.checksum.mismatch.count", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker MultigetCoroutineCount: rocksdb.multiget.coroutine.count (core)
pub fn tickerMetaMultigetCoroutineCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultigetCoroutineCount, key: "rocksdb.multiget.coroutine.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker ReadAsyncMicros: rocksdb.read.async.micros (core)
pub fn tickerMetaReadAsyncMicros(): TickerMeta {
    return TickerMeta { ticker: Ticker.ReadAsyncMicros, key: "rocksdb.read.async.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Ticker AsyncReadErrorCount: rocksdb.async.read.error.count (core)
pub fn tickerMetaAsyncReadErrorCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.AsyncReadErrorCount, key: "rocksdb.async.read.error.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker TableOpenPrefetchTailMiss: rocksdb.table.open.prefetch.tail.miss (sst)
pub fn tickerMetaTableOpenPrefetchTailMiss(): TickerMeta {
    return TickerMeta { ticker: Ticker.TableOpenPrefetchTailMiss, key: "rocksdb.table.open.prefetch.tail.miss", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker TableOpenPrefetchTailHit: rocksdb.table.open.prefetch.tail.hit (sst)
pub fn tickerMetaTableOpenPrefetchTailHit(): TickerMeta {
    return TickerMeta { ticker: Ticker.TableOpenPrefetchTailHit, key: "rocksdb.table.open.prefetch.tail.hit", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker TimestampFilterTableChecked: rocksdb.timestamp.filter.table.checked (filter)
pub fn tickerMetaTimestampFilterTableChecked(): TickerMeta {
    return TickerMeta { ticker: Ticker.TimestampFilterTableChecked, key: "rocksdb.timestamp.filter.table.checked", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker TimestampFilterTableFiltered: rocksdb.timestamp.filter.table.filtered (filter)
pub fn tickerMetaTimestampFilterTableFiltered(): TickerMeta {
    return TickerMeta { ticker: Ticker.TimestampFilterTableFiltered, key: "rocksdb.timestamp.filter.table.filtered", unit: MetricUnit.Count, subsystem: "filter" };
}

// Ticker ReadaheadTrimmed: rocksdb.readahead.trimmed (core)
pub fn tickerMetaReadaheadTrimmed(): TickerMeta {
    return TickerMeta { ticker: Ticker.ReadaheadTrimmed, key: "rocksdb.readahead.trimmed", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker FifoMaxSizeCompactions: rocksdb.fifo.max.size.compactions (compaction)
pub fn tickerMetaFifoMaxSizeCompactions(): TickerMeta {
    return TickerMeta { ticker: Ticker.FifoMaxSizeCompactions, key: "rocksdb.fifo.max.size.compactions", unit: MetricUnit.Bytes, subsystem: "compaction" };
}

// Ticker FifoTtlCompactions: rocksdb.fifo.ttl.compactions (compaction)
pub fn tickerMetaFifoTtlCompactions(): TickerMeta {
    return TickerMeta { ticker: Ticker.FifoTtlCompactions, key: "rocksdb.fifo.ttl.compactions", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker FifoChangeTemperatureCompactions: rocksdb.fifo.change_temperature.compactions (compaction)
pub fn tickerMetaFifoChangeTemperatureCompactions(): TickerMeta {
    return TickerMeta { ticker: Ticker.FifoChangeTemperatureCompactions, key: "rocksdb.fifo.change_temperature.compactions", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Ticker PrefetchBytes: rocksdb.prefetch.bytes (core)
pub fn tickerMetaPrefetchBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.PrefetchBytes, key: "rocksdb.prefetch.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker PrefetchBytesUseful: rocksdb.prefetch.bytes.useful (core)
pub fn tickerMetaPrefetchBytesUseful(): TickerMeta {
    return TickerMeta { ticker: Ticker.PrefetchBytesUseful, key: "rocksdb.prefetch.bytes.useful", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker PrefetchHits: rocksdb.prefetch.hits (core)
pub fn tickerMetaPrefetchHits(): TickerMeta {
    return TickerMeta { ticker: Ticker.PrefetchHits, key: "rocksdb.prefetch.hits", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker SstFooterCorruptionCount: rocksdb.footer.corruption.count (core)
pub fn tickerMetaSstFooterCorruptionCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.SstFooterCorruptionCount, key: "rocksdb.footer.corruption.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker FileReadCorruptionRetryCount: rocksdb.file.read.corruption.retry.count (sst)
pub fn tickerMetaFileReadCorruptionRetryCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.FileReadCorruptionRetryCount, key: "rocksdb.file.read.corruption.retry.count", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker FileReadCorruptionRetrySuccessCount: rocksdb.file.read.corruption.retry.success.count (sst)
pub fn tickerMetaFileReadCorruptionRetrySuccessCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.FileReadCorruptionRetrySuccessCount, key: "rocksdb.file.read.corruption.retry.success.count", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker NumberWbwiIngest: rocksdb.number.wbwi.ingest (core)
pub fn tickerMetaNumberWbwiIngest(): TickerMeta {
    return TickerMeta { ticker: Ticker.NumberWbwiIngest, key: "rocksdb.number.wbwi.ingest", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker SstUserDefinedIndexLoadFailCount: rocksdb.sst.user.defined.index.load.fail.count (sst)
pub fn tickerMetaSstUserDefinedIndexLoadFailCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.SstUserDefinedIndexLoadFailCount, key: "rocksdb.sst.user.defined.index.load.fail.count", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker MultiscanPrepareCalls: rocksdb.multiscan.prepare.calls (core)
pub fn tickerMetaMultiscanPrepareCalls(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanPrepareCalls, key: "rocksdb.multiscan.prepare.calls", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker MultiscanPrepareErrors: rocksdb.multiscan.prepare.errors (core)
pub fn tickerMetaMultiscanPrepareErrors(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanPrepareErrors, key: "rocksdb.multiscan.prepare.errors", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker MultiscanBlocksPrefetched: rocksdb.multiscan.blocks.prefetched (transaction)
pub fn tickerMetaMultiscanBlocksPrefetched(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanBlocksPrefetched, key: "rocksdb.multiscan.blocks.prefetched", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker MultiscanBlocksFromCache: rocksdb.multiscan.blocks.from.cache (block_cache)
pub fn tickerMetaMultiscanBlocksFromCache(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanBlocksFromCache, key: "rocksdb.multiscan.blocks.from.cache", unit: MetricUnit.Count, subsystem: "block_cache" };
}

// Ticker MultiscanPrefetchBytes: rocksdb.multiscan.prefetch.bytes (core)
pub fn tickerMetaMultiscanPrefetchBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanPrefetchBytes, key: "rocksdb.multiscan.prefetch.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker MultiscanPrefetchBlocksWasted: rocksdb.multiscan.prefetch.blocks.wasted (transaction)
pub fn tickerMetaMultiscanPrefetchBlocksWasted(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanPrefetchBlocksWasted, key: "rocksdb.multiscan.prefetch.blocks.wasted", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker MultiscanIoRequests: rocksdb.multiscan.io.requests (core)
pub fn tickerMetaMultiscanIoRequests(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanIoRequests, key: "rocksdb.multiscan.io.requests", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker MultiscanIoCoalescedNonadjacent: rocksdb.multiscan.io.coalesced.nonadjacent (core)
pub fn tickerMetaMultiscanIoCoalescedNonadjacent(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanIoCoalescedNonadjacent, key: "rocksdb.multiscan.io.coalesced.nonadjacent", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker MultiscanSeekErrors: rocksdb.multiscan.seek.errors (core)
pub fn tickerMetaMultiscanSeekErrors(): TickerMeta {
    return TickerMeta { ticker: Ticker.MultiscanSeekErrors, key: "rocksdb.multiscan.seek.errors", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker PrefetchMemoryBytesGranted: rocksdb.prefetch.memory.bytes.granted (core)
pub fn tickerMetaPrefetchMemoryBytesGranted(): TickerMeta {
    return TickerMeta { ticker: Ticker.PrefetchMemoryBytesGranted, key: "rocksdb.prefetch.memory.bytes.granted", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker PrefetchMemoryBytesReleased: rocksdb.prefetch.memory.bytes.released (core)
pub fn tickerMetaPrefetchMemoryBytesReleased(): TickerMeta {
    return TickerMeta { ticker: Ticker.PrefetchMemoryBytesReleased, key: "rocksdb.prefetch.memory.bytes.released", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker PrefetchMemoryRequestsBlocked: rocksdb.prefetch.memory.requests.blocked (transaction)
pub fn tickerMetaPrefetchMemoryRequestsBlocked(): TickerMeta {
    return TickerMeta { ticker: Ticker.PrefetchMemoryRequestsBlocked, key: "rocksdb.prefetch.memory.requests.blocked", unit: MetricUnit.Count, subsystem: "transaction" };
}

// Ticker ReadPathRangeTombstonesInserted: rocksdb.read.path.range.tombstones.inserted (core)
pub fn tickerMetaReadPathRangeTombstonesInserted(): TickerMeta {
    return TickerMeta { ticker: Ticker.ReadPathRangeTombstonesInserted, key: "rocksdb.read.path.range.tombstones.inserted", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker ReadPathRangeTombstonesDiscarded: rocksdb.read.path.range.tombstones.discarded (core)
pub fn tickerMetaReadPathRangeTombstonesDiscarded(): TickerMeta {
    return TickerMeta { ticker: Ticker.ReadPathRangeTombstonesDiscarded, key: "rocksdb.read.path.range.tombstones.discarded", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker FileOpenMetadataRetrieved: rocksdb.file.open.metadata.retrieved (sst)
pub fn tickerMetaFileOpenMetadataRetrieved(): TickerMeta {
    return TickerMeta { ticker: Ticker.FileOpenMetadataRetrieved, key: "rocksdb.file.open.metadata.retrieved", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker FileOpenMetadataPassed: rocksdb.file.open.metadata.passed (sst)
pub fn tickerMetaFileOpenMetadataPassed(): TickerMeta {
    return TickerMeta { ticker: Ticker.FileOpenMetadataPassed, key: "rocksdb.file.open.metadata.passed", unit: MetricUnit.Count, subsystem: "sst" };
}

// Ticker ManifestValidationFailureCount: rocksdb.manifest.validation.failure.count (core)
pub fn tickerMetaManifestValidationFailureCount(): TickerMeta {
    return TickerMeta { ticker: Ticker.ManifestValidationFailureCount, key: "rocksdb.manifest.validation.failure.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Ticker FlushReasonWriteBufferFull: rocksdb.flush.reason.write_buffer_full (memtable)
pub fn tickerMetaFlushReasonWriteBufferFull(): TickerMeta {
    return TickerMeta { ticker: Ticker.FlushReasonWriteBufferFull, key: "rocksdb.flush.reason.write_buffer_full", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker FlushReasonWriteBufferManager: rocksdb.flush.reason.write_buffer_manager (memtable)
pub fn tickerMetaFlushReasonWriteBufferManager(): TickerMeta {
    return TickerMeta { ticker: Ticker.FlushReasonWriteBufferManager, key: "rocksdb.flush.reason.write_buffer_manager", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker FlushReasonMemtableMaxRangeDeletions: rocksdb.flush.reason.memtable_max_range_deletions (memtable)
pub fn tickerMetaFlushReasonMemtableMaxRangeDeletions(): TickerMeta {
    return TickerMeta { ticker: Ticker.FlushReasonMemtableMaxRangeDeletions, key: "rocksdb.flush.reason.memtable_max_range_deletions", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker AtomicFlushRequestReasonWriteBufferFull: rocksdb.atomic_flush.request.reason.write_buffer_full (memtable)
pub fn tickerMetaAtomicFlushRequestReasonWriteBufferFull(): TickerMeta {
    return TickerMeta { ticker: Ticker.AtomicFlushRequestReasonWriteBufferFull, key: "rocksdb.atomic_flush.request.reason.write_buffer_full", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker AtomicFlushRequestReasonWriteBufferManager: rocksdb.atomic_flush.request.reason.write_buffer_manager (memtable)
pub fn tickerMetaAtomicFlushRequestReasonWriteBufferManager(): TickerMeta {
    return TickerMeta { ticker: Ticker.AtomicFlushRequestReasonWriteBufferManager, key: "rocksdb.atomic_flush.request.reason.write_buffer_manager", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker AtomicFlushRequestReasonMemtableMaxRangeDeletions: rocksdb.atomic_flush.request.reason.memtable_max_range_deletions (memtable)
pub fn tickerMetaAtomicFlushRequestReasonMemtableMaxRangeDeletions(): TickerMeta {
    return TickerMeta { ticker: Ticker.AtomicFlushRequestReasonMemtableMaxRangeDeletions, key: "rocksdb.atomic_flush.request.reason.memtable_max_range_deletions", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker AtomicFlushRequestReasonOther: rocksdb.atomic_flush.request.reason.other (memtable)
pub fn tickerMetaAtomicFlushRequestReasonOther(): TickerMeta {
    return TickerMeta { ticker: Ticker.AtomicFlushRequestReasonOther, key: "rocksdb.atomic_flush.request.reason.other", unit: MetricUnit.Count, subsystem: "memtable" };
}

// Ticker CheckpointReadBytes: rocksdb.checkpoint.read.bytes (core)
pub fn tickerMetaCheckpointReadBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.CheckpointReadBytes, key: "rocksdb.checkpoint.read.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker CheckpointWriteBytes: rocksdb.checkpoint.write.bytes (core)
pub fn tickerMetaCheckpointWriteBytes(): TickerMeta {
    return TickerMeta { ticker: Ticker.CheckpointWriteBytes, key: "rocksdb.checkpoint.write.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Ticker FileSubmitAsyncReadFallback: rocksdb.file.submit.async.read.fallback (sst)
pub fn tickerMetaFileSubmitAsyncReadFallback(): TickerMeta {
    return TickerMeta { ticker: Ticker.FileSubmitAsyncReadFallback, key: "rocksdb.file.submit.async.read.fallback", unit: MetricUnit.Count, subsystem: "sst" };
}

pub fn getTickerMeta(t: Ticker): TickerMeta {
    switch (t) {
        Ticker.BlockCacheMiss => return tickerMetaBlockCacheMiss(),
        Ticker.BlockCacheHit => return tickerMetaBlockCacheHit(),
        Ticker.BlockCacheAdd => return tickerMetaBlockCacheAdd(),
        Ticker.BlockCacheAddFailures => return tickerMetaBlockCacheAddFailures(),
        Ticker.BlockCacheIndexMiss => return tickerMetaBlockCacheIndexMiss(),
        Ticker.BlockCacheIndexHit => return tickerMetaBlockCacheIndexHit(),
        Ticker.BlockCacheIndexAdd => return tickerMetaBlockCacheIndexAdd(),
        Ticker.BlockCacheIndexBytesInsert => return tickerMetaBlockCacheIndexBytesInsert(),
        Ticker.BlockCacheFilterMiss => return tickerMetaBlockCacheFilterMiss(),
        Ticker.BlockCacheFilterHit => return tickerMetaBlockCacheFilterHit(),
        Ticker.BlockCacheFilterAdd => return tickerMetaBlockCacheFilterAdd(),
        Ticker.BlockCacheFilterBytesInsert => return tickerMetaBlockCacheFilterBytesInsert(),
        Ticker.BlockCacheDataMiss => return tickerMetaBlockCacheDataMiss(),
        Ticker.BlockCacheDataHit => return tickerMetaBlockCacheDataHit(),
        Ticker.BlockCacheDataAdd => return tickerMetaBlockCacheDataAdd(),
        Ticker.BlockCacheDataBytesInsert => return tickerMetaBlockCacheDataBytesInsert(),
        Ticker.BlockCacheBytesRead => return tickerMetaBlockCacheBytesRead(),
        Ticker.BlockCacheBytesWrite => return tickerMetaBlockCacheBytesWrite(),
        Ticker.BlockCacheCompressionDictMiss => return tickerMetaBlockCacheCompressionDictMiss(),
        Ticker.BlockCacheCompressionDictHit => return tickerMetaBlockCacheCompressionDictHit(),
        Ticker.BlockCacheCompressionDictAdd => return tickerMetaBlockCacheCompressionDictAdd(),
        Ticker.BlockCacheCompressionDictBytesInsert => return tickerMetaBlockCacheCompressionDictBytesInsert(),
        Ticker.BlockCacheAddRedundant => return tickerMetaBlockCacheAddRedundant(),
        Ticker.BlockCacheIndexAddRedundant => return tickerMetaBlockCacheIndexAddRedundant(),
        Ticker.BlockCacheFilterAddRedundant => return tickerMetaBlockCacheFilterAddRedundant(),
        Ticker.BlockCacheDataAddRedundant => return tickerMetaBlockCacheDataAddRedundant(),
        Ticker.BlockCacheCompressionDictAddRedundant => return tickerMetaBlockCacheCompressionDictAddRedundant(),
        Ticker.SecondaryCacheHits => return tickerMetaSecondaryCacheHits(),
        Ticker.SecondaryCacheFilterHits => return tickerMetaSecondaryCacheFilterHits(),
        Ticker.SecondaryCacheIndexHits => return tickerMetaSecondaryCacheIndexHits(),
        Ticker.SecondaryCacheDataHits => return tickerMetaSecondaryCacheDataHits(),
        Ticker.CompressedSecondaryCacheDummyHits => return tickerMetaCompressedSecondaryCacheDummyHits(),
        Ticker.CompressedSecondaryCacheHits => return tickerMetaCompressedSecondaryCacheHits(),
        Ticker.CompressedSecondaryCachePromotions => return tickerMetaCompressedSecondaryCachePromotions(),
        Ticker.CompressedSecondaryCachePromotionSkips => return tickerMetaCompressedSecondaryCachePromotionSkips(),
        Ticker.BloomFilterUseful => return tickerMetaBloomFilterUseful(),
        Ticker.BloomFilterFullPositive => return tickerMetaBloomFilterFullPositive(),
        Ticker.BloomFilterFullTruePositive => return tickerMetaBloomFilterFullTruePositive(),
        Ticker.BloomFilterPrefixChecked => return tickerMetaBloomFilterPrefixChecked(),
        Ticker.BloomFilterPrefixUseful => return tickerMetaBloomFilterPrefixUseful(),
        Ticker.BloomFilterPrefixTruePositive => return tickerMetaBloomFilterPrefixTruePositive(),
        Ticker.PersistentCacheHit => return tickerMetaPersistentCacheHit(),
        Ticker.PersistentCacheMiss => return tickerMetaPersistentCacheMiss(),
        Ticker.SimBlockCacheHit => return tickerMetaSimBlockCacheHit(),
        Ticker.SimBlockCacheMiss => return tickerMetaSimBlockCacheMiss(),
        Ticker.MemtableHit => return tickerMetaMemtableHit(),
        Ticker.MemtableMiss => return tickerMetaMemtableMiss(),
        Ticker.GetHitL0 => return tickerMetaGetHitL0(),
        Ticker.GetHitL1 => return tickerMetaGetHitL1(),
        Ticker.GetHitL2AndUp => return tickerMetaGetHitL2AndUp(),
        Ticker.CompactionKeyDropNewerEntry => return tickerMetaCompactionKeyDropNewerEntry(),
        Ticker.CompactionKeyDropObsolete => return tickerMetaCompactionKeyDropObsolete(),
        Ticker.CompactionKeyDropRangeDel => return tickerMetaCompactionKeyDropRangeDel(),
        Ticker.CompactionKeyDropUser => return tickerMetaCompactionKeyDropUser(),
        Ticker.CompactionRangeDelDropObsolete => return tickerMetaCompactionRangeDelDropObsolete(),
        Ticker.CompactionOptimizedDelDropObsolete => return tickerMetaCompactionOptimizedDelDropObsolete(),
        Ticker.CompactionCancelled => return tickerMetaCompactionCancelled(),
        Ticker.CompactionAborted => return tickerMetaCompactionAborted(),
        Ticker.NumberKeysWritten => return tickerMetaNumberKeysWritten(),
        Ticker.NumberKeysRead => return tickerMetaNumberKeysRead(),
        Ticker.NumberKeysUpdated => return tickerMetaNumberKeysUpdated(),
        Ticker.BytesWritten => return tickerMetaBytesWritten(),
        Ticker.BytesRead => return tickerMetaBytesRead(),
        Ticker.NumberDbSeek => return tickerMetaNumberDbSeek(),
        Ticker.NumberDbNext => return tickerMetaNumberDbNext(),
        Ticker.NumberDbPrev => return tickerMetaNumberDbPrev(),
        Ticker.NumberDbSeekFound => return tickerMetaNumberDbSeekFound(),
        Ticker.NumberDbNextFound => return tickerMetaNumberDbNextFound(),
        Ticker.NumberDbPrevFound => return tickerMetaNumberDbPrevFound(),
        Ticker.IterBytesRead => return tickerMetaIterBytesRead(),
        Ticker.NumberIterSkip => return tickerMetaNumberIterSkip(),
        Ticker.NumberOfReseeksInIteration => return tickerMetaNumberOfReseeksInIteration(),
        Ticker.NoIteratorCreated => return tickerMetaNoIteratorCreated(),
        Ticker.NoIteratorDeleted => return tickerMetaNoIteratorDeleted(),
        Ticker.NoFileOpens => return tickerMetaNoFileOpens(),
        Ticker.NoFileErrors => return tickerMetaNoFileErrors(),
        Ticker.StallMicros => return tickerMetaStallMicros(),
        Ticker.DbMutexWaitMicros => return tickerMetaDbMutexWaitMicros(),
        Ticker.NumberMultigetCalls => return tickerMetaNumberMultigetCalls(),
        Ticker.NumberMultigetKeysRead => return tickerMetaNumberMultigetKeysRead(),
        Ticker.NumberMultigetBytesRead => return tickerMetaNumberMultigetBytesRead(),
        Ticker.NumberMultigetKeysFound => return tickerMetaNumberMultigetKeysFound(),
        Ticker.NumberMergeFailures => return tickerMetaNumberMergeFailures(),
        Ticker.GetUpdatesSinceCalls => return tickerMetaGetUpdatesSinceCalls(),
        Ticker.WalFileSynced => return tickerMetaWalFileSynced(),
        Ticker.WalFileBytes => return tickerMetaWalFileBytes(),
        Ticker.WalPrecreateHit => return tickerMetaWalPrecreateHit(),
        Ticker.WalPrecreateMiss => return tickerMetaWalPrecreateMiss(),
        Ticker.WalPrecreateWaited => return tickerMetaWalPrecreateWaited(),
        Ticker.WalPrecreateWaitMicros => return tickerMetaWalPrecreateWaitMicros(),
        Ticker.WalPrecreateFailed => return tickerMetaWalPrecreateFailed(),
        Ticker.WriteDoneBySelf => return tickerMetaWriteDoneBySelf(),
        Ticker.WriteDoneByOther => return tickerMetaWriteDoneByOther(),
        Ticker.WriteWithWal => return tickerMetaWriteWithWal(),
        Ticker.CompactReadBytes => return tickerMetaCompactReadBytes(),
        Ticker.CompactWriteBytes => return tickerMetaCompactWriteBytes(),
        Ticker.FlushWriteBytes => return tickerMetaFlushWriteBytes(),
        Ticker.CompactReadBytesMarked => return tickerMetaCompactReadBytesMarked(),
        Ticker.CompactReadBytesPeriodic => return tickerMetaCompactReadBytesPeriodic(),
        Ticker.CompactReadBytesTtl => return tickerMetaCompactReadBytesTtl(),
        Ticker.CompactWriteBytesMarked => return tickerMetaCompactWriteBytesMarked(),
        Ticker.CompactWriteBytesPeriodic => return tickerMetaCompactWriteBytesPeriodic(),
        Ticker.CompactWriteBytesTtl => return tickerMetaCompactWriteBytesTtl(),
        Ticker.NumberDirectLoadTableProperties => return tickerMetaNumberDirectLoadTableProperties(),
        Ticker.NumberSuperversionAcquires => return tickerMetaNumberSuperversionAcquires(),
        Ticker.NumberSuperversionReleases => return tickerMetaNumberSuperversionReleases(),
        Ticker.NumberSuperversionCleanups => return tickerMetaNumberSuperversionCleanups(),
        Ticker.NumberBlockCompressed => return tickerMetaNumberBlockCompressed(),
        Ticker.NumberBlockDecompressed => return tickerMetaNumberBlockDecompressed(),
        Ticker.BytesCompressedFrom => return tickerMetaBytesCompressedFrom(),
        Ticker.BytesCompressedTo => return tickerMetaBytesCompressedTo(),
        Ticker.BytesCompressionBypassed => return tickerMetaBytesCompressionBypassed(),
        Ticker.BytesCompressionRejected => return tickerMetaBytesCompressionRejected(),
        Ticker.NumberBlockCompressionBypassed => return tickerMetaNumberBlockCompressionBypassed(),
        Ticker.NumberBlockCompressionRejected => return tickerMetaNumberBlockCompressionRejected(),
        Ticker.BytesDecompressedFrom => return tickerMetaBytesDecompressedFrom(),
        Ticker.BytesDecompressedTo => return tickerMetaBytesDecompressedTo(),
        Ticker.MergeOperationTotalTime => return tickerMetaMergeOperationTotalTime(),
        Ticker.FilterOperationTotalTime => return tickerMetaFilterOperationTotalTime(),
        Ticker.CompactionCpuTotalTime => return tickerMetaCompactionCpuTotalTime(),
        Ticker.RowCacheHit => return tickerMetaRowCacheHit(),
        Ticker.RowCacheMiss => return tickerMetaRowCacheMiss(),
        Ticker.ReadAmpEstimateUsefulBytes => return tickerMetaReadAmpEstimateUsefulBytes(),
        Ticker.ReadAmpTotalReadBytes => return tickerMetaReadAmpTotalReadBytes(),
        Ticker.NumberRateLimiterDrains => return tickerMetaNumberRateLimiterDrains(),
        Ticker.RateLimiterBytesRead => return tickerMetaRateLimiterBytesRead(),
        Ticker.RateLimiterBytesWrite => return tickerMetaRateLimiterBytesWrite(),
        Ticker.RateLimiterRequestsRead => return tickerMetaRateLimiterRequestsRead(),
        Ticker.RateLimiterRequestsWrite => return tickerMetaRateLimiterRequestsWrite(),
        Ticker.RateLimiterDelayedRequestsRead => return tickerMetaRateLimiterDelayedRequestsRead(),
        Ticker.RateLimiterDelayedRequestsWrite => return tickerMetaRateLimiterDelayedRequestsWrite(),
        Ticker.RateLimiterTotalWaitMicrosRead => return tickerMetaRateLimiterTotalWaitMicrosRead(),
        Ticker.RateLimiterTotalWaitMicrosWrite => return tickerMetaRateLimiterTotalWaitMicrosWrite(),
        Ticker.BlobDbNumPut => return tickerMetaBlobDbNumPut(),
        Ticker.BlobDbNumWrite => return tickerMetaBlobDbNumWrite(),
        Ticker.BlobDbNumGet => return tickerMetaBlobDbNumGet(),
        Ticker.BlobDbNumMultiget => return tickerMetaBlobDbNumMultiget(),
        Ticker.BlobDbNumSeek => return tickerMetaBlobDbNumSeek(),
        Ticker.BlobDbNumNext => return tickerMetaBlobDbNumNext(),
        Ticker.BlobDbNumPrev => return tickerMetaBlobDbNumPrev(),
        Ticker.BlobDbNumKeysWritten => return tickerMetaBlobDbNumKeysWritten(),
        Ticker.BlobDbNumKeysRead => return tickerMetaBlobDbNumKeysRead(),
        Ticker.BlobDbBytesWritten => return tickerMetaBlobDbBytesWritten(),
        Ticker.BlobDbBytesRead => return tickerMetaBlobDbBytesRead(),
        Ticker.BlobDbWriteInlinedDeprecated => return tickerMetaBlobDbWriteInlinedDeprecated(),
        Ticker.BlobDbWriteInlinedTtlDeprecated => return tickerMetaBlobDbWriteInlinedTtlDeprecated(),
        Ticker.BlobDbWriteBlob => return tickerMetaBlobDbWriteBlob(),
        Ticker.BlobDbWriteBlobTtl => return tickerMetaBlobDbWriteBlobTtl(),
        Ticker.BlobDbBlobFileBytesWritten => return tickerMetaBlobDbBlobFileBytesWritten(),
        Ticker.BlobDbBlobFileBytesRead => return tickerMetaBlobDbBlobFileBytesRead(),
        Ticker.BlobDbBlobFileSynced => return tickerMetaBlobDbBlobFileSynced(),
        Ticker.BlobDbBlobIndexExpiredCount => return tickerMetaBlobDbBlobIndexExpiredCount(),
        Ticker.BlobDbBlobIndexExpiredSize => return tickerMetaBlobDbBlobIndexExpiredSize(),
        Ticker.BlobDbBlobIndexEvictedCount => return tickerMetaBlobDbBlobIndexEvictedCount(),
        Ticker.BlobDbBlobIndexEvictedSize => return tickerMetaBlobDbBlobIndexEvictedSize(),
        Ticker.BlobDbGcNumFiles => return tickerMetaBlobDbGcNumFiles(),
        Ticker.BlobDbGcNumNewFiles => return tickerMetaBlobDbGcNumNewFiles(),
        Ticker.BlobDbGcFailures => return tickerMetaBlobDbGcFailures(),
        Ticker.BlobDbGcNumKeysRelocated => return tickerMetaBlobDbGcNumKeysRelocated(),
        Ticker.BlobDbGcBytesRelocated => return tickerMetaBlobDbGcBytesRelocated(),
        Ticker.BlobDbFifoNumFilesEvicted => return tickerMetaBlobDbFifoNumFilesEvicted(),
        Ticker.BlobDbFifoNumKeysEvicted => return tickerMetaBlobDbFifoNumKeysEvicted(),
        Ticker.BlobDbFifoBytesEvicted => return tickerMetaBlobDbFifoBytesEvicted(),
        Ticker.BlobDbCacheMiss => return tickerMetaBlobDbCacheMiss(),
        Ticker.BlobDbCacheHit => return tickerMetaBlobDbCacheHit(),
        Ticker.BlobDbCacheAdd => return tickerMetaBlobDbCacheAdd(),
        Ticker.BlobDbCacheAddFailures => return tickerMetaBlobDbCacheAddFailures(),
        Ticker.BlobDbCacheBytesRead => return tickerMetaBlobDbCacheBytesRead(),
        Ticker.BlobDbCacheBytesWrite => return tickerMetaBlobDbCacheBytesWrite(),
        Ticker.TxnPrepareMutexOverhead => return tickerMetaTxnPrepareMutexOverhead(),
        Ticker.TxnOldCommitMapMutexOverhead => return tickerMetaTxnOldCommitMapMutexOverhead(),
        Ticker.TxnDuplicateKeyOverhead => return tickerMetaTxnDuplicateKeyOverhead(),
        Ticker.TxnSnapshotMutexOverhead => return tickerMetaTxnSnapshotMutexOverhead(),
        Ticker.TxnGetTryAgain => return tickerMetaTxnGetTryAgain(),
        Ticker.FilesMarkedTrash => return tickerMetaFilesMarkedTrash(),
        Ticker.FilesDeletedFromTrashQueue => return tickerMetaFilesDeletedFromTrashQueue(),
        Ticker.FilesDeletedImmediately => return tickerMetaFilesDeletedImmediately(),
        Ticker.ErrorHandlerBgErrorCount => return tickerMetaErrorHandlerBgErrorCount(),
        Ticker.ErrorHandlerBgIoErrorCount => return tickerMetaErrorHandlerBgIoErrorCount(),
        Ticker.ErrorHandlerBgRetryableIoErrorCount => return tickerMetaErrorHandlerBgRetryableIoErrorCount(),
        Ticker.ErrorHandlerAutoresumeCount => return tickerMetaErrorHandlerAutoresumeCount(),
        Ticker.ErrorHandlerAutoresumeRetryTotalCount => return tickerMetaErrorHandlerAutoresumeRetryTotalCount(),
        Ticker.ErrorHandlerAutoresumeSuccessCount => return tickerMetaErrorHandlerAutoresumeSuccessCount(),
        Ticker.MemtablePayloadBytesAtFlush => return tickerMetaMemtablePayloadBytesAtFlush(),
        Ticker.MemtableGarbageBytesAtFlush => return tickerMetaMemtableGarbageBytesAtFlush(),
        Ticker.VerifyChecksumReadBytes => return tickerMetaVerifyChecksumReadBytes(),
        Ticker.BackupReadBytes => return tickerMetaBackupReadBytes(),
        Ticker.BackupWriteBytes => return tickerMetaBackupWriteBytes(),
        Ticker.RemoteCompactReadBytes => return tickerMetaRemoteCompactReadBytes(),
        Ticker.RemoteCompactWriteBytes => return tickerMetaRemoteCompactWriteBytes(),
        Ticker.RemoteCompactResumedBytes => return tickerMetaRemoteCompactResumedBytes(),
        Ticker.HotFileReadBytes => return tickerMetaHotFileReadBytes(),
        Ticker.WarmFileReadBytes => return tickerMetaWarmFileReadBytes(),
        Ticker.CoolFileReadBytes => return tickerMetaCoolFileReadBytes(),
        Ticker.ColdFileReadBytes => return tickerMetaColdFileReadBytes(),
        Ticker.IceFileReadBytes => return tickerMetaIceFileReadBytes(),
        Ticker.HotFileReadCount => return tickerMetaHotFileReadCount(),
        Ticker.WarmFileReadCount => return tickerMetaWarmFileReadCount(),
        Ticker.CoolFileReadCount => return tickerMetaCoolFileReadCount(),
        Ticker.ColdFileReadCount => return tickerMetaColdFileReadCount(),
        Ticker.IceFileReadCount => return tickerMetaIceFileReadCount(),
        Ticker.LastLevelReadBytes => return tickerMetaLastLevelReadBytes(),
        Ticker.LastLevelReadCount => return tickerMetaLastLevelReadCount(),
        Ticker.NonLastLevelReadBytes => return tickerMetaNonLastLevelReadBytes(),
        Ticker.NonLastLevelReadCount => return tickerMetaNonLastLevelReadCount(),
        Ticker.LastLevelSeekFiltered => return tickerMetaLastLevelSeekFiltered(),
        Ticker.LastLevelSeekFilterMatch => return tickerMetaLastLevelSeekFilterMatch(),
        Ticker.LastLevelSeekData => return tickerMetaLastLevelSeekData(),
        Ticker.LastLevelSeekDataUsefulNoFilter => return tickerMetaLastLevelSeekDataUsefulNoFilter(),
        Ticker.LastLevelSeekDataUsefulFilterMatch => return tickerMetaLastLevelSeekDataUsefulFilterMatch(),
        Ticker.NonLastLevelSeekFiltered => return tickerMetaNonLastLevelSeekFiltered(),
        Ticker.NonLastLevelSeekFilterMatch => return tickerMetaNonLastLevelSeekFilterMatch(),
        Ticker.NonLastLevelSeekData => return tickerMetaNonLastLevelSeekData(),
        Ticker.NonLastLevelSeekDataUsefulNoFilter => return tickerMetaNonLastLevelSeekDataUsefulNoFilter(),
        Ticker.NonLastLevelSeekDataUsefulFilterMatch => return tickerMetaNonLastLevelSeekDataUsefulFilterMatch(),
        Ticker.BlockChecksumComputeCount => return tickerMetaBlockChecksumComputeCount(),
        Ticker.BlockChecksumMismatchCount => return tickerMetaBlockChecksumMismatchCount(),
        Ticker.MultigetCoroutineCount => return tickerMetaMultigetCoroutineCount(),
        Ticker.ReadAsyncMicros => return tickerMetaReadAsyncMicros(),
        Ticker.AsyncReadErrorCount => return tickerMetaAsyncReadErrorCount(),
        Ticker.TableOpenPrefetchTailMiss => return tickerMetaTableOpenPrefetchTailMiss(),
        Ticker.TableOpenPrefetchTailHit => return tickerMetaTableOpenPrefetchTailHit(),
        Ticker.TimestampFilterTableChecked => return tickerMetaTimestampFilterTableChecked(),
        Ticker.TimestampFilterTableFiltered => return tickerMetaTimestampFilterTableFiltered(),
        Ticker.ReadaheadTrimmed => return tickerMetaReadaheadTrimmed(),
        Ticker.FifoMaxSizeCompactions => return tickerMetaFifoMaxSizeCompactions(),
        Ticker.FifoTtlCompactions => return tickerMetaFifoTtlCompactions(),
        Ticker.FifoChangeTemperatureCompactions => return tickerMetaFifoChangeTemperatureCompactions(),
        Ticker.PrefetchBytes => return tickerMetaPrefetchBytes(),
        Ticker.PrefetchBytesUseful => return tickerMetaPrefetchBytesUseful(),
        Ticker.PrefetchHits => return tickerMetaPrefetchHits(),
        Ticker.SstFooterCorruptionCount => return tickerMetaSstFooterCorruptionCount(),
        Ticker.FileReadCorruptionRetryCount => return tickerMetaFileReadCorruptionRetryCount(),
        Ticker.FileReadCorruptionRetrySuccessCount => return tickerMetaFileReadCorruptionRetrySuccessCount(),
        Ticker.NumberWbwiIngest => return tickerMetaNumberWbwiIngest(),
        Ticker.SstUserDefinedIndexLoadFailCount => return tickerMetaSstUserDefinedIndexLoadFailCount(),
        Ticker.MultiscanPrepareCalls => return tickerMetaMultiscanPrepareCalls(),
        Ticker.MultiscanPrepareErrors => return tickerMetaMultiscanPrepareErrors(),
        Ticker.MultiscanBlocksPrefetched => return tickerMetaMultiscanBlocksPrefetched(),
        Ticker.MultiscanBlocksFromCache => return tickerMetaMultiscanBlocksFromCache(),
        Ticker.MultiscanPrefetchBytes => return tickerMetaMultiscanPrefetchBytes(),
        Ticker.MultiscanPrefetchBlocksWasted => return tickerMetaMultiscanPrefetchBlocksWasted(),
        Ticker.MultiscanIoRequests => return tickerMetaMultiscanIoRequests(),
        Ticker.MultiscanIoCoalescedNonadjacent => return tickerMetaMultiscanIoCoalescedNonadjacent(),
        Ticker.MultiscanSeekErrors => return tickerMetaMultiscanSeekErrors(),
        Ticker.PrefetchMemoryBytesGranted => return tickerMetaPrefetchMemoryBytesGranted(),
        Ticker.PrefetchMemoryBytesReleased => return tickerMetaPrefetchMemoryBytesReleased(),
        Ticker.PrefetchMemoryRequestsBlocked => return tickerMetaPrefetchMemoryRequestsBlocked(),
        Ticker.ReadPathRangeTombstonesInserted => return tickerMetaReadPathRangeTombstonesInserted(),
        Ticker.ReadPathRangeTombstonesDiscarded => return tickerMetaReadPathRangeTombstonesDiscarded(),
        Ticker.FileOpenMetadataRetrieved => return tickerMetaFileOpenMetadataRetrieved(),
        Ticker.FileOpenMetadataPassed => return tickerMetaFileOpenMetadataPassed(),
        Ticker.ManifestValidationFailureCount => return tickerMetaManifestValidationFailureCount(),
        Ticker.FlushReasonWriteBufferFull => return tickerMetaFlushReasonWriteBufferFull(),
        Ticker.FlushReasonWriteBufferManager => return tickerMetaFlushReasonWriteBufferManager(),
        Ticker.FlushReasonMemtableMaxRangeDeletions => return tickerMetaFlushReasonMemtableMaxRangeDeletions(),
        Ticker.AtomicFlushRequestReasonWriteBufferFull => return tickerMetaAtomicFlushRequestReasonWriteBufferFull(),
        Ticker.AtomicFlushRequestReasonWriteBufferManager => return tickerMetaAtomicFlushRequestReasonWriteBufferManager(),
        Ticker.AtomicFlushRequestReasonMemtableMaxRangeDeletions => return tickerMetaAtomicFlushRequestReasonMemtableMaxRangeDeletions(),
        Ticker.AtomicFlushRequestReasonOther => return tickerMetaAtomicFlushRequestReasonOther(),
        Ticker.CheckpointReadBytes => return tickerMetaCheckpointReadBytes(),
        Ticker.CheckpointWriteBytes => return tickerMetaCheckpointWriteBytes(),
        Ticker.FileSubmitAsyncReadFallback => return tickerMetaFileSubmitAsyncReadFallback(),
    }
}

// Histogram DbGet: rocksdb.db.get.micros (core)
pub fn histogramMetaDbGet(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.DbGet, key: "rocksdb.db.get.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Histogram DbWrite: rocksdb.db.write.micros (core)
pub fn histogramMetaDbWrite(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.DbWrite, key: "rocksdb.db.write.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Histogram CompactionTime: rocksdb.compaction.times.micros (compaction)
pub fn histogramMetaCompactionTime(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.CompactionTime, key: "rocksdb.compaction.times.micros", unit: MetricUnit.Microseconds, subsystem: "compaction" };
}

// Histogram CompactionCpuTime: rocksdb.compaction.times.cpu_micros (compaction)
pub fn histogramMetaCompactionCpuTime(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.CompactionCpuTime, key: "rocksdb.compaction.times.cpu_micros", unit: MetricUnit.Microseconds, subsystem: "compaction" };
}

// Histogram SubcompactionSetupTime: rocksdb.subcompaction.setup.times.micros (compaction)
pub fn histogramMetaSubcompactionSetupTime(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.SubcompactionSetupTime, key: "rocksdb.subcompaction.setup.times.micros", unit: MetricUnit.Microseconds, subsystem: "compaction" };
}

// Histogram TableSyncMicros: rocksdb.table.sync.micros (sst)
pub fn histogramMetaTableSyncMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.TableSyncMicros, key: "rocksdb.table.sync.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram CompactionOutfileSyncMicros: rocksdb.compaction.outfile.sync.micros (compaction)
pub fn histogramMetaCompactionOutfileSyncMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.CompactionOutfileSyncMicros, key: "rocksdb.compaction.outfile.sync.micros", unit: MetricUnit.Microseconds, subsystem: "compaction" };
}

// Histogram WalFileSyncMicros: rocksdb.wal.file.sync.micros (wal)
pub fn histogramMetaWalFileSyncMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.WalFileSyncMicros, key: "rocksdb.wal.file.sync.micros", unit: MetricUnit.Microseconds, subsystem: "wal" };
}

// Histogram ManifestFileSyncMicros: rocksdb.manifest.file.sync.micros (sst)
pub fn histogramMetaManifestFileSyncMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.ManifestFileSyncMicros, key: "rocksdb.manifest.file.sync.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram TableOpenIoMicros: rocksdb.table.open.io.micros (sst)
pub fn histogramMetaTableOpenIoMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.TableOpenIoMicros, key: "rocksdb.table.open.io.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram DbMultiget: rocksdb.db.multiget.micros (core)
pub fn histogramMetaDbMultiget(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.DbMultiget, key: "rocksdb.db.multiget.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Histogram ReadBlockCompactionMicros: rocksdb.read.block.compaction.micros (compaction)
pub fn histogramMetaReadBlockCompactionMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.ReadBlockCompactionMicros, key: "rocksdb.read.block.compaction.micros", unit: MetricUnit.Microseconds, subsystem: "compaction" };
}

// Histogram ReadBlockGetMicros: rocksdb.read.block.get.micros (transaction)
pub fn histogramMetaReadBlockGetMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.ReadBlockGetMicros, key: "rocksdb.read.block.get.micros", unit: MetricUnit.Microseconds, subsystem: "transaction" };
}

// Histogram WriteRawBlockMicros: rocksdb.write.raw.block.micros (transaction)
pub fn histogramMetaWriteRawBlockMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.WriteRawBlockMicros, key: "rocksdb.write.raw.block.micros", unit: MetricUnit.Microseconds, subsystem: "transaction" };
}

// Histogram NumFilesInSingleCompaction: rocksdb.numfiles.in.singlecompaction (compaction)
pub fn histogramMetaNumFilesInSingleCompaction(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.NumFilesInSingleCompaction, key: "rocksdb.numfiles.in.singlecompaction", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Histogram DbSeek: rocksdb.db.seek.micros (core)
pub fn histogramMetaDbSeek(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.DbSeek, key: "rocksdb.db.seek.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Histogram WriteStall: rocksdb.db.write.stall (core)
pub fn histogramMetaWriteStall(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.WriteStall, key: "rocksdb.db.write.stall", unit: MetricUnit.Count, subsystem: "core" };
}

// Histogram SstReadMicros: rocksdb.sst.read.micros (sst)
pub fn histogramMetaSstReadMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.SstReadMicros, key: "rocksdb.sst.read.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram FileReadFlushMicros: rocksdb.file.read.flush.micros (memtable)
pub fn histogramMetaFileReadFlushMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileReadFlushMicros, key: "rocksdb.file.read.flush.micros", unit: MetricUnit.Microseconds, subsystem: "memtable" };
}

// Histogram FileReadCompactionMicros: rocksdb.file.read.compaction.micros (compaction)
pub fn histogramMetaFileReadCompactionMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileReadCompactionMicros, key: "rocksdb.file.read.compaction.micros", unit: MetricUnit.Microseconds, subsystem: "compaction" };
}

// Histogram FileReadDbOpenMicros: rocksdb.file.read.db.open.micros (sst)
pub fn histogramMetaFileReadDbOpenMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileReadDbOpenMicros, key: "rocksdb.file.read.db.open.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram FileReadGetMicros: rocksdb.file.read.get.micros (sst)
pub fn histogramMetaFileReadGetMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileReadGetMicros, key: "rocksdb.file.read.get.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram FileReadMultigetMicros: rocksdb.file.read.multiget.micros (sst)
pub fn histogramMetaFileReadMultigetMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileReadMultigetMicros, key: "rocksdb.file.read.multiget.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram FileReadDbIteratorMicros: rocksdb.file.read.db.iterator.micros (iterator)
pub fn histogramMetaFileReadDbIteratorMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileReadDbIteratorMicros, key: "rocksdb.file.read.db.iterator.micros", unit: MetricUnit.Microseconds, subsystem: "iterator" };
}

// Histogram FileReadVerifyDbChecksumMicros: rocksdb.file.read.verify.db.checksum.micros (sst)
pub fn histogramMetaFileReadVerifyDbChecksumMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileReadVerifyDbChecksumMicros, key: "rocksdb.file.read.verify.db.checksum.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram FileReadVerifyFileChecksumsMicros: rocksdb.file.read.verify.file.checksums.micros (sst)
pub fn histogramMetaFileReadVerifyFileChecksumsMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileReadVerifyFileChecksumsMicros, key: "rocksdb.file.read.verify.file.checksums.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram SstWriteMicros: rocksdb.sst.write.micros (sst)
pub fn histogramMetaSstWriteMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.SstWriteMicros, key: "rocksdb.sst.write.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram FileWriteFlushMicros: rocksdb.file.write.flush.micros (memtable)
pub fn histogramMetaFileWriteFlushMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileWriteFlushMicros, key: "rocksdb.file.write.flush.micros", unit: MetricUnit.Microseconds, subsystem: "memtable" };
}

// Histogram FileWriteCompactionMicros: rocksdb.file.write.compaction.micros (compaction)
pub fn histogramMetaFileWriteCompactionMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileWriteCompactionMicros, key: "rocksdb.file.write.compaction.micros", unit: MetricUnit.Microseconds, subsystem: "compaction" };
}

// Histogram FileWriteDbOpenMicros: rocksdb.file.write.db.open.micros (sst)
pub fn histogramMetaFileWriteDbOpenMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FileWriteDbOpenMicros, key: "rocksdb.file.write.db.open.micros", unit: MetricUnit.Microseconds, subsystem: "sst" };
}

// Histogram NumSubcompactionsScheduled: rocksdb.num.subcompactions.scheduled (compaction)
pub fn histogramMetaNumSubcompactionsScheduled(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.NumSubcompactionsScheduled, key: "rocksdb.num.subcompactions.scheduled", unit: MetricUnit.Count, subsystem: "compaction" };
}

// Histogram BytesPerRead: rocksdb.bytes.per.read (core)
pub fn histogramMetaBytesPerRead(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BytesPerRead, key: "rocksdb.bytes.per.read", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Histogram BytesPerWrite: rocksdb.bytes.per.write (core)
pub fn histogramMetaBytesPerWrite(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BytesPerWrite, key: "rocksdb.bytes.per.write", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Histogram BytesPerMultiget: rocksdb.bytes.per.multiget (core)
pub fn histogramMetaBytesPerMultiget(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BytesPerMultiget, key: "rocksdb.bytes.per.multiget", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Histogram CompressionTimesNanos: rocksdb.compression.times.nanos (core)
pub fn histogramMetaCompressionTimesNanos(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.CompressionTimesNanos, key: "rocksdb.compression.times.nanos", unit: MetricUnit.Nanoseconds, subsystem: "core" };
}

// Histogram DecompressionTimesNanos: rocksdb.decompression.times.nanos (core)
pub fn histogramMetaDecompressionTimesNanos(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.DecompressionTimesNanos, key: "rocksdb.decompression.times.nanos", unit: MetricUnit.Nanoseconds, subsystem: "core" };
}

// Histogram ReadNumMergeOperands: rocksdb.read.num.merge_operands (core)
pub fn histogramMetaReadNumMergeOperands(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.ReadNumMergeOperands, key: "rocksdb.read.num.merge_operands", unit: MetricUnit.Count, subsystem: "core" };
}

// Histogram BlobDbKeySize: rocksdb.blobdb.key.size (blobdb)
pub fn histogramMetaBlobDbKeySize(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbKeySize, key: "rocksdb.blobdb.key.size", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Histogram BlobDbValueSize: rocksdb.blobdb.value.size (blobdb)
pub fn histogramMetaBlobDbValueSize(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbValueSize, key: "rocksdb.blobdb.value.size", unit: MetricUnit.Bytes, subsystem: "blobdb" };
}

// Histogram BlobDbWriteMicros: rocksdb.blobdb.write.micros (blobdb)
pub fn histogramMetaBlobDbWriteMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbWriteMicros, key: "rocksdb.blobdb.write.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbGetMicros: rocksdb.blobdb.get.micros (blobdb)
pub fn histogramMetaBlobDbGetMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbGetMicros, key: "rocksdb.blobdb.get.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbMultigetMicros: rocksdb.blobdb.multiget.micros (blobdb)
pub fn histogramMetaBlobDbMultigetMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbMultigetMicros, key: "rocksdb.blobdb.multiget.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbSeekMicros: rocksdb.blobdb.seek.micros (blobdb)
pub fn histogramMetaBlobDbSeekMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbSeekMicros, key: "rocksdb.blobdb.seek.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbNextMicros: rocksdb.blobdb.next.micros (blobdb)
pub fn histogramMetaBlobDbNextMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbNextMicros, key: "rocksdb.blobdb.next.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbPrevMicros: rocksdb.blobdb.prev.micros (blobdb)
pub fn histogramMetaBlobDbPrevMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbPrevMicros, key: "rocksdb.blobdb.prev.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbBlobFileWriteMicros: rocksdb.blobdb.blob.file.write.micros (blobdb)
pub fn histogramMetaBlobDbBlobFileWriteMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbBlobFileWriteMicros, key: "rocksdb.blobdb.blob.file.write.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbBlobFileReadMicros: rocksdb.blobdb.blob.file.read.micros (blobdb)
pub fn histogramMetaBlobDbBlobFileReadMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbBlobFileReadMicros, key: "rocksdb.blobdb.blob.file.read.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbBlobFileSyncMicros: rocksdb.blobdb.blob.file.sync.micros (blobdb)
pub fn histogramMetaBlobDbBlobFileSyncMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbBlobFileSyncMicros, key: "rocksdb.blobdb.blob.file.sync.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbCompressionMicros: rocksdb.blobdb.compression.micros (blobdb)
pub fn histogramMetaBlobDbCompressionMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbCompressionMicros, key: "rocksdb.blobdb.compression.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram BlobDbDecompressionMicros: rocksdb.blobdb.decompression.micros (blobdb)
pub fn histogramMetaBlobDbDecompressionMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.BlobDbDecompressionMicros, key: "rocksdb.blobdb.decompression.micros", unit: MetricUnit.Microseconds, subsystem: "blobdb" };
}

// Histogram FlushTime: rocksdb.db.flush.micros (memtable)
pub fn histogramMetaFlushTime(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.FlushTime, key: "rocksdb.db.flush.micros", unit: MetricUnit.Microseconds, subsystem: "memtable" };
}

// Histogram SstBatchSize: rocksdb.sst.batch.size (sst)
pub fn histogramMetaSstBatchSize(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.SstBatchSize, key: "rocksdb.sst.batch.size", unit: MetricUnit.Bytes, subsystem: "sst" };
}

// Histogram MultigetIoBatchSize: rocksdb.multiget.io.batch.size (core)
pub fn histogramMetaMultigetIoBatchSize(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.MultigetIoBatchSize, key: "rocksdb.multiget.io.batch.size", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Histogram NumIndexAndFilterBlocksReadPerLevel: rocksdb.num.index.and.filter.blocks.read.per.level (filter)
pub fn histogramMetaNumIndexAndFilterBlocksReadPerLevel(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.NumIndexAndFilterBlocksReadPerLevel, key: "rocksdb.num.index.and.filter.blocks.read.per.level", unit: MetricUnit.Count, subsystem: "filter" };
}

// Histogram NumSstReadPerLevel: rocksdb.num.sst.read.per.level (sst)
pub fn histogramMetaNumSstReadPerLevel(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.NumSstReadPerLevel, key: "rocksdb.num.sst.read.per.level", unit: MetricUnit.Count, subsystem: "sst" };
}

// Histogram NumLevelReadPerMultiget: rocksdb.num.level.read.per.multiget (core)
pub fn histogramMetaNumLevelReadPerMultiget(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.NumLevelReadPerMultiget, key: "rocksdb.num.level.read.per.multiget", unit: MetricUnit.Count, subsystem: "core" };
}

// Histogram ErrorHandlerAutoresumeRetryCount: rocksdb.error.handler.autoresume.retry.count (core)
pub fn histogramMetaErrorHandlerAutoresumeRetryCount(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.ErrorHandlerAutoresumeRetryCount, key: "rocksdb.error.handler.autoresume.retry.count", unit: MetricUnit.Count, subsystem: "core" };
}

// Histogram AsyncReadBytes: rocksdb.async.read.bytes (core)
pub fn histogramMetaAsyncReadBytes(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.AsyncReadBytes, key: "rocksdb.async.read.bytes", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Histogram PollWaitMicros: rocksdb.poll.wait.micros (core)
pub fn histogramMetaPollWaitMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.PollWaitMicros, key: "rocksdb.poll.wait.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Histogram PrefetchedBytesDiscarded: rocksdb.prefetched.bytes.discarded (core)
pub fn histogramMetaPrefetchedBytesDiscarded(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.PrefetchedBytesDiscarded, key: "rocksdb.prefetched.bytes.discarded", unit: MetricUnit.Bytes, subsystem: "core" };
}

// Histogram AsyncPrefetchAbortMicros: rocksdb.async.prefetch.abort.micros (core)
pub fn histogramMetaAsyncPrefetchAbortMicros(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.AsyncPrefetchAbortMicros, key: "rocksdb.async.prefetch.abort.micros", unit: MetricUnit.Microseconds, subsystem: "core" };
}

// Histogram TableOpenPrefetchTailReadBytes: rocksdb.table.open.prefetch.tail.read.bytes (sst)
pub fn histogramMetaTableOpenPrefetchTailReadBytes(): HistogramMeta {
    return HistogramMeta { histogram: Histogram.TableOpenPrefetchTailReadBytes, key: "rocksdb.table.open.prefetch.tail.read.bytes", unit: MetricUnit.Bytes, subsystem: "sst" };
}

pub fn getHistogramMeta(h: Histogram): HistogramMeta {
    switch (h) {
        Histogram.DbGet => return histogramMetaDbGet(),
        Histogram.DbWrite => return histogramMetaDbWrite(),
        Histogram.CompactionTime => return histogramMetaCompactionTime(),
        Histogram.CompactionCpuTime => return histogramMetaCompactionCpuTime(),
        Histogram.SubcompactionSetupTime => return histogramMetaSubcompactionSetupTime(),
        Histogram.TableSyncMicros => return histogramMetaTableSyncMicros(),
        Histogram.CompactionOutfileSyncMicros => return histogramMetaCompactionOutfileSyncMicros(),
        Histogram.WalFileSyncMicros => return histogramMetaWalFileSyncMicros(),
        Histogram.ManifestFileSyncMicros => return histogramMetaManifestFileSyncMicros(),
        Histogram.TableOpenIoMicros => return histogramMetaTableOpenIoMicros(),
        Histogram.DbMultiget => return histogramMetaDbMultiget(),
        Histogram.ReadBlockCompactionMicros => return histogramMetaReadBlockCompactionMicros(),
        Histogram.ReadBlockGetMicros => return histogramMetaReadBlockGetMicros(),
        Histogram.WriteRawBlockMicros => return histogramMetaWriteRawBlockMicros(),
        Histogram.NumFilesInSingleCompaction => return histogramMetaNumFilesInSingleCompaction(),
        Histogram.DbSeek => return histogramMetaDbSeek(),
        Histogram.WriteStall => return histogramMetaWriteStall(),
        Histogram.SstReadMicros => return histogramMetaSstReadMicros(),
        Histogram.FileReadFlushMicros => return histogramMetaFileReadFlushMicros(),
        Histogram.FileReadCompactionMicros => return histogramMetaFileReadCompactionMicros(),
        Histogram.FileReadDbOpenMicros => return histogramMetaFileReadDbOpenMicros(),
        Histogram.FileReadGetMicros => return histogramMetaFileReadGetMicros(),
        Histogram.FileReadMultigetMicros => return histogramMetaFileReadMultigetMicros(),
        Histogram.FileReadDbIteratorMicros => return histogramMetaFileReadDbIteratorMicros(),
        Histogram.FileReadVerifyDbChecksumMicros => return histogramMetaFileReadVerifyDbChecksumMicros(),
        Histogram.FileReadVerifyFileChecksumsMicros => return histogramMetaFileReadVerifyFileChecksumsMicros(),
        Histogram.SstWriteMicros => return histogramMetaSstWriteMicros(),
        Histogram.FileWriteFlushMicros => return histogramMetaFileWriteFlushMicros(),
        Histogram.FileWriteCompactionMicros => return histogramMetaFileWriteCompactionMicros(),
        Histogram.FileWriteDbOpenMicros => return histogramMetaFileWriteDbOpenMicros(),
        Histogram.NumSubcompactionsScheduled => return histogramMetaNumSubcompactionsScheduled(),
        Histogram.BytesPerRead => return histogramMetaBytesPerRead(),
        Histogram.BytesPerWrite => return histogramMetaBytesPerWrite(),
        Histogram.BytesPerMultiget => return histogramMetaBytesPerMultiget(),
        Histogram.CompressionTimesNanos => return histogramMetaCompressionTimesNanos(),
        Histogram.DecompressionTimesNanos => return histogramMetaDecompressionTimesNanos(),
        Histogram.ReadNumMergeOperands => return histogramMetaReadNumMergeOperands(),
        Histogram.BlobDbKeySize => return histogramMetaBlobDbKeySize(),
        Histogram.BlobDbValueSize => return histogramMetaBlobDbValueSize(),
        Histogram.BlobDbWriteMicros => return histogramMetaBlobDbWriteMicros(),
        Histogram.BlobDbGetMicros => return histogramMetaBlobDbGetMicros(),
        Histogram.BlobDbMultigetMicros => return histogramMetaBlobDbMultigetMicros(),
        Histogram.BlobDbSeekMicros => return histogramMetaBlobDbSeekMicros(),
        Histogram.BlobDbNextMicros => return histogramMetaBlobDbNextMicros(),
        Histogram.BlobDbPrevMicros => return histogramMetaBlobDbPrevMicros(),
        Histogram.BlobDbBlobFileWriteMicros => return histogramMetaBlobDbBlobFileWriteMicros(),
        Histogram.BlobDbBlobFileReadMicros => return histogramMetaBlobDbBlobFileReadMicros(),
        Histogram.BlobDbBlobFileSyncMicros => return histogramMetaBlobDbBlobFileSyncMicros(),
        Histogram.BlobDbCompressionMicros => return histogramMetaBlobDbCompressionMicros(),
        Histogram.BlobDbDecompressionMicros => return histogramMetaBlobDbDecompressionMicros(),
        Histogram.FlushTime => return histogramMetaFlushTime(),
        Histogram.SstBatchSize => return histogramMetaSstBatchSize(),
        Histogram.MultigetIoBatchSize => return histogramMetaMultigetIoBatchSize(),
        Histogram.NumIndexAndFilterBlocksReadPerLevel => return histogramMetaNumIndexAndFilterBlocksReadPerLevel(),
        Histogram.NumSstReadPerLevel => return histogramMetaNumSstReadPerLevel(),
        Histogram.NumLevelReadPerMultiget => return histogramMetaNumLevelReadPerMultiget(),
        Histogram.ErrorHandlerAutoresumeRetryCount => return histogramMetaErrorHandlerAutoresumeRetryCount(),
        Histogram.AsyncReadBytes => return histogramMetaAsyncReadBytes(),
        Histogram.PollWaitMicros => return histogramMetaPollWaitMicros(),
        Histogram.PrefetchedBytesDiscarded => return histogramMetaPrefetchedBytesDiscarded(),
        Histogram.AsyncPrefetchAbortMicros => return histogramMetaAsyncPrefetchAbortMicros(),
        Histogram.TableOpenPrefetchTailReadBytes => return histogramMetaTableOpenPrefetchTailReadBytes(),
    }
}

// 'rocksdb.stats' - returns a multi-line string containing the data
// described by kCFStats followed by the data described by kDBStats.
pub fn propMetaSTATS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.stats", is_integer: false, description: "'rocksdb.stats' - returns a multi-line string containing the data described by kCFStats followed by the data described by kDBStats." };
}

// 'rocksdb.sstables' - returns a multi-line string summarizing current
// SST files.
pub fn propMetaSSTABLES(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.sstables", is_integer: false, description: "'rocksdb.sstables' - returns a multi-line string summarizing current SST files." };
}

// 'rocksdb.cfstats' - Both of 'rocksdb.cfstats-no-file-histogram' and
// 'rocksdb.cf-file-histogram' together. See below for description
// of the two.
pub fn propMetaCFSTATS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.CFSTATS", is_integer: false, description: "'rocksdb.cfstats' - Both of 'rocksdb.cfstats-no-file-histogram' and 'rocksdb.cf-file-histogram' together. See below for description of the t" };
}

// 'rocksdb.cfstats-no-file-histogram' - returns a multi-line string with
// general column family stats per-level over db's lifetime ('`L<n>`'),
// aggregated over db's lifetime ('Sum'), and aggregated over the
pub fn propMetaCFSTATS_NO_FILE_HISTOGRAM(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.cfstats-no-file-histogram", is_integer: false, description: "'rocksdb.cfstats-no-file-histogram' - returns a multi-line string with general column family stats per-level over db's lifetime ('`L<n>`'), " };
}

// 'rocksdb.cf-file-histogram' - print out how many file reads to every
// level, as well as the histogram of latency of single requests.
pub fn propMetaCF_FILE_HISTOGRAM(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.cf-file-histogram", is_integer: false, description: "'rocksdb.cf-file-histogram' - print out how many file reads to every level, as well as the histogram of latency of single requests." };
}

// 'rocksdb.dbstats' - returns a multi-line string with general database
// stats, both cumulative (over the db's lifetime) and interval (since
// the last retrieval of kDBStats).
pub fn propMetaDBSTATS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.dbstats", is_integer: false, description: "'rocksdb.dbstats' - returns a multi-line string with general database stats, both cumulative (over the db's lifetime) and interval (since th" };
}

// 'rocksdb.levelstats' - returns multi-line string containing the number
// of files per level and total size of each level (MB).
pub fn propMetaLEVELSTATS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.levelstats", is_integer: false, description: "'rocksdb.levelstats' - returns multi-line string containing the number of files per level and total size of each level (MB)." };
}

// 'rocksdb.num-immutable-mem-table' - returns number of immutable
// memtables that have not yet been flushed.
pub fn propMetaNUM_IMMUTABLE_MEM_TABLE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-immutable-mem-table", is_integer: true, description: "'rocksdb.num-immutable-mem-table' - returns number of immutable memtables that have not yet been flushed." };
}

// 'rocksdb.num-immutable-mem-table-flushed' - returns number of immutable
// memtables that have already been flushed.
pub fn propMetaNUM_IMMUTABLE_MEM_TABLE_FLUSHED(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-immutable-mem-table-flushed", is_integer: true, description: "'rocksdb.num-immutable-mem-table-flushed' - returns number of immutable memtables that have already been flushed." };
}

// 'rocksdb.mem-table-flush-pending' - returns 1 if a memtable flush is
// pending; otherwise, returns 0.
pub fn propMetaMEM_TABLE_FLUSH_PENDING(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.mem-table-flush-pending", is_integer: false, description: "'rocksdb.mem-table-flush-pending' - returns 1 if a memtable flush is pending; otherwise, returns 0." };
}

// 'rocksdb.num-running-flushes' - returns the number of currently running
// flushes.
pub fn propMetaNUM_RUNNING_FLUSHES(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-running-flushes", is_integer: true, description: "'rocksdb.num-running-flushes' - returns the number of currently running flushes." };
}

// 'rocksdb.compaction-pending' - returns 1 if at least one compaction is
// pending; otherwise, returns 0.
pub fn propMetaCOMPACTION_PENDING(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.compaction-pending", is_integer: false, description: "'rocksdb.compaction-pending' - returns 1 if at least one compaction is pending; otherwise, returns 0." };
}

// 'rocksdb.num-running-compactions' - returns the number of currently
// running compactions.
pub fn propMetaNUM_RUNNING_COMPACTIONS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-running-compactions", is_integer: true, description: "'rocksdb.num-running-compactions' - returns the number of currently running compactions." };
}

// 'rocksdb.background-errors' - returns accumulated number of background
// errors.
pub fn propMetaBACKGROUND_ERRORS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.background-errors", is_integer: false, description: "'rocksdb.background-errors' - returns accumulated number of background errors." };
}

// 'rocksdb.cur-size-active-mem-table' - returns approximate size of active
// memtable (bytes).
pub fn propMetaCUR_SIZE_ACTIVE_MEM_TABLE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.cur-size-active-mem-table", is_integer: true, description: "'rocksdb.cur-size-active-mem-table' - returns approximate size of active memtable (bytes)." };
}

// 'rocksdb.cur-size-all-mem-tables' - returns approximate size of active
// and unflushed immutable memtables (bytes).
pub fn propMetaCUR_SIZE_ALL_MEM_TABLES(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.cur-size-all-mem-tables", is_integer: true, description: "'rocksdb.cur-size-all-mem-tables' - returns approximate size of active and unflushed immutable memtables (bytes)." };
}

// 'rocksdb.size-all-mem-tables' - returns approximate size of active,
// unflushed immutable, and pinned immutable memtables (bytes).
pub fn propMetaSIZE_ALL_MEM_TABLES(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.size-all-mem-tables", is_integer: true, description: "'rocksdb.size-all-mem-tables' - returns approximate size of active, unflushed immutable, and pinned immutable memtables (bytes)." };
}

// 'rocksdb.num-entries-active-mem-table' - returns total number of entries
// in the active memtable.
pub fn propMetaNUM_ENTRIES_ACTIVE_MEM_TABLE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-entries-active-mem-table", is_integer: true, description: "'rocksdb.num-entries-active-mem-table' - returns total number of entries in the active memtable." };
}

// 'rocksdb.num-entries-imm-mem-tables' - returns total number of entries
// in the unflushed immutable memtables.
pub fn propMetaNUM_ENTRIES_IMM_MEM_TABLES(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-entries-imm-mem-tables", is_integer: true, description: "'rocksdb.num-entries-imm-mem-tables' - returns total number of entries in the unflushed immutable memtables." };
}

// 'rocksdb.num-deletes-active-mem-table' - returns total number of delete
// entries in the active memtable.
pub fn propMetaNUM_DELETES_ACTIVE_MEM_TABLE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-deletes-active-mem-table", is_integer: true, description: "'rocksdb.num-deletes-active-mem-table' - returns total number of delete entries in the active memtable." };
}

// 'rocksdb.num-deletes-imm-mem-tables' - returns total number of delete
// entries in the unflushed immutable memtables.
pub fn propMetaNUM_DELETES_IMM_MEM_TABLES(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-deletes-imm-mem-tables", is_integer: true, description: "'rocksdb.num-deletes-imm-mem-tables' - returns total number of delete entries in the unflushed immutable memtables." };
}

// 'rocksdb.estimate-num-keys' - returns estimated number of total keys in
// the active and unflushed immutable memtables and storage.
pub fn propMetaESTIMATE_NUM_KEYS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.estimate-num-keys", is_integer: true, description: "'rocksdb.estimate-num-keys' - returns estimated number of total keys in the active and unflushed immutable memtables and storage." };
}

// 'rocksdb.estimate-table-readers-mem' - returns estimated memory used for
// reading SST tables, excluding memory used in block cache (e.g.,
// filter and index blocks).
pub fn propMetaESTIMATE_TABLE_READERS_MEM(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.estimate-table-readers-mem", is_integer: true, description: "'rocksdb.estimate-table-readers-mem' - returns estimated memory used for reading SST tables, excluding memory used in block cache (e.g., fil" };
}

// 'rocksdb.is-file-deletions-enabled' - returns 0 if deletion of obsolete
// files is enabled; otherwise, returns a non-zero number.
pub fn propMetaIS_FILE_DELETIONS_ENABLED(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.is-file-deletions-enabled", is_integer: true, description: "'rocksdb.is-file-deletions-enabled' - returns 0 if deletion of obsolete files is enabled; otherwise, returns a non-zero number." };
}

// 'rocksdb.num-snapshots' - returns number of unreleased snapshots of the
// database.
pub fn propMetaNUM_SNAPSHOTS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-snapshots", is_integer: true, description: "'rocksdb.num-snapshots' - returns number of unreleased snapshots of the database." };
}

// 'rocksdb.oldest-snapshot-time' - returns number representing unix
// timestamp of oldest unreleased snapshot.
pub fn propMetaOLDEST_SNAPSHOT_TIME(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.oldest-snapshot-time", is_integer: false, description: "'rocksdb.oldest-snapshot-time' - returns number representing unix timestamp of oldest unreleased snapshot." };
}

// 'rocksdb.num-live-versions' - returns number of live versions. `Version`
// is an internal data structure. See version_set.h for details. More
// live versions often mean more SST files are prevented from being deleted,
pub fn propMetaNUM_LIVE_VERSIONS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.num-live-versions", is_integer: true, description: "'rocksdb.num-live-versions' - returns number of live versions. `Version` is an internal data structure. See version_set.h for details. More " };
}

// 'rocksdb.current-super-version-number' - returns number of current LSM
// version. It is a uint64_t integer number, incremented after there is
// any change to the LSM tree. The number is not preserved after restarting
pub fn propMetaCURRENT_SUPER_VERSION_NUMBER(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.current-super-version-number", is_integer: false, description: "'rocksdb.current-super-version-number' - returns number of current LSM version. It is a uint64_t integer number, incremented after there is " };
}

// 'rocksdb.estimate-live-data-size' - returns an estimate of the amount of
// live data in bytes.
pub fn propMetaESTIMATE_LIVE_DATA_SIZE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.estimate-live-data-size", is_integer: true, description: "'rocksdb.estimate-live-data-size' - returns an estimate of the amount of live data in bytes." };
}

// 'rocksdb.min-log-number-to-keep' - return the minimum log number of the
// log files that should be kept.
pub fn propMetaMIN_LOG_NUMBER_TO_KEEP(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.min-log-number-to-keep", is_integer: true, description: "'rocksdb.min-log-number-to-keep' - return the minimum log number of the log files that should be kept." };
}

// 'rocksdb.min-obsolete-sst-number-to-keep' - return the minimum file
// number for an obsolete SST to be kept. The max value of `uint64_t`
// will be returned if all obsolete files can be deleted.
pub fn propMetaMIN_OBSOLETE_SST_NUMBER_TO_KEEP(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.min-obsolete-sst-number-to-keep", is_integer: true, description: "'rocksdb.min-obsolete-sst-number-to-keep' - return the minimum file number for an obsolete SST to be kept. The max value of `uint64_t` will " };
}

// 'rocksdb.total-sst-files-size' - returns total size (bytes) of all SST
// files.
// WARNING: may slow down online queries if there are too many files.
pub fn propMetaTOTAL_SST_FILES_SIZE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.total-sst-files-size", is_integer: true, description: "'rocksdb.total-sst-files-size' - returns total size (bytes) of all SST files. WARNING: may slow down online queries if there are too many fi" };
}

// 'rocksdb.live-sst-files-size' - returns total size (bytes) of all SST
// files belong to the latest LSM tree.
pub fn propMetaLIVE_SST_FILES_SIZE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.live-sst-files-size", is_integer: true, description: "'rocksdb.live-sst-files-size' - returns total size (bytes) of all SST files belong to the latest LSM tree." };
}

// 'rocksdb.base-level' - returns number of level to which L0 data will be
// compacted.
pub fn propMetaBASE_LEVEL(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.base-level", is_integer: false, description: "'rocksdb.base-level' - returns number of level to which L0 data will be compacted." };
}

// 'rocksdb.aggregated-table-properties' - returns a string representation
// of the aggregated table properties of the target column family.
pub fn propMetaAGGREGATED_TABLE_PROPERTIES(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.aggregated-table-properties", is_integer: false, description: "'rocksdb.aggregated-table-properties' - returns a string representation of the aggregated table properties of the target column family." };
}

// 'rocksdb.actual-delayed-write-rate' - returns the current actual delayed
// write rate. 0 means no delay.
pub fn propMetaACTUAL_DELAYED_WRITE_RATE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.actual-delayed-write-rate", is_integer: true, description: "'rocksdb.actual-delayed-write-rate' - returns the current actual delayed write rate. 0 means no delay." };
}

// 'rocksdb.is-write-stopped' - Return 1 if write has been stopped.
pub fn propMetaIS_WRITE_STOPPED(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.is-write-stopped", is_integer: true, description: "'rocksdb.is-write-stopped' - Return 1 if write has been stopped." };
}

// 'rocksdb.estimate-oldest-key-time' - returns an estimation of
// oldest key timestamp in the DB. Currently only available for
// FIFO compaction with
pub fn propMetaESTIMATE_OLDEST_KEY_TIME(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.estimate-oldest-key-time", is_integer: true, description: "'rocksdb.estimate-oldest-key-time' - returns an estimation of oldest key timestamp in the DB. Currently only available for FIFO compaction w" };
}

// 'rocksdb.block-cache-capacity' - returns block cache capacity.
pub fn propMetaBLOCK_CACHE_CAPACITY(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.block-cache-capacity", is_integer: false, description: "'rocksdb.block-cache-capacity' - returns block cache capacity." };
}

// 'rocksdb.block-cache-usage' - returns the memory size for the entries
// residing in block cache.
pub fn propMetaBLOCK_CACHE_USAGE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.block-cache-usage", is_integer: false, description: "'rocksdb.block-cache-usage' - returns the memory size for the entries residing in block cache." };
}

// 'rocksdb.block-cache-pinned-usage' - returns the memory size for the
// entries being pinned.
pub fn propMetaBLOCK_CACHE_PINNED_USAGE(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.block-cache-pinned-usage", is_integer: false, description: "'rocksdb.block-cache-pinned-usage' - returns the memory size for the entries being pinned." };
}

// 'rocksdb.options-statistics' - returns multi-line string
// of options.statistics
pub fn propMetaOPTIONS_STATISTICS(): PropertyMeta {
    return PropertyMeta { key: "rocksdb.options-statistics", is_integer: false, description: "'rocksdb.options-statistics' - returns multi-line string of options.statistics" };
}

pub fn lookupPropertyMeta(key: []const u8): (PropertyMeta)? {
    if (std.mem.eql(u8, key, "rocksdb.stats")) { return propMetaSTATS(); }
    if (std.mem.eql(u8, key, "rocksdb.sstables")) { return propMetaSSTABLES(); }
    if (std.mem.eql(u8, key, "rocksdb.CFSTATS")) { return propMetaCFSTATS(); }
    if (std.mem.eql(u8, key, "rocksdb.cfstats-no-file-histogram")) { return propMetaCFSTATS_NO_FILE_HISTOGRAM(); }
    if (std.mem.eql(u8, key, "rocksdb.cf-file-histogram")) { return propMetaCF_FILE_HISTOGRAM(); }
    if (std.mem.eql(u8, key, "rocksdb.dbstats")) { return propMetaDBSTATS(); }
    if (std.mem.eql(u8, key, "rocksdb.levelstats")) { return propMetaLEVELSTATS(); }
    if (std.mem.eql(u8, key, "rocksdb.num-immutable-mem-table")) { return propMetaNUM_IMMUTABLE_MEM_TABLE(); }
    if (std.mem.eql(u8, key, "rocksdb.num-immutable-mem-table-flushed")) { return propMetaNUM_IMMUTABLE_MEM_TABLE_FLUSHED(); }
    if (std.mem.eql(u8, key, "rocksdb.mem-table-flush-pending")) { return propMetaMEM_TABLE_FLUSH_PENDING(); }
    if (std.mem.eql(u8, key, "rocksdb.num-running-flushes")) { return propMetaNUM_RUNNING_FLUSHES(); }
    if (std.mem.eql(u8, key, "rocksdb.compaction-pending")) { return propMetaCOMPACTION_PENDING(); }
    if (std.mem.eql(u8, key, "rocksdb.num-running-compactions")) { return propMetaNUM_RUNNING_COMPACTIONS(); }
    if (std.mem.eql(u8, key, "rocksdb.background-errors")) { return propMetaBACKGROUND_ERRORS(); }
    if (std.mem.eql(u8, key, "rocksdb.cur-size-active-mem-table")) { return propMetaCUR_SIZE_ACTIVE_MEM_TABLE(); }
    if (std.mem.eql(u8, key, "rocksdb.cur-size-all-mem-tables")) { return propMetaCUR_SIZE_ALL_MEM_TABLES(); }
    if (std.mem.eql(u8, key, "rocksdb.size-all-mem-tables")) { return propMetaSIZE_ALL_MEM_TABLES(); }
    if (std.mem.eql(u8, key, "rocksdb.num-entries-active-mem-table")) { return propMetaNUM_ENTRIES_ACTIVE_MEM_TABLE(); }
    if (std.mem.eql(u8, key, "rocksdb.num-entries-imm-mem-tables")) { return propMetaNUM_ENTRIES_IMM_MEM_TABLES(); }
    if (std.mem.eql(u8, key, "rocksdb.num-deletes-active-mem-table")) { return propMetaNUM_DELETES_ACTIVE_MEM_TABLE(); }
    if (std.mem.eql(u8, key, "rocksdb.num-deletes-imm-mem-tables")) { return propMetaNUM_DELETES_IMM_MEM_TABLES(); }
    if (std.mem.eql(u8, key, "rocksdb.estimate-num-keys")) { return propMetaESTIMATE_NUM_KEYS(); }
    if (std.mem.eql(u8, key, "rocksdb.estimate-table-readers-mem")) { return propMetaESTIMATE_TABLE_READERS_MEM(); }
    if (std.mem.eql(u8, key, "rocksdb.is-file-deletions-enabled")) { return propMetaIS_FILE_DELETIONS_ENABLED(); }
    if (std.mem.eql(u8, key, "rocksdb.num-snapshots")) { return propMetaNUM_SNAPSHOTS(); }
    if (std.mem.eql(u8, key, "rocksdb.oldest-snapshot-time")) { return propMetaOLDEST_SNAPSHOT_TIME(); }
    if (std.mem.eql(u8, key, "rocksdb.num-live-versions")) { return propMetaNUM_LIVE_VERSIONS(); }
    if (std.mem.eql(u8, key, "rocksdb.current-super-version-number")) { return propMetaCURRENT_SUPER_VERSION_NUMBER(); }
    if (std.mem.eql(u8, key, "rocksdb.estimate-live-data-size")) { return propMetaESTIMATE_LIVE_DATA_SIZE(); }
    if (std.mem.eql(u8, key, "rocksdb.min-log-number-to-keep")) { return propMetaMIN_LOG_NUMBER_TO_KEEP(); }
    if (std.mem.eql(u8, key, "rocksdb.min-obsolete-sst-number-to-keep")) { return propMetaMIN_OBSOLETE_SST_NUMBER_TO_KEEP(); }
    if (std.mem.eql(u8, key, "rocksdb.total-sst-files-size")) { return propMetaTOTAL_SST_FILES_SIZE(); }
    if (std.mem.eql(u8, key, "rocksdb.live-sst-files-size")) { return propMetaLIVE_SST_FILES_SIZE(); }
    if (std.mem.eql(u8, key, "rocksdb.base-level")) { return propMetaBASE_LEVEL(); }
    if (std.mem.eql(u8, key, "rocksdb.aggregated-table-properties")) { return propMetaAGGREGATED_TABLE_PROPERTIES(); }
    if (std.mem.eql(u8, key, "rocksdb.actual-delayed-write-rate")) { return propMetaACTUAL_DELAYED_WRITE_RATE(); }
    if (std.mem.eql(u8, key, "rocksdb.is-write-stopped")) { return propMetaIS_WRITE_STOPPED(); }
    if (std.mem.eql(u8, key, "rocksdb.estimate-oldest-key-time")) { return propMetaESTIMATE_OLDEST_KEY_TIME(); }
    if (std.mem.eql(u8, key, "rocksdb.block-cache-capacity")) { return propMetaBLOCK_CACHE_CAPACITY(); }
    if (std.mem.eql(u8, key, "rocksdb.block-cache-usage")) { return propMetaBLOCK_CACHE_USAGE(); }
    if (std.mem.eql(u8, key, "rocksdb.block-cache-pinned-usage")) { return propMetaBLOCK_CACHE_PINNED_USAGE(); }
    if (std.mem.eql(u8, key, "rocksdb.options-statistics")) { return propMetaOPTIONS_STATISTICS(); }
    return null;
}
