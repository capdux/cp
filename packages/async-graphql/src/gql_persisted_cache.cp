// APQ Persisted Queries, Parsed Document Cache, Response Cache, and Query Plan Cache DTOs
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

pub struct ParsedDocCacheConfig {
    pub capacity: usize = 1024;
    pub ttl_secs: u64 = 3600;
    pub enabled: bool = true;

    pub static fn init(): ParsedDocCacheConfig { return ParsedDocCacheConfig{}; }

    pub fn withCapacity(*_, val: usize): *ParsedDocCacheConfig {
        _.capacity = val;
        return _;
    }

    pub fn getCapacity(): usize {
        return _.capacity;
    }

    pub fn withTtlSecs(*_, val: u64): *ParsedDocCacheConfig {
        _.ttl_secs = val;
        return _;
    }

    pub fn getTtlSecs(): u64 {
        return _.ttl_secs;
    }

    pub fn withEnabled(*_, val: bool): *ParsedDocCacheConfig {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn reset(*_) {
        _.capacity = 1024;
        _.ttl_secs = 3600;
        _.enabled = true;
    }

    pub fn eql(other: ParsedDocCacheConfig): bool {
        if (_.capacity != other.capacity) { return false; }
        if (_.ttl_secs != other.ttl_secs) { return false; }
        if (_.enabled != other.enabled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"capacity\":")?;
        pushGqlU64(alloc, &out, _.capacity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ttl_secs\":")?;
        pushGqlU64(alloc, &out, _.ttl_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ParsedDocCacheStats {
    pub size: usize = 0;
    pub hits: u64 = 0;
    pub misses: u64 = 0;
    pub evictions: u64 = 0;

    pub static fn init(): ParsedDocCacheStats { return ParsedDocCacheStats{}; }

    pub fn withSize(*_, val: usize): *ParsedDocCacheStats {
        _.size = val;
        return _;
    }

    pub fn getSize(): usize {
        return _.size;
    }

    pub fn withHits(*_, val: u64): *ParsedDocCacheStats {
        _.hits = val;
        return _;
    }

    pub fn getHits(): u64 {
        return _.hits;
    }

    pub fn withMisses(*_, val: u64): *ParsedDocCacheStats {
        _.misses = val;
        return _;
    }

    pub fn getMisses(): u64 {
        return _.misses;
    }

    pub fn withEvictions(*_, val: u64): *ParsedDocCacheStats {
        _.evictions = val;
        return _;
    }

    pub fn getEvictions(): u64 {
        return _.evictions;
    }

    pub fn reset(*_) {
        _.size = 0;
        _.hits = 0;
        _.misses = 0;
        _.evictions = 0;
    }

    pub fn eql(other: ParsedDocCacheStats): bool {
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

pub struct ApqStorageEntry {
    pub sha256_hex: string = "";
    pub query_len: usize = 0;
    pub hit_count: u64 = 0;
    pub created_unix: i64 = 0;

    pub static fn init(): ApqStorageEntry { return ApqStorageEntry{}; }

    pub fn withSha256Hex(*_, val: string): *ApqStorageEntry {
        _.sha256_hex = val;
        return _;
    }

    pub fn getSha256Hex(): string {
        return _.sha256_hex;
    }

    pub fn withQueryLen(*_, val: usize): *ApqStorageEntry {
        _.query_len = val;
        return _;
    }

    pub fn getQueryLen(): usize {
        return _.query_len;
    }

    pub fn withHitCount(*_, val: u64): *ApqStorageEntry {
        _.hit_count = val;
        return _;
    }

    pub fn getHitCount(): u64 {
        return _.hit_count;
    }

    pub fn withCreatedUnix(*_, val: i64): *ApqStorageEntry {
        _.created_unix = val;
        return _;
    }

    pub fn getCreatedUnix(): i64 {
        return _.created_unix;
    }

    pub fn reset(*_) {
        _.sha256_hex = "";
        _.query_len = 0;
        _.hit_count = 0;
        _.created_unix = 0;
    }

    pub fn eql(other: ApqStorageEntry): bool {
        if (!std.mem.eql(u8, _.sha256_hex, other.sha256_hex)) { return false; }
        if (_.query_len != other.query_len) { return false; }
        if (_.hit_count != other.hit_count) { return false; }
        if (_.created_unix != other.created_unix) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"sha256_hex\":")?;
        appendEscapedJsonString(alloc, &out, _.sha256_hex)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"query_len\":")?;
        pushGqlU64(alloc, &out, _.query_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hit_count\":")?;
        pushGqlU64(alloc, &out, _.hit_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"created_unix\":")?;
        pushGqlI64(alloc, &out, _.created_unix as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ResponseCacheConfig {
    pub max_entries: usize = 4096;
    pub default_ttl_secs: u64 = 60;
    pub vary_by_auth: bool = true;
    pub enabled: bool = true;

    pub static fn init(): ResponseCacheConfig { return ResponseCacheConfig{}; }

    pub fn withMaxEntries(*_, val: usize): *ResponseCacheConfig {
        _.max_entries = val;
        return _;
    }

    pub fn getMaxEntries(): usize {
        return _.max_entries;
    }

    pub fn withDefaultTtlSecs(*_, val: u64): *ResponseCacheConfig {
        _.default_ttl_secs = val;
        return _;
    }

    pub fn getDefaultTtlSecs(): u64 {
        return _.default_ttl_secs;
    }

    pub fn withVaryByAuth(*_, val: bool): *ResponseCacheConfig {
        _.vary_by_auth = val;
        return _;
    }

    pub fn getVaryByAuth(): bool {
        return _.vary_by_auth;
    }

    pub fn withEnabled(*_, val: bool): *ResponseCacheConfig {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn reset(*_) {
        _.max_entries = 4096;
        _.default_ttl_secs = 60;
        _.vary_by_auth = true;
        _.enabled = true;
    }

    pub fn eql(other: ResponseCacheConfig): bool {
        if (_.max_entries != other.max_entries) { return false; }
        if (_.default_ttl_secs != other.default_ttl_secs) { return false; }
        if (_.vary_by_auth != other.vary_by_auth) { return false; }
        if (_.enabled != other.enabled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_entries\":")?;
        pushGqlU64(alloc, &out, _.max_entries as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"default_ttl_secs\":")?;
        pushGqlU64(alloc, &out, _.default_ttl_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"vary_by_auth\":")?;
        out.appendSlice(alloc, if (_.vary_by_auth) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ResponseCacheKeyMeta {
    pub operation_hash: u64 = 0;
    pub variables_hash: u64 = 0;
    pub scope_private: bool = false;
    pub ttl_secs: u64 = 60;

    pub static fn init(): ResponseCacheKeyMeta { return ResponseCacheKeyMeta{}; }

    pub fn withOperationHash(*_, val: u64): *ResponseCacheKeyMeta {
        _.operation_hash = val;
        return _;
    }

    pub fn getOperationHash(): u64 {
        return _.operation_hash;
    }

    pub fn withVariablesHash(*_, val: u64): *ResponseCacheKeyMeta {
        _.variables_hash = val;
        return _;
    }

    pub fn getVariablesHash(): u64 {
        return _.variables_hash;
    }

    pub fn withScopePrivate(*_, val: bool): *ResponseCacheKeyMeta {
        _.scope_private = val;
        return _;
    }

    pub fn getScopePrivate(): bool {
        return _.scope_private;
    }

    pub fn withTtlSecs(*_, val: u64): *ResponseCacheKeyMeta {
        _.ttl_secs = val;
        return _;
    }

    pub fn getTtlSecs(): u64 {
        return _.ttl_secs;
    }

    pub fn reset(*_) {
        _.operation_hash = 0;
        _.variables_hash = 0;
        _.scope_private = false;
        _.ttl_secs = 60;
    }

    pub fn eql(other: ResponseCacheKeyMeta): bool {
        if (_.operation_hash != other.operation_hash) { return false; }
        if (_.variables_hash != other.variables_hash) { return false; }
        if (_.scope_private != other.scope_private) { return false; }
        if (_.ttl_secs != other.ttl_secs) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"operation_hash\":")?;
        pushGqlU64(alloc, &out, _.operation_hash as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"variables_hash\":")?;
        pushGqlU64(alloc, &out, _.variables_hash as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"scope_private\":")?;
        out.appendSlice(alloc, if (_.scope_private) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ttl_secs\":")?;
        pushGqlU64(alloc, &out, _.ttl_secs as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ResponseCacheStats {
    pub entries: usize = 0;
    pub hits: u64 = 0;
    pub misses: u64 = 0;
    pub stale_hits: u64 = 0;
    pub bytes_stored: u64 = 0;

    pub static fn init(): ResponseCacheStats { return ResponseCacheStats{}; }

    pub fn withEntries(*_, val: usize): *ResponseCacheStats {
        _.entries = val;
        return _;
    }

    pub fn getEntries(): usize {
        return _.entries;
    }

    pub fn withHits(*_, val: u64): *ResponseCacheStats {
        _.hits = val;
        return _;
    }

    pub fn getHits(): u64 {
        return _.hits;
    }

    pub fn withMisses(*_, val: u64): *ResponseCacheStats {
        _.misses = val;
        return _;
    }

    pub fn getMisses(): u64 {
        return _.misses;
    }

    pub fn withStaleHits(*_, val: u64): *ResponseCacheStats {
        _.stale_hits = val;
        return _;
    }

    pub fn getStaleHits(): u64 {
        return _.stale_hits;
    }

    pub fn withBytesStored(*_, val: u64): *ResponseCacheStats {
        _.bytes_stored = val;
        return _;
    }

    pub fn getBytesStored(): u64 {
        return _.bytes_stored;
    }

    pub fn reset(*_) {
        _.entries = 0;
        _.hits = 0;
        _.misses = 0;
        _.stale_hits = 0;
        _.bytes_stored = 0;
    }

    pub fn eql(other: ResponseCacheStats): bool {
        if (_.entries != other.entries) { return false; }
        if (_.hits != other.hits) { return false; }
        if (_.misses != other.misses) { return false; }
        if (_.stale_hits != other.stale_hits) { return false; }
        if (_.bytes_stored != other.bytes_stored) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"entries\":")?;
        pushGqlU64(alloc, &out, _.entries as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hits\":")?;
        pushGqlU64(alloc, &out, _.hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"misses\":")?;
        pushGqlU64(alloc, &out, _.misses as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stale_hits\":")?;
        pushGqlU64(alloc, &out, _.stale_hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes_stored\":")?;
        pushGqlU64(alloc, &out, _.bytes_stored as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ValidationCacheEntry {
    pub doc_hash: u64 = 0;
    pub valid: bool = true;
    pub depth: usize = 0;
    pub complexity: usize = 0;

    pub static fn init(): ValidationCacheEntry { return ValidationCacheEntry{}; }

    pub fn withDocHash(*_, val: u64): *ValidationCacheEntry {
        _.doc_hash = val;
        return _;
    }

    pub fn getDocHash(): u64 {
        return _.doc_hash;
    }

    pub fn withValid(*_, val: bool): *ValidationCacheEntry {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withDepth(*_, val: usize): *ValidationCacheEntry {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn withComplexity(*_, val: usize): *ValidationCacheEntry {
        _.complexity = val;
        return _;
    }

    pub fn getComplexity(): usize {
        return _.complexity;
    }

    pub fn reset(*_) {
        _.doc_hash = 0;
        _.valid = true;
        _.depth = 0;
        _.complexity = 0;
    }

    pub fn eql(other: ValidationCacheEntry): bool {
        if (_.doc_hash != other.doc_hash) { return false; }
        if (_.valid != other.valid) { return false; }
        if (_.depth != other.depth) { return false; }
        if (_.complexity != other.complexity) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"doc_hash\":")?;
        pushGqlU64(alloc, &out, _.doc_hash as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"complexity\":")?;
        pushGqlU64(alloc, &out, _.complexity as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct QueryPlanCacheEntry {
    pub doc_hash: u64 = 0;
    pub fetch_steps: usize = 0;
    pub hits: u64 = 0;
    pub plan_bytes: usize = 0;

    pub static fn init(): QueryPlanCacheEntry { return QueryPlanCacheEntry{}; }

    pub fn withDocHash(*_, val: u64): *QueryPlanCacheEntry {
        _.doc_hash = val;
        return _;
    }

    pub fn getDocHash(): u64 {
        return _.doc_hash;
    }

    pub fn withFetchSteps(*_, val: usize): *QueryPlanCacheEntry {
        _.fetch_steps = val;
        return _;
    }

    pub fn getFetchSteps(): usize {
        return _.fetch_steps;
    }

    pub fn withHits(*_, val: u64): *QueryPlanCacheEntry {
        _.hits = val;
        return _;
    }

    pub fn getHits(): u64 {
        return _.hits;
    }

    pub fn withPlanBytes(*_, val: usize): *QueryPlanCacheEntry {
        _.plan_bytes = val;
        return _;
    }

    pub fn getPlanBytes(): usize {
        return _.plan_bytes;
    }

    pub fn reset(*_) {
        _.doc_hash = 0;
        _.fetch_steps = 0;
        _.hits = 0;
        _.plan_bytes = 0;
    }

    pub fn eql(other: QueryPlanCacheEntry): bool {
        if (_.doc_hash != other.doc_hash) { return false; }
        if (_.fetch_steps != other.fetch_steps) { return false; }
        if (_.hits != other.hits) { return false; }
        if (_.plan_bytes != other.plan_bytes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"doc_hash\":")?;
        pushGqlU64(alloc, &out, _.doc_hash as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fetch_steps\":")?;
        pushGqlU64(alloc, &out, _.fetch_steps as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hits\":")?;
        pushGqlU64(alloc, &out, _.hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"plan_bytes\":")?;
        pushGqlU64(alloc, &out, _.plan_bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CacheInvalidationRule {
    pub type_name: string = "";
    pub entity_id: string = "";
    pub cascade: bool = false;
    pub invalidated_keys: usize = 0;

    pub static fn init(): CacheInvalidationRule { return CacheInvalidationRule{}; }

    pub fn withTypeName(*_, val: string): *CacheInvalidationRule {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withEntityId(*_, val: string): *CacheInvalidationRule {
        _.entity_id = val;
        return _;
    }

    pub fn getEntityId(): string {
        return _.entity_id;
    }

    pub fn withCascade(*_, val: bool): *CacheInvalidationRule {
        _.cascade = val;
        return _;
    }

    pub fn getCascade(): bool {
        return _.cascade;
    }

    pub fn withInvalidatedKeys(*_, val: usize): *CacheInvalidationRule {
        _.invalidated_keys = val;
        return _;
    }

    pub fn getInvalidatedKeys(): usize {
        return _.invalidated_keys;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.entity_id = "";
        _.cascade = false;
        _.invalidated_keys = 0;
    }

    pub fn eql(other: CacheInvalidationRule): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.entity_id, other.entity_id)) { return false; }
        if (_.cascade != other.cascade) { return false; }
        if (_.invalidated_keys != other.invalidated_keys) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"entity_id\":")?;
        appendEscapedJsonString(alloc, &out, _.entity_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cascade\":")?;
        out.appendSlice(alloc, if (_.cascade) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"invalidated_keys\":")?;
        pushGqlU64(alloc, &out, _.invalidated_keys as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FragmentCacheStats {
    pub fragments_cached: usize = 0;
    pub hits: u64 = 0;
    pub misses: u64 = 0;

    pub static fn init(): FragmentCacheStats { return FragmentCacheStats{}; }

    pub fn withFragmentsCached(*_, val: usize): *FragmentCacheStats {
        _.fragments_cached = val;
        return _;
    }

    pub fn getFragmentsCached(): usize {
        return _.fragments_cached;
    }

    pub fn withHits(*_, val: u64): *FragmentCacheStats {
        _.hits = val;
        return _;
    }

    pub fn getHits(): u64 {
        return _.hits;
    }

    pub fn withMisses(*_, val: u64): *FragmentCacheStats {
        _.misses = val;
        return _;
    }

    pub fn getMisses(): u64 {
        return _.misses;
    }

    pub fn reset(*_) {
        _.fragments_cached = 0;
        _.hits = 0;
        _.misses = 0;
    }

    pub fn eql(other: FragmentCacheStats): bool {
        if (_.fragments_cached != other.fragments_cached) { return false; }
        if (_.hits != other.hits) { return false; }
        if (_.misses != other.misses) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"fragments_cached\":")?;
        pushGqlU64(alloc, &out, _.fragments_cached as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hits\":")?;
        pushGqlU64(alloc, &out, _.hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"misses\":")?;
        pushGqlU64(alloc, &out, _.misses as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SchemaSdlCacheMeta {
    pub sdl_hash: u64 = 0;
    pub sdl_bytes: usize = 0;
    pub federation_mode: bool = false;

    pub static fn init(): SchemaSdlCacheMeta { return SchemaSdlCacheMeta{}; }

    pub fn withSdlHash(*_, val: u64): *SchemaSdlCacheMeta {
        _.sdl_hash = val;
        return _;
    }

    pub fn getSdlHash(): u64 {
        return _.sdl_hash;
    }

    pub fn withSdlBytes(*_, val: usize): *SchemaSdlCacheMeta {
        _.sdl_bytes = val;
        return _;
    }

    pub fn getSdlBytes(): usize {
        return _.sdl_bytes;
    }

    pub fn withFederationMode(*_, val: bool): *SchemaSdlCacheMeta {
        _.federation_mode = val;
        return _;
    }

    pub fn getFederationMode(): bool {
        return _.federation_mode;
    }

    pub fn reset(*_) {
        _.sdl_hash = 0;
        _.sdl_bytes = 0;
        _.federation_mode = false;
    }

    pub fn eql(other: SchemaSdlCacheMeta): bool {
        if (_.sdl_hash != other.sdl_hash) { return false; }
        if (_.sdl_bytes != other.sdl_bytes) { return false; }
        if (_.federation_mode != other.federation_mode) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"sdl_hash\":")?;
        pushGqlU64(alloc, &out, _.sdl_hash as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sdl_bytes\":")?;
        pushGqlU64(alloc, &out, _.sdl_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"federation_mode\":")?;
        out.appendSlice(alloc, if (_.federation_mode) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MetricsExportConfig {
    pub prefix: string = "graphql";
    pub include_field_metrics: bool = false;
    pub histogram_buckets: usize = 12;

    pub static fn init(): MetricsExportConfig { return MetricsExportConfig{}; }

    pub fn withPrefix(*_, val: string): *MetricsExportConfig {
        _.prefix = val;
        return _;
    }

    pub fn getPrefix(): string {
        return _.prefix;
    }

    pub fn withIncludeFieldMetrics(*_, val: bool): *MetricsExportConfig {
        _.include_field_metrics = val;
        return _;
    }

    pub fn getIncludeFieldMetrics(): bool {
        return _.include_field_metrics;
    }

    pub fn withHistogramBuckets(*_, val: usize): *MetricsExportConfig {
        _.histogram_buckets = val;
        return _;
    }

    pub fn getHistogramBuckets(): usize {
        return _.histogram_buckets;
    }

    pub fn reset(*_) {
        _.prefix = "graphql";
        _.include_field_metrics = false;
        _.histogram_buckets = 12;
    }

    pub fn eql(other: MetricsExportConfig): bool {
        if (!std.mem.eql(u8, _.prefix, other.prefix)) { return false; }
        if (_.include_field_metrics != other.include_field_metrics) { return false; }
        if (_.histogram_buckets != other.histogram_buckets) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"prefix\":")?;
        appendEscapedJsonString(alloc, &out, _.prefix)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_field_metrics\":")?;
        out.appendSlice(alloc, if (_.include_field_metrics) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"histogram_buckets\":")?;
        pushGqlU64(alloc, &out, _.histogram_buckets as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct QueryCostBudget {
    pub max_cost: usize = 5000;
    pub estimated_cost: usize = 0;
    pub actual_cost: usize = 0;
    pub allowed: bool = true;

    pub static fn init(): QueryCostBudget { return QueryCostBudget{}; }

    pub fn withMaxCost(*_, val: usize): *QueryCostBudget {
        _.max_cost = val;
        return _;
    }

    pub fn getMaxCost(): usize {
        return _.max_cost;
    }

    pub fn withEstimatedCost(*_, val: usize): *QueryCostBudget {
        _.estimated_cost = val;
        return _;
    }

    pub fn getEstimatedCost(): usize {
        return _.estimated_cost;
    }

    pub fn withActualCost(*_, val: usize): *QueryCostBudget {
        _.actual_cost = val;
        return _;
    }

    pub fn getActualCost(): usize {
        return _.actual_cost;
    }

    pub fn withAllowed(*_, val: bool): *QueryCostBudget {
        _.allowed = val;
        return _;
    }

    pub fn getAllowed(): bool {
        return _.allowed;
    }

    pub fn reset(*_) {
        _.max_cost = 5000;
        _.estimated_cost = 0;
        _.actual_cost = 0;
        _.allowed = true;
    }

    pub fn eql(other: QueryCostBudget): bool {
        if (_.max_cost != other.max_cost) { return false; }
        if (_.estimated_cost != other.estimated_cost) { return false; }
        if (_.actual_cost != other.actual_cost) { return false; }
        if (_.allowed != other.allowed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_cost\":")?;
        pushGqlU64(alloc, &out, _.max_cost as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"estimated_cost\":")?;
        pushGqlU64(alloc, &out, _.estimated_cost as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"actual_cost\":")?;
        pushGqlU64(alloc, &out, _.actual_cost as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allowed\":")?;
        out.appendSlice(alloc, if (_.allowed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ExecutionDeadlineMeta {
    pub timeout_ms: u64 = 30000;
    pub elapsed_ms: u64 = 0;
    pub cancelled: bool = false;

    pub static fn init(): ExecutionDeadlineMeta { return ExecutionDeadlineMeta{}; }

    pub fn withTimeoutMs(*_, val: u64): *ExecutionDeadlineMeta {
        _.timeout_ms = val;
        return _;
    }

    pub fn getTimeoutMs(): u64 {
        return _.timeout_ms;
    }

    pub fn withElapsedMs(*_, val: u64): *ExecutionDeadlineMeta {
        _.elapsed_ms = val;
        return _;
    }

    pub fn getElapsedMs(): u64 {
        return _.elapsed_ms;
    }

    pub fn withCancelled(*_, val: bool): *ExecutionDeadlineMeta {
        _.cancelled = val;
        return _;
    }

    pub fn getCancelled(): bool {
        return _.cancelled;
    }

    pub fn reset(*_) {
        _.timeout_ms = 30000;
        _.elapsed_ms = 0;
        _.cancelled = false;
    }

    pub fn eql(other: ExecutionDeadlineMeta): bool {
        if (_.timeout_ms != other.timeout_ms) { return false; }
        if (_.elapsed_ms != other.elapsed_ms) { return false; }
        if (_.cancelled != other.cancelled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"timeout_ms\":")?;
        pushGqlU64(alloc, &out, _.timeout_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"elapsed_ms\":")?;
        pushGqlU64(alloc, &out, _.elapsed_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cancelled\":")?;
        out.appendSlice(alloc, if (_.cancelled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConcurrencyLimiterMeta {
    pub max_in_flight: usize = 256;
    pub current_in_flight: usize = 0;
    pub rejected: u64 = 0;

    pub static fn init(): ConcurrencyLimiterMeta { return ConcurrencyLimiterMeta{}; }

    pub fn withMaxInFlight(*_, val: usize): *ConcurrencyLimiterMeta {
        _.max_in_flight = val;
        return _;
    }

    pub fn getMaxInFlight(): usize {
        return _.max_in_flight;
    }

    pub fn withCurrentInFlight(*_, val: usize): *ConcurrencyLimiterMeta {
        _.current_in_flight = val;
        return _;
    }

    pub fn getCurrentInFlight(): usize {
        return _.current_in_flight;
    }

    pub fn withRejected(*_, val: u64): *ConcurrencyLimiterMeta {
        _.rejected = val;
        return _;
    }

    pub fn getRejected(): u64 {
        return _.rejected;
    }

    pub fn reset(*_) {
        _.max_in_flight = 256;
        _.current_in_flight = 0;
        _.rejected = 0;
    }

    pub fn eql(other: ConcurrencyLimiterMeta): bool {
        if (_.max_in_flight != other.max_in_flight) { return false; }
        if (_.current_in_flight != other.current_in_flight) { return false; }
        if (_.rejected != other.rejected) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_in_flight\":")?;
        pushGqlU64(alloc, &out, _.max_in_flight as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"current_in_flight\":")?;
        pushGqlU64(alloc, &out, _.current_in_flight as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"rejected\":")?;
        pushGqlU64(alloc, &out, _.rejected as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct TelemetrySnapshotDto {
    pub total_requests: u64 = 0;
    pub total_errors: u64 = 0;
    pub avg_latency_us: u64 = 0;
    pub p99_latency_us: u64 = 0;

    pub static fn init(): TelemetrySnapshotDto { return TelemetrySnapshotDto{}; }

    pub fn withTotalRequests(*_, val: u64): *TelemetrySnapshotDto {
        _.total_requests = val;
        return _;
    }

    pub fn getTotalRequests(): u64 {
        return _.total_requests;
    }

    pub fn withTotalErrors(*_, val: u64): *TelemetrySnapshotDto {
        _.total_errors = val;
        return _;
    }

    pub fn getTotalErrors(): u64 {
        return _.total_errors;
    }

    pub fn withAvgLatencyUs(*_, val: u64): *TelemetrySnapshotDto {
        _.avg_latency_us = val;
        return _;
    }

    pub fn getAvgLatencyUs(): u64 {
        return _.avg_latency_us;
    }

    pub fn withP99LatencyUs(*_, val: u64): *TelemetrySnapshotDto {
        _.p99_latency_us = val;
        return _;
    }

    pub fn getP99LatencyUs(): u64 {
        return _.p99_latency_us;
    }

    pub fn reset(*_) {
        _.total_requests = 0;
        _.total_errors = 0;
        _.avg_latency_us = 0;
        _.p99_latency_us = 0;
    }

    pub fn eql(other: TelemetrySnapshotDto): bool {
        if (_.total_requests != other.total_requests) { return false; }
        if (_.total_errors != other.total_errors) { return false; }
        if (_.avg_latency_us != other.avg_latency_us) { return false; }
        if (_.p99_latency_us != other.p99_latency_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"total_requests\":")?;
        pushGqlU64(alloc, &out, _.total_requests as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"total_errors\":")?;
        pushGqlU64(alloc, &out, _.total_errors as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"avg_latency_us\":")?;
        pushGqlU64(alloc, &out, _.avg_latency_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"p99_latency_us\":")?;
        pushGqlU64(alloc, &out, _.p99_latency_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

