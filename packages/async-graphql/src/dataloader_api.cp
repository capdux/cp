// DataLoader Batch Scheduling, Cache Policies (LRU / HashMap / NoCache), and Coalescing Metrics
const std = @import("std");
import { GqlErr, appendEscapedJsonString } from "./value.cp";

fn pushGqlU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushGqlI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct DataLoaderConfigDto {
    pub max_batch_size: usize = 1000;
    pub delay_ms: u64 = 1;
    pub cache_enabled: bool = true;
    pub batching_enabled: bool = true;
    pub lru_capacity: usize = 4096;

    pub static fn init(): DataLoaderConfigDto { return DataLoaderConfigDto{}; }

    pub fn withMaxBatchSize(*_, val: usize): *DataLoaderConfigDto {
        _.max_batch_size = val;
        return _;
    }

    pub fn getMaxBatchSize(): usize {
        return _.max_batch_size;
    }

    pub fn withDelayMs(*_, val: u64): *DataLoaderConfigDto {
        _.delay_ms = val;
        return _;
    }

    pub fn getDelayMs(): u64 {
        return _.delay_ms;
    }

    pub fn withCacheEnabled(*_, val: bool): *DataLoaderConfigDto {
        _.cache_enabled = val;
        return _;
    }

    pub fn getCacheEnabled(): bool {
        return _.cache_enabled;
    }

    pub fn withBatchingEnabled(*_, val: bool): *DataLoaderConfigDto {
        _.batching_enabled = val;
        return _;
    }

    pub fn getBatchingEnabled(): bool {
        return _.batching_enabled;
    }

    pub fn withLruCapacity(*_, val: usize): *DataLoaderConfigDto {
        _.lru_capacity = val;
        return _;
    }

    pub fn getLruCapacity(): usize {
        return _.lru_capacity;
    }

    pub fn reset(*_) {
        _.max_batch_size = 1000;
        _.delay_ms = 1;
        _.cache_enabled = true;
        _.batching_enabled = true;
        _.lru_capacity = 4096;
    }

    pub fn eql(other: DataLoaderConfigDto): bool {
        if (_.max_batch_size != other.max_batch_size) { return false; }
        if (_.delay_ms != other.delay_ms) { return false; }
        if (_.cache_enabled != other.cache_enabled) { return false; }
        if (_.batching_enabled != other.batching_enabled) { return false; }
        if (_.lru_capacity != other.lru_capacity) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_batch_size\":")?;
        pushGqlU64(alloc, &out, _.max_batch_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"delay_ms\":")?;
        pushGqlU64(alloc, &out, _.delay_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_enabled\":")?;
        out.appendSlice(alloc, if (_.cache_enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batching_enabled\":")?;
        out.appendSlice(alloc, if (_.batching_enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"lru_capacity\":")?;
        pushGqlU64(alloc, &out, _.lru_capacity as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchDispatchMetrics {
    pub batches_dispatched: u64 = 0;
    pub keys_loaded: u64 = 0;
    pub keys_deduplicated: u64 = 0;
    pub cache_hits: u64 = 0;
    pub cache_misses: u64 = 0;
    pub errors: u64 = 0;

    pub static fn init(): BatchDispatchMetrics { return BatchDispatchMetrics{}; }

    pub fn withBatchesDispatched(*_, val: u64): *BatchDispatchMetrics {
        _.batches_dispatched = val;
        return _;
    }

    pub fn getBatchesDispatched(): u64 {
        return _.batches_dispatched;
    }

    pub fn withKeysLoaded(*_, val: u64): *BatchDispatchMetrics {
        _.keys_loaded = val;
        return _;
    }

    pub fn getKeysLoaded(): u64 {
        return _.keys_loaded;
    }

    pub fn withKeysDeduplicated(*_, val: u64): *BatchDispatchMetrics {
        _.keys_deduplicated = val;
        return _;
    }

    pub fn getKeysDeduplicated(): u64 {
        return _.keys_deduplicated;
    }

    pub fn withCacheHits(*_, val: u64): *BatchDispatchMetrics {
        _.cache_hits = val;
        return _;
    }

    pub fn getCacheHits(): u64 {
        return _.cache_hits;
    }

    pub fn withCacheMisses(*_, val: u64): *BatchDispatchMetrics {
        _.cache_misses = val;
        return _;
    }

    pub fn getCacheMisses(): u64 {
        return _.cache_misses;
    }

    pub fn withErrors(*_, val: u64): *BatchDispatchMetrics {
        _.errors = val;
        return _;
    }

    pub fn getErrors(): u64 {
        return _.errors;
    }

    pub fn reset(*_) {
        _.batches_dispatched = 0;
        _.keys_loaded = 0;
        _.keys_deduplicated = 0;
        _.cache_hits = 0;
        _.cache_misses = 0;
        _.errors = 0;
    }

    pub fn eql(other: BatchDispatchMetrics): bool {
        if (_.batches_dispatched != other.batches_dispatched) { return false; }
        if (_.keys_loaded != other.keys_loaded) { return false; }
        if (_.keys_deduplicated != other.keys_deduplicated) { return false; }
        if (_.cache_hits != other.cache_hits) { return false; }
        if (_.cache_misses != other.cache_misses) { return false; }
        if (_.errors != other.errors) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"batches_dispatched\":")?;
        pushGqlU64(alloc, &out, _.batches_dispatched as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"keys_loaded\":")?;
        pushGqlU64(alloc, &out, _.keys_loaded as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"keys_deduplicated\":")?;
        pushGqlU64(alloc, &out, _.keys_deduplicated as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_hits\":")?;
        pushGqlU64(alloc, &out, _.cache_hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_misses\":")?;
        pushGqlU64(alloc, &out, _.cache_misses as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"errors\":")?;
        pushGqlU64(alloc, &out, _.errors as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct LruCacheStats {
    pub capacity: usize = 1024;
    pub size: usize = 0;
    pub hits: u64 = 0;
    pub misses: u64 = 0;
    pub evictions: u64 = 0;

    pub static fn init(): LruCacheStats { return LruCacheStats{}; }

    pub fn withCapacity(*_, val: usize): *LruCacheStats {
        _.capacity = val;
        return _;
    }

    pub fn getCapacity(): usize {
        return _.capacity;
    }

    pub fn withSize(*_, val: usize): *LruCacheStats {
        _.size = val;
        return _;
    }

    pub fn getSize(): usize {
        return _.size;
    }

    pub fn withHits(*_, val: u64): *LruCacheStats {
        _.hits = val;
        return _;
    }

    pub fn getHits(): u64 {
        return _.hits;
    }

    pub fn withMisses(*_, val: u64): *LruCacheStats {
        _.misses = val;
        return _;
    }

    pub fn getMisses(): u64 {
        return _.misses;
    }

    pub fn withEvictions(*_, val: u64): *LruCacheStats {
        _.evictions = val;
        return _;
    }

    pub fn getEvictions(): u64 {
        return _.evictions;
    }

    pub fn reset(*_) {
        _.capacity = 1024;
        _.size = 0;
        _.hits = 0;
        _.misses = 0;
        _.evictions = 0;
    }

    pub fn eql(other: LruCacheStats): bool {
        if (_.capacity != other.capacity) { return false; }
        if (_.size != other.size) { return false; }
        if (_.hits != other.hits) { return false; }
        if (_.misses != other.misses) { return false; }
        if (_.evictions != other.evictions) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"capacity\":")?;
        pushGqlU64(alloc, &out, _.capacity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"size\":")?;
        pushGqlU64(alloc, &out, _.size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hits\":")?;
        pushGqlU64(alloc, &out, _.hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"misses\":")?;
        pushGqlU64(alloc, &out, _.misses as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"evictions\":")?;
        pushGqlU64(alloc, &out, _.evictions as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct LoaderQueueSnapshot {
    pub pending_keys: usize = 0;
    pub in_flight_batches: usize = 0;
    pub max_queue_seen: usize = 0;
    pub flushed_batches: u64 = 0;

    pub static fn init(): LoaderQueueSnapshot { return LoaderQueueSnapshot{}; }

    pub fn withPendingKeys(*_, val: usize): *LoaderQueueSnapshot {
        _.pending_keys = val;
        return _;
    }

    pub fn getPendingKeys(): usize {
        return _.pending_keys;
    }

    pub fn withInFlightBatches(*_, val: usize): *LoaderQueueSnapshot {
        _.in_flight_batches = val;
        return _;
    }

    pub fn getInFlightBatches(): usize {
        return _.in_flight_batches;
    }

    pub fn withMaxQueueSeen(*_, val: usize): *LoaderQueueSnapshot {
        _.max_queue_seen = val;
        return _;
    }

    pub fn getMaxQueueSeen(): usize {
        return _.max_queue_seen;
    }

    pub fn withFlushedBatches(*_, val: u64): *LoaderQueueSnapshot {
        _.flushed_batches = val;
        return _;
    }

    pub fn getFlushedBatches(): u64 {
        return _.flushed_batches;
    }

    pub fn reset(*_) {
        _.pending_keys = 0;
        _.in_flight_batches = 0;
        _.max_queue_seen = 0;
        _.flushed_batches = 0;
    }

    pub fn eql(other: LoaderQueueSnapshot): bool {
        if (_.pending_keys != other.pending_keys) { return false; }
        if (_.in_flight_batches != other.in_flight_batches) { return false; }
        if (_.max_queue_seen != other.max_queue_seen) { return false; }
        if (_.flushed_batches != other.flushed_batches) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"pending_keys\":")?;
        pushGqlU64(alloc, &out, _.pending_keys as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"in_flight_batches\":")?;
        pushGqlU64(alloc, &out, _.in_flight_batches as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_queue_seen\":")?;
        pushGqlU64(alloc, &out, _.max_queue_seen as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"flushed_batches\":")?;
        pushGqlU64(alloc, &out, _.flushed_batches as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CoalescedKeyStats {
    pub unique_keys: usize = 0;
    pub duplicate_requests: usize = 0;
    pub saved_roundtrips: u64 = 0;

    pub static fn init(): CoalescedKeyStats { return CoalescedKeyStats{}; }

    pub fn withUniqueKeys(*_, val: usize): *CoalescedKeyStats {
        _.unique_keys = val;
        return _;
    }

    pub fn getUniqueKeys(): usize {
        return _.unique_keys;
    }

    pub fn withDuplicateRequests(*_, val: usize): *CoalescedKeyStats {
        _.duplicate_requests = val;
        return _;
    }

    pub fn getDuplicateRequests(): usize {
        return _.duplicate_requests;
    }

    pub fn withSavedRoundtrips(*_, val: u64): *CoalescedKeyStats {
        _.saved_roundtrips = val;
        return _;
    }

    pub fn getSavedRoundtrips(): u64 {
        return _.saved_roundtrips;
    }

    pub fn reset(*_) {
        _.unique_keys = 0;
        _.duplicate_requests = 0;
        _.saved_roundtrips = 0;
    }

    pub fn eql(other: CoalescedKeyStats): bool {
        if (_.unique_keys != other.unique_keys) { return false; }
        if (_.duplicate_requests != other.duplicate_requests) { return false; }
        if (_.saved_roundtrips != other.saved_roundtrips) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"unique_keys\":")?;
        pushGqlU64(alloc, &out, _.unique_keys as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duplicate_requests\":")?;
        pushGqlU64(alloc, &out, _.duplicate_requests as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"saved_roundtrips\":")?;
        pushGqlU64(alloc, &out, _.saved_roundtrips as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct LoaderErrorRecord {
    pub batch_id: u64 = 0;
    pub key_count: usize = 0;
    pub error_msg: string = "";
    pub retryable: bool = false;

    pub static fn init(): LoaderErrorRecord { return LoaderErrorRecord{}; }

    pub fn withBatchId(*_, val: u64): *LoaderErrorRecord {
        _.batch_id = val;
        return _;
    }

    pub fn getBatchId(): u64 {
        return _.batch_id;
    }

    pub fn withKeyCount(*_, val: usize): *LoaderErrorRecord {
        _.key_count = val;
        return _;
    }

    pub fn getKeyCount(): usize {
        return _.key_count;
    }

    pub fn withErrorMsg(*_, val: string): *LoaderErrorRecord {
        _.error_msg = val;
        return _;
    }

    pub fn getErrorMsg(): string {
        return _.error_msg;
    }

    pub fn withRetryable(*_, val: bool): *LoaderErrorRecord {
        _.retryable = val;
        return _;
    }

    pub fn getRetryable(): bool {
        return _.retryable;
    }

    pub fn reset(*_) {
        _.batch_id = 0;
        _.key_count = 0;
        _.error_msg = "";
        _.retryable = false;
    }

    pub fn eql(other: LoaderErrorRecord): bool {
        if (_.batch_id != other.batch_id) { return false; }
        if (_.key_count != other.key_count) { return false; }
        if (!std.mem.eql(u8, _.error_msg, other.error_msg)) { return false; }
        if (_.retryable != other.retryable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"batch_id\":")?;
        pushGqlU64(alloc, &out, _.batch_id as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key_count\":")?;
        pushGqlU64(alloc, &out, _.key_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_msg\":")?;
        appendEscapedJsonString(alloc, &out, _.error_msg)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"retryable\":")?;
        out.appendSlice(alloc, if (_.retryable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CacheInvalidationEvent {
    pub loader_name: string = "";
    pub key: string = "";
    pub cleared_all: bool = false;
    pub timestamp_ms: u64 = 0;

    pub static fn init(): CacheInvalidationEvent { return CacheInvalidationEvent{}; }

    pub fn withLoaderName(*_, val: string): *CacheInvalidationEvent {
        _.loader_name = val;
        return _;
    }

    pub fn getLoaderName(): string {
        return _.loader_name;
    }

    pub fn withKey(*_, val: string): *CacheInvalidationEvent {
        _.key = val;
        return _;
    }

    pub fn getKey(): string {
        return _.key;
    }

    pub fn withClearedAll(*_, val: bool): *CacheInvalidationEvent {
        _.cleared_all = val;
        return _;
    }

    pub fn getClearedAll(): bool {
        return _.cleared_all;
    }

    pub fn withTimestampMs(*_, val: u64): *CacheInvalidationEvent {
        _.timestamp_ms = val;
        return _;
    }

    pub fn getTimestampMs(): u64 {
        return _.timestamp_ms;
    }

    pub fn reset(*_) {
        _.loader_name = "";
        _.key = "";
        _.cleared_all = false;
        _.timestamp_ms = 0;
    }

    pub fn eql(other: CacheInvalidationEvent): bool {
        if (!std.mem.eql(u8, _.loader_name, other.loader_name)) { return false; }
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (_.cleared_all != other.cleared_all) { return false; }
        if (_.timestamp_ms != other.timestamp_ms) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"loader_name\":")?;
        appendEscapedJsonString(alloc, &out, _.loader_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key\":")?;
        appendEscapedJsonString(alloc, &out, _.key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cleared_all\":")?;
        out.appendSlice(alloc, if (_.cleared_all) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ms\":")?;
        pushGqlU64(alloc, &out, _.timestamp_ms as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BatchLatencyRecord {
    pub loader_name: string = "";
    pub batch_size: usize = 0;
    pub duration_us: u64 = 0;
    pub cache_hit_ratio_bps: u32 = 0;

    pub static fn init(): BatchLatencyRecord { return BatchLatencyRecord{}; }

    pub fn withLoaderName(*_, val: string): *BatchLatencyRecord {
        _.loader_name = val;
        return _;
    }

    pub fn getLoaderName(): string {
        return _.loader_name;
    }

    pub fn withBatchSize(*_, val: usize): *BatchLatencyRecord {
        _.batch_size = val;
        return _;
    }

    pub fn getBatchSize(): usize {
        return _.batch_size;
    }

    pub fn withDurationUs(*_, val: u64): *BatchLatencyRecord {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn withCacheHitRatioBps(*_, val: u32): *BatchLatencyRecord {
        _.cache_hit_ratio_bps = val;
        return _;
    }

    pub fn getCacheHitRatioBps(): u32 {
        return _.cache_hit_ratio_bps;
    }

    pub fn reset(*_) {
        _.loader_name = "";
        _.batch_size = 0;
        _.duration_us = 0;
        _.cache_hit_ratio_bps = 0;
    }

    pub fn eql(other: BatchLatencyRecord): bool {
        if (!std.mem.eql(u8, _.loader_name, other.loader_name)) { return false; }
        if (_.batch_size != other.batch_size) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        if (_.cache_hit_ratio_bps != other.cache_hit_ratio_bps) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"loader_name\":")?;
        appendEscapedJsonString(alloc, &out, _.loader_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batch_size\":")?;
        pushGqlU64(alloc, &out, _.batch_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_hit_ratio_bps\":")?;
        pushGqlU64(alloc, &out, _.cache_hit_ratio_bps as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MultiLoaderRegistry {
    pub loader_count: usize = 0;
    pub total_batches: u64 = 0;
    pub total_keys: u64 = 0;

    pub static fn init(): MultiLoaderRegistry { return MultiLoaderRegistry{}; }

    pub fn withLoaderCount(*_, val: usize): *MultiLoaderRegistry {
        _.loader_count = val;
        return _;
    }

    pub fn getLoaderCount(): usize {
        return _.loader_count;
    }

    pub fn withTotalBatches(*_, val: u64): *MultiLoaderRegistry {
        _.total_batches = val;
        return _;
    }

    pub fn getTotalBatches(): u64 {
        return _.total_batches;
    }

    pub fn withTotalKeys(*_, val: u64): *MultiLoaderRegistry {
        _.total_keys = val;
        return _;
    }

    pub fn getTotalKeys(): u64 {
        return _.total_keys;
    }

    pub fn reset(*_) {
        _.loader_count = 0;
        _.total_batches = 0;
        _.total_keys = 0;
    }

    pub fn eql(other: MultiLoaderRegistry): bool {
        if (_.loader_count != other.loader_count) { return false; }
        if (_.total_batches != other.total_batches) { return false; }
        if (_.total_keys != other.total_keys) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"loader_count\":")?;
        pushGqlU64(alloc, &out, _.loader_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_batches\":")?;
        pushGqlU64(alloc, &out, _.total_batches as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_keys\":")?;
        pushGqlU64(alloc, &out, _.total_keys as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PrefetchHintDto {
    pub loader_name: string = "";
    pub key_count: usize = 0;
    pub priority: u8 = 0;

    pub static fn init(): PrefetchHintDto { return PrefetchHintDto{}; }

    pub fn withLoaderName(*_, val: string): *PrefetchHintDto {
        _.loader_name = val;
        return _;
    }

    pub fn getLoaderName(): string {
        return _.loader_name;
    }

    pub fn withKeyCount(*_, val: usize): *PrefetchHintDto {
        _.key_count = val;
        return _;
    }

    pub fn getKeyCount(): usize {
        return _.key_count;
    }

    pub fn withPriority(*_, val: u8): *PrefetchHintDto {
        _.priority = val;
        return _;
    }

    pub fn getPriority(): u8 {
        return _.priority;
    }

    pub fn reset(*_) {
        _.loader_name = "";
        _.key_count = 0;
        _.priority = 0;
    }

    pub fn eql(other: PrefetchHintDto): bool {
        if (!std.mem.eql(u8, _.loader_name, other.loader_name)) { return false; }
        if (_.key_count != other.key_count) { return false; }
        if (_.priority != other.priority) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"loader_name\":")?;
        appendEscapedJsonString(alloc, &out, _.loader_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key_count\":")?;
        pushGqlU64(alloc, &out, _.key_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"priority\":")?;
        pushGqlU64(alloc, &out, _.priority as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

