// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error ChannelRouterError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyAccountId, EmptyPeerId, EmptyMessageId, EmptySessionId, EmptyAgentId, EmptyDeliveryId, EmptyPairingCode, EmptyPayload, TenantAlreadyExists, TenantNotFound, TenantCapacityExceeded, ChannelAlreadyExists, ChannelNotFound, ChannelDisabled, ChannelCapacityExceeded, AccessDenied, SenderBlocked, PairingRequired, PairingCodeNotFound, PairingCodeExpired, PairingCodeAlreadyUsed, DuplicateMessage, SessionNotFound, SessionCapacityExceeded, InvalidChunkLimit, DeliveryNotFound, DeliveryAlreadyFinalized, OutboundCapacityExceeded, DeadLetterNotFound, DlqCapacityExceeded, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export enum ChannelKind {
    Telegram,
    Discord,
    Slack,
    WhatsApp,
    WebChat,
    Email,
    Webhook
}

export enum DmPolicy {
    Open,
    Pairing,
    AllowlistOnly
}

export enum AccessListKind {
    Allow,
    Deny
}

export enum SlashCommandKind {
    None,
    New,
    Reset,
    Model,
    Stop,
    Status,
    Custom
}

export enum RouteAction {
    DeliverToAgent,
    SessionReset,
    SessionNew,
    ModelSwitch,
    StopRun,
    StatusQuery
}

export enum DeliveryStatus {
    Pending,
    InFlight,
    Delivered,
    DeadLettered
}

export class ChannelRouterConfig {
    max_tenants: usize,
    max_channels_per_tenant: usize,
    max_sessions_per_tenant: usize,
    max_dedup_window_per_tenant: usize,
    dedup_ttl_ms: i64,
    pairing_ttl_ms: i64,
    max_delivery_attempts: u32,
    base_retry_backoff_ms: i64,
    max_retry_backoff_ms: i64,
    max_outbound_per_tenant: usize,
    max_dlq_per_tenant: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
}

export class ChannelEndpointConfig {
    tenant_id: &[]u8,
    channel: ChannelKind,
    account_id: &[]u8,
    default_agent_id: &[]u8,
    dm_policy: DmPolicy,
    max_chunk_bytes: usize,
    enabled: bool,
    created_at_ms: i64,
}

export class InboundMessageInput {
    tenant_id: &[]u8,
    channel: ChannelKind,
    account_id: &[]u8,
    peer_id: &[]u8,
    thread_id: &[]u8,
    message_id: &[]u8,
    sender_name: &[]u8,
    text: &[]u8,
    is_direct_message: bool,
    timestamp_ms: i64,
    metadata_json: &[]u8,
}

export class OutboundMessageInput {
    tenant_id: &[]u8,
    delivery_id: &[]u8,
    channel: ChannelKind,
    account_id: &[]u8,
    peer_id: &[]u8,
    thread_id: &[]u8,
    agent_session_id: &[]u8,
    payload: &[]u8,
    now_ms: i64,
    max_attempts: u32,
}

export class SlashCommand {
    kind: SlashCommandKind,
    name: &[]u8,
    args: &[]u8,
}

export class NormalizedEnvelope {
    alloc: std.mem.Allocator,
    released: bool,
    tenant_id: []u8,
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    thread_id: []u8,
    message_id: []u8,
    sender_name: []u8,
    text: []u8,
    normalized_text: []u8,
    is_direct_message: bool,
    timestamp_ms: i64,
    metadata_json: []u8,
    command_kind: SlashCommandKind,
    command_name: []u8,
    command_args: []u8,
    route_key_hash: u64,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut NormalizedEnvelope);
}

export class RouteDecision {
    alloc: std.mem.Allocator,
    released: bool,
    action: RouteAction,
    is_new_session: bool,
    session_rotated: bool,
    previous_session_id: []u8,
    agent_session_id: []u8,
    agent_id: []u8,
    route_key_hash: u64,
    generation: u32,
    envelope: NormalizedEnvelope,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut RouteDecision);
}

export class SessionSnapshot {
    alloc: std.mem.Allocator,
    released: bool,
    tenant_id: []u8,
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    thread_id: []u8,
    agent_session_id: []u8,
    agent_id: []u8,
    route_key_hash: u64,
    generation: u32,
    message_count: u64,
    created_at_ms: i64,
    last_active_ms: i64,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut SessionSnapshot);
}

export class PairingTicket {
    alloc: std.mem.Allocator,
    released: bool,
    code: []u8,
    tenant_id: []u8,
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    created_at_ms: i64,
    expires_at_ms: i64,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut PairingTicket);
}

export class ChunkResult {
    alloc: std.mem.Allocator,
    released: bool,
    channel: ChannelKind,
    max_bytes: usize,
    chunks: std.ArrayListUnmanaged([]u8),
    fn count(): usize;
    fn at(idx: usize): &[]u8;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ChunkResult);
}

export class DeliveryView {
    delivery_id: []u8,
    tenant_id: []u8,
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    thread_id: []u8,
    agent_session_id: []u8,
    payload: []u8,
    status: DeliveryStatus,
    attempt_count: u32,
    max_attempts: u32,
    next_attempt_at_ms: i64,
    created_at_ms: i64,
    updated_at_ms: i64,
    last_error: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DeliveryBatch {
    alloc: std.mem.Allocator,
    released: bool,
    items: std.ArrayListUnmanaged(DeliveryView),
    fn count(): usize;
    fn at(idx: usize): DeliveryView;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DeliveryBatch);
}

export class DeliveryFailResult {
    moved_to_dlq: bool,
    attempt_count: u32,
    max_attempts: u32,
    next_attempt_at_ms: i64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    tenant_count: u16,
    session_count: u16,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
}

export class RestoreReport {
    tenants_restored: usize,
    channels_restored: usize,
    sessions_restored: usize,
    access_rules_restored: usize,
    pairing_codes_restored: usize,
    dedup_entries_restored: usize,
    outbound_restored: usize,
    dlq_restored: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export class RouterStats {
    tenant_count: usize,
    channel_count: usize,
    session_count: usize,
    access_rule_count: usize,
    pairing_code_count: usize,
    dedup_entry_count: usize,
    outbound_pending_count: usize,
    outbound_inflight_count: usize,
    outbound_delivered_count: usize,
    dlq_count: usize,
}

export fn fnv1a64(data: &[]u8): u64;
export fn fnv1a64Update(h_in: u64, data: &[]u8): u64;
export fn fnv1a64UpdateByte(h_in: u64, b: u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn trimAscii(s: &[]u8): &[]u8;
export fn asciiLowerEq(a: &[]u8, b: &[]u8): bool;
export fn computeRouteKeyHash(tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, thread_id: &[]u8): u64;
export fn formatDeterministicSessionId(alloc: std.mem.Allocator, tenant_id: &[]u8, route_key_hash: u64, generation: u32): ![]u8;
export fn formatDeterministicPairingCode(alloc: std.mem.Allocator, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, now_ms: i64, seq: u64): ![]u8;
export fn writeU8(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): !void;
export fn writeU16LE(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u16): !void;
export fn writeU32LE(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn writeU64LE(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn writeI64LE(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn writeStr(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU16LE(_: auto): !u16;
    fn readU32LE(_: auto): !u32;
    fn readU64LE(_: auto): !u64;
    fn readI64LE(_: auto): !i64;
    fn readStrOwned(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn parseSlashCommand(text: &[]u8): SlashCommand;
export fn normalizeInboundMessage(alloc: std.mem.Allocator, input: InboundMessageInput): !NormalizedEnvelope;
export fn utf8SequenceLen(first_byte: u8): usize;
export fn floorUtf8Boundary(text: &[]u8, start: usize, candidate: usize): usize;
export class FenceState {
    in_fence: bool,
    lang_buf: [32]u8,
    lang_len: usize,
    fn lang(): &[]u8;
    fn setLang(_: auto, s: &[]u8);
    fn clearLang(_: auto);
}

export fn updateFenceState(state: &mut FenceState, slice: &[]u8);
export fn findBestSplitPoint(text: &[]u8, start: usize, budget: usize, in_fence: bool): usize;
export fn chunkMessageForChannel(alloc: std.mem.Allocator, channel: ChannelKind, text: &[]u8): !ChunkResult;
export fn chunkMessageWithLimit(alloc: std.mem.Allocator, channel: ChannelKind, text: &[]u8, max_bytes: usize): !ChunkResult;
export class ChannelEndpoint {
    channel: ChannelKind,
    account_id: []u8,
    default_agent_id: []u8,
    dm_policy: DmPolicy,
    max_chunk_bytes: usize,
    enabled: bool,
    created_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AccessRule {
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    kind: AccessListKind,
    updated_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PairingRecord {
    code: []u8,
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    created_at_ms: i64,
    expires_at_ms: i64,
    redeemed: bool,
    redeemed_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DedupEntry {
    channel: ChannelKind,
    account_id: []u8,
    message_id: []u8,
    seen_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SessionBinding {
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    thread_id: []u8,
    agent_session_id: []u8,
    agent_id: []u8,
    route_key_hash: u64,
    generation: u32,
    message_count: u64,
    created_at_ms: i64,
    last_active_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OutboundDelivery {
    delivery_id: []u8,
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    thread_id: []u8,
    agent_session_id: []u8,
    payload: []u8,
    status: DeliveryStatus,
    attempt_count: u32,
    max_attempts: u32,
    next_attempt_at_ms: i64,
    created_at_ms: i64,
    updated_at_ms: i64,
    last_error: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !DeliveryView;
}

export class TenantRouterState {
    tenant_id: []u8,
    pairing_seq: u64,
    channels: std.ArrayListUnmanaged(ChannelEndpoint),
    access_rules: std.ArrayListUnmanaged(AccessRule),
    pairing_codes: std.ArrayListUnmanaged(PairingRecord),
    dedup_window: std.ArrayListUnmanaged(DedupEntry),
    sessions: std.ArrayListUnmanaged(SessionBinding),
    outbound: std.ArrayListUnmanaged(OutboundDelivery),
    dlq: std.ArrayListUnmanaged(OutboundDelivery),
    fn init(alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantRouterState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findChannelIndex(channel: ChannelKind, account_id: &[]u8): usize?;
    fn findAccessRuleIndex(channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8): usize?;
    fn findSessionIndex(channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, thread_id: &[]u8): usize?;
    fn findOutboundIndex(delivery_id: &[]u8): usize?;
    fn findDlqIndex(delivery_id: &[]u8): usize?;
    fn upsertAccessRule(_: auto, alloc: std.mem.Allocator, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, kind: AccessListKind, now_ms: i64): !void;
    fn pruneExpiredDedup(_: auto, alloc: std.mem.Allocator, now_ms: i64, dedup_ttl_ms: i64);
    fn checkAndRecordDedup(_: auto, alloc: std.mem.Allocator, channel: ChannelKind, account_id: &[]u8, message_id: &[]u8, now_ms: i64, dedup_ttl_ms: i64, max_window: usize): !void;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class ChannelRouterHub {
    alloc: std.mem.Allocator,
    released: bool,
    config: ChannelRouterConfig,
    tenants: std.ArrayListUnmanaged(TenantRouterState),
    fn init(alloc: std.mem.Allocator): ChannelRouterHub;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: ChannelRouterConfig): !ChannelRouterHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ChannelRouterHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn ensureTenant(_: auto, tenant_id: &[]u8): !usize;
    fn registerChannel(_: auto, cfg: ChannelEndpointConfig): !void;
    fn setChannelEnabled(_: auto, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, enabled: bool): !void;
    fn setChannelDmPolicy(_: auto, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, dm_policy: DmPolicy): !void;
    fn allowPeer(_: auto, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, now_ms: i64): !void;
    fn denyPeer(_: auto, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, now_ms: i64): !void;
    fn removeAccessRule(_: auto, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8): !bool;
    fn isPeerAllowed(tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8): bool;
    fn issuePairingCode(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, now_ms: i64, ttl_ms: i64): !PairingTicket;
    fn redeemPairingCode(_: auto, tenant_id: &[]u8, code: &[]u8, peer_id: &[]u8, now_ms: i64): !void;
    fn routeInbound(_: auto, out_alloc: std.mem.Allocator, input: InboundMessageInput): !RouteDecision;
    fn rebindSession(_: auto, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, thread_id: &[]u8, new_agent_session_id: &[]u8, new_agent_id: &[]u8, now_ms: i64): !void;
    fn resetSession(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, thread_id: &[]u8, now_ms: i64): ![]u8;
    fn hasSession(tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, thread_id: &[]u8): bool;
    fn lookupSession(out_alloc: std.mem.Allocator, tenant_id: &[]u8, channel: ChannelKind, account_id: &[]u8, peer_id: &[]u8, thread_id: &[]u8): !SessionSnapshot;
    fn enqueueOutbound(_: auto, input: OutboundMessageInput): !bool;
    fn enqueueChunkedOutbound(_: auto, input: OutboundMessageInput): !usize;
    fn pollDueDeliveries(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, now_ms: i64, limit: usize): !DeliveryBatch;
    fn ackDelivery(_: auto, tenant_id: &[]u8, delivery_id: &[]u8, now_ms: i64): !void;
    fn computeBackoffMs(attempt_count: u32): i64;
    fn failDelivery(_: auto, tenant_id: &[]u8, delivery_id: &[]u8, err_reason: &[]u8, now_ms: i64): !DeliveryFailResult;
    fn listDeadLetters(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !DeliveryBatch;
    fn replayDeadLetter(_: auto, tenant_id: &[]u8, delivery_id: &[]u8, now_ms: i64): !void;
    fn purgeDeadLetter(_: auto, tenant_id: &[]u8, delivery_id: &[]u8): !void;
    fn stats(): RouterStats;
    fn encodeDelivery(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, d: OutboundDelivery): !void;
    fn decodeDelivery(r: &mut BinReader, alloc: std.mem.Allocator): !OutboundDelivery;
    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: (&[]u8)?): ![]u8;
    fn buildArchiveFrame(out_alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u16, session_count: u16, zstd_level: i32): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: &[]u8, zstd_level: i32): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !RestoreReport;
}

