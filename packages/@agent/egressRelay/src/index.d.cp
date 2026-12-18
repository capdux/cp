// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error RelayError { OutOfMemory, EmptyTenantId, EmptyNodeId, InvalidMaxStreams, NodeAlreadyExists, NodeNotFound, NodeRevoked, NoAvailableRoute, InvalidFrame, UnsupportedVersion, AuthFailed, CompressionFailed, DecompressionFailed, InvalidAuditBlob }

export enum EdgeKind {
    HomeRouter = 0,
    DesktopDaemon = 1,
    BrowserExtension = 2,
    MobileCompanion = 3,
    ByoProxy = 4
}

export enum RelayFrameKind {
    HttpRequest = 1,
    SseChunk = 2,
    SseDone = 3,
    Heartbeat = 4,
    Error = 5,
    Cancel = 6
}

export enum RouteDecision {
    EdgeNode = 0,
    TenantByoProxy = 1,
    DirectFallback = 2,
    Rejected = 3
}

export class EdgeNode {
    node_id: []u8,
    tenant_id: []u8,
    kind: EdgeKind,
    region: []u8,
    key_id: []u8,
    shared_secret: [32]u8,
    ewma_latency_ms: f64,
    active_streams: u32,
    max_streams: u32,
    last_heartbeat_ms: i64,
    consecutive_failures: u32,
    circuit_open_until_ms: i64,
    revoked: bool,
    has_latency_sample: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isCircuitOpen(now_ms: i64): bool;
    fn isStale(now_ms: i64, stale_window_ms: i64): bool;
    fn hasCapacity(): bool;
}

export class DecodedRelayFrame {
    version: u8,
    kind: RelayFrameKind,
    stream_id: u64,
    seq: u32,
    nonce: [12]u8,
    payload: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RouteSelection {
    decision: RouteDecision,
    node_id: &[]u8,
    region: &[]u8,
    key_id: &[]u8,
    kind: EdgeKind?,
    ewma_latency_ms: f64,
    active_streams: u32,
    region_matched: bool,
}

export class RelayAuditEntry {
    tenant_id: []u8,
    node_id: []u8,
    decision: RouteDecision,
    latency_ms: f64,
    timestamp_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RelayConfig {
    heartbeat_stale_ms: i64,
    circuit_fail_threshold: u32,
    circuit_cooldown_ms: i64,
    ewma_alpha: f64,
    zstd_level: i32,
    record_audit: bool,
}

export fn encodeEncryptedFrame(alloc: std.mem.Allocator, key: [32]u8, kind: RelayFrameKind, stream_id: u64, seq: u32, nonce: [12]u8, plaintext: &[]u8): ![]u8;
export fn decodeEncryptedFrame(alloc: std.mem.Allocator, key: [32]u8, frame_bytes: &[]u8): !DecodedRelayFrame;
export fn dupeOrEmpty(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn deriveKeyId(alloc: std.mem.Allocator, secret: [32]u8): ![]u8;
export fn writeU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u32): !void;
export fn writeU64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u64): !void;
export fn writeI64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: i64): !void;
export fn readU32Le(src: &[]u8, pos: &mut usize): !u32;
export fn readU64Le(src: &[]u8, pos: &mut usize): !u64;
export fn readI64Le(src: &[]u8, pos: &mut usize): !i64;
export fn readLenSlice(src: &[]u8, pos: &mut usize): !&[]u8;
export class EgressRelayHub {
    alloc: std.mem.Allocator,
    config: RelayConfig,
    nodes: std.ArrayListUnmanaged(EdgeNode),
    audit_logs: std.ArrayListUnmanaged(RelayAuditEntry),
    active: bool,
    fn init(alloc: std.mem.Allocator): EgressRelayHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: RelayConfig): EgressRelayHub;
    fn __cp_deinit(_: &mut EgressRelayHub);
    fn deinit(_: auto);
    fn nodeCount(): usize;
    fn tenantNodeCount(tenant_id: &[]u8): usize;
    fn auditCount(): usize;
    fn getAuditEntry(idx: usize): RelayAuditEntry?;
    fn clearAuditLogs(_: auto);
    fn findNodeIndex(tenant_id: &[]u8, node_id: &[]u8): usize?;
    fn getNode(tenant_id: &[]u8, node_id: &[]u8): EdgeNode?;
    fn appendAudit(_: auto, tenant_id: &[]u8, node_id: &[]u8, decision: RouteDecision, latency_ms: f64, timestamp_ms: i64): !void;
    fn updateEwma(node: &mut EdgeNode, sample_ms: f64);
    fn registerNode(_: auto, tenant_id: &[]u8, node_id: &[]u8, kind: EdgeKind, region: &[]u8, secret: [32]u8, max_streams: u32, now_ms: i64): !void;
    fn registerNodeWithKeyId(_: auto, tenant_id: &[]u8, node_id: &[]u8, kind: EdgeKind, region: &[]u8, key_id: &[]u8, secret: [32]u8, max_streams: u32, now_ms: i64): !void;
    fn heartbeat(_: auto, tenant_id: &[]u8, node_id: &[]u8, latency_ms: f64, now_ms: i64): !void;
    fn isBetterCandidate(cand: EdgeNode, cand_region_match: bool, best: EdgeNode, best_region_match: bool): bool;
    fn findBestEligibleNode(tenant_id: &[]u8, preferred_region: &[]u8, now_ms: i64, want_edge: bool): usize?;
    fn selectRoute(_: auto, tenant_id: &[]u8, preferred_region: &[]u8, now_ms: i64, allow_direct_fallback: bool): !RouteSelection;
    fn recordSuccess(_: auto, tenant_id: &[]u8, node_id: &[]u8, latency_ms: f64, now_ms: i64): !void;
    fn recordFailure(_: auto, tenant_id: &[]u8, node_id: &[]u8, now_ms: i64): !void;
    fn revokeNode(_: auto, tenant_id: &[]u8, node_id: &[]u8): !void;
    fn evictTenant(_: auto, tenant_id: &[]u8): usize;
    fn evictStaleNodes(_: auto, now_ms: i64): usize;
    fn rawAuditSize(): usize;
    fn exportAuditZstd(alloc: std.mem.Allocator): ![]u8;
    fn importAuditZstd(_: auto, compressed: &[]u8): !usize;
}

