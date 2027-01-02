// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";
export error MemoryGraphError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyEntityId, EmptyEntityType, EmptyEntityName, EmptyEdgeId, EmptyRelationType, EmptyAttrKey, InvalidConfidence, InvalidTimeRange, InvalidTimestamp, InvalidDepth, InvalidMaxResults, SelfLoopNotAllowed, TenantNotFound, TenantCapacityExceeded, EntityNotFound, EntityCapacityExceeded, EdgeNotFound, EdgeAlreadyExists, EdgeAlreadyInvalidated, EdgeCapacityExceeded, AttrCapacityExceeded, DuplicateAttrKey, PathNotFound, InvalidArchiveMagic, UnsupportedArchiveVersion, TruncatedArchive, CorruptArchive, ChecksumMismatch, ArchiveTooLarge, ZstdError }

export enum EdgeStatus {
    Active = 0,
    Invalidated = 1,
    Superseded = 2
}

export enum TraversalDirection {
    Outgoing = 0,
    Incoming = 1,
    Both = 2
}

export class MemoryGraphConfig {
    max_tenants: usize,
    max_entities_per_tenant: usize,
    max_edges_per_tenant: usize,
    max_attrs_per_item: usize,
    max_traversal_depth: usize,
    max_traversal_nodes: usize,
    max_path_depth: usize,
    allow_self_loops: bool,
    default_zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class AttrKv {
    key: &[]u8,
    value: &[]u8,
}

export class AttrKvOwned {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EntityInput {
    tenant_id: &[]u8,
    entity_id: &[]u8,
    entity_type: &[]u8,
    name: &[]u8,
    summary: &[]u8,
    confidence_bps: u16,
    attributes: &[]AttrKv,
    now_ms: i64,
}

export class EntityUpsertResult {
    alloc: std.mem.Allocator,
    entity_id: []u8,
    created: bool,
    version: u32,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EntityUpsertResult);
}

export class RelationInput {
    tenant_id: &[]u8,
    edge_id: &[]u8,
    source_id: &[]u8,
    relation: &[]u8,
    target_id: &[]u8,
    fact_text: &[]u8,
    source_episode_id: &[]u8,
    confidence_bps: u16,
    valid_from_ms: i64,
    valid_until_ms: i64,
    recorded_at_ms: i64,
    attributes: &[]AttrKv,
}

export class RelationAddResult {
    alloc: std.mem.Allocator,
    edge_id: []u8,
    valid_from_ms: i64,
    valid_until_ms: i64,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut RelationAddResult);
}

export class FunctionalFactResult {
    alloc: std.mem.Allocator,
    edge_id: []u8,
    superseded_count: usize,
    superseded_edge_ids: [][]u8,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut FunctionalFactResult);
}

export class InvalidateRelationInput {
    tenant_id: &[]u8,
    edge_id: &[]u8,
    valid_until_ms: i64,
    reason: &[]u8,
    superseded_by_edge_id: &[]u8,
}

export class EntityView {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EntityView);
}

export class EntityList {
    alloc: std.mem.Allocator,
    items: []EntityView,
    deinitialized: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EntityList);
}

export class EdgeView {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EdgeView);
}

export class EdgeList {
    alloc: std.mem.Allocator,
    items: []EdgeView,
    deinitialized: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EdgeList);
}

export class TraversalOptions {
    as_of_ms: i64,
    max_depth: usize,
    max_nodes: usize,
    max_edges: usize,
    direction: TraversalDirection,
    relation_filter: &[]u8,
    min_confidence_bps: u16,
    include_invalidated: bool,
}

export class SubgraphNodeItem {
    entity_id: []u8,
    entity_type: []u8,
    name: []u8,
    summary: []u8,
    confidence_bps: u16,
    depth: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SubgraphEdgeItem {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SubgraphView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    seed_entity_id: []u8,
    as_of_ms: i64,
    max_depth: usize,
    nodes: []SubgraphNodeItem,
    edges: []SubgraphEdgeItem,
    truncated: bool,
    deinitialized: bool,
    fn nodeCount(): usize;
    fn edgeCount(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut SubgraphView);
}

export class ShortestPathOptions {
    as_of_ms: i64,
    max_depth: usize,
    direction: TraversalDirection,
    relation_filter: &[]u8,
    min_confidence_bps: u16,
}

export class PathStepItem {
    edge_id: []u8,
    from_entity_id: []u8,
    relation: []u8,
    to_entity_id: []u8,
    fact_text: []u8,
    confidence_bps: u16,
    valid_from_ms: i64,
    valid_until_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ShortestPathView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    source_id: []u8,
    target_id: []u8,
    as_of_ms: i64,
    found: bool,
    hop_count: usize,
    node_ids: [][]u8,
    steps: []PathStepItem,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ShortestPathView);
}

export class ContextRenderOptions {
    max_chars: usize,
    include_timestamps: bool,
    include_confidence: bool,
    include_entity_summaries: bool,
}

export class TenantGraphStatsView {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantGraphStatsView);
}

export class GraphHubMetrics {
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

export class ArchiveHeader {
    version: u8,
    flags: u8,
    tenant_count: u32,
    raw_len: u32,
    compressed_len: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    tenants_imported: usize,
    entities_imported: usize,
    edges_imported: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn isEdgeValidAt(valid_from_ms: i64, valid_until_ms: i64, status: EdgeStatus, as_of_ms: i64, include_invalidated: bool): bool;
export fn decodeU16Le(buf: &[]u8): u16;
export fn decodeU32Le(buf: &[]u8): u32;
export fn decodeU64Le(buf: &[]u8): u64;
export fn writeU32LeSlice(dst: []u8, v: u32);
export fn writeU64LeSlice(dst: []u8, v: u64);
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16Le(_: auto, v: u16): !void;
    fn writeU32Le(_: auto, v: u32): !void;
    fn writeU64Le(_: auto, v: u64): !void;
    fn writeI64Le(_: auto, v: i64): !void;
    fn writeStr(_: auto, s: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU16Le(_: auto): !u16;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readI64Le(_: auto): !i64;
    fn readStrDup(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class EntityRecord {
    entity_id: []u8,
    entity_type: []u8,
    name: []u8,
    summary: []u8,
    confidence_bps: u16,
    version: u32,
    created_at_ms: i64,
    updated_at_ms: i64,
    attributes: ManagedVec<AttrKvOwned>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EdgeRecord {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantGraph {
    tenant_id: []u8,
    next_edge_seq: u64,
    functional_conflict_count: u64,
    latest_update_ms: i64,
    entities: ManagedVec<EntityRecord>,
    edges: ManagedVec<EdgeRecord>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findEntityIndex(entity_id: &[]u8): usize?;
    fn findEdgeIndex(edge_id: &[]u8): usize?;
}

export fn cloneAttrList(alloc: std.mem.Allocator, attrs: &[]AttrKv, max_attrs: usize): !ManagedVec<AttrKvOwned>;
export fn cloneOwnedAttrSlice(alloc: std.mem.Allocator, src: &[]AttrKvOwned): ![]AttrKvOwned;
export fn asciiContainsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn buildEntityView(alloc: std.mem.Allocator, rec: &EntityRecord): !EntityView;
export fn buildEdgeView(alloc: std.mem.Allocator, rec: &EdgeRecord): !EdgeView;
export fn appendLimited(alloc: std.mem.Allocator, out: &mut OwnedBytes, chunk: &[]u8, max_chars: usize): !bool;
export fn renderSubgraphContext(alloc: std.mem.Allocator, subgraph: SubgraphView, options: ContextRenderOptions): ![]u8;
export class BfsItem {
    entity_idx: usize,
    depth: usize,
}

export class MemoryGraphHub {
    alloc: std.mem.Allocator,
    config: MemoryGraphConfig,
    tenants: ManagedVec<TenantGraph>,
    total_upserts: u64,
    total_relations_added: u64,
    total_functional_supersessions: u64,
    total_traversals: u64,
    total_shortest_path_queries: u64,
    deinitialized: bool,
    fn init(alloc: std.mem.Allocator): !MemoryGraphHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: MemoryGraphConfig): !MemoryGraphHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut MemoryGraphHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn requireTenantIndex(tenant_id: &[]u8): !usize;
    fn ensureTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn ensureTenant(_: auto, tenant_id: &[]u8): !void;
    fn removeTenant(_: auto, tenant_id: &[]u8): !void;
    fn upsertEntity(_: auto, alloc: std.mem.Allocator, input: EntityInput): !EntityUpsertResult;
    fn hasEntity(tenant_id: &[]u8, entity_id: &[]u8): bool;
    fn getEntity(alloc: std.mem.Allocator, tenant_id: &[]u8, entity_id: &[]u8): !EntityView;
    fn removeEntity(_: auto, tenant_id: &[]u8, entity_id: &[]u8): !usize;
    fn listEntities(alloc: std.mem.Allocator, tenant_id: &[]u8): !EntityList;
    fn searchEntitiesByType(alloc: std.mem.Allocator, tenant_id: &[]u8, entity_type: &[]u8): !EntityList;
    fn findEntitiesByName(alloc: std.mem.Allocator, tenant_id: &[]u8, name_query: &[]u8): !EntityList;
    fn validateRelationInput(tenant: &TenantGraph, input: RelationInput): !void;
    fn allocateEdgeId(_: auto, tenant: &mut TenantGraph, requested: &[]u8): ![]u8;
    fn appendEdgeRecord(_: auto, tenant: &mut TenantGraph, edge_id_owned: []u8, input: RelationInput): !void;
    fn addRelation(_: auto, alloc: std.mem.Allocator, input: RelationInput): !RelationAddResult;
    fn assertFunctionalFact(_: auto, alloc: std.mem.Allocator, input: RelationInput): !FunctionalFactResult;
    fn invalidateRelation(_: auto, input: InvalidateRelationInput): !void;
    fn getEdge(alloc: std.mem.Allocator, tenant_id: &[]u8, edge_id: &[]u8): !EdgeView;
    fn listEdges(alloc: std.mem.Allocator, tenant_id: &[]u8, as_of_ms: i64, include_invalidated: bool): !EdgeList;
    fn listEntityEdges(alloc: std.mem.Allocator, tenant_id: &[]u8, entity_id: &[]u8, direction: TraversalDirection, as_of_ms: i64, include_invalidated: bool): !EdgeList;
    fn getFactHistory(alloc: std.mem.Allocator, tenant_id: &[]u8, source_id: &[]u8, relation: &[]u8): !EdgeList;
    fn edgeMatchesFilter(edge: &EdgeRecord, as_of_ms: i64, relation_filter: &[]u8, min_confidence_bps: u16, include_invalidated: bool): bool;
    fn traverseNeighborhood(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, seed_entity_id: &[]u8, options: TraversalOptions): !SubgraphView;
    fn findShortestPath(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, source_id: &[]u8, target_id: &[]u8, options: ShortestPathOptions): !ShortestPathView;
    fn getTenantStats(alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantGraphStatsView;
    fn getMetrics(): GraphHubMetrics;
    fn renderMarkdownReport(alloc: std.mem.Allocator): ![]u8;
    fn serializeAttrs(w: &mut BinWriter, attrs: &[]AttrKvOwned): !void;
    fn deserializeAttrs(r: &mut BinReader, alloc: std.mem.Allocator, max_attrs: usize): !ManagedVec<AttrKvOwned>;
    fn serializeTenant(w: &mut BinWriter, tenant: &TenantGraph): !void;
    fn deserializeTenant(r: &mut BinReader, alloc: std.mem.Allocator, config: MemoryGraphConfig, entities_total: &mut usize, edges_total: &mut usize): !TenantGraph;
    fn buildArchiveFrame(alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u32, level: i32, max_archive_bytes: usize): ![]u8;
    fn exportArchive(alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): ![]u8;
    fn exportTenantArchive(alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator, tenant_id: &[]u8, level: i32): ![]u8;
    fn importArchive(_: auto, archive: &[]u8, replace_existing: bool): !ArchiveImportReport;
}

import {  } from "./hypercube.cp";
export { HypercubeError, TAG_BIT_SAFETY, TAG_BIT_CONSTRAINT, TAG_BIT_DESIGNATOR, TAG_BIT_THERMAL, TAG_BIT_POWER, TAG_BIT_SCHEDULE, TAG_BIT_COST, TAG_BIT_RULE, TAG_BIT_CROSS_APP, RANK_SYS_PINNED_SAFETY, RANK_EXACT_ENTITY, RANK_GRAPH_1HOP_FLOOR, RANK_PINNED_BOOST, SQLITE_WAL_PRAGMAS, SQLITE_HYPERCUBE_SCHEMA_DDL, buildSqliteRememberSql, buildSqliteFtsInsertSql, buildSqliteEdgeUpsertSql, buildSqliteSkillResolveSql, buildSqliteRecallSql, ScopeLayer, Visibility, MemoryTier, OverlayCascadeMode, HypercubeCoord, AccessContext, VisibilityDecision, parseScopeLayer, scopeLayerName, formatCanonicalLayerKey, csvHasToken, canRead, canWrite, evaluateReadDecision, HypercubeMemoryInput, HypercubeEdgeInput, RecallOptions, RecallItem, RecallResult, OneHopNeighborEdge, OneHopExpansion, SkillOverlayInput, ResolvedSkillItem, SkillResolution, SkillOverlayResolver, InspectorOptions, LayerStat, InspectorSnapshot, CompactionReport, HypercubeStore } from "./hypercube.cp";
