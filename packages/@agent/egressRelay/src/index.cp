// @agent/egressRelay — Pure-CP multi-tenant BYO-Edge LLM Egress Relay & Anti-Ban Control Plane
// Features:
//   1. Authenticated Binary Tunnel Framing (`encodeEncryptedFrame` / `decodeEncryptedFrame`):
//      Compact "CRLY" (0x43524C59) wire frame with ChaCha20-Poly1305 AEAD over payload + 34-byte
//      header AAD, keeping OAuth Bearer tokens & LLM prompts end-to-end encrypted across relays.
//   2. Multi-Tenant Edge Node Registry & Egress Control Plane (`EgressRelayHub`):
//      Strict tenant isolation, EWMA latency & health scoring (alpha = 0.3), region preference,
//      stream capacity gating, 3-strike per-node circuit breaker with cooldown recovery, stale
//      heartbeat eviction, node revocation, and tiered failover (EdgeNode -> ByoProxy -> Direct).
//   3. Zstd-Compressed Relay Telemetry & Audit Export (`exportAuditZstd` / `importAuditZstd`):
//      Compact binary audit log encoding ("CRA1") compressed via `cap:pack` Zstd level 3.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const FRAME_MAGIC: u32 = 0x4352_4C59; // "CRLY"
pub const FRAME_VERSION: u8 = 1;
pub const FRAME_HEADER_LEN: usize = 34; // 4 magic + 1 ver + 1 kind + 8 stream_id + 4 seq + 12 nonce + 4 len
pub const FRAME_TAG_LEN: usize = 16;
pub const FRAME_OVERHEAD: usize = FRAME_HEADER_LEN + FRAME_TAG_LEN; // 50 bytes

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_AUDIT_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_HEARTBEAT_STALE_MS: i64 = 30_000;
pub const DEFAULT_CIRCUIT_FAIL_THRESHOLD: u32 = 3;
pub const DEFAULT_CIRCUIT_COOLDOWN_MS: i64 = 30_000;
pub const DEFAULT_EWMA_ALPHA: f64 = 0.3;

const AUDIT_MAGIC: []const u8 = "CRA1";

pub err RelayError {
    OutOfMemory,
    EmptyTenantId,
    EmptyNodeId,
    InvalidMaxStreams,
    NodeAlreadyExists,
    NodeNotFound,
    NodeRevoked,
    NoAvailableRoute,
    InvalidFrame,
    UnsupportedVersion,
    AuthFailed,
    CompressionFailed,
    DecompressionFailed,
    InvalidAuditBlob,
}

// ============================================================================
// 1. Edge Node & Frame Enums / Data Models
// ============================================================================

pub enum EdgeKind: u8 {
    HomeRouter = 0,
    DesktopDaemon = 1,
    BrowserExtension = 2,
    MobileCompanion = 3,
    ByoProxy = 4,

    pub static fn fromU8(v: u8): EdgeKind! {
        return switch (v) {
            0 => .HomeRouter,
            1 => .DesktopDaemon,
            2 => .BrowserExtension,
            3 => .MobileCompanion,
            4 => .ByoProxy,
            else => RelayError.InvalidAuditBlob,
        };
    }

    pub fn isEdge(): bool {
        return _ != .ByoProxy;
    }
}

pub enum RelayFrameKind: u8 {
    HttpRequest = 1,
    SseChunk = 2,
    SseDone = 3,
    Heartbeat = 4,
    Error = 5,
    Cancel = 6,

    pub static fn fromU8(v: u8): RelayFrameKind! {
        return switch (v) {
            1 => .HttpRequest,
            2 => .SseChunk,
            3 => .SseDone,
            4 => .Heartbeat,
            5 => .Error,
            6 => .Cancel,
            else => RelayError.InvalidFrame,
        };
    }
}

pub enum RouteDecision: u8 {
    EdgeNode = 0,
    TenantByoProxy = 1,
    DirectFallback = 2,
    Rejected = 3,

    pub static fn fromU8(v: u8): RouteDecision! {
        return switch (v) {
            0 => .EdgeNode,
            1 => .TenantByoProxy,
            2 => .DirectFallback,
            3 => .Rejected,
            else => RelayError.InvalidAuditBlob,
        };
    }
}

pub struct EdgeNode {
    node_id: []u8,
    tenant_id: []u8,
    kind: EdgeKind,
    region: []u8,
    key_id: []u8,
    shared_secret: [32]u8,
    ewma_latency_ms: f64 = 0.0,
    active_streams: u32 = 0,
    max_streams: u32 = 16,
    last_heartbeat_ms: i64 = 0,
    consecutive_failures: u32 = 0,
    circuit_open_until_ms: i64 = 0,
    revoked: bool = false,
    has_latency_sample: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        std.crypto.secureZero(u8, &_.shared_secret);
        unsafe {
            if (_.node_id.len > 0) alloc.free(_.node_id);
            if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
            if (_.region.len > 0) alloc.free(_.region);
            if (_.key_id.len > 0) alloc.free(_.key_id);
        }
        _.node_id = &.{};
        _.tenant_id = &.{};
        _.region = &.{};
        _.key_id = &.{};
    }

    pub fn isCircuitOpen(now_ms: i64): bool {
        return _.circuit_open_until_ms > now_ms;
    }

    pub fn isStale(now_ms: i64, stale_window_ms: i64): bool {
        return (now_ms - _.last_heartbeat_ms) > stale_window_ms;
    }

    pub fn hasCapacity(): bool {
        return _.active_streams < _.max_streams;
    }
}

pub struct DecodedRelayFrame {
    version: u8,
    kind: RelayFrameKind,
    stream_id: u64,
    seq: u32,
    nonce: [12]u8,
    payload: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.payload.len > 0) {
            unsafe { alloc.free(_.payload); }
            _.payload = &.{};
        }
    }
}

pub struct RouteSelection {
    decision: RouteDecision,
    node_id: []const u8,
    region: []const u8,
    key_id: []const u8,
    kind: EdgeKind?,
    ewma_latency_ms: f64,
    active_streams: u32,
    region_matched: bool,
}

pub struct RelayAuditEntry {
    tenant_id: []u8,
    node_id: []u8,
    decision: RouteDecision,
    latency_ms: f64,
    timestamp_ms: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
            if (_.node_id.len > 0) alloc.free(_.node_id);
        }
        _.tenant_id = &.{};
        _.node_id = &.{};
    }
}

pub struct RelayConfig {
    heartbeat_stale_ms: i64 = DEFAULT_HEARTBEAT_STALE_MS,
    circuit_fail_threshold: u32 = DEFAULT_CIRCUIT_FAIL_THRESHOLD,
    circuit_cooldown_ms: i64 = DEFAULT_CIRCUIT_COOLDOWN_MS,
    ewma_alpha: f64 = DEFAULT_EWMA_ALPHA,
    zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    record_audit: bool = true,
}

// ============================================================================
// 2. Authenticated Binary Tunnel Framing (ChaCha20-Poly1305 AEAD)
// ============================================================================
// Wire Layout (big-endian integers):
//   [0..4]   magic       u32    = 0x43524C59 ("CRLY")
//   [4]      version     u8     = 1
//   [5]      kind        u8     = RelayFrameKind
//   [6..14]  stream_id   u64
//   [14..18] seq         u32
//   [18..30] nonce       [12]u8
//   [30..34] payload_len u32
//   [34..34+len]         ciphertext (ChaCha20-Poly1305, AAD = header[0..34])
//   [34+len..50+len]     Poly1305 authentication tag ([16]u8)

/// Encrypts `plaintext` into a self-contained "CRLY" AEAD binary tunnel frame.
/// The 34-byte frame header is bound as ChaCha20-Poly1305 AAD so any header or
/// ciphertext modification fails authentication during decoding.
/// Caller owns returned slice and must free it with `alloc.free(...)`.
pub fn encodeEncryptedFrame(
    alloc: std.mem.Allocator,
    key: [32]u8,
    kind: RelayFrameKind,
    stream_id: u64,
    seq: u32,
    nonce: [12]u8,
    plaintext: []const u8,
): []u8! {
    if (plaintext.len > 0xFFFF_FFFF) {
        return RelayError.InvalidFrame;
    }

    const total_len = FRAME_OVERHEAD + plaintext.len;
    let out = unsafe { alloc.alloc(u8, total_len) } catch return RelayError.OutOfMemory;
    errdefer unsafe { alloc.free(out); }

    // Populate 34-byte header (used as AAD)
    std.mem.writeInt(u32, out[0..4], FRAME_MAGIC, .big);
    out[4] = FRAME_VERSION;
    out[5] = @intFromEnum(kind);
    std.mem.writeInt(u64, out[6..14], stream_id, .big);
    std.mem.writeInt(u32, out[14..18], seq, .big);
    @memcpy(out[18..30], &nonce);
    std.mem.writeInt(u32, out[30..34], plaintext.len as u32, .big);

    const header = out[0..FRAME_HEADER_LEN];
    const ciphertext = out[FRAME_HEADER_LEN .. FRAME_HEADER_LEN + plaintext.len];
    let tag: [FRAME_TAG_LEN]u8 = undefined;

    std.crypto.aead.chacha_poly.ChaCha20Poly1305.encrypt(
        ciphertext,
        &tag,
        plaintext,
        header,
        nonce,
        key,
    );

    @memcpy(out[FRAME_HEADER_LEN + plaintext.len .. total_len], &tag);
    return out;
}

/// Validates and decrypts a "CRLY" AEAD binary tunnel frame.
/// Rejects malformed headers with `InvalidFrame`/`UnsupportedVersion` and any
/// header AAD, ciphertext, or tag tampering with `AuthFailed`.
/// Caller owns `DecodedRelayFrame.payload` and must call `frame.deinit(alloc)`.
pub fn decodeEncryptedFrame(
    alloc: std.mem.Allocator,
    key: [32]u8,
    frame_bytes: []const u8,
): DecodedRelayFrame! {
    if (frame_bytes.len < FRAME_OVERHEAD) {
        return RelayError.InvalidFrame;
    }

    const magic = std.mem.readInt(u32, frame_bytes[0..4], .big);
    if (magic != FRAME_MAGIC) {
        return RelayError.InvalidFrame;
    }

    const version = frame_bytes[4];
    if (version != FRAME_VERSION) {
        return RelayError.UnsupportedVersion;
    }

    const kind = RelayFrameKind.fromU8(frame_bytes[5])?;
    const stream_id = std.mem.readInt(u64, frame_bytes[6..14], .big);
    const seq = std.mem.readInt(u32, frame_bytes[14..18], .big);

    let nonce: [12]u8 = undefined;
    @memcpy(&nonce, frame_bytes[18..30]);

    const payload_len = std.mem.readInt(u32, frame_bytes[30..34], .big) as usize;
    if (FRAME_OVERHEAD + payload_len != frame_bytes.len) {
        return RelayError.InvalidFrame;
    }

    const header = frame_bytes[0..FRAME_HEADER_LEN];
    const ciphertext = frame_bytes[FRAME_HEADER_LEN .. FRAME_HEADER_LEN + payload_len];
    let tag: [FRAME_TAG_LEN]u8 = undefined;
    @memcpy(&tag, frame_bytes[FRAME_HEADER_LEN + payload_len .. frame_bytes.len]);

    let plaintext: []u8 = if (payload_len == 0)
        &.{}
    else
        unsafe { alloc.alloc(u8, payload_len) } catch return RelayError.OutOfMemory;
    errdefer if (plaintext.len > 0) unsafe { alloc.free(plaintext); }

    std.crypto.aead.chacha_poly.ChaCha20Poly1305.decrypt(
        plaintext,
        ciphertext,
        tag,
        header,
        nonce,
        key,
    ) catch {
        return RelayError.AuthFailed;
    };

    return DecodedRelayFrame {
        version: version,
        kind: kind,
        stream_id: stream_id,
        seq: seq,
        nonce: nonce,
        payload: plaintext,
    };
}

// ============================================================================
// 3. Internal Allocation & Binary Serialization Helpers
// ============================================================================

fn dupeOrEmpty(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return &.{};
    }
    return unsafe { alloc.dupe(u8, src) } catch return RelayError.OutOfMemory;
}

/// Derives a short deterministic non-secret key identifier (`k-<8 hex chars>`)
/// from SHA-256(secret) so logs and headers never expose raw key material.
fn deriveKeyId(alloc: std.mem.Allocator, secret: [32]u8): []u8! {
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(&secret, &digest, .{});
    const hex_chars = "0123456789abcdef";
    let out = unsafe { alloc.alloc(u8, 10) } catch return RelayError.OutOfMemory;
    out[0] = 'k';
    out[1] = '-';
    let i: usize = 0;
    while (i < 4) {
        out[2 + i * 2] = hex_chars[(digest[i] >> 4) & 0x0F];
        out[3 + i * 2] = hex_chars[digest[i] & 0x0F];
        i += 1;
    }
    return out;
}

fn writeU32Le(buf: *OwnedBytes, val: u32): void! {
    let bytes: [4]u8 = undefined;
    std.mem.writeInt(u32, &bytes, val, .little);
    buf.appendSlice(bytes[0..]) catch return RelayError.OutOfMemory;
}

fn writeU64Le(buf: *OwnedBytes, val: u64): void! {
    let bytes: [8]u8 = undefined;
    std.mem.writeInt(u64, &bytes, val, .little);
    buf.appendSlice(bytes[0..]) catch return RelayError.OutOfMemory;
}

fn writeI64Le(buf: *OwnedBytes, val: i64): void! {
    let bytes: [8]u8 = undefined;
    std.mem.writeInt(i64, &bytes, val, .little);
    buf.appendSlice(bytes[0..]) catch return RelayError.OutOfMemory;
}

fn readU32Le(src: []const u8, pos: *usize): u32! {
    if (pos.* + 4 > src.len) return RelayError.InvalidAuditBlob;
    const val = std.mem.readInt(u32, src[pos.* .. pos.* + 4][0..4], .little);
    pos.* += 4;
    return val;
}

fn readU64Le(src: []const u8, pos: *usize): u64! {
    if (pos.* + 8 > src.len) return RelayError.InvalidAuditBlob;
    const val = std.mem.readInt(u64, src[pos.* .. pos.* + 8][0..8], .little);
    pos.* += 8;
    return val;
}

fn readI64Le(src: []const u8, pos: *usize): i64! {
    if (pos.* + 8 > src.len) return RelayError.InvalidAuditBlob;
    const val = std.mem.readInt(i64, src[pos.* .. pos.* + 8][0..8], .little);
    pos.* += 8;
    return val;
}

fn readLenSlice(src: []const u8, pos: *usize): []const u8! {
    const n = readU32Le(src, pos)? as usize;
    if (pos.* + n > src.len) return RelayError.InvalidAuditBlob;
    const out = src[pos.* .. pos.* + n];
    pos.* += n;
    return out;
}

// ============================================================================
// 4. Multi-Tenant Egress Control Plane (`EgressRelayHub`)
// ============================================================================

pub struct EgressRelayHub {
    alloc: std.mem.Allocator,
    config: RelayConfig = .{},
    nodes: ManagedVec<EdgeNode>,
    audit_logs: ManagedVec<RelayAuditEntry>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): EgressRelayHub {
        return EgressRelayHub {
            alloc: alloc,
            config: .{},
            nodes: ManagedVec<EdgeNode>.init(alloc),
            audit_logs: ManagedVec<RelayAuditEntry>.init(alloc),
            active: true,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: RelayConfig): EgressRelayHub {
        return EgressRelayHub {
            alloc: alloc,
            config: config,
            nodes: ManagedVec<EdgeNode>.init(alloc),
            audit_logs: ManagedVec<RelayAuditEntry>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let ni: usize = 0;
            while (ni < _.nodes.items.len) {
                _.nodes.items[ni].deinit(_.alloc);
                ni += 1;
            }
            _.nodes.deinit();

            let ai: usize = 0;
            while (ai < _.audit_logs.items.len) {
                _.audit_logs.items[ai].deinit(_.alloc);
                ai += 1;
            }
            _.audit_logs.deinit();

            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn tenantNodeCount(tenant_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (std.mem.eql(u8, _.nodes.items[i].tenant_id, tenant_id)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn auditCount(): usize {
        return _.audit_logs.items.len;
    }

    pub fn getAuditEntry(idx: usize): RelayAuditEntry? {
        if (idx >= _.audit_logs.items.len) {
            return null;
        }
        return _.audit_logs.items[idx];
    }

    pub fn clearAuditLogs(*_) {
        let i: usize = 0;
        while (i < _.audit_logs.items.len) {
            _.audit_logs.items[i].deinit(_.alloc);
            i += 1;
        }
        _.audit_logs.clearRetainingCapacity();
    }

    fn findNodeIndex(tenant_id: []const u8, node_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (std.mem.eql(u8, _.nodes.items[i].tenant_id, tenant_id) &&
                std.mem.eql(u8, _.nodes.items[i].node_id, node_id))
            {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn getNode(tenant_id: []const u8, node_id: []const u8): EdgeNode? {
        if (idx := _.findNodeIndex(tenant_id, node_id)) {
            return _.nodes.items[idx];
        }
        return null;
    }

    fn appendAudit(
        *_,
        tenant_id: []const u8,
        node_id: []const u8,
        decision: RouteDecision,
        latency_ms: f64,
        timestamp_ms: i64,
    ): void! {
        if (!_.config.record_audit) {
            return;
        }
        const owned_tid = dupeOrEmpty(_.alloc, tenant_id)?;
        errdefer if (owned_tid.len > 0) unsafe { _.alloc.free(owned_tid); }
        const owned_nid = dupeOrEmpty(_.alloc, node_id)?;
        errdefer if (owned_nid.len > 0) unsafe { _.alloc.free(owned_nid); }

        _.audit_logs.push(RelayAuditEntry {
            tenant_id: owned_tid,
            node_id: owned_nid,
            decision: decision,
            latency_ms: latency_ms,
            timestamp_ms: timestamp_ms,
        }) catch return RelayError.OutOfMemory;
    }

    fn updateEwma(node: *EdgeNode, sample_ms: f64) {
        const clamped: f64 = if (sample_ms < 0.0) 0.0 else sample_ms;
        if (!node.has_latency_sample) {
            node.ewma_latency_ms = clamped;
            node.has_latency_sample = true;
        } else {
            const alpha = _.config.ewma_alpha;
            node.ewma_latency_ms = alpha * clamped + (1.0 - alpha) * node.ewma_latency_ms;
        }
    }

    /// Registers a tenant-bound edge node with an auto-derived deterministic `key_id`.
    pub fn registerNode(
        *_,
        tenant_id: []const u8,
        node_id: []const u8,
        kind: EdgeKind,
        region: []const u8,
        secret: [32]u8,
        max_streams: u32,
        now_ms: i64,
    ): void! {
        const derived_kid = deriveKeyId(_.alloc, secret)?;
        defer unsafe { _.alloc.free(derived_kid); }
        return _.registerNodeWithKeyId(
            tenant_id,
            node_id,
            kind,
            region,
            derived_kid,
            secret,
            max_streams,
            now_ms,
        );
    }

    /// Registers a tenant-bound edge node with an explicit `key_id`.
    pub fn registerNodeWithKeyId(
        *_,
        tenant_id: []const u8,
        node_id: []const u8,
        kind: EdgeKind,
        region: []const u8,
        key_id: []const u8,
        secret: [32]u8,
        max_streams: u32,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return RelayError.EmptyTenantId;
        if (node_id.len == 0) return RelayError.EmptyNodeId;
        if (max_streams == 0) return RelayError.InvalidMaxStreams;
        if (_.findNodeIndex(tenant_id, node_id) != null) {
            return RelayError.NodeAlreadyExists;
        }

        const owned_nid = dupeOrEmpty(_.alloc, node_id)?;
        errdefer if (owned_nid.len > 0) unsafe { _.alloc.free(owned_nid); }
        const owned_tid = dupeOrEmpty(_.alloc, tenant_id)?;
        errdefer if (owned_tid.len > 0) unsafe { _.alloc.free(owned_tid); }
        const owned_region = dupeOrEmpty(_.alloc, region)?;
        errdefer if (owned_region.len > 0) unsafe { _.alloc.free(owned_region); }
        const owned_kid = dupeOrEmpty(_.alloc, key_id)?;
        errdefer if (owned_kid.len > 0) unsafe { _.alloc.free(owned_kid); }

        _.nodes.push(EdgeNode {
            node_id: owned_nid,
            tenant_id: owned_tid,
            kind: kind,
            region: owned_region,
            key_id: owned_kid,
            shared_secret: secret,
            ewma_latency_ms: 0.0,
            active_streams: 0,
            max_streams: max_streams,
            last_heartbeat_ms: now_ms,
            consecutive_failures: 0,
            circuit_open_until_ms: 0,
            revoked: false,
            has_latency_sample: false,
        }) catch return RelayError.OutOfMemory;
    }

    /// Records a node heartbeat: updates EWMA latency (`0.3 * sample + 0.7 * prev`),
    /// refreshes `last_heartbeat_ms`, and resets `consecutive_failures`.
    pub fn heartbeat(
        *_,
        tenant_id: []const u8,
        node_id: []const u8,
        latency_ms: f64,
        now_ms: i64,
    ): void! {
        const idx = _.findNodeIndex(tenant_id, node_id) orelse return RelayError.NodeNotFound;
        let node = &_.nodes.items[idx];
        if (node.revoked) {
            return RelayError.NodeRevoked;
        }
        node.last_heartbeat_ms = now_ms;
        node.consecutive_failures = 0;
        _.updateEwma(node, latency_ms);
    }

    fn isBetterCandidate(
        cand: EdgeNode,
        cand_region_match: bool,
        best: EdgeNode,
        best_region_match: bool,
    ): bool {
        if (cand_region_match != best_region_match) {
            return cand_region_match;
        }
        if (cand.ewma_latency_ms != best.ewma_latency_ms) {
            return cand.ewma_latency_ms < best.ewma_latency_ms;
        }
        if (cand.active_streams != best.active_streams) {
            return cand.active_streams < best.active_streams;
        }
        return std.mem.order(u8, cand.node_id, best.node_id) == .lt;
    }

    fn findBestEligibleNode(
        tenant_id: []const u8,
        preferred_region: []const u8,
        now_ms: i64,
        want_edge: bool,
    ): usize? {
        let best_idx: usize? = null;
        let best_region_match = false;

        let i: usize = 0;
        while (i < _.nodes.items.len) {
            const node = _.nodes.items[i];
            if (std.mem.eql(u8, node.tenant_id, tenant_id) &&
                node.kind.isEdge() == want_edge &&
                !node.revoked &&
                !node.isStale(now_ms, _.config.heartbeat_stale_ms) &&
                !node.isCircuitOpen(now_ms) &&
                node.hasCapacity())
            {
                const region_match = preferred_region.len > 0 &&
                    std.mem.eql(u8, node.region, preferred_region);
                if (bidx := best_idx) {
                    if (_.isBetterCandidate(node, region_match, _.nodes.items[bidx], best_region_match)) {
                        best_idx = i;
                        best_region_match = region_match;
                    }
                } else {
                    best_idx = i;
                    best_region_match = region_match;
                }
            }
            i += 1;
        }
        return best_idx;
    }

    /// Selects the healthiest route for `tenant_id` with strict tenant isolation.
    /// Failover chain: healthy EdgeNode -> healthy TenantByoProxy -> DirectFallback (if allowed)
    /// or `RelayError.NoAvailableRoute` when strict edge/proxy-only.
    /// Increments `active_streams` on the chosen node; call `recordSuccess` or `recordFailure`
    /// when the stream finishes.
    pub fn selectRoute(
        *_,
        tenant_id: []const u8,
        preferred_region: []const u8,
        now_ms: i64,
        allow_direct_fallback: bool,
    ): RouteSelection! {
        if (tenant_id.len == 0) {
            return RelayError.EmptyTenantId;
        }

        // Tier 1: Tenant's own residential / desktop / browser / mobile EdgeNode
        if (edge_idx := _.findBestEligibleNode(tenant_id, preferred_region, now_ms, true)) {
            let node = &_.nodes.items[edge_idx];
            const region_match = preferred_region.len > 0 &&
                std.mem.eql(u8, node.region, preferred_region);
            _.appendAudit(tenant_id, node.node_id, .EdgeNode, node.ewma_latency_ms, now_ms)?;
            node.active_streams += 1;
            return RouteSelection {
                decision: .EdgeNode,
                node_id: node.node_id,
                region: node.region,
                key_id: node.key_id,
                kind: node.kind,
                ewma_latency_ms: node.ewma_latency_ms,
                active_streams: node.active_streams,
                region_matched: region_match,
            };
        }

        // Tier 2: Tenant's BYO proxy fallback
        if (proxy_idx := _.findBestEligibleNode(tenant_id, preferred_region, now_ms, false)) {
            let node = &_.nodes.items[proxy_idx];
            const region_match = preferred_region.len > 0 &&
                std.mem.eql(u8, node.region, preferred_region);
            _.appendAudit(tenant_id, node.node_id, .TenantByoProxy, node.ewma_latency_ms, now_ms)?;
            node.active_streams += 1;
            return RouteSelection {
                decision: .TenantByoProxy,
                node_id: node.node_id,
                region: node.region,
                key_id: node.key_id,
                kind: node.kind,
                ewma_latency_ms: node.ewma_latency_ms,
                active_streams: node.active_streams,
                region_matched: region_match,
            };
        }

        // Tier 3: Direct server egress fallback (if permitted) or strict rejection
        if (allow_direct_fallback) {
            _.appendAudit(tenant_id, "", .DirectFallback, 0.0, now_ms)?;
            return RouteSelection {
                decision: .DirectFallback,
                node_id: "",
                region: "",
                key_id: "",
                kind: null,
                ewma_latency_ms: 0.0,
                active_streams: 0,
                region_matched: false,
            };
        }

        _.appendAudit(tenant_id, "", .Rejected, 0.0, now_ms)?;
        return RelayError.NoAvailableRoute;
    }

    /// Marks an in-flight stream on `(tenant_id, node_id)` as completed successfully.
    /// Releases one stream slot, updates EWMA latency, and closes any half-open circuit.
    pub fn recordSuccess(
        *_,
        tenant_id: []const u8,
        node_id: []const u8,
        latency_ms: f64,
        now_ms: i64,
    ): void! {
        const idx = _.findNodeIndex(tenant_id, node_id) orelse return RelayError.NodeNotFound;
        let node = &_.nodes.items[idx];
        if (node.active_streams > 0) {
            node.active_streams -= 1;
        }
        node.consecutive_failures = 0;
        node.circuit_open_until_ms = 0;
        node.last_heartbeat_ms = now_ms;
        _.updateEwma(node, latency_ms);
    }

    /// Marks an in-flight stream on `(tenant_id, node_id)` as failed.
    /// Releases one stream slot and trips the per-node circuit breaker for
    /// `config.circuit_cooldown_ms` after `config.circuit_fail_threshold` (default 3) strikes.
    pub fn recordFailure(
        *_,
        tenant_id: []const u8,
        node_id: []const u8,
        now_ms: i64,
    ): void! {
        const idx = _.findNodeIndex(tenant_id, node_id) orelse return RelayError.NodeNotFound;
        let node = &_.nodes.items[idx];
        if (node.active_streams > 0) {
            node.active_streams -= 1;
        }
        node.consecutive_failures += 1;
        if (node.consecutive_failures >= _.config.circuit_fail_threshold) {
            node.circuit_open_until_ms = now_ms + _.config.circuit_cooldown_ms;
        }
    }

    /// Permanently revokes a compromised or decommissioned edge node and zeroes its secret.
    pub fn revokeNode(*_, tenant_id: []const u8, node_id: []const u8): void! {
        const idx = _.findNodeIndex(tenant_id, node_id) orelse return RelayError.NodeNotFound;
        let node = &_.nodes.items[idx];
        node.revoked = true;
        node.active_streams = 0;
        std.crypto.secureZero(u8, &node.shared_secret);
    }

    /// Removes and frees all edge nodes belonging to `tenant_id`.
    /// Returns the number of evicted nodes.
    pub fn evictTenant(*_, tenant_id: []const u8): usize {
        let removed: usize = 0;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.nodes.items.len) {
            if (std.mem.eql(u8, _.nodes.items[read_idx].tenant_id, tenant_id)) {
                _.nodes.items[read_idx].deinit(_.alloc);
                removed += 1;
            } else {
                if (write_idx != read_idx) {
                    _.nodes.items[write_idx] = _.nodes.items[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.nodes.len = write_idx;
        _.nodes.items = _.nodes.buf[0..write_idx];
        return removed;
    }

    /// Evicts all nodes whose `last_heartbeat_ms` has exceeded `config.heartbeat_stale_ms`.
    /// Returns the number of evicted nodes.
    pub fn evictStaleNodes(*_, now_ms: i64): usize {
        let removed: usize = 0;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.nodes.items.len) {
            if (_.nodes.items[read_idx].isStale(now_ms, _.config.heartbeat_stale_ms)) {
                _.nodes.items[read_idx].deinit(_.alloc);
                removed += 1;
            } else {
                if (write_idx != read_idx) {
                    _.nodes.items[write_idx] = _.nodes.items[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.nodes.len = write_idx;
        _.nodes.items = _.nodes.buf[0..write_idx];
        return removed;
    }

    // ========================================================================
    // 5. Zstd-Compressed Relay Telemetry & Audit Export (`exportAuditZstd` / `importAuditZstd`)
    // ========================================================================

    /// Returns the exact uncompressed binary size in bytes of all stored audit entries.
    pub fn rawAuditSize(): usize {
        // Header: 4B magic ("CRA1") + 4B entry_count
        let total: usize = 8;
        // Per entry fixed: 1B decision + 8B latency_ms + 8B timestamp_ms + 4B tid_len + 4B nid_len = 25B
        let i: usize = 0;
        while (i < _.audit_logs.items.len) {
            const entry = _.audit_logs.items[i];
            total += 25 + entry.tenant_id.len + entry.node_id.len;
            i += 1;
        }
        return total;
    }

    /// Serializes all recorded relay routing audit entries into a compact binary frame ("CRA1")
    /// and compresses with Zstd via `cap:pack`.
    /// Caller owns returned slice and must free it with `alloc.free(...)`.
    pub fn exportAuditZstd(alloc: std.mem.Allocator): []u8! {
        let raw = OwnedBytes.init(alloc);
        defer raw.deinit();

        raw.reserve(_.rawAuditSize()) catch return RelayError.OutOfMemory;
        raw.appendSlice(AUDIT_MAGIC) catch return RelayError.OutOfMemory;
        writeU32Le(&raw, _.audit_logs.items.len as u32)?;

        let i: usize = 0;
        while (i < _.audit_logs.items.len) {
            const entry = _.audit_logs.items[i];
            raw.appendByte(@intFromEnum(entry.decision)) catch return RelayError.OutOfMemory;
            const lat_bits: u64 = @bitCast(entry.latency_ms);
            writeU64Le(&raw, lat_bits)?;
            writeI64Le(&raw, entry.timestamp_ms)?;
            writeU32Le(&raw, entry.tenant_id.len as u32)?;
            raw.appendSlice(entry.tenant_id) catch return RelayError.OutOfMemory;
            writeU32Le(&raw, entry.node_id.len as u32)?;
            raw.appendSlice(entry.node_id) catch return RelayError.OutOfMemory;
            i += 1;
        }

        const compressed = zstdCompressWithLevel(alloc, raw.items, _.config.zstd_level, true) catch {
            return RelayError.CompressionFailed;
        };
        return compressed;
    }

    /// Decompresses and restores a Zstd relay audit log blob, atomically replacing
    /// the hub's current audit log buffer. Returns the number of restored entries.
    pub fn importAuditZstd(*_, compressed: []const u8): usize! {
        const raw = zstdDecompress(_.alloc, compressed, DEFAULT_MAX_AUDIT_BYTES) catch {
            return RelayError.DecompressionFailed;
        };
        defer unsafe { _.alloc.free(raw); }

        if (raw.len < 8 || !std.mem.eql(u8, raw[0..4], AUDIT_MAGIC)) {
            return RelayError.InvalidAuditBlob;
        }

        let pos: usize = 4;
        const count = readU32Le(raw, &pos)? as usize;

        let restored = ManagedVec<RelayAuditEntry>.init(_.alloc);
        errdefer {
            let ri: usize = 0;
            while (ri < restored.items.len) {
                restored.items[ri].deinit(_.alloc);
                ri += 1;
            }
            restored.deinit();
        }

        let i: usize = 0;
        while (i < count) {
            if (pos + 1 > raw.len) return RelayError.InvalidAuditBlob;
            const decision = RouteDecision.fromU8(raw[pos])?;
            pos += 1;

            const lat_bits = readU64Le(raw, &pos)?;
            const latency_ms: f64 = @bitCast(lat_bits);
            const timestamp_ms = readI64Le(raw, &pos)?;
            const tid_slice = readLenSlice(raw, &pos)?;
            const nid_slice = readLenSlice(raw, &pos)?;

            const owned_tid = dupeOrEmpty(_.alloc, tid_slice)?;
            errdefer if (owned_tid.len > 0) unsafe { _.alloc.free(owned_tid); }
            const owned_nid = dupeOrEmpty(_.alloc, nid_slice)?;
            errdefer if (owned_nid.len > 0) unsafe { _.alloc.free(owned_nid); }

            restored.push(RelayAuditEntry {
                tenant_id: owned_tid,
                node_id: owned_nid,
                decision: decision,
                latency_ms: latency_ms,
                timestamp_ms: timestamp_ms,
            }) catch return RelayError.OutOfMemory;
            i += 1;
        }

        if (pos != raw.len) {
            return RelayError.InvalidAuditBlob;
        }

        // Atomically replace existing audit log entries
        let old_i: usize = 0;
        while (old_i < _.audit_logs.items.len) {
            _.audit_logs.items[old_i].deinit(_.alloc);
            old_i += 1;
        }
        _.audit_logs.deinit();
        _.audit_logs = restored;

        return count;
    }
}
