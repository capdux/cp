// @agent/memoryGraph — Pure-CP, zero-FFI multi-tenant AI Agent bi-temporal
// knowledge graph & episodic memory engine with functional fact conflict supersession,
// time-travel multi-hop BFS subgraph retrieval, shortest path reasoning, compact LLM
// context rendering, Markdown operations reports, and RFC 8878 Zstd ("MGR1") cold archive.
//
// Architecture:
//   1. Multi-Tenant Entities & Bi-Temporal Directed Relations (`MemoryGraphHub`):
//      - Physically isolated tenant graph partitions with typed entities (`upsertEntity`),
//        versioned attributes, confidence scores (0..10,000 bps), and bi-temporal directed
//        relation edges carrying validity intervals `[valid_from_ms, valid_until_ms)` plus
//        recording timestamp `recorded_at_ms` and episodic provenance `source_episode_id`.
//   2. Functional Fact Conflict Supersession (`assertFunctionalFact`):
//      - For single-valued functional predicates (e.g. `prefers_model`, `owned_by`,
//        `current_role`, `primary_region`), asserting a new fact automatically closes any
//        overlapping active relation on `(tenant, source_id, relation)` by setting
//        `valid_until_ms = new_valid_from_ms`, transitioning status to `Superseded`, and
//        linking `superseded_by_edge_id` so full temporal lineage is preserved without loss.
//   3. Time-Travel Multi-Hop BFS Subgraph & Shortest Path (`traverseNeighborhood` /
//      `findShortestPath` / `renderSubgraphContext`):
//      - Evaluates graph topology at any historical timestamp `as_of_ms` using bounded-depth,
//        cycle-safe BFS traversal with direction, relation-type, and confidence filters.
//      - Finds shortest directed/undirected relation chains between entities at `as_of_ms`.
//      - Renders deterministic, token-compact LLM prompt context with configurable character
//        budgets (`max_chars`), timestamps, confidence bps, and entity summaries.
//   4. RFC 8878 Zstd ("MGR1") Cold Archive & Lossless Atomic Recovery:
//      - 36-byte dual FNV-1a64 self-verifying `"MGR1"` binary frame compressed via `cap:pack`
//        `zstdCompressWithLevel` / `zstdDecompress`.
//      - Supports full-hub and single-tenant privacy-isolated export, single-bit tamper
//        detection (`ChecksumMismatch`), and staged atomic cross-instance restore with 0 leaks.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const MGR_MAGIC: []const u8 = "MGR1";
pub const MGR_VERSION: u8 = 1;
pub const MGR_HEADER_SIZE: usize = 36;
pub const MGR_FLAG_ZSTD: u8 = 1;

pub const CONFIDENCE_BPS_SCALE: u16 = 10_000;
pub const NO_EXPIRY_MS: i64 = 0;

// Default hub limits
pub const DEFAULT_MAX_TENANTS: usize = 1_024;
pub const DEFAULT_MAX_ENTITIES_PER_TENANT: usize = 32_768;
pub const DEFAULT_MAX_EDGES_PER_TENANT: usize = 131_072;
pub const DEFAULT_MAX_ATTRS_PER_ITEM: usize = 64;
pub const DEFAULT_MAX_TRAVERSAL_DEPTH: usize = 6;
pub const DEFAULT_MAX_TRAVERSAL_NODES: usize = 512;
pub const DEFAULT_MAX_PATH_DEPTH: usize = 8;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Configuration
// ============================================================================

pub err MemoryGraphError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyEntityId,
    EmptyEntityType,
    EmptyEntityName,
    EmptyEdgeId,
    EmptyRelationType,
    EmptyAttrKey,
    InvalidConfidence,
    InvalidTimeRange,
    InvalidTimestamp,
    InvalidDepth,
    InvalidMaxResults,
    SelfLoopNotAllowed,
    TenantNotFound,
    TenantCapacityExceeded,
    EntityNotFound,
    EntityCapacityExceeded,
    EdgeNotFound,
    EdgeAlreadyExists,
    EdgeAlreadyInvalidated,
    EdgeCapacityExceeded,
    AttrCapacityExceeded,
    DuplicateAttrKey,
    PathNotFound,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    TruncatedArchive,
    CorruptArchive,
    ChecksumMismatch,
    ArchiveTooLarge,
    ZstdError,
}

pub enum EdgeStatus : u8 {
    Active = 0,
    Invalidated = 1,
    Superseded = 2,

    pub fn asStr(): []const u8 {
        return match (_) {
            .Active => "active",
            .Invalidated => "invalidated",
            .Superseded => "superseded",
        };
    }

    pub static fn fromU8(v: u8): EdgeStatus! {
        return match (v) {
            0 => .Active,
            1 => .Invalidated,
            2 => .Superseded,
            else => error.CorruptArchive,
        };
    }
}

pub enum TraversalDirection : u8 {
    Outgoing = 0,
    Incoming = 1,
    Both = 2,

    pub fn asStr(): []const u8 {
        return match (_) {
            .Outgoing => "outgoing",
            .Incoming => "incoming",
            .Both => "both",
        };
    }

    pub static fn fromU8(v: u8): TraversalDirection! {
        return match (v) {
            0 => .Outgoing,
            1 => .Incoming,
            2 => .Both,
            else => error.CorruptArchive,
        };
    }
}

pub struct MemoryGraphConfig {
    max_tenants: usize = DEFAULT_MAX_TENANTS,
    max_entities_per_tenant: usize = DEFAULT_MAX_ENTITIES_PER_TENANT,
    max_edges_per_tenant: usize = DEFAULT_MAX_EDGES_PER_TENANT,
    max_attrs_per_item: usize = DEFAULT_MAX_ATTRS_PER_ITEM,
    max_traversal_depth: usize = DEFAULT_MAX_TRAVERSAL_DEPTH,
    max_traversal_nodes: usize = DEFAULT_MAX_TRAVERSAL_NODES,
    max_path_depth: usize = DEFAULT_MAX_PATH_DEPTH,
    allow_self_loops: bool = false,
    default_zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_tenants == 0) return error.InvalidConfig;
        if (_.max_entities_per_tenant == 0) return error.InvalidConfig;
        if (_.max_edges_per_tenant == 0) return error.InvalidConfig;
        if (_.max_attrs_per_item == 0) return error.InvalidConfig;
        if (_.max_traversal_depth == 0) return error.InvalidConfig;
        if (_.max_traversal_nodes == 0) return error.InvalidConfig;
        if (_.max_path_depth == 0) return error.InvalidConfig;
        if (_.max_archive_bytes < MGR_HEADER_SIZE) return error.InvalidConfig;
        if (_.default_zstd_level < 1 || _.default_zstd_level > 22) return error.InvalidConfig;
    }
}

// ============================================================================
// 2. Public Input / Output Data Models (Explicit Allocator + Idempotent RAII)
// ============================================================================

pub struct AttrKv {
    key: []const u8,
    value: []const u8,
}

pub struct AttrKvOwned {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

pub struct EntityInput {
    tenant_id: []const u8,
    entity_id: []const u8,
    entity_type: []const u8,
    name: []const u8,
    summary: []const u8 = "",
    confidence_bps: u16 = CONFIDENCE_BPS_SCALE,
    attributes: []const AttrKv = &.{},
    now_ms: i64,
}

pub struct EntityUpsertResult {
    alloc: std.mem.Allocator,
    entity_id: []u8,
    created: bool,
    version: u32,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.entity_id); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct RelationInput {
    tenant_id: []const u8,
    edge_id: []const u8 = "",
    source_id: []const u8,
    relation: []const u8,
    target_id: []const u8,
    fact_text: []const u8 = "",
    source_episode_id: []const u8 = "",
    confidence_bps: u16 = CONFIDENCE_BPS_SCALE,
    valid_from_ms: i64,
    valid_until_ms: i64 = NO_EXPIRY_MS,
    recorded_at_ms: i64 = 0,
    attributes: []const AttrKv = &.{},
}

pub struct RelationAddResult {
    alloc: std.mem.Allocator,
    edge_id: []u8,
    valid_from_ms: i64,
    valid_until_ms: i64,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.edge_id); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct FunctionalFactResult {
    alloc: std.mem.Allocator,
    edge_id: []u8,
    superseded_count: usize,
    superseded_edge_ids: [][]u8,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.edge_id); }
        let i: usize = 0;
        while (i < _.superseded_edge_ids.len) {
            unsafe { _.alloc.free(_.superseded_edge_ids[i]); }
            i += 1;
        }
        unsafe { _.alloc.free(_.superseded_edge_ids); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct InvalidateRelationInput {
    tenant_id: []const u8,
    edge_id: []const u8,
    valid_until_ms: i64,
    reason: []const u8 = "",
    superseded_by_edge_id: []const u8 = "",
}

pub struct EntityView {
    alloc: std.mem.Allocator,
    entity_id: []u8,
    entity_type: []u8,
    name: []u8,
    summary: []u8,
    confidence_bps: u16,
    version: u32,
    created_at_ms: i64,
    updated_at_ms: i64,
    attributes: []AttrKvOwned,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.entity_id); }
        unsafe { _.alloc.free(_.entity_type); }
        unsafe { _.alloc.free(_.name); }
        unsafe { _.alloc.free(_.summary); }
        let i: usize = 0;
        while (i < _.attributes.len) {
            _.attributes[i].deinit(_.alloc);
            i += 1;
        }
        unsafe { _.alloc.free(_.attributes); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct EntityList {
    alloc: std.mem.Allocator,
    items: []EntityView,
    deinitialized: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct EdgeView {
    alloc: std.mem.Allocator,
    edge_id: []u8,
    source_id: []u8,
    relation: []u8,
    target_id: []u8,
    fact_text: []u8,
    source_episode_id: []u8,
    confidence_bps: u16,
    valid_from_ms: i64,
    valid_until_ms: i64,
    recorded_at_ms: i64,
    invalidated_at_ms: i64,
    invalidation_reason: []u8,
    superseded_by_edge_id: []u8,
    status: EdgeStatus,
    attributes: []AttrKvOwned,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.edge_id); }
        unsafe { _.alloc.free(_.source_id); }
        unsafe { _.alloc.free(_.relation); }
        unsafe { _.alloc.free(_.target_id); }
        unsafe { _.alloc.free(_.fact_text); }
        unsafe { _.alloc.free(_.source_episode_id); }
        unsafe { _.alloc.free(_.invalidation_reason); }
        unsafe { _.alloc.free(_.superseded_by_edge_id); }
        let i: usize = 0;
        while (i < _.attributes.len) {
            _.attributes[i].deinit(_.alloc);
            i += 1;
        }
        unsafe { _.alloc.free(_.attributes); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct EdgeList {
    alloc: std.mem.Allocator,
    items: []EdgeView,
    deinitialized: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct TraversalOptions {
    as_of_ms: i64 = 0,
    max_depth: usize = 2,
    max_nodes: usize = 64,
    max_edges: usize = 128,
    direction: TraversalDirection = .Both,
    relation_filter: []const u8 = "",
    min_confidence_bps: u16 = 0,
    include_invalidated: bool = false,
}

pub struct SubgraphNodeItem {
    entity_id: []u8,
    entity_type: []u8,
    name: []u8,
    summary: []u8,
    confidence_bps: u16,
    depth: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.entity_id); }
        unsafe { alloc.free(_.entity_type); }
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.summary); }
    }
}

pub struct SubgraphEdgeItem {
    edge_id: []u8,
    source_id: []u8,
    relation: []u8,
    target_id: []u8,
    fact_text: []u8,
    confidence_bps: u16,
    valid_from_ms: i64,
    valid_until_ms: i64,
    status: EdgeStatus,
    superseded_by_edge_id: []u8,
    hop_depth: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.edge_id); }
        unsafe { alloc.free(_.source_id); }
        unsafe { alloc.free(_.relation); }
        unsafe { alloc.free(_.target_id); }
        unsafe { alloc.free(_.fact_text); }
        unsafe { alloc.free(_.superseded_by_edge_id); }
    }
}

pub struct SubgraphView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    seed_entity_id: []u8,
    as_of_ms: i64,
    max_depth: usize,
    nodes: []SubgraphNodeItem,
    edges: []SubgraphEdgeItem,
    truncated: bool,
    deinitialized: bool = false,

    pub fn nodeCount(): usize {
        return _.nodes.len;
    }

    pub fn edgeCount(): usize {
        return _.edges.len;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.seed_entity_id); }
        let i: usize = 0;
        while (i < _.nodes.len) {
            _.nodes[i].deinit(_.alloc);
            i += 1;
        }
        unsafe { _.alloc.free(_.nodes); }
        let j: usize = 0;
        while (j < _.edges.len) {
            _.edges[j].deinit(_.alloc);
            j += 1;
        }
        unsafe { _.alloc.free(_.edges); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct ShortestPathOptions {
    as_of_ms: i64 = 0,
    max_depth: usize = 6,
    direction: TraversalDirection = .Outgoing,
    relation_filter: []const u8 = "",
    min_confidence_bps: u16 = 0,
}

pub struct PathStepItem {
    edge_id: []u8,
    from_entity_id: []u8,
    relation: []u8,
    to_entity_id: []u8,
    fact_text: []u8,
    confidence_bps: u16,
    valid_from_ms: i64,
    valid_until_ms: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.edge_id); }
        unsafe { alloc.free(_.from_entity_id); }
        unsafe { alloc.free(_.relation); }
        unsafe { alloc.free(_.to_entity_id); }
        unsafe { alloc.free(_.fact_text); }
    }
}

pub struct ShortestPathView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    source_id: []u8,
    target_id: []u8,
    as_of_ms: i64,
    found: bool,
    hop_count: usize,
    node_ids: [][]u8,
    steps: []PathStepItem,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.source_id); }
        unsafe { _.alloc.free(_.target_id); }
        let i: usize = 0;
        while (i < _.node_ids.len) {
            unsafe { _.alloc.free(_.node_ids[i]); }
            i += 1;
        }
        unsafe { _.alloc.free(_.node_ids); }
        let j: usize = 0;
        while (j < _.steps.len) {
            _.steps[j].deinit(_.alloc);
            j += 1;
        }
        unsafe { _.alloc.free(_.steps); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct ContextRenderOptions {
    max_chars: usize = 4_096,
    include_timestamps: bool = true,
    include_confidence: bool = true,
    include_entity_summaries: bool = true,
}

pub struct TenantGraphStatsView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    entity_count: usize,
    total_edge_count: usize,
    active_edge_count: usize,
    invalidated_edge_count: usize,
    superseded_edge_count: usize,
    functional_conflict_count: u64,
    episode_ref_count: usize,
    avg_confidence_bps: u16,
    latest_update_ms: i64,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.tenant_id); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct GraphHubMetrics {
    tenant_count: usize,
    total_entities: usize,
    total_edges: usize,
    active_edges: usize,
    invalidated_edges: usize,
    superseded_edges: usize,
    total_upserts: u64,
    total_relations_added: u64,
    total_functional_supersessions: u64,
    total_traversals: u64,
    total_shortest_path_queries: u64,
}

pub struct ArchiveHeader {
    version: u8,
    flags: u8,
    tenant_count: u32,
    raw_len: u32,
    compressed_len: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) return 10_000;
        const total = @as(u64, _.compressed_len) + @as(u64, MGR_HEADER_SIZE);
        const ratio = (total * 10_000) / @as(u64, _.raw_len);
        return @as(u32, @intCast(ratio));
    }
}

pub struct ArchiveImportReport {
    tenants_imported: usize,
    entities_imported: usize,
    edges_imported: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

// ============================================================================
// 3. Standalone Utilities: FNV-1a64, Bi-Temporal Validity & Archive Inspector
// ============================================================================

pub fn computeFnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]);
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

/// Pure bi-temporal validity predicate for interval `[valid_from_ms, valid_until_ms)`.
/// When `as_of_ms <= 0`, checks whether the edge is currently open-ended (`valid_until_ms == 0`)
/// and in `Active` status. When `as_of_ms > 0`, checks whether `as_of_ms` falls within
/// `[valid_from_ms, valid_until_ms)` (with `valid_until_ms == 0` meaning `+infinity`).
pub fn isEdgeValidAt(
    valid_from_ms: i64,
    valid_until_ms: i64,
    status: EdgeStatus,
    as_of_ms: i64,
    include_invalidated: bool,
): bool {
    if (as_of_ms <= 0) {
        if (include_invalidated) return true;
        return status == .Active && valid_until_ms == NO_EXPIRY_MS;
    }
    if (as_of_ms < valid_from_ms) return false;
    if (valid_until_ms != NO_EXPIRY_MS && as_of_ms >= valid_until_ms) return false;
    if (!include_invalidated && status == .Invalidated && valid_until_ms == NO_EXPIRY_MS) {
        return false;
    }
    return true;
}

fn decodeU16Le(buf: []const u8): u16 {
    return @as(u16, buf[0]) | (@as(u16, buf[1]) << 8);
}

fn decodeU32Le(buf: []const u8): u32 {
    return @as(u32, buf[0]) |
        (@as(u32, buf[1]) << 8) |
        (@as(u32, buf[2]) << 16) |
        (@as(u32, buf[3]) << 24);
}

fn decodeU64Le(buf: []const u8): u64 {
    return @as(u64, buf[0]) |
        (@as(u64, buf[1]) << 8) |
        (@as(u64, buf[2]) << 16) |
        (@as(u64, buf[3]) << 24) |
        (@as(u64, buf[4]) << 32) |
        (@as(u64, buf[5]) << 40) |
        (@as(u64, buf[6]) << 48) |
        (@as(u64, buf[7]) << 56);
}

fn writeU32LeSlice(dst: []u8, v: u32) {
    dst[0] = @as(u8, @truncate(v));
    dst[1] = @as(u8, @truncate(v >> 8));
    dst[2] = @as(u8, @truncate(v >> 16));
    dst[3] = @as(u8, @truncate(v >> 24));
}

fn writeU64LeSlice(dst: []u8, v: u64) {
    dst[0] = @as(u8, @truncate(v));
    dst[1] = @as(u8, @truncate(v >> 8));
    dst[2] = @as(u8, @truncate(v >> 16));
    dst[3] = @as(u8, @truncate(v >> 24));
    dst[4] = @as(u8, @truncate(v >> 32));
    dst[5] = @as(u8, @truncate(v >> 40));
    dst[6] = @as(u8, @truncate(v >> 48));
    dst[7] = @as(u8, @truncate(v >> 56));
}

/// Validates a 36-byte `"MGR1"` archive frame header and its outer compressed FNV-1a64 checksum
/// without decompressing the payload.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < MGR_HEADER_SIZE) return error.TruncatedArchive;
    if (!std.mem.eql(u8, archive[0..4], MGR_MAGIC)) return error.InvalidArchiveMagic;
    const version = archive[4];
    if (version != MGR_VERSION) return error.UnsupportedArchiveVersion;
    const flags = archive[5];
    if ((flags & MGR_FLAG_ZSTD) == 0) return error.CorruptArchive;

    const tenant_count = decodeU32Le(archive[8..12]);
    const raw_len = decodeU32Le(archive[12..16]);
    const comp_len = decodeU32Le(archive[16..20]);
    const raw_fnv64 = decodeU64Le(archive[20..28]);
    const comp_fnv64 = decodeU64Le(archive[28..36]);

    if (archive.len != MGR_HEADER_SIZE + @as(usize, comp_len)) {
        return error.TruncatedArchive;
    }

    const comp_slice = archive[MGR_HEADER_SIZE..];
    if (computeFnv1a64(comp_slice) != comp_fnv64) {
        return error.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        tenant_count: tenant_count,
        raw_len: raw_len,
        compressed_len: comp_len,
        raw_fnv64: raw_fnv64,
        compressed_fnv64: comp_fnv64,
    };
}

// ============================================================================
// 4. Internal Binary Codec & Storage Structures
// ============================================================================

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter {
            alloc: alloc,
            buf: OwnedBytes.init(alloc),
        };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return error.OutOfMemory;
    }

    fn writeU16Le(*_, v: u16): void! {
        let tmp: [2]u8 = .{
            @as(u8, @truncate(v)),
            @as(u8, @truncate(v >> 8)),
        };
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeU32Le(*_, v: u32): void! {
        let tmp: [4]u8 = .{
            @as(u8, @truncate(v)),
            @as(u8, @truncate(v >> 8)),
            @as(u8, @truncate(v >> 16)),
            @as(u8, @truncate(v >> 24)),
        };
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeU64Le(*_, v: u64): void! {
        let tmp: [8]u8 = .{
            @as(u8, @truncate(v)),
            @as(u8, @truncate(v >> 8)),
            @as(u8, @truncate(v >> 16)),
            @as(u8, @truncate(v >> 24)),
            @as(u8, @truncate(v >> 32)),
            @as(u8, @truncate(v >> 40)),
            @as(u8, @truncate(v >> 48)),
            @as(u8, @truncate(v >> 56)),
        };
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeI64Le(*_, v: i64): void! {
        _.writeU64Le(@as(u64, @bitCast(v)))?;
    }

    fn writeStr(*_, s: []const u8): void! {
        if (s.len > 0x7fff_ffff) return error.ArchiveTooLarge;
        _.writeU32Le(@as(u32, @intCast(s.len)))?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch return error.OutOfMemory;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return error.CorruptArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16Le(*_): u16! {
        if (_.pos + 2 > _.data.len) return error.CorruptArchive;
        const v = decodeU16Le(_.data[_.pos .. _.pos + 2]);
        _.pos += 2;
        return v;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) return error.CorruptArchive;
        const v = decodeU32Le(_.data[_.pos .. _.pos + 4]);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) return error.CorruptArchive;
        const v = decodeU64Le(_.data[_.pos .. _.pos + 8]);
        _.pos += 8;
        return v;
    }

    fn readI64Le(*_): i64! {
        const u = _.readU64Le()?;
        return @as(i64, @bitCast(u));
    }

    fn readStrDup(*_, alloc: std.mem.Allocator): []u8! {
        const n = @as(usize, _.readU32Le()?);
        if (_.pos + n > _.data.len) return error.CorruptArchive;
        const s = unsafe { alloc.dupe(u8, _.data[_.pos .. _.pos + n]) } catch return error.OutOfMemory;
        _.pos += n;
        return s;
    }
}

struct EntityRecord {
    entity_id: []u8,
    entity_type: []u8,
    name: []u8,
    summary: []u8,
    confidence_bps: u16,
    version: u32,
    created_at_ms: i64,
    updated_at_ms: i64,
    attributes: ManagedVec<AttrKvOwned>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.entity_id); }
        unsafe { alloc.free(_.entity_type); }
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.summary); }
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            _.attributes.items[i].deinit(alloc);
            i += 1;
        }
        _.attributes.deinit();
    }
}

struct EdgeRecord {
    edge_id: []u8,
    source_id: []u8,
    relation: []u8,
    target_id: []u8,
    fact_text: []u8,
    source_episode_id: []u8,
    confidence_bps: u16,
    valid_from_ms: i64,
    valid_until_ms: i64,
    recorded_at_ms: i64,
    invalidated_at_ms: i64,
    invalidation_reason: []u8,
    superseded_by_edge_id: []u8,
    status: EdgeStatus,
    attributes: ManagedVec<AttrKvOwned>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.edge_id); }
        unsafe { alloc.free(_.source_id); }
        unsafe { alloc.free(_.relation); }
        unsafe { alloc.free(_.target_id); }
        unsafe { alloc.free(_.fact_text); }
        unsafe { alloc.free(_.source_episode_id); }
        unsafe { alloc.free(_.invalidation_reason); }
        unsafe { alloc.free(_.superseded_by_edge_id); }
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            _.attributes.items[i].deinit(alloc);
            i += 1;
        }
        _.attributes.deinit();
    }
}

struct TenantGraph {
    tenant_id: []u8,
    next_edge_seq: u64,
    functional_conflict_count: u64,
    latest_update_ms: i64,
    entities: ManagedVec<EntityRecord>,
    edges: ManagedVec<EdgeRecord>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        let i: usize = 0;
        while (i < _.entities.items.len) {
            _.entities.items[i].deinit(alloc);
            i += 1;
        }
        _.entities.deinit();
        let j: usize = 0;
        while (j < _.edges.items.len) {
            _.edges.items[j].deinit(alloc);
            j += 1;
        }
        _.edges.deinit();
    }

    fn findEntityIndex(entity_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entities.items.len) {
            if (std.mem.eql(u8, _.entities.items[i].entity_id, entity_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findEdgeIndex(edge_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            if (std.mem.eql(u8, _.edges.items[i].edge_id, edge_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}

fn cloneAttrList(
    alloc: std.mem.Allocator,
    attrs: []const AttrKv,
    max_attrs: usize,
): ManagedVec<AttrKvOwned>! {
    if (attrs.len > max_attrs) return error.AttrCapacityExceeded;
    let out = ManagedVec<AttrKvOwned>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            out.items[k].deinit(alloc);
            k += 1;
        }
        out.deinit();
    }
    let i: usize = 0;
    while (i < attrs.len) {
        if (attrs[i].key.len == 0) return error.EmptyAttrKey;
        let j: usize = 0;
        while (j < out.items.len) {
            if (std.mem.eql(u8, out.items[j].key, attrs[i].key)) {
                return error.DuplicateAttrKey;
            }
            j += 1;
        }
        const k_dup = unsafe { alloc.dupe(u8, attrs[i].key) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(k_dup); } }
        const v_dup = unsafe { alloc.dupe(u8, attrs[i].value) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(v_dup); } }
        out.push(AttrKvOwned { key: k_dup, value: v_dup }) catch return error.OutOfMemory;
        i += 1;
    }
    return out;
}

fn cloneOwnedAttrSlice(
    alloc: std.mem.Allocator,
    src: []const AttrKvOwned,
): []AttrKvOwned! {
    let out = unsafe { alloc.alloc(AttrKvOwned, src.len) } catch return error.OutOfMemory;
    let initialized: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < initialized) {
            out[k].deinit(alloc);
            k += 1;
        }
        unsafe { alloc.free(out); }
    }
    let i: usize = 0;
    while (i < src.len) {
        const k_dup = unsafe { alloc.dupe(u8, src[i].key) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(k_dup); } }
        const v_dup = unsafe { alloc.dupe(u8, src[i].value) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(v_dup); } }
        out[i] = AttrKvOwned { key: k_dup, value: v_dup };
        initialized += 1;
        i += 1;
    }
    return out;
}

fn asciiContainsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        let matched = true;
        let j: usize = 0;
        while (j < needle.len) {
            const a = std.ascii.toLower(haystack[i + j]);
            const b = std.ascii.toLower(needle[j]);
            if (a != b) {
                matched = false;
                break;
            }
            j += 1;
        }
        if (matched) return true;
        i += 1;
    }
    return false;
}

fn buildEntityView(alloc: std.mem.Allocator, rec: *const EntityRecord): EntityView! {
    const id_dup = unsafe { alloc.dupe(u8, rec.entity_id) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(id_dup); } }
    const type_dup = unsafe { alloc.dupe(u8, rec.entity_type) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(type_dup); } }
    const name_dup = unsafe { alloc.dupe(u8, rec.name) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(name_dup); } }
    const sum_dup = unsafe { alloc.dupe(u8, rec.summary) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(sum_dup); } }
    const attrs_dup = cloneOwnedAttrSlice(alloc, rec.attributes.items)?;
    return EntityView {
        alloc: alloc,
        entity_id: id_dup,
        entity_type: type_dup,
        name: name_dup,
        summary: sum_dup,
        confidence_bps: rec.confidence_bps,
        version: rec.version,
        created_at_ms: rec.created_at_ms,
        updated_at_ms: rec.updated_at_ms,
        attributes: attrs_dup,
    };
}

fn buildEdgeView(alloc: std.mem.Allocator, rec: *const EdgeRecord): EdgeView! {
    const id_dup = unsafe { alloc.dupe(u8, rec.edge_id) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(id_dup); } }
    const src_dup = unsafe { alloc.dupe(u8, rec.source_id) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(src_dup); } }
    const rel_dup = unsafe { alloc.dupe(u8, rec.relation) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(rel_dup); } }
    const tgt_dup = unsafe { alloc.dupe(u8, rec.target_id) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(tgt_dup); } }
    const fact_dup = unsafe { alloc.dupe(u8, rec.fact_text) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(fact_dup); } }
    const ep_dup = unsafe { alloc.dupe(u8, rec.source_episode_id) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(ep_dup); } }
    const reason_dup = unsafe { alloc.dupe(u8, rec.invalidation_reason) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(reason_dup); } }
    const sup_dup = unsafe { alloc.dupe(u8, rec.superseded_by_edge_id) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(sup_dup); } }
    const attrs_dup = cloneOwnedAttrSlice(alloc, rec.attributes.items)?;
    return EdgeView {
        alloc: alloc,
        edge_id: id_dup,
        source_id: src_dup,
        relation: rel_dup,
        target_id: tgt_dup,
        fact_text: fact_dup,
        source_episode_id: ep_dup,
        confidence_bps: rec.confidence_bps,
        valid_from_ms: rec.valid_from_ms,
        valid_until_ms: rec.valid_until_ms,
        recorded_at_ms: rec.recorded_at_ms,
        invalidated_at_ms: rec.invalidated_at_ms,
        invalidation_reason: reason_dup,
        superseded_by_edge_id: sup_dup,
        status: rec.status,
        attributes: attrs_dup,
    };
}

fn appendLimited(
    alloc: std.mem.Allocator,
    out: *OwnedBytes,
    chunk: []const u8,
    max_chars: usize,
): bool! {
    if (out.items.len >= max_chars) return false;
    const rem = max_chars - out.items.len;
    if (chunk.len <= rem) {
        out.appendSlice(chunk) catch return error.OutOfMemory;
        return true;
    }
    if (rem > 3) {
        out.appendSlice(chunk[0 .. rem - 3]) catch return error.OutOfMemory;
        out.appendSlice("...") catch return error.OutOfMemory;
    } else {
        out.appendSlice(chunk[0..rem]) catch return error.OutOfMemory;
    }
    return false;
}

/// Renders a retrieved `SubgraphView` into a deterministic, token-compact LLM context block.
pub fn renderSubgraphContext(
    alloc: std.mem.Allocator,
    subgraph: SubgraphView,
    options: ContextRenderOptions,
): []u8! {
    let out = OwnedBytes.init(alloc);

    let header_buf: [256]u8 = undefined;
    const header_line = std.fmt.bufPrint(
        &header_buf,
        "[MemoryGraph tenant={s} seed={s} as_of_ms={d} nodes={d} edges={d}]\n",
        .{
            subgraph.tenant_id,
            subgraph.seed_entity_id,
            subgraph.as_of_ms,
            subgraph.nodes.len,
            subgraph.edges.len,
        },
    ) catch "[MemoryGraph]\n";
    let ok = appendLimited(alloc, &out, header_line, options.max_chars)?;
    if (!ok) return out.toOwnedSlice() catch return error.OutOfMemory;

    if (subgraph.nodes.len > 0) {
        ok = appendLimited(alloc, &out, "Entities:\n", options.max_chars)?;
        if (!ok) return out.toOwnedSlice() catch return error.OutOfMemory;

        let i: usize = 0;
        while (i < subgraph.nodes.len) {
            const n = &subgraph.nodes[i];
            let line = if (options.include_entity_summaries && n.summary.len > 0)
                if (options.include_confidence)
                    std.fmt.allocPrint(
                        alloc,
                        "- {s} ({s}) \"{s}\" [hop={d}, conf={d}bps]: {s}\n",
                        .{ n.entity_id, n.entity_type, n.name, n.depth, n.confidence_bps, n.summary },
                    ) catch return error.OutOfMemory
                else
                    std.fmt.allocPrint(
                        alloc,
                        "- {s} ({s}) \"{s}\" [hop={d}]: {s}\n",
                        .{ n.entity_id, n.entity_type, n.name, n.depth, n.summary },
                    ) catch return error.OutOfMemory
            else if (options.include_confidence)
                std.fmt.allocPrint(
                    alloc,
                    "- {s} ({s}) \"{s}\" [hop={d}, conf={d}bps]\n",
                    .{ n.entity_id, n.entity_type, n.name, n.depth, n.confidence_bps },
                ) catch return error.OutOfMemory
            else
                std.fmt.allocPrint(
                    alloc,
                    "- {s} ({s}) \"{s}\" [hop={d}]\n",
                    .{ n.entity_id, n.entity_type, n.name, n.depth },
                ) catch return error.OutOfMemory;
            defer { unsafe { alloc.free(line); } }

            ok = appendLimited(alloc, &out, line, options.max_chars)?;
            if (!ok) return out.toOwnedSlice() catch return error.OutOfMemory;
            i += 1;
        }
    }

    if (subgraph.edges.len > 0) {
        ok = appendLimited(alloc, &out, "Relations:\n", options.max_chars)?;
        if (!ok) return out.toOwnedSlice() catch return error.OutOfMemory;

        let j: usize = 0;
        while (j < subgraph.edges.len) {
            const e = &subgraph.edges[j];
            let line: []u8 = undefined;
            if (options.include_timestamps && options.include_confidence) {
                if (e.fact_text.len > 0) {
                    line = std.fmt.allocPrint(
                        alloc,
                        "- ({s}) -[{s}]-> ({s}) [valid={d}..{d}, conf={d}bps]: {s}\n",
                        .{ e.source_id, e.relation, e.target_id, e.valid_from_ms, e.valid_until_ms, e.confidence_bps, e.fact_text },
                    ) catch return error.OutOfMemory;
                } else {
                    line = std.fmt.allocPrint(
                        alloc,
                        "- ({s}) -[{s}]-> ({s}) [valid={d}..{d}, conf={d}bps]\n",
                        .{ e.source_id, e.relation, e.target_id, e.valid_from_ms, e.valid_until_ms, e.confidence_bps },
                    ) catch return error.OutOfMemory;
                }
            } else if (e.fact_text.len > 0) {
                line = std.fmt.allocPrint(
                    alloc,
                    "- ({s}) -[{s}]-> ({s}): {s}\n",
                    .{ e.source_id, e.relation, e.target_id, e.fact_text },
                ) catch return error.OutOfMemory;
            } else {
                line = std.fmt.allocPrint(
                    alloc,
                    "- ({s}) -[{s}]-> ({s})\n",
                    .{ e.source_id, e.relation, e.target_id },
                ) catch return error.OutOfMemory;
            }
            defer { unsafe { alloc.free(line); } }

            ok = appendLimited(alloc, &out, line, options.max_chars)?;
            if (!ok) return out.toOwnedSlice() catch return error.OutOfMemory;
            j += 1;
        }
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}

// ============================================================================
// 5. Core Multi-Tenant Temporal Knowledge Graph Engine (`MemoryGraphHub`)
// ============================================================================

struct BfsItem {
    entity_idx: usize,
    depth: usize,
}

pub struct MemoryGraphHub {
    alloc: std.mem.Allocator,
    config: MemoryGraphConfig,
    tenants: ManagedVec<TenantGraph>,
    total_upserts: u64 = 0,
    total_relations_added: u64 = 0,
    total_functional_supersessions: u64 = 0,
    total_traversals: u64 = 0,
    total_shortest_path_queries: u64 = 0,
    deinitialized: bool = false,

    pub static fn init(alloc: std.mem.Allocator): MemoryGraphHub! {
        return MemoryGraphHub.initWithConfig(alloc, MemoryGraphConfig {});
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: MemoryGraphConfig): MemoryGraphHub! {
        config.validate()?;
        return MemoryGraphHub {
            alloc: alloc,
            config: config,
            tenants: ManagedVec<TenantGraph>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }

    // ------------------------------------------------------------------------
    // 5.1 Tenant Partition Management
    // ------------------------------------------------------------------------

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn requireTenantIndex(tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        return error.TenantNotFound;
    }

    fn ensureTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }
        const tid_dup = unsafe { _.alloc.dupe(u8, tenant_id) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(tid_dup); } }
        const idx = _.tenants.items.len;
        _.tenants.push(TenantGraph {
            tenant_id: tid_dup,
            next_edge_seq: 1,
            functional_conflict_count: 0,
            latest_update_ms: 0,
            entities: ManagedVec<EntityRecord>.init(_.alloc),
            edges: ManagedVec<EdgeRecord>.init(_.alloc),
        }) catch return error.OutOfMemory;
        return idx;
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        if (tenant_id.len == 0) return false;
        return _.findTenantIndex(tenant_id) != null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn ensureTenant(*_, tenant_id: []const u8): void! {
        * = _.ensureTenantIndex(tenant_id)?;
    }

    pub fn removeTenant(*_, tenant_id: []const u8): void! {
        const idx = _.requireTenantIndex(tenant_id)?;
        _.tenants.items[idx].deinit(_.alloc);
        * = _.tenants.orderedRemove(idx);
    }

    // ------------------------------------------------------------------------
    // 5.2 Entity CRUD & Lookup
    // ------------------------------------------------------------------------

    pub fn upsertEntity(
        *_,
        alloc: std.mem.Allocator,
        input: EntityInput,
    ): EntityUpsertResult! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        if (input.entity_id.len == 0) return error.EmptyEntityId;
        if (input.entity_type.len == 0) return error.EmptyEntityType;
        if (input.name.len == 0) return error.EmptyEntityName;
        if (input.confidence_bps > CONFIDENCE_BPS_SCALE) return error.InvalidConfidence;
        if (input.now_ms < 0) return error.InvalidTimestamp;

        const t_idx = _.ensureTenantIndex(input.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        let attrs_owned = cloneAttrList(_.alloc, input.attributes, _.config.max_attrs_per_item)?;
        errdefer {
            let k: usize = 0;
            while (k < attrs_owned.items.len) {
                attrs_owned.items[k].deinit(_.alloc);
                k += 1;
            }
            attrs_owned.deinit();
        }

        if (e_idx := tenant.findEntityIndex(input.entity_id)) {
            let existing = &tenant.entities.items[e_idx];
            const type_dup = unsafe { _.alloc.dupe(u8, input.entity_type) } catch return error.OutOfMemory;
            errdefer { unsafe { _.alloc.free(type_dup); } }
            const name_dup = unsafe { _.alloc.dupe(u8, input.name) } catch return error.OutOfMemory;
            errdefer { unsafe { _.alloc.free(name_dup); } }
            const sum_dup = unsafe { _.alloc.dupe(u8, input.summary) } catch return error.OutOfMemory;
            errdefer { unsafe { _.alloc.free(sum_dup); } }
            const out_id = unsafe { alloc.dupe(u8, existing.entity_id) } catch return error.OutOfMemory;

            unsafe { _.alloc.free(existing.entity_type); }
            unsafe { _.alloc.free(existing.name); }
            unsafe { _.alloc.free(existing.summary); }
            let old_a: usize = 0;
            while (old_a < existing.attributes.items.len) {
                existing.attributes.items[old_a].deinit(_.alloc);
                old_a += 1;
            }
            existing.attributes.deinit();

            existing.entity_type = type_dup;
            existing.name = name_dup;
            existing.summary = sum_dup;
            existing.confidence_bps = input.confidence_bps;
            existing.version += 1;
            existing.updated_at_ms = input.now_ms;
            existing.attributes = attrs_owned;
            attrs_owned = ManagedVec<AttrKvOwned>.init(_.alloc);

            if (input.now_ms > tenant.latest_update_ms) {
                tenant.latest_update_ms = input.now_ms;
            }
            _.total_upserts += 1;

            return EntityUpsertResult {
                alloc: alloc,
                entity_id: out_id,
                created: false,
                version: existing.version,
            };
        }

        if (tenant.entities.items.len >= _.config.max_entities_per_tenant) {
            return error.EntityCapacityExceeded;
        }

        const id_dup = unsafe { _.alloc.dupe(u8, input.entity_id) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(id_dup); } }
        const type_dup = unsafe { _.alloc.dupe(u8, input.entity_type) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(type_dup); } }
        const name_dup = unsafe { _.alloc.dupe(u8, input.name) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(name_dup); } }
        const sum_dup = unsafe { _.alloc.dupe(u8, input.summary) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(sum_dup); } }
        const out_id = unsafe { alloc.dupe(u8, input.entity_id) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(out_id); } }

        tenant.entities.push(EntityRecord {
            entity_id: id_dup,
            entity_type: type_dup,
            name: name_dup,
            summary: sum_dup,
            confidence_bps: input.confidence_bps,
            version: 1,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
            attributes: attrs_owned,
        }) catch return error.OutOfMemory;
        attrs_owned = ManagedVec<AttrKvOwned>.init(_.alloc);

        if (input.now_ms > tenant.latest_update_ms) {
            tenant.latest_update_ms = input.now_ms;
        }
        _.total_upserts += 1;

        return EntityUpsertResult {
            alloc: alloc,
            entity_id: out_id,
            created: true,
            version: 1,
        };
    }

    pub fn hasEntity(tenant_id: []const u8, entity_id: []const u8): bool {
        if (tenant_id.len == 0 || entity_id.len == 0) return false;
        if (t_idx := _.findTenantIndex(tenant_id)) {
            return _.tenants.items[t_idx].findEntityIndex(entity_id) != null;
        }
        return false;
    }

    pub fn getEntity(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        entity_id: []const u8,
    ): EntityView! {
        if (entity_id.len == 0) return error.EmptyEntityId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const e_idx = tenant.findEntityIndex(entity_id) ?? return error.EntityNotFound;
        return buildEntityView(alloc, &tenant.entities.items[e_idx]);
    }

    /// Removes an entity and cascades removal of all incident edges within the same tenant.
    pub fn removeEntity(
        *_,
        tenant_id: []const u8,
        entity_id: []const u8,
    ): usize! {
        if (entity_id.len == 0) return error.EmptyEntityId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const e_idx = tenant.findEntityIndex(entity_id) ?? return error.EntityNotFound;

        let removed_edges: usize = 0;
        let i: usize = 0;
        while (i < tenant.edges.items.len) {
            const edge = &tenant.edges.items[i];
            if (std.mem.eql(u8, edge.source_id, entity_id) ||
                std.mem.eql(u8, edge.target_id, entity_id))
            {
                tenant.edges.items[i].deinit(_.alloc);
                * = tenant.edges.orderedRemove(i);
                removed_edges += 1;
            } else {
                i += 1;
            }
        }

        tenant.entities.items[e_idx].deinit(_.alloc);
        * = tenant.entities.orderedRemove(e_idx);
        return removed_edges;
    }

    pub fn listEntities(alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): EntityList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        let out = unsafe { alloc.alloc(EntityView, tenant.entities.items.len) } catch return error.OutOfMemory;
        let initialized: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < initialized) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }
        let i: usize = 0;
        while (i < tenant.entities.items.len) {
            out[i] = buildEntityView(alloc, &tenant.entities.items[i])?;
            initialized += 1;
            i += 1;
        }
        return EntityList {
            alloc: alloc,
            items: out,
        };
    }

    pub fn searchEntitiesByType(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        entity_type: []const u8,
    ): EntityList! {
        if (entity_type.len == 0) return error.EmptyEntityType;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];

        let indices = ManagedVec<usize>.init(alloc);
        defer indices.deinit();

        let i: usize = 0;
        while (i < tenant.entities.items.len) {
            if (std.mem.eql(u8, tenant.entities.items[i].entity_type, entity_type)) {
                indices.push(i) catch return error.OutOfMemory;
            }
            i += 1;
        }

        let out = unsafe { alloc.alloc(EntityView, indices.items.len) } catch return error.OutOfMemory;
        let initialized: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < initialized) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }
        let j: usize = 0;
        while (j < indices.items.len) {
            out[j] = buildEntityView(alloc, &tenant.entities.items[indices.items[j]])?;
            initialized += 1;
            j += 1;
        }

        return EntityList {
            alloc: alloc,
            items: out,
        };
    }

    pub fn findEntitiesByName(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        name_query: []const u8,
    ): EntityList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];

        let indices = ManagedVec<usize>.init(alloc);
        defer indices.deinit();

        let i: usize = 0;
        while (i < tenant.entities.items.len) {
            if (asciiContainsIgnoreCase(tenant.entities.items[i].name, name_query) ||
                asciiContainsIgnoreCase(tenant.entities.items[i].entity_id, name_query))
            {
                indices.push(i) catch return error.OutOfMemory;
            }
            i += 1;
        }

        let out = unsafe { alloc.alloc(EntityView, indices.items.len) } catch return error.OutOfMemory;
        let initialized: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < initialized) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }
        let j: usize = 0;
        while (j < indices.items.len) {
            out[j] = buildEntityView(alloc, &tenant.entities.items[indices.items[j]])?;
            initialized += 1;
            j += 1;
        }

        return EntityList {
            alloc: alloc,
            items: out,
        };
    }

    // ------------------------------------------------------------------------
    // 5.3 Bi-Temporal Directed Relations & Functional Fact Supersession
    // ------------------------------------------------------------------------

    fn validateRelationInput(tenant: *const TenantGraph, input: RelationInput): void! {
        if (input.source_id.len == 0) return error.EmptyEntityId;
        if (input.target_id.len == 0) return error.EmptyEntityId;
        if (input.relation.len == 0) return error.EmptyRelationType;
        if (input.confidence_bps > CONFIDENCE_BPS_SCALE) return error.InvalidConfidence;
        if (input.valid_from_ms < 0) return error.InvalidTimestamp;
        if (input.valid_until_ms < 0) return error.InvalidTimeRange;
        if (input.valid_until_ms != NO_EXPIRY_MS && input.valid_until_ms <= input.valid_from_ms) {
            return error.InvalidTimeRange;
        }
        if (input.recorded_at_ms < 0) return error.InvalidTimestamp;
        if (!_.config.allow_self_loops && std.mem.eql(u8, input.source_id, input.target_id)) {
            return error.SelfLoopNotAllowed;
        }
        if (tenant.findEntityIndex(input.source_id) == null) return error.EntityNotFound;
        if (tenant.findEntityIndex(input.target_id) == null) return error.EntityNotFound;
        if (tenant.edges.items.len >= _.config.max_edges_per_tenant) {
            return error.EdgeCapacityExceeded;
        }
    }

    fn allocateEdgeId(*_, tenant: *TenantGraph, requested: []const u8): []u8! {
        if (requested.len > 0) {
            if (tenant.findEdgeIndex(requested) != null) {
                return error.EdgeAlreadyExists;
            }
            return unsafe { _.alloc.dupe(u8, requested) } catch return error.OutOfMemory;
        }
        while (true) {
            const seq = tenant.next_edge_seq;
            tenant.next_edge_seq += 1;
            const candidate = std.fmt.allocPrint(_.alloc, "edge-{d}", .{seq}) catch return error.OutOfMemory;
            if (tenant.findEdgeIndex(candidate) == null) {
                return candidate;
            }
            unsafe { _.alloc.free(candidate); }
        }
    }

    fn appendEdgeRecord(
        *_,
        tenant: *TenantGraph,
        edge_id_owned: []u8,
        input: RelationInput,
    ): void! {
        let attrs_owned = cloneAttrList(_.alloc, input.attributes, _.config.max_attrs_per_item)?;
        errdefer {
            let k: usize = 0;
            while (k < attrs_owned.items.len) {
                attrs_owned.items[k].deinit(_.alloc);
                k += 1;
            }
            attrs_owned.deinit();
        }

        const src_dup = unsafe { _.alloc.dupe(u8, input.source_id) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(src_dup); } }
        const rel_dup = unsafe { _.alloc.dupe(u8, input.relation) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(rel_dup); } }
        const tgt_dup = unsafe { _.alloc.dupe(u8, input.target_id) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(tgt_dup); } }
        const fact_dup = unsafe { _.alloc.dupe(u8, input.fact_text) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(fact_dup); } }
        const ep_dup = unsafe { _.alloc.dupe(u8, input.source_episode_id) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(ep_dup); } }
        const reason_dup = unsafe { _.alloc.dupe(u8, "") } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(reason_dup); } }
        const sup_dup = unsafe { _.alloc.dupe(u8, "") } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(sup_dup); } }

        const rec_ms = if (input.recorded_at_ms > 0) input.recorded_at_ms else input.valid_from_ms;
        const init_status: EdgeStatus = .Active;

        tenant.edges.push(EdgeRecord {
            edge_id: edge_id_owned,
            source_id: src_dup,
            relation: rel_dup,
            target_id: tgt_dup,
            fact_text: fact_dup,
            source_episode_id: ep_dup,
            confidence_bps: input.confidence_bps,
            valid_from_ms: input.valid_from_ms,
            valid_until_ms: input.valid_until_ms,
            recorded_at_ms: rec_ms,
            invalidated_at_ms: 0,
            invalidation_reason: reason_dup,
            superseded_by_edge_id: sup_dup,
            status: init_status,
            attributes: attrs_owned,
        }) catch return error.OutOfMemory;
        attrs_owned = ManagedVec<AttrKvOwned>.init(_.alloc);

        if (rec_ms > tenant.latest_update_ms) {
            tenant.latest_update_ms = rec_ms;
        }
        _.total_relations_added += 1;
    }

    pub fn addRelation(
        *_,
        alloc: std.mem.Allocator,
        input: RelationInput,
    ): RelationAddResult! {
        const t_idx = _.requireTenantIndex(input.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        _.validateRelationInput(tenant, input)?;

        const edge_id_owned = _.allocateEdgeId(tenant, input.edge_id)?;
        let transferred = false;
        errdefer {
            if (!transferred) {
                unsafe {
                    _.alloc.free(edge_id_owned);
                }
            }
        }

        const out_id = unsafe { alloc.dupe(u8, edge_id_owned) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(out_id); } }

        _.appendEdgeRecord(tenant, edge_id_owned, input)?;
        transferred = true;

        return RelationAddResult {
            alloc: alloc,
            edge_id: out_id,
            valid_from_ms: input.valid_from_ms,
            valid_until_ms: input.valid_until_ms,
        };
    }

    /// Asserts a single-valued functional relation on `(tenant_id, source_id, relation)`.
    /// Any existing active edge matching `(source_id, relation)` that overlaps `input.valid_from_ms`
    /// is automatically closed (`valid_until_ms = input.valid_from_ms`), marked `Superseded`,
    /// and linked via `superseded_by_edge_id` to the newly created edge without deleting history.
    pub fn assertFunctionalFact(
        *_,
        alloc: std.mem.Allocator,
        input: RelationInput,
    ): FunctionalFactResult! {
        const t_idx = _.requireTenantIndex(input.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        _.validateRelationInput(tenant, input)?;

        const edge_id_owned = _.allocateEdgeId(tenant, input.edge_id)?;
        let transferred = false;
        errdefer {
            if (!transferred) {
                unsafe {
                    _.alloc.free(edge_id_owned);
                }
            }
        }

        const out_id = unsafe { alloc.dupe(u8, edge_id_owned) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(out_id); } }

        // Identify all active overlapping functional edges first before mutating
        let conflict_indices = ManagedVec<usize>.init(_.alloc);
        defer conflict_indices.deinit();

        let i: usize = 0;
        while (i < tenant.edges.items.len) {
            const e = &tenant.edges.items[i];
            if (e.status == .Active &&
                std.mem.eql(u8, e.source_id, input.source_id) &&
                std.mem.eql(u8, e.relation, input.relation))
            {
                const overlaps = (e.valid_from_ms <= input.valid_from_ms) &&
                    (e.valid_until_ms == NO_EXPIRY_MS || e.valid_until_ms > input.valid_from_ms);
                if (overlaps) {
                    if (input.valid_from_ms <= e.valid_from_ms) {
                        return error.InvalidTimeRange;
                    }
                    conflict_indices.push(i) catch return error.OutOfMemory;
                }
            }
            i += 1;
        }

        // Pre-allocate caller-visible superseded IDs and internal replacement strings
        let sup_out = unsafe { alloc.alloc([]u8, conflict_indices.items.len) } catch return error.OutOfMemory;
        let sup_out_init: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < sup_out_init) {
                unsafe { alloc.free(sup_out[k]); }
                k += 1;
            }
            unsafe { alloc.free(sup_out); }
        }

        let sup_links = unsafe { _.alloc.alloc([]u8, conflict_indices.items.len) } catch return error.OutOfMemory;
        let sup_links_init: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < sup_links_init) {
                unsafe { _.alloc.free(sup_links[k]); }
                k += 1;
            }
            unsafe { _.alloc.free(sup_links); }
        }

        let sup_reasons = unsafe { _.alloc.alloc([]u8, conflict_indices.items.len) } catch return error.OutOfMemory;
        let sup_reasons_init: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < sup_reasons_init) {
                unsafe { _.alloc.free(sup_reasons[k]); }
                k += 1;
            }
            unsafe { _.alloc.free(sup_reasons); }
        }

        let c: usize = 0;
        while (c < conflict_indices.items.len) {
            const old_edge = &tenant.edges.items[conflict_indices.items[c]];
            sup_out[c] = unsafe { alloc.dupe(u8, old_edge.edge_id) } catch return error.OutOfMemory;
            sup_out_init += 1;
            sup_links[c] = unsafe { _.alloc.dupe(u8, edge_id_owned) } catch return error.OutOfMemory;
            sup_links_init += 1;
            sup_reasons[c] = unsafe { _.alloc.dupe(u8, "functional_fact_superseded") } catch return error.OutOfMemory;
            sup_reasons_init += 1;
            c += 1;
        }

        // Append the new edge first so any OOM leaves existing edges completely untouched
        _.appendEdgeRecord(tenant, edge_id_owned, input)?;
        transferred = true;

        // Commit supersessions (infallible now)
        const rec_ms = if (input.recorded_at_ms > 0) input.recorded_at_ms else input.valid_from_ms;
        let m: usize = 0;
        while (m < conflict_indices.items.len) {
            let old_edge = &tenant.edges.items[conflict_indices.items[m]];
            old_edge.valid_until_ms = input.valid_from_ms;
            old_edge.invalidated_at_ms = rec_ms;
            old_edge.status = .Superseded;
            unsafe { _.alloc.free(old_edge.superseded_by_edge_id); }
            old_edge.superseded_by_edge_id = sup_links[m];
            unsafe { _.alloc.free(old_edge.invalidation_reason); }
            old_edge.invalidation_reason = sup_reasons[m];
            m += 1;
        }
        unsafe { _.alloc.free(sup_links); }
        unsafe { _.alloc.free(sup_reasons); }

        if (conflict_indices.items.len > 0) {
            tenant.functional_conflict_count += @as(u64, @intCast(conflict_indices.items.len));
            _.total_functional_supersessions += @as(u64, @intCast(conflict_indices.items.len));
        }

        return FunctionalFactResult {
            alloc: alloc,
            edge_id: out_id,
            superseded_count: conflict_indices.items.len,
            superseded_edge_ids: sup_out,
        };
    }

    pub fn invalidateRelation(
        *_,
        input: InvalidateRelationInput,
    ): void! {
        if (input.edge_id.len == 0) return error.EmptyEdgeId;
        if (input.valid_until_ms <= 0) return error.InvalidTimestamp;
        const t_idx = _.requireTenantIndex(input.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const idx = tenant.findEdgeIndex(input.edge_id) ?? return error.EdgeNotFound;
        let edge = &tenant.edges.items[idx];

        if (edge.status != .Active) return error.EdgeAlreadyInvalidated;
        if (input.valid_until_ms <= edge.valid_from_ms) return error.InvalidTimeRange;

        const reason_dup = unsafe { _.alloc.dupe(u8, input.reason) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(reason_dup); } }
        const sup_dup = unsafe { _.alloc.dupe(u8, input.superseded_by_edge_id) } catch return error.OutOfMemory;

        unsafe { _.alloc.free(edge.invalidation_reason); }
        unsafe { _.alloc.free(edge.superseded_by_edge_id); }
        edge.invalidation_reason = reason_dup;
        edge.superseded_by_edge_id = sup_dup;
        edge.valid_until_ms = input.valid_until_ms;
        edge.invalidated_at_ms = input.valid_until_ms;
        edge.status = if (input.superseded_by_edge_id.len > 0) .Superseded else .Invalidated;

        if (input.valid_until_ms > tenant.latest_update_ms) {
            tenant.latest_update_ms = input.valid_until_ms;
        }
    }

    pub fn getEdge(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        edge_id: []const u8,
    ): EdgeView! {
        if (edge_id.len == 0) return error.EmptyEdgeId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const idx = tenant.findEdgeIndex(edge_id) ?? return error.EdgeNotFound;
        return buildEdgeView(alloc, &tenant.edges.items[idx]);
    }

    pub fn listEdges(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        as_of_ms: i64,
        include_invalidated: bool,
    ): EdgeList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];

        let indices = ManagedVec<usize>.init(alloc);
        defer indices.deinit();

        let i: usize = 0;
        while (i < tenant.edges.items.len) {
            const e = &tenant.edges.items[i];
            if (isEdgeValidAt(e.valid_from_ms, e.valid_until_ms, e.status, as_of_ms, include_invalidated)) {
                indices.push(i) catch return error.OutOfMemory;
            }
            i += 1;
        }

        let out = unsafe { alloc.alloc(EdgeView, indices.items.len) } catch return error.OutOfMemory;
        let initialized: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < initialized) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }
        let j: usize = 0;
        while (j < indices.items.len) {
            out[j] = buildEdgeView(alloc, &tenant.edges.items[indices.items[j]])?;
            initialized += 1;
            j += 1;
        }

        return EdgeList {
            alloc: alloc,
            items: out,
        };
    }

    pub fn listEntityEdges(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        entity_id: []const u8,
        direction: TraversalDirection,
        as_of_ms: i64,
        include_invalidated: bool,
    ): EdgeList! {
        if (entity_id.len == 0) return error.EmptyEntityId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        if (tenant.findEntityIndex(entity_id) == null) return error.EntityNotFound;

        let indices = ManagedVec<usize>.init(alloc);
        defer indices.deinit();

        let i: usize = 0;
        while (i < tenant.edges.items.len) {
            const e = &tenant.edges.items[i];
            const dir_ok = match (direction) {
                .Outgoing => std.mem.eql(u8, e.source_id, entity_id),
                .Incoming => std.mem.eql(u8, e.target_id, entity_id),
                .Both => std.mem.eql(u8, e.source_id, entity_id) || std.mem.eql(u8, e.target_id, entity_id),
            };
            if (dir_ok &&
                isEdgeValidAt(e.valid_from_ms, e.valid_until_ms, e.status, as_of_ms, include_invalidated))
            {
                indices.push(i) catch return error.OutOfMemory;
            }
            i += 1;
        }

        let out = unsafe { alloc.alloc(EdgeView, indices.items.len) } catch return error.OutOfMemory;
        let initialized: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < initialized) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }
        let j: usize = 0;
        while (j < indices.items.len) {
            out[j] = buildEdgeView(alloc, &tenant.edges.items[indices.items[j]])?;
            initialized += 1;
            j += 1;
        }

        return EdgeList {
            alloc: alloc,
            items: out,
        };
    }

    /// Returns the full chronological evolution of `(source_id, relation)` ordered by `valid_from_ms` ascending.
    pub fn getFactHistory(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        source_id: []const u8,
        relation: []const u8,
    ): EdgeList! {
        if (source_id.len == 0) return error.EmptyEntityId;
        if (relation.len == 0) return error.EmptyRelationType;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        if (tenant.findEntityIndex(source_id) == null) return error.EntityNotFound;

        let indices = ManagedVec<usize>.init(alloc);
        defer indices.deinit();

        let i: usize = 0;
        while (i < tenant.edges.items.len) {
            const e = &tenant.edges.items[i];
            if (std.mem.eql(u8, e.source_id, source_id) &&
                std.mem.eql(u8, e.relation, relation))
            {
                indices.push(i) catch return error.OutOfMemory;
            }
            i += 1;
        }

        // Insertion sort by (valid_from_ms, recorded_at_ms) ascending
        let s: usize = 1;
        while (s < indices.items.len) {
            const key_idx = indices.items[s];
            const key_edge = &tenant.edges.items[key_idx];
            let p: usize = s;
            while (p > 0) {
                const prev_edge = &tenant.edges.items[indices.items[p - 1]];
                if (prev_edge.valid_from_ms > key_edge.valid_from_ms ||
                    (prev_edge.valid_from_ms == key_edge.valid_from_ms &&
                        prev_edge.recorded_at_ms > key_edge.recorded_at_ms))
                {
                    indices.items[p] = indices.items[p - 1];
                    p -= 1;
                } else {
                    break;
                }
            }
            indices.items[p] = key_idx;
            s += 1;
        }

        let out = unsafe { alloc.alloc(EdgeView, indices.items.len) } catch return error.OutOfMemory;
        let initialized: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < initialized) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }

        let j: usize = 0;
        while (j < indices.items.len) {
            out[j] = buildEdgeView(alloc, &tenant.edges.items[indices.items[j]])?;
            initialized += 1;
            j += 1;
        }

        return EdgeList {
            alloc: alloc,
            items: out,
        };
    }

    // ------------------------------------------------------------------------
    // 5.4 Time-Travel Multi-Hop BFS Subgraph Retrieval & Shortest Path
    // ------------------------------------------------------------------------

    static fn edgeMatchesFilter(
        edge: *const EdgeRecord,
        as_of_ms: i64,
        relation_filter: []const u8,
        min_confidence_bps: u16,
        include_invalidated: bool,
    ): bool {
        if (!isEdgeValidAt(edge.valid_from_ms, edge.valid_until_ms, edge.status, as_of_ms, include_invalidated)) {
            return false;
        }
        if (edge.confidence_bps < min_confidence_bps) return false;
        if (relation_filter.len > 0 && !std.mem.eql(u8, edge.relation, relation_filter)) {
            return false;
        }
        return true;
    }

    /// Bounded-depth, cycle-safe multi-hop BFS neighborhood retrieval at timestamp `options.as_of_ms`.
    pub fn traverseNeighborhood(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        seed_entity_id: []const u8,
        options: TraversalOptions,
    ): SubgraphView! {
        if (seed_entity_id.len == 0) return error.EmptyEntityId;
        if (options.max_depth > _.config.max_traversal_depth) return error.InvalidDepth;
        if (options.max_nodes == 0 || options.max_edges == 0) return error.InvalidMaxResults;
        if (options.min_confidence_bps > CONFIDENCE_BPS_SCALE) return error.InvalidConfidence;

        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const seed_idx = tenant.findEntityIndex(seed_entity_id) ?? return error.EntityNotFound;
        const entity_count = tenant.entities.items.len;
        const edge_count = tenant.edges.items.len;

        const effective_max_nodes = if (options.max_nodes > _.config.max_traversal_nodes)
            _.config.max_traversal_nodes
        else
            options.max_nodes;

        let visited_nodes = unsafe { alloc.alloc(bool, entity_count) } catch return error.OutOfMemory;
        defer { unsafe { alloc.free(visited_nodes); } }
        @memset(visited_nodes, false);

        let visited_edges = unsafe { alloc.alloc(bool, edge_count) } catch return error.OutOfMemory;
        defer { unsafe { alloc.free(visited_edges); } }
        @memset(visited_edges, false);

        let queue = ManagedVec<BfsItem>.init(alloc);
        defer queue.deinit();

        let collected_nodes = ManagedVec<SubgraphNodeItem>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < collected_nodes.items.len) {
                collected_nodes.items[k].deinit(alloc);
                k += 1;
            }
            collected_nodes.deinit();
        }

        let collected_edges = ManagedVec<SubgraphEdgeItem>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < collected_edges.items.len) {
                collected_edges.items[k].deinit(alloc);
                k += 1;
            }
            collected_edges.deinit();
        }

        visited_nodes[seed_idx] = true;
        queue.push(BfsItem { entity_idx: seed_idx, depth: 0 }) catch return error.OutOfMemory;

        let truncated = false;
        let head: usize = 0;
        while (head < queue.items.len) {
            const cur = queue.items[head];
            head += 1;

            const ent = &tenant.entities.items[cur.entity_idx];
            const n_id = unsafe { alloc.dupe(u8, ent.entity_id) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(n_id); } }
            const n_type = unsafe { alloc.dupe(u8, ent.entity_type) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(n_type); } }
            const n_name = unsafe { alloc.dupe(u8, ent.name) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(n_name); } }
            const n_sum = unsafe { alloc.dupe(u8, ent.summary) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(n_sum); } }

            collected_nodes.push(SubgraphNodeItem {
                entity_id: n_id,
                entity_type: n_type,
                name: n_name,
                summary: n_sum,
                confidence_bps: ent.confidence_bps,
                depth: cur.depth,
            }) catch return error.OutOfMemory;

            if (cur.depth >= options.max_depth) {
                continue;
            }

            let e_i: usize = 0;
            while (e_i < edge_count) {
                const edge = &tenant.edges.items[e_i];
                if (!MemoryGraphHub.edgeMatchesFilter(
                    edge,
                    options.as_of_ms,
                    options.relation_filter,
                    options.min_confidence_bps,
                    options.include_invalidated,
                )) {
                    e_i += 1;
                    continue;
                }

                let neighbor_id: []const u8 = "";
                if (options.direction == .Outgoing || options.direction == .Both) {
                    if (std.mem.eql(u8, edge.source_id, ent.entity_id)) {
                        neighbor_id = edge.target_id;
                    }
                }
                if (neighbor_id.len == 0 && (options.direction == .Incoming || options.direction == .Both)) {
                    if (std.mem.eql(u8, edge.target_id, ent.entity_id)) {
                        neighbor_id = edge.source_id;
                    }
                }

                if (neighbor_id.len > 0) {
                    if (nb_idx := tenant.findEntityIndex(neighbor_id)) {
                        if (!visited_edges[e_i]) {
                            if (collected_edges.items.len < options.max_edges) {
                                visited_edges[e_i] = true;
                                const e_id = unsafe { alloc.dupe(u8, edge.edge_id) } catch return error.OutOfMemory;
                                errdefer { unsafe { alloc.free(e_id); } }
                                const e_src = unsafe { alloc.dupe(u8, edge.source_id) } catch return error.OutOfMemory;
                                errdefer { unsafe { alloc.free(e_src); } }
                                const e_rel = unsafe { alloc.dupe(u8, edge.relation) } catch return error.OutOfMemory;
                                errdefer { unsafe { alloc.free(e_rel); } }
                                const e_tgt = unsafe { alloc.dupe(u8, edge.target_id) } catch return error.OutOfMemory;
                                errdefer { unsafe { alloc.free(e_tgt); } }
                                const e_fact = unsafe { alloc.dupe(u8, edge.fact_text) } catch return error.OutOfMemory;
                                errdefer { unsafe { alloc.free(e_fact); } }
                                const e_sup = unsafe { alloc.dupe(u8, edge.superseded_by_edge_id) } catch return error.OutOfMemory;
                                errdefer { unsafe { alloc.free(e_sup); } }

                                collected_edges.push(SubgraphEdgeItem {
                                    edge_id: e_id,
                                    source_id: e_src,
                                    relation: e_rel,
                                    target_id: e_tgt,
                                    fact_text: e_fact,
                                    confidence_bps: edge.confidence_bps,
                                    valid_from_ms: edge.valid_from_ms,
                                    valid_until_ms: edge.valid_until_ms,
                                    status: edge.status,
                                    superseded_by_edge_id: e_sup,
                                    hop_depth: cur.depth + 1,
                                }) catch return error.OutOfMemory;
                            } else {
                                truncated = true;
                            }
                        }

                        if (!visited_nodes[nb_idx]) {
                            if (queue.items.len < effective_max_nodes) {
                                visited_nodes[nb_idx] = true;
                                queue.push(BfsItem {
                                    entity_idx: nb_idx,
                                    depth: cur.depth + 1,
                                }) catch return error.OutOfMemory;
                            } else {
                                truncated = true;
                            }
                        }
                    }
                }
                e_i += 1;
            }
        }

        const tid_dup = unsafe { alloc.dupe(u8, tenant.tenant_id) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(tid_dup); } }
        const seed_dup = unsafe { alloc.dupe(u8, seed_entity_id) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(seed_dup); } }

        const nodes_owned = unsafe { alloc.alloc(SubgraphNodeItem, collected_nodes.items.len) } catch return error.OutOfMemory;
        if (collected_nodes.items.len > 0) {
            @memcpy(nodes_owned, collected_nodes.items);
        }
        collected_nodes.clear();
        errdefer {
            let k: usize = 0;
            while (k < nodes_owned.len) {
                nodes_owned[k].deinit(alloc);
                k += 1;
            }
            unsafe {
                unsafe { alloc.free(nodes_owned); }
            }
        }
        const edges_owned = unsafe { alloc.alloc(SubgraphEdgeItem, collected_edges.items.len) } catch return error.OutOfMemory;
        if (collected_edges.items.len > 0) {
            @memcpy(edges_owned, collected_edges.items);
        }
        collected_edges.clear();

        _.total_traversals += 1;

        return SubgraphView {
            alloc: alloc,
            tenant_id: tid_dup,
            seed_entity_id: seed_dup,
            as_of_ms: options.as_of_ms,
            max_depth: options.max_depth,
            nodes: nodes_owned,
            edges: edges_owned,
            truncated: truncated,
        };
    }

    /// Finds the shortest path between `source_id` and `target_id` at timestamp `options.as_of_ms`.
    pub fn findShortestPath(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        source_id: []const u8,
        target_id: []const u8,
        options: ShortestPathOptions,
    ): ShortestPathView! {
        if (source_id.len == 0 || target_id.len == 0) return error.EmptyEntityId;
        if (options.max_depth > _.config.max_path_depth) return error.InvalidDepth;
        if (options.min_confidence_bps > CONFIDENCE_BPS_SCALE) return error.InvalidConfidence;

        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const src_idx = tenant.findEntityIndex(source_id) ?? return error.EntityNotFound;
        const tgt_idx = tenant.findEntityIndex(target_id) ?? return error.EntityNotFound;

        _.total_shortest_path_queries += 1;

        const tid_dup = unsafe { alloc.dupe(u8, tenant.tenant_id) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(tid_dup); } }
        const src_dup = unsafe { alloc.dupe(u8, source_id) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(src_dup); } }
        const tgt_dup = unsafe { alloc.dupe(u8, target_id) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(tgt_dup); } }

        if (src_idx == tgt_idx) {
            let single_node = unsafe { alloc.alloc([]u8, 1) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(single_node); } }
            single_node[0] = unsafe { alloc.dupe(u8, source_id) } catch return error.OutOfMemory;
            const empty_steps = unsafe { alloc.alloc(PathStepItem, 0) } catch return error.OutOfMemory;
            return ShortestPathView {
                alloc: alloc,
                tenant_id: tid_dup,
                source_id: src_dup,
                target_id: tgt_dup,
                as_of_ms: options.as_of_ms,
                found: true,
                hop_count: 0,
                node_ids: single_node,
                steps: empty_steps,
            };
        }

        const n_entities = tenant.entities.items.len;
        let visited = unsafe { alloc.alloc(bool, n_entities) } catch return error.OutOfMemory;
        defer { unsafe { alloc.free(visited); } }
        @memset(visited, false);

        let parent_node = unsafe { alloc.alloc(usize, n_entities) } catch return error.OutOfMemory;
        defer { unsafe { alloc.free(parent_node); } }
        @memset(parent_node, 0);

        let parent_edge = unsafe { alloc.alloc(usize, n_entities) } catch return error.OutOfMemory;
        defer { unsafe { alloc.free(parent_edge); } }
        @memset(parent_edge, 0);

        let depth_arr = unsafe { alloc.alloc(usize, n_entities) } catch return error.OutOfMemory;
        defer { unsafe { alloc.free(depth_arr); } }
        @memset(depth_arr, 0);

        let queue = ManagedVec<usize>.init(alloc);
        defer queue.deinit();

        visited[src_idx] = true;
        queue.push(src_idx) catch return error.OutOfMemory;

        let found = false;
        let head: usize = 0;
        while (head < queue.items.len && !found) {
            const cur_idx = queue.items[head];
            head += 1;
            const cur_depth = depth_arr[cur_idx];
            if (cur_depth >= options.max_depth) continue;

            const cur_ent = &tenant.entities.items[cur_idx];
            let e_i: usize = 0;
            while (e_i < tenant.edges.items.len) {
                const edge = &tenant.edges.items[e_i];
                if (!MemoryGraphHub.edgeMatchesFilter(
                    edge,
                    options.as_of_ms,
                    options.relation_filter,
                    options.min_confidence_bps,
                    false,
                )) {
                    e_i += 1;
                    continue;
                }

                let next_id: []const u8 = "";
                if (options.direction == .Outgoing || options.direction == .Both) {
                    if (std.mem.eql(u8, edge.source_id, cur_ent.entity_id)) {
                        next_id = edge.target_id;
                    }
                }
                if (next_id.len == 0 && (options.direction == .Incoming || options.direction == .Both)) {
                    if (std.mem.eql(u8, edge.target_id, cur_ent.entity_id)) {
                        next_id = edge.source_id;
                    }
                }

                if (next_id.len > 0) {
                    if (nb_idx := tenant.findEntityIndex(next_id)) {
                        if (!visited[nb_idx]) {
                            visited[nb_idx] = true;
                            parent_node[nb_idx] = cur_idx;
                            parent_edge[nb_idx] = e_i;
                            depth_arr[nb_idx] = cur_depth + 1;
                            if (nb_idx == tgt_idx) {
                                found = true;
                                break;
                            }
                            queue.push(nb_idx) catch return error.OutOfMemory;
                        }
                    }
                }
                e_i += 1;
            }
        }

        if (!found) {
            const empty_nodes = unsafe { alloc.alloc([]u8, 0) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(empty_nodes); } }
            const empty_steps = unsafe { alloc.alloc(PathStepItem, 0) } catch return error.OutOfMemory;
            return ShortestPathView {
                alloc: alloc,
                tenant_id: tid_dup,
                source_id: src_dup,
                target_id: tgt_dup,
                as_of_ms: options.as_of_ms,
                found: false,
                hop_count: 0,
                node_ids: empty_nodes,
                steps: empty_steps,
            };
        }

        // Reconstruct path backwards from tgt_idx to src_idx
        const hops = depth_arr[tgt_idx];
        let rev_nodes = unsafe { alloc.alloc(usize, hops + 1) } catch return error.OutOfMemory;
        defer { unsafe { alloc.free(rev_nodes); } }
        let rev_edges = unsafe { alloc.alloc(usize, hops) } catch return error.OutOfMemory;
        defer { unsafe { alloc.free(rev_edges); } }

        let cur = tgt_idx;
        let step_k = hops;
        rev_nodes[step_k] = cur;
        while (step_k > 0) {
            rev_edges[step_k - 1] = parent_edge[cur];
            cur = parent_node[cur];
            step_k -= 1;
            rev_nodes[step_k] = cur;
        }

        let out_nodes = unsafe { alloc.alloc([]u8, hops + 1) } catch return error.OutOfMemory;
        let out_nodes_init: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < out_nodes_init) {
                unsafe { alloc.free(out_nodes[k]); }
                k += 1;
            }
            unsafe { alloc.free(out_nodes); }
        }

        let ni: usize = 0;
        while (ni < hops + 1) {
            out_nodes[ni] = unsafe { alloc.dupe(u8, tenant.entities.items[rev_nodes[ni]].entity_id) } catch return error.OutOfMemory;
            out_nodes_init += 1;
            ni += 1;
        }

        let out_steps = unsafe { alloc.alloc(PathStepItem, hops) } catch return error.OutOfMemory;
        let out_steps_init: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < out_steps_init) {
                out_steps[k].deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(out_steps); }
        }

        let si: usize = 0;
        while (si < hops) {
            const edge = &tenant.edges.items[rev_edges[si]];
            const from_ent = &tenant.entities.items[rev_nodes[si]];
            const to_ent = &tenant.entities.items[rev_nodes[si + 1]];

            const e_id = unsafe { alloc.dupe(u8, edge.edge_id) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(e_id); } }
            const f_id = unsafe { alloc.dupe(u8, from_ent.entity_id) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(f_id); } }
            const rel = unsafe { alloc.dupe(u8, edge.relation) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(rel); } }
            const t_id = unsafe { alloc.dupe(u8, to_ent.entity_id) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(t_id); } }
            const fact = unsafe { alloc.dupe(u8, edge.fact_text) } catch return error.OutOfMemory;

            out_steps[si] = PathStepItem {
                edge_id: e_id,
                from_entity_id: f_id,
                relation: rel,
                to_entity_id: t_id,
                fact_text: fact,
                confidence_bps: edge.confidence_bps,
                valid_from_ms: edge.valid_from_ms,
                valid_until_ms: edge.valid_until_ms,
            };
            out_steps_init += 1;
            si += 1;
        }

        return ShortestPathView {
            alloc: alloc,
            tenant_id: tid_dup,
            source_id: src_dup,
            target_id: tgt_dup,
            as_of_ms: options.as_of_ms,
            found: true,
            hop_count: hops,
            node_ids: out_nodes,
            steps: out_steps,
        };
    }

    // ------------------------------------------------------------------------
    // 5.5 Metrics & Markdown Operations Diagnostics Report
    // ------------------------------------------------------------------------

    pub fn getTenantStats(alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): TenantGraphStatsView! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];

        let active_cnt: usize = 0;
        let inv_cnt: usize = 0;
        let sup_cnt: usize = 0;
        let ep_refs: usize = 0;
        let conf_sum: u64 = 0;

        let i: usize = 0;
        while (i < tenant.edges.items.len) {
            const e = &tenant.edges.items[i];
            match (e.status) {
                .Active => active_cnt += 1,
                .Invalidated => inv_cnt += 1,
                .Superseded => sup_cnt += 1,
            }
            if (e.source_episode_id.len > 0) ep_refs += 1;
            conf_sum += @as(u64, e.confidence_bps);
            i += 1;
        }

        const avg_conf: u16 = if (tenant.edges.items.len == 0)
            CONFIDENCE_BPS_SCALE
        else
            @as(u16, @intCast(conf_sum / @as(u64, @intCast(tenant.edges.items.len))));

        const tid_dup = unsafe { alloc.dupe(u8, tenant.tenant_id) } catch return error.OutOfMemory;
        return TenantGraphStatsView {
            alloc: alloc,
            tenant_id: tid_dup,
            entity_count: tenant.entities.items.len,
            total_edge_count: tenant.edges.items.len,
            active_edge_count: active_cnt,
            invalidated_edge_count: inv_cnt,
            superseded_edge_count: sup_cnt,
            functional_conflict_count: tenant.functional_conflict_count,
            episode_ref_count: ep_refs,
            avg_confidence_bps: avg_conf,
            latest_update_ms: tenant.latest_update_ms,
        };
    }

    pub fn getMetrics(): GraphHubMetrics {
        let total_ents: usize = 0;
        let total_edgs: usize = 0;
        let active_edgs: usize = 0;
        let inv_edgs: usize = 0;
        let sup_edgs: usize = 0;

        let t: usize = 0;
        while (t < _.tenants.items.len) {
            const tenant = &_.tenants.items[t];
            total_ents += tenant.entities.items.len;
            total_edgs += tenant.edges.items.len;
            let e: usize = 0;
            while (e < tenant.edges.items.len) {
                match (tenant.edges.items[e].status) {
                    .Active => active_edgs += 1,
                    .Invalidated => inv_edgs += 1,
                    .Superseded => sup_edgs += 1,
                }
                e += 1;
            }
            t += 1;
        }

        return GraphHubMetrics {
            tenant_count: _.tenants.items.len,
            total_entities: total_ents,
            total_edges: total_edgs,
            active_edges: active_edgs,
            invalidated_edges: inv_edgs,
            superseded_edges: sup_edgs,
            total_upserts: _.total_upserts,
            total_relations_added: _.total_relations_added,
            total_functional_supersessions: _.total_functional_supersessions,
            total_traversals: _.total_traversals,
            total_shortest_path_queries: _.total_shortest_path_queries,
        };
    }

    pub fn renderMarkdownReport(alloc: std.mem.Allocator): []u8! {
        const m = _.getMetrics();
        let out = OwnedBytes.init(alloc);

        const header = std.fmt.allocPrint(
            alloc,
            "# Agent Memory Graph Report\n\n- Tenants: {d}\n- Total Entities: {d}\n- Total Edges: {d} (Active: {d}, Superseded: {d}, Invalidated: {d})\n- Operations: upserts={d}, relations_added={d}, functional_supersessions={d}, traversals={d}, shortest_paths={d}\n\n## Tenant Breakdown\n\n| Tenant | Entities | Edges | Active | Superseded | Invalidated | Conflicts | Avg Confidence (bps) |\n|---|---:|---:|---:|---:|---:|---:|---:|\n",
            .{
                m.tenant_count,
                m.total_entities,
                m.total_edges,
                m.active_edges,
                m.superseded_edges,
                m.invalidated_edges,
                m.total_upserts,
                m.total_relations_added,
                m.total_functional_supersessions,
                m.total_traversals,
                m.total_shortest_path_queries,
            },
        ) catch return error.OutOfMemory;
        defer { unsafe { alloc.free(header); } }
        out.appendSlice(header) catch return error.OutOfMemory;

        let t: usize = 0;
        while (t < _.tenants.items.len) {
            let stats = _.getTenantStats(alloc, _.tenants.items[t].tenant_id)?;
            defer stats.deinit();
            const row = std.fmt.allocPrint(
                alloc,
                "| `{s}` | {d} | {d} | {d} | {d} | {d} | {d} | {d} |\n",
                .{
                    stats.tenant_id,
                    stats.entity_count,
                    stats.total_edge_count,
                    stats.active_edge_count,
                    stats.superseded_edge_count,
                    stats.invalidated_edge_count,
                    stats.functional_conflict_count,
                    stats.avg_confidence_bps,
                },
            ) catch return error.OutOfMemory;
            defer { unsafe { alloc.free(row); } }
            out.appendSlice(row) catch return error.OutOfMemory;
            t += 1;
        }

        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 5.6 RFC 8878 Zstd ("MGR1") Cold Archive & Lossless Atomic Recovery
    // ------------------------------------------------------------------------

    static fn serializeAttrs(w: *BinWriter, attrs: []const AttrKvOwned): void! {
        w.writeU32Le(@as(u32, @intCast(attrs.len)))?;
        let i: usize = 0;
        while (i < attrs.len) {
            w.writeStr(attrs[i].key)?;
            w.writeStr(attrs[i].value)?;
            i += 1;
        }
    }

    static fn deserializeAttrs(
        r: *BinReader,
        alloc: std.mem.Allocator,
        max_attrs: usize,
    ): ManagedVec<AttrKvOwned>! {
        const count = @as(usize, r.readU32Le()?);
        if (count > max_attrs) return error.CorruptArchive;
        let out = ManagedVec<AttrKvOwned>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                out.items[k].deinit(alloc);
                k += 1;
            }
            out.deinit();
        }
        let i: usize = 0;
        while (i < count) {
            const k_s = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(k_s); } }
            const v_s = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(v_s); } }
            out.push(AttrKvOwned { key: k_s, value: v_s }) catch return error.OutOfMemory;
            i += 1;
        }
        return out;
    }

    static fn serializeTenant(w: *BinWriter, tenant: *const TenantGraph): void! {
        w.writeStr(tenant.tenant_id)?;
        w.writeU64Le(tenant.next_edge_seq)?;
        w.writeU64Le(tenant.functional_conflict_count)?;
        w.writeI64Le(tenant.latest_update_ms)?;

        w.writeU32Le(@as(u32, @intCast(tenant.entities.items.len)))?;
        let i: usize = 0;
        while (i < tenant.entities.items.len) {
            const e = &tenant.entities.items[i];
            w.writeStr(e.entity_id)?;
            w.writeStr(e.entity_type)?;
            w.writeStr(e.name)?;
            w.writeStr(e.summary)?;
            w.writeU16Le(e.confidence_bps)?;
            w.writeU32Le(e.version)?;
            w.writeI64Le(e.created_at_ms)?;
            w.writeI64Le(e.updated_at_ms)?;
            MemoryGraphHub.serializeAttrs(w, e.attributes.items)?;
            i += 1;
        }

        w.writeU32Le(@as(u32, @intCast(tenant.edges.items.len)))?;
        let j: usize = 0;
        while (j < tenant.edges.items.len) {
            const ed = &tenant.edges.items[j];
            w.writeStr(ed.edge_id)?;
            w.writeStr(ed.source_id)?;
            w.writeStr(ed.relation)?;
            w.writeStr(ed.target_id)?;
            w.writeStr(ed.fact_text)?;
            w.writeStr(ed.source_episode_id)?;
            w.writeU16Le(ed.confidence_bps)?;
            w.writeI64Le(ed.valid_from_ms)?;
            w.writeI64Le(ed.valid_until_ms)?;
            w.writeI64Le(ed.recorded_at_ms)?;
            w.writeI64Le(ed.invalidated_at_ms)?;
            w.writeStr(ed.invalidation_reason)?;
            w.writeStr(ed.superseded_by_edge_id)?;
            w.writeU8(@intFromEnum(ed.status))?;
            MemoryGraphHub.serializeAttrs(w, ed.attributes.items)?;
            j += 1;
        }
    }

    static fn deserializeTenant(
        r: *BinReader,
        alloc: std.mem.Allocator,
        config: MemoryGraphConfig,
        entities_total: *usize,
        edges_total: *usize,
    ): TenantGraph! {
        const tid = r.readStrDup(alloc)?;
        errdefer { unsafe { alloc.free(tid); } }
        if (tid.len == 0) return error.CorruptArchive;

        const next_seq = r.readU64Le()?;
        const conflict_cnt = r.readU64Le()?;
        const latest_ms = r.readI64Le()?;

        const e_count = @as(usize, r.readU32Le()?);
        if (e_count > config.max_entities_per_tenant) return error.EntityCapacityExceeded;

        let entities = ManagedVec<EntityRecord>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < entities.items.len) {
                entities.items[k].deinit(alloc);
                k += 1;
            }
            entities.deinit();
        }

        let i: usize = 0;
        while (i < e_count) {
            const eid = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(eid); } }
            const etype = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(etype); } }
            const ename = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(ename); } }
            const esum = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(esum); } }
            const conf = r.readU16Le()?;
            const ver = r.readU32Le()?;
            const created = r.readI64Le()?;
            const updated = r.readI64Le()?;
            let attrs = MemoryGraphHub.deserializeAttrs(r, alloc, config.max_attrs_per_item)?;
            errdefer {
                let a: usize = 0;
                while (a < attrs.items.len) {
                    attrs.items[a].deinit(alloc);
                    a += 1;
                }
                attrs.deinit();
            }
            entities.push(EntityRecord {
                entity_id: eid,
                entity_type: etype,
                name: ename,
                summary: esum,
                confidence_bps: conf,
                version: ver,
                created_at_ms: created,
                updated_at_ms: updated,
                attributes: attrs,
            }) catch return error.OutOfMemory;
            attrs = ManagedVec<AttrKvOwned>.init(alloc);
            entities_total.* += 1;
            i += 1;
        }

        const ed_count = @as(usize, r.readU32Le()?);
        if (ed_count > config.max_edges_per_tenant) return error.EdgeCapacityExceeded;

        let edges = ManagedVec<EdgeRecord>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < edges.items.len) {
                edges.items[k].deinit(alloc);
                k += 1;
            }
            edges.deinit();
        }

        let j: usize = 0;
        while (j < ed_count) {
            const edge_id = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(edge_id); } }
            const src_id = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(src_id); } }
            const rel = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(rel); } }
            const tgt_id = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(tgt_id); } }
            const fact = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(fact); } }
            const ep = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(ep); } }
            const conf = r.readU16Le()?;
            const vf = r.readI64Le()?;
            const vu = r.readI64Le()?;
            const rec = r.readI64Le()?;
            const inv = r.readI64Le()?;
            const reason = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(reason); } }
            const sup_by = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(sup_by); } }
            const st = EdgeStatus.fromU8(r.readU8()?)?;
            let attrs = MemoryGraphHub.deserializeAttrs(r, alloc, config.max_attrs_per_item)?;
            errdefer {
                let a: usize = 0;
                while (a < attrs.items.len) {
                    attrs.items[a].deinit(alloc);
                    a += 1;
                }
                attrs.deinit();
            }

            edges.push(EdgeRecord {
                edge_id: edge_id,
                source_id: src_id,
                relation: rel,
                target_id: tgt_id,
                fact_text: fact,
                source_episode_id: ep,
                confidence_bps: conf,
                valid_from_ms: vf,
                valid_until_ms: vu,
                recorded_at_ms: rec,
                invalidated_at_ms: inv,
                invalidation_reason: reason,
                superseded_by_edge_id: sup_by,
                status: st,
                attributes: attrs,
            }) catch return error.OutOfMemory;
            attrs = ManagedVec<AttrKvOwned>.init(alloc);
            edges_total.* += 1;
            j += 1;
        }

        const tg = TenantGraph {
            tenant_id: tid,
            next_edge_seq: next_seq,
            functional_conflict_count: conflict_cnt,
            latest_update_ms: latest_ms,
            entities: entities,
            edges: edges,
        };
        entities = ManagedVec<EntityRecord>.init(alloc);
        edges = ManagedVec<EdgeRecord>.init(alloc);
        return tg;
    }

    static fn buildArchiveFrame(
        alloc: std.mem.Allocator,
        raw: []const u8,
        tenant_count: u32,
        level: i32,
        max_archive_bytes: usize,
    ): []u8! {
        if (raw.len > max_archive_bytes) return error.ArchiveTooLarge;
        const compressed = zstdCompressWithLevel(alloc, raw, level, true) catch return error.ZstdError;
        defer { unsafe { alloc.free(compressed); } }

        const total_len = MGR_HEADER_SIZE + compressed.len;
        if (total_len > max_archive_bytes) return error.ArchiveTooLarge;

        let frame = unsafe { alloc.alloc(u8, total_len) } catch return error.OutOfMemory;
        @memcpy(frame[0..4], MGR_MAGIC);
        frame[4] = MGR_VERSION;
        frame[5] = MGR_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        writeU32LeSlice(frame[8..12], tenant_count);
        writeU32LeSlice(frame[12..16], @as(u32, @intCast(raw.len)));
        writeU32LeSlice(frame[16..20], @as(u32, @intCast(compressed.len)));
        writeU64LeSlice(frame[20..28], computeFnv1a64(raw));
        writeU64LeSlice(frame[28..36], computeFnv1a64(compressed));
        @memcpy(frame[MGR_HEADER_SIZE..], compressed);
        return frame;
    }

    pub fn exportArchive(alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(alloc, _.config.default_zstd_level);
    }

    pub fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): []u8! {
        let w = BinWriter.init(alloc);
        defer w.deinit();

        const t_count = @as(u32, @intCast(_.tenants.items.len));
        w.writeU32Le(t_count)?;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            MemoryGraphHub.serializeTenant(&w, &_.tenants.items[i])?;
            i += 1;
        }

        return MemoryGraphHub.buildArchiveFrame(
            alloc,
            w.buf.items,
            t_count,
            level,
            _.config.max_archive_bytes,
        );
    }

    pub fn exportTenantArchive(alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): []u8! {
        return _.exportTenantArchiveWithLevel(alloc, tenant_id, _.config.default_zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        level: i32,
    ): []u8! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        let w = BinWriter.init(alloc);
        defer w.deinit();

        w.writeU32Le(1)?;
        MemoryGraphHub.serializeTenant(&w, tenant)?;

        return MemoryGraphHub.buildArchiveFrame(
            alloc,
            w.buf.items,
            1,
            level,
            _.config.max_archive_bytes,
        );
    }

    /// Atomically verifies, decompresses, and imports a `"MGR1"` Zstd archive.
    /// When `replace_existing` is true, replaces all tenants atomically; otherwise merges
    /// imported tenants (replacing matching tenant IDs). Any corruption or OOM rolls back cleanly.
    pub fn importArchive(
        *_,
        archive: []const u8,
        replace_existing: bool,
    ): ArchiveImportReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if (@as(usize, hdr.raw_len) > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }

        const comp_payload = archive[MGR_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch return error.ZstdError;
        defer { unsafe { _.alloc.free(raw); } }

        if (raw.len != @as(usize, hdr.raw_len)) return error.CorruptArchive;
        if (computeFnv1a64(raw) != hdr.raw_fnv64) return error.ChecksumMismatch;

        let reader = BinReader { data: raw, pos: 0 };
        const t_count = @as(usize, reader.readU32Le()?);
        if (t_count != @as(usize, hdr.tenant_count)) return error.CorruptArchive;

        let staged = ManagedVec<TenantGraph>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged.items.len) {
                staged.items[k].deinit(_.alloc);
                k += 1;
            }
            staged.deinit();
        }

        let entities_total: usize = 0;
        let edges_total: usize = 0;

        let i: usize = 0;
        while (i < t_count) {
            const tg = MemoryGraphHub.deserializeTenant(
                &reader,
                _.alloc,
                _.config,
                &entities_total,
                &edges_total,
            )?;
            staged.push(tg) catch return error.OutOfMemory;
            i += 1;
        }

        if (reader.pos != raw.len) return error.CorruptArchive;

        if (replace_existing) {
            let old_i: usize = 0;
            while (old_i < _.tenants.items.len) {
                _.tenants.items[old_i].deinit(_.alloc);
                old_i += 1;
            }
            _.tenants.deinit();
            _.tenants = staged;
            staged = ManagedVec<TenantGraph>.init(_.alloc);
        } else {
            let s_i: usize = 0;
            while (s_i < staged.items.len) {
                const incoming = staged.items[s_i];
                if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                    _.tenants.items[existing_idx].deinit(_.alloc);
                    _.tenants.items[existing_idx] = incoming;
                } else {
                    _.tenants.push(incoming) catch {
                        let rem = s_i;
                        while (rem < staged.items.len) {
                            staged.items[rem].deinit(_.alloc);
                            rem += 1;
                        }
                        staged.deinit();
                        return error.OutOfMemory;
                    };
                }
                s_i += 1;
            }
            staged.deinit();
        }

        return ArchiveImportReport {
            tenants_imported: t_count,
            entities_imported: entities_total,
            edges_imported: edges_total,
            raw_bytes: raw.len,
            compressed_bytes: archive.len,
        };
    }
}

// ============================================================================
// Additive Multi-Dimensional Memory Hypercube v2 Exports (Pure-CP Zero-FFI)
// ============================================================================

import * as hypercube_mod from "./hypercube.cp";
pub const hypercube = hypercube_mod;
export {
    HypercubeError,
    TAG_BIT_SAFETY,
    TAG_BIT_CONSTRAINT,
    TAG_BIT_DESIGNATOR,
    TAG_BIT_THERMAL,
    TAG_BIT_POWER,
    TAG_BIT_SCHEDULE,
    TAG_BIT_COST,
    TAG_BIT_RULE,
    TAG_BIT_CROSS_APP,
    RANK_SYS_PINNED_SAFETY,
    RANK_EXACT_ENTITY,
    RANK_GRAPH_1HOP_FLOOR,
    RANK_PINNED_BOOST,
    SQLITE_WAL_PRAGMAS,
    SQLITE_HYPERCUBE_SCHEMA_DDL,
    buildSqliteRememberSql,
    buildSqliteFtsInsertSql,
    buildSqliteEdgeUpsertSql,
    buildSqliteSkillResolveSql,
    buildSqliteRecallSql,
    ScopeLayer,
    Visibility,
    MemoryTier,
    OverlayCascadeMode,
    HypercubeCoord,
    AccessContext,
    VisibilityDecision,
    parseScopeLayer,
    scopeLayerName,
    formatCanonicalLayerKey,
    csvHasToken,
    canRead,
    canWrite,
    evaluateReadDecision,
    HypercubeMemoryInput,
    HypercubeEdgeInput,
    RecallOptions,
    RecallItem,
    RecallResult,
    OneHopNeighborEdge,
    OneHopExpansion,
    SkillOverlayInput,
    ResolvedSkillItem,
    SkillResolution,
    SkillOverlayResolver,
    InspectorOptions,
    LayerStat,
    InspectorSnapshot,
    CompactionReport,
    HypercubeStore,
} from "./hypercube.cp";
