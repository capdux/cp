// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error GatewayError { OutOfMemory, EmptyTenantId, TenantNotFound, TenantAlreadyExists, InvalidConfig, RateLimited, DuplicateEvent, SessionLimitReached, InvalidSignature, ReplayWindowExceeded, CompressionFailed, DecompressionFailed, InvalidPayload }

export enum ChannelKind {
    Slack = 0,
    Discord = 1,
    Telegram = 2,
    WebChat = 3,
    Webhook = 4,
    Cli = 5
}

export class InboundEnvelope {
    tenant_id: &[]u8,
    channel: ChannelKind,
    channel_user_id: &[]u8,
    thread_id: &[]u8,
    message_id: &[]u8,
    text: &[]u8,
    timestamp_ms: i64,
    idempotency_key: &[]u8,
}

export class OutboundEnvelope {
    tenant_id: &[]u8,
    channel: ChannelKind,
    thread_id: &[]u8,
    reply_to_id: &[]u8,
    text: &[]u8,
    chunks_total: u32,
    chunk_index: u32,
}

export fn freeChunks(alloc: std.mem.Allocator, chunks: [][]u8);
export fn freeEnvelopes(alloc: std.mem.Allocator, envs: []OutboundEnvelope);
export fn splitForChannel(alloc: std.mem.Allocator, channel: ChannelKind, text: &[]u8): ![][]u8;
export fn hexNibble(ch: u8): u8?;
export fn decodeHex32(hex: &[]u8): [32]u8?;
export fn encodeHex32(mac: [32]u8): [64]u8;
export fn constantTimeEql(a: &[]u8, b: &[]u8): bool;
export fn computeHmacSha256Hex(secret: &[]u8, payload: &[]u8): [64]u8;
export fn verifyWebhookHmacSha256(secret: &[]u8, payload: &[]u8, expected_hex: &[]u8): bool;
export fn computeSlackSignatureV0(secret: &[]u8, timestamp_str: &[]u8, body: &[]u8): [67]u8;
export fn verifySlackSignature(secret: &[]u8, timestamp_str: &[]u8, body: &[]u8, sig_v0: &[]u8, now_sec: i64, max_skew_sec: i64): !void;
export class RouteDecision {
    actor_slot_id: u64,
    is_new_session: bool,
    remaining_tokens: u64,
}

export class TenantMetrics {
    routed_count: u64,
    rate_limited_count: u64,
    duplicate_count: u64,
    session_rejected_count: u64,
    active_sessions: usize,
}

export class StickySession {
    channel: ChannelKind,
    thread_id: []u8,
    actor_slot_id: u64,
    last_seen_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantState {
    tenant_id: []u8,
    rate_per_sec: u64,
    burst_cap: u64,
    max_sessions: usize,
    tokens_milli: u64,
    last_refill_ms: i64,
    has_refilled: bool,
    sessions: std.ArrayListUnmanaged(StickySession),
    idempotency_ring: std.ArrayListUnmanaged([]u8),
    idempotency_cursor: usize,
    idempotency_cap: usize,
    routed_count: u64,
    rate_limited_count: u64,
    duplicate_count: u64,
    session_rejected_count: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn refill(_: auto, now_ms: i64);
    fn hasIdempotencyKey(key: &[]u8): bool;
    fn recordIdempotencyKey(_: auto, alloc: std.mem.Allocator, key: &[]u8): !void;
}

export class GatewayRouter {
    alloc: std.mem.Allocator,
    tenants: std.ArrayListUnmanaged(TenantState),
    next_actor_slot_id: u64,
    idempotency_cap: usize,
    active: bool,
    fn init(alloc: std.mem.Allocator): GatewayRouter;
    fn __cp_deinit(_: &mut GatewayRouter);
    fn deinit(_: auto);
    fn tenantCount(): usize;
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn registerTenant(_: auto, tenant_id: &[]u8, rate_per_sec: u64, burst_cap: u64, max_sessions: usize): !void;
    fn routeInbound(_: auto, env: InboundEnvelope, now_ms: i64): !RouteDecision;
    fn releaseSession(_: auto, tenant_id: &[]u8, channel: ChannelKind, thread_id: &[]u8): bool;
    fn getTenantMetrics(tenant_id: &[]u8): !TenantMetrics;
}

export fn writeU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u32): !void;
export fn readU32Le(src: &[]u8, pos: &mut usize): !u32;
export fn encodeOutboundWire(alloc: std.mem.Allocator, env: OutboundEnvelope): ![]u8;
export fn decodeOutboundWire(alloc: std.mem.Allocator, tenant_id: &[]u8, raw: &[]u8): !OutboundEnvelope;
export class CompressedDlqEntry {
    tenant_id: []u8,
    compressed_payload: []u8,
    raw_bytes: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DeadLetterQueue {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(CompressedDlqEntry),
    raw_bytes_total: usize,
    compressed_bytes_total: usize,
    zstd_level: i32,
    active: bool,
    fn init(alloc: std.mem.Allocator): DeadLetterQueue;
    fn initWithLevel(alloc: std.mem.Allocator, zstd_level: i32): DeadLetterQueue;
    fn __cp_deinit(_: &mut DeadLetterQueue);
    fn deinit(_: auto);
    fn count(): usize;
    fn countForTenant(tenant_id: &[]u8): usize;
    fn totalRawBytes(): usize;
    fn totalCompressedBytes(): usize;
    fn enqueue(_: auto, env: OutboundEnvelope): !void;
    fn drainTenant(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8): ![]OutboundEnvelope;
}

