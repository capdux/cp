// @agent/gateway — Pure-CP multi-tenant Agent Channel Gateway & Session Router
// Features:
//   1. Channel Normalization (Slack, Discord, Telegram, WebChat, Webhook, Cli)
//      with UTF-8-boundary-safe platform chunking (`splitForChannel`).
//   2. Constant-time HMAC-SHA256 & Slack v0= webhook signature verification
//      with replay-window enforcement (`verifyWebhookHmacSha256`, `verifySlackSignature`).
//   3. Multi-tenant token-bucket rate limiter, idempotency deduplication ring,
//      and sticky actor-slot session router (`GatewayRouter`).
//   4. Zstd-compressed in-memory offline dead-letter queue (`DeadLetterQueue`)
//      powered by `cap:pack` for ultra-low-RAM multi-tenant Capdux hosting.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const SLACK_MAX_BYTES: usize = 4000;
pub const DISCORD_MAX_BYTES: usize = 2000;
pub const TELEGRAM_MAX_BYTES: usize = 4096;
pub const WEBCHAT_MAX_BYTES: usize = 16384;
pub const WEBHOOK_MAX_BYTES: usize = 65536;
pub const CLI_MAX_BYTES: usize = 65536;

pub const DEFAULT_IDEMPOTENCY_RING_CAP: usize = 1024;
pub const DEFAULT_DLQ_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_DLQ_MAX_DECOMPRESS_BYTES: usize = 16 * 1024 * 1024;

pub err GatewayError {
    OutOfMemory,
    EmptyTenantId,
    TenantNotFound,
    TenantAlreadyExists,
    InvalidConfig,
    RateLimited,
    DuplicateEvent,
    SessionLimitReached,
    InvalidSignature,
    ReplayWindowExceeded,
    CompressionFailed,
    DecompressionFailed,
    InvalidPayload,
}

// ============================================================================
// 1. Channel Normalization & UTF-8-Safe Platform Chunking
// ============================================================================

pub enum ChannelKind: u8 {
    Slack = 0,
    Discord = 1,
    Telegram = 2,
    WebChat = 3,
    Webhook = 4,
    Cli = 5,

    pub fn maxMessageBytes(): usize {
        return switch (_) {
            .Slack => SLACK_MAX_BYTES,
            .Discord => DISCORD_MAX_BYTES,
            .Telegram => TELEGRAM_MAX_BYTES,
            .WebChat => WEBCHAT_MAX_BYTES,
            .Webhook => WEBHOOK_MAX_BYTES,
            .Cli => CLI_MAX_BYTES,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Slack => "slack",
            .Discord => "discord",
            .Telegram => "telegram",
            .WebChat => "webchat",
            .Webhook => "webhook",
            .Cli => "cli",
        };
    }

    pub static fn fromU8(raw: u8): ChannelKind! {
        return switch (raw) {
            0 => ChannelKind.Slack,
            1 => ChannelKind.Discord,
            2 => ChannelKind.Telegram,
            3 => ChannelKind.WebChat,
            4 => ChannelKind.Webhook,
            5 => ChannelKind.Cli,
            else => GatewayError.InvalidPayload,
        };
    }
}

pub struct InboundEnvelope {
    tenant_id: []const u8 = "",
    channel: ChannelKind = .WebChat,
    channel_user_id: []const u8 = "",
    thread_id: []const u8 = "",
    message_id: []const u8 = "",
    text: []const u8 = "",
    timestamp_ms: i64 = 0,
    idempotency_key: []const u8 = "",
}

pub struct OutboundEnvelope {
    tenant_id: []const u8 = "",
    channel: ChannelKind = .WebChat,
    thread_id: []const u8 = "",
    reply_to_id: []const u8 = "",
    text: []const u8 = "",
    chunks_total: u32 = 1,
    chunk_index: u32 = 0,
}

/// Frees a chunk slice array returned by `splitForChannel`.
pub fn freeChunks(alloc: std.mem.Allocator, chunks: [][]u8) {
    let i: usize = 0;
    while (i < chunks.len) {
        if (chunks[i].len > 0) {
            unsafe { alloc.free(chunks[i]); }
        }
        i += 1;
    }
    if (chunks.len > 0) {
        unsafe { alloc.free(chunks); }
    }
}

/// Frees an `OutboundEnvelope` slice returned by `DeadLetterQueue.drainTenant`.
pub fn freeEnvelopes(alloc: std.mem.Allocator, envs: []OutboundEnvelope) {
    let i: usize = 0;
    while (i < envs.len) {
        unsafe {
            if (envs[i].tenant_id.len > 0) {
                alloc.free(envs[i].tenant_id);
            }
            if (envs[i].thread_id.len > 0) {
                alloc.free(envs[i].thread_id);
            }
            if (envs[i].reply_to_id.len > 0) {
                alloc.free(envs[i].reply_to_id);
            }
            if (envs[i].text.len > 0) {
                alloc.free(envs[i].text);
            }
        }
        i += 1;
    }
    if (envs.len > 0) {
        unsafe { alloc.free(envs); }
    }
}

/// Deterministically splits `text` into chunks respecting `channel.maxMessageBytes()`
/// while never splitting inside a multibyte UTF-8 sequence.
/// Caller owns the returned slice and must release it with `freeChunks(alloc, chunks)`.
pub fn splitForChannel(alloc: std.mem.Allocator, channel: ChannelKind, text: []const u8): [][]u8! {
    const max_bytes = channel.maxMessageBytes();
    let chunks = ManagedVec<[]u8>.init(alloc);
    errdefer {
        let ci: usize = 0;
        while (ci < chunks.items.len) {
            if (chunks.items[ci].len > 0) {
                unsafe { alloc.free(chunks.items[ci]); }
            }
            ci += 1;
        }
        chunks.deinit();
    }

    if (text.len == 0) {
        chunks.push("") catch return GatewayError.OutOfMemory;
        const out = unsafe { alloc.alloc([]u8, chunks.len) } catch return GatewayError.OutOfMemory;
        @memcpy(out, chunks.items);
        chunks.deinit();
        return out;
    }

    let offset: usize = 0;
    while (offset < text.len) {
        let end: usize = text.len;
        if (text.len - offset > max_bytes) {
            end = offset + max_bytes;
            // Walk back across any UTF-8 continuation bytes (0b10xxxxxx) so we
            // land cleanly on a UTF-8 codepoint boundary.
            while (end > offset && (text[end] & 0xC0) == 0x80) {
                end -= 1;
            }
            // Guard against malformed input consisting solely of >max_bytes continuation bytes.
            if (end == offset) {
                end = offset + max_bytes;
            }
        }

        const piece = unsafe { alloc.dupe(u8, text[offset..end]) } catch return GatewayError.OutOfMemory;
        chunks.push(piece) catch {
            unsafe { alloc.free(piece); }
            return GatewayError.OutOfMemory;
        };
        offset = end;
    }

    const out = unsafe { alloc.alloc([]u8, chunks.len) } catch return GatewayError.OutOfMemory;
    @memcpy(out, chunks.items);
    chunks.deinit();
    return out;
}

// ============================================================================
// 2. Constant-Time Webhook HMAC-SHA256 & Slack v0= Signature Verification
// ============================================================================

const HEX_LOWER: []const u8 = "0123456789abcdef";

fn hexNibble(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn decodeHex32(hex: []const u8): ([32]u8)? {
    if (hex.len != 64) {
        return null;
    }
    let out: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const hi = hexNibble(hex[i * 2]) orelse return null;
        const lo = hexNibble(hex[i * 2 + 1]) orelse return null;
        out[i] = (hi << 4) | lo;
        i += 1;
    }
    return out;
}

fn encodeHex32(mac: [32]u8): [64]u8 {
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        out[i * 2] = HEX_LOWER[(mac[i] >> 4) & 0x0F];
        out[i * 2 + 1] = HEX_LOWER[mac[i] & 0x0F];
        i += 1;
    }
    return out;
}

/// Constant-time byte-slice equality check (prevents timing side-channels).
pub fn constantTimeEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) {
        diff |= a[i] ^ b[i];
        i += 1;
    }
    return diff == 0;
}

/// Computes lowercase hex-encoded HMAC-SHA256 digest of `payload` under `secret`.
pub fn computeHmacSha256Hex(secret: []const u8, payload: []const u8): [64]u8 {
    let mac: [32]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, payload, secret);
    return encodeHex32(mac);
}

/// Verifies a hex-encoded HMAC-SHA256 webhook signature in constant time.
/// Accepts both lowercase and uppercase 64-character hex digests.
pub fn verifyWebhookHmacSha256(secret: []const u8, payload: []const u8, expected_hex: []const u8): bool {
    const expected_mac = decodeHex32(expected_hex) orelse return false;
    let computed_mac: [32]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&computed_mac, payload, secret);
    return constantTimeEql(computed_mac[0..], expected_mac[0..]);
}

/// Computes a Slack `v0=<hex>` signature for `v0:<timestamp_str>:<body>` with zero heap allocations.
pub fn computeSlackSignatureV0(secret: []const u8, timestamp_str: []const u8, body: []const u8): [67]u8 {
    let h = std.crypto.auth.hmac.sha2.HmacSha256.init(secret);
    h.update("v0:");
    h.update(timestamp_str);
    h.update(":");
    h.update(body);
    let mac: [32]u8 = undefined;
    h.final(&mac);
    const hex = encodeHex32(mac);

    let out: [67]u8 = undefined;
    out[0] = 'v';
    out[1] = '0';
    out[2] = '=';
    let i: usize = 0;
    while (i < 64) {
        out[3 + i] = hex[i];
        i += 1;
    }
    return out;
}

/// Verifies a Slack webhook signature (`X-Slack-Signature: v0=<hex>`) against
/// `v0:<timestamp_str>:<body>` in constant time and enforces the replay window
/// (`|now_sec - ts| <= max_skew_sec`).
pub fn verifySlackSignature(
    secret: []const u8,
    timestamp_str: []const u8,
    body: []const u8,
    sig_v0: []const u8,
    now_sec: i64,
    max_skew_sec: i64,
): void! {
    if (max_skew_sec < 0) {
        return GatewayError.InvalidConfig;
    }
    const ts = std.fmt.parseInt(i64, timestamp_str, 10) catch return GatewayError.InvalidSignature;
    const skew = now_sec - ts;
    if (skew > max_skew_sec || skew < -max_skew_sec) {
        return GatewayError.ReplayWindowExceeded;
    }

    if (sig_v0.len != 67 || sig_v0[0] != 'v' || sig_v0[1] != '0' || sig_v0[2] != '=') {
        return GatewayError.InvalidSignature;
    }
    const expected_mac = decodeHex32(sig_v0[3..67]) orelse return GatewayError.InvalidSignature;

    let h = std.crypto.auth.hmac.sha2.HmacSha256.init(secret);
    h.update("v0:");
    h.update(timestamp_str);
    h.update(":");
    h.update(body);
    let computed_mac: [32]u8 = undefined;
    h.final(&computed_mac);

    if (!constantTimeEql(computed_mac[0..], expected_mac[0..])) {
        return GatewayError.InvalidSignature;
    }
}

// ============================================================================
// 3. Per-Tenant Token-Bucket Rate Limiter & Sticky Actor Session Router
// ============================================================================

pub struct RouteDecision {
    actor_slot_id: u64 = 0,
    is_new_session: bool = false,
    remaining_tokens: u64 = 0,
}

pub struct TenantMetrics {
    routed_count: u64 = 0,
    rate_limited_count: u64 = 0,
    duplicate_count: u64 = 0,
    session_rejected_count: u64 = 0,
    active_sessions: usize = 0,
}

struct StickySession {
    channel: ChannelKind,
    thread_id: []u8,
    actor_slot_id: u64,
    last_seen_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.thread_id.len > 0) {
            unsafe { alloc.free(_.thread_id); }
        }
        _.thread_id = "";
    }
}

struct TenantState {
    tenant_id: []u8,
    rate_per_sec: u64,
    burst_cap: u64,
    max_sessions: usize,
    // Fixed-point milli-tokens (1 token = 1000 milli-tokens) for drift-free integer math.
    tokens_milli: u64,
    last_refill_ms: i64,
    has_refilled: bool,
    sessions: ManagedVec<StickySession>,
    idempotency_ring: ManagedVec<[]u8>,
    idempotency_cursor: usize,
    idempotency_cap: usize,
    routed_count: u64,
    rate_limited_count: u64,
    duplicate_count: u64,
    session_rejected_count: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) {
            unsafe { alloc.free(_.tenant_id); }
        }
        _.tenant_id = "";

        let si: usize = 0;
        while (si < _.sessions.items.len) {
            _.sessions.items[si].deinit(alloc);
            si += 1;
        }
        _.sessions.deinit();

        let ri: usize = 0;
        while (ri < _.idempotency_ring.items.len) {
            if (_.idempotency_ring.items[ri].len > 0) {
                unsafe { alloc.free(_.idempotency_ring.items[ri]); }
            }
            ri += 1;
        }
        _.idempotency_ring.deinit();
    }

    fn refill(*_, now_ms: i64) {
        const cap_milli: u128 = (_.burst_cap as u128) * 1000;
        if (!_.has_refilled) {
            _.tokens_milli = cap_milli as u64;
            _.last_refill_ms = now_ms;
            _.has_refilled = true;
            return;
        }
        if (now_ms > _.last_refill_ms) {
            const elapsed_ms: u64 = (now_ms - _.last_refill_ms) as u64;
            const added_milli: u128 = (elapsed_ms as u128) * (_.rate_per_sec as u128);
            const sum_milli: u128 = (_.tokens_milli as u128) + added_milli;
            if (sum_milli >= cap_milli) {
                _.tokens_milli = cap_milli as u64;
            } else {
                _.tokens_milli = sum_milli as u64;
            }
            _.last_refill_ms = now_ms;
        }
    }

    fn hasIdempotencyKey(key: []const u8): bool {
        if (key.len == 0) {
            return false;
        }
        let i: usize = 0;
        while (i < _.idempotency_ring.items.len) {
            if (std.mem.eql(u8, _.idempotency_ring.items[i], key)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn recordIdempotencyKey(*_, alloc: std.mem.Allocator, key: []const u8): void! {
        if (key.len == 0 || _.idempotency_cap == 0) {
            return;
        }
        const dup_key = unsafe { alloc.dupe(u8, key) } catch return GatewayError.OutOfMemory;
        if (_.idempotency_ring.items.len < _.idempotency_cap) {
            _.idempotency_ring.push(dup_key) catch {
                unsafe { alloc.free(dup_key); }
                return GatewayError.OutOfMemory;
            };
        } else {
            const old = _.idempotency_ring.items[_.idempotency_cursor];
            if (old.len > 0) {
                unsafe { alloc.free(old); }
            }
            _.idempotency_ring.items[_.idempotency_cursor] = dup_key;
            _.idempotency_cursor = (_.idempotency_cursor + 1) % _.idempotency_cap;
        }
    }
}

pub struct GatewayRouter {
    alloc: std.mem.Allocator,
    tenants: ManagedVec<TenantState>,
    next_actor_slot_id: u64 = 1,
    idempotency_cap: usize = DEFAULT_IDEMPOTENCY_RING_CAP,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): GatewayRouter {
        return GatewayRouter {
            alloc: alloc,
            tenants: ManagedVec<TenantState>.init(alloc),
            next_actor_slot_id: 1,
            idempotency_cap: DEFAULT_IDEMPOTENCY_RING_CAP,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.tenants.items.len) {
                _.tenants.items[i].deinit(_.alloc);
                i += 1;
            }
            _.tenants.deinit();
            _.next_actor_slot_id = 1;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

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

    /// Registers an isolated tenant with per-tenant token-bucket rate limits and sticky session quota.
    pub fn registerTenant(
        *_,
        tenant_id: []const u8,
        rate_per_sec: u64,
        burst_cap: u64,
        max_sessions: usize,
    ): void! {
        if (tenant_id.len == 0) {
            return GatewayError.EmptyTenantId;
        }
        if (burst_cap == 0 || max_sessions == 0) {
            return GatewayError.InvalidConfig;
        }
        if (_.findTenantIndex(tenant_id) != null) {
            return GatewayError.TenantAlreadyExists;
        }

        const owned_tid = unsafe { _.alloc.dupe(u8, tenant_id) } catch return GatewayError.OutOfMemory;
        const st = TenantState {
            tenant_id: owned_tid,
            rate_per_sec: rate_per_sec,
            burst_cap: burst_cap,
            max_sessions: max_sessions,
            tokens_milli: burst_cap * 1000,
            last_refill_ms: 0,
            has_refilled: false,
            sessions: ManagedVec<StickySession>.init(_.alloc),
            idempotency_ring: ManagedVec<[]u8>.init(_.alloc),
            idempotency_cursor: 0,
            idempotency_cap: _.idempotency_cap,
            routed_count: 0,
            rate_limited_count: 0,
            duplicate_count: 0,
            session_rejected_count: 0,
        };
        _.tenants.push(st) catch {
            unsafe { _.alloc.free(owned_tid); }
            return GatewayError.OutOfMemory;
        };
    }

    /// Routes an inbound message through per-tenant rate limiting, idempotency deduplication,
    /// and sticky `(tenant_id, channel, thread_id)` -> `actor_slot_id` session affinity.
    pub fn routeInbound(*_, env: InboundEnvelope, now_ms: i64): RouteDecision! {
        if (env.tenant_id.len == 0) {
            return GatewayError.EmptyTenantId;
        }
        const tidx = _.findTenantIndex(env.tenant_id) orelse return GatewayError.TenantNotFound;
        let tenant = &_.tenants.items[tidx];

        // 1. Token-bucket refill & rate-limit enforcement
        tenant.refill(now_ms);
        if (tenant.tokens_milli < 1000) {
            tenant.rate_limited_count += 1;
            return GatewayError.RateLimited;
        }

        // 2. Idempotency deduplication
        if (tenant.hasIdempotencyKey(env.idempotency_key)) {
            tenant.duplicate_count += 1;
            return GatewayError.DuplicateEvent;
        }

        // 3. Sticky session lookup for (tenant_id, channel, thread_id)
        let si: usize = 0;
        while (si < tenant.sessions.items.len) {
            let sess = &tenant.sessions.items[si];
            if (sess.channel == env.channel && std.mem.eql(u8, sess.thread_id, env.thread_id)) {
                tenant.recordIdempotencyKey(_.alloc, env.idempotency_key)?;
                tenant.tokens_milli -= 1000;
                tenant.routed_count += 1;
                sess.last_seen_ms = now_ms;
                return RouteDecision {
                    actor_slot_id: sess.actor_slot_id,
                    is_new_session: false,
                    remaining_tokens: tenant.tokens_milli / 1000,
                };
            }
            si += 1;
        }

        // 4. Allocate new sticky actor slot within tenant's max_sessions quota
        if (tenant.sessions.items.len >= tenant.max_sessions) {
            tenant.session_rejected_count += 1;
            return GatewayError.SessionLimitReached;
        }

        const owned_thread = unsafe { _.alloc.dupe(u8, env.thread_id) } catch return GatewayError.OutOfMemory;
        const assigned_slot = _.next_actor_slot_id;
        tenant.sessions.push(StickySession {
            channel: env.channel,
            thread_id: owned_thread,
            actor_slot_id: assigned_slot,
            last_seen_ms: now_ms,
        }) catch {
            unsafe { _.alloc.free(owned_thread); }
            return GatewayError.OutOfMemory;
        };

        tenant.recordIdempotencyKey(_.alloc, env.idempotency_key) catch |e| {
            // Roll back appended session on OOM so state stays consistent.
            let popped = tenant.sessions.pop().?;
            popped.deinit(_.alloc);
            return e;
        };

        _.next_actor_slot_id += 1;
        tenant.tokens_milli -= 1000;
        tenant.routed_count += 1;

        return RouteDecision {
            actor_slot_id: assigned_slot,
            is_new_session: true,
            remaining_tokens: tenant.tokens_milli / 1000,
        };
    }

    /// Releases an active sticky session for `(tenant_id, channel, thread_id)`.
    pub fn releaseSession(*_, tenant_id: []const u8, channel: ChannelKind, thread_id: []const u8): bool {
        const tidx = _.findTenantIndex(tenant_id) orelse return false;
        let tenant = &_.tenants.items[tidx];
        let si: usize = 0;
        while (si < tenant.sessions.items.len) {
            if (tenant.sessions.items[si].channel == channel &&
                std.mem.eql(u8, tenant.sessions.items[si].thread_id, thread_id))
            {
                let removed = tenant.sessions.swapRemove(si).?;
                removed.deinit(_.alloc);
                return true;
            }
            si += 1;
        }
        return false;
    }

    /// Returns a point-in-time metrics snapshot for `tenant_id`.
    pub fn getTenantMetrics(tenant_id: []const u8): TenantMetrics! {
        const tidx = _.findTenantIndex(tenant_id) orelse return GatewayError.TenantNotFound;
        const t = _.tenants.items[tidx];
        return TenantMetrics {
            routed_count: t.routed_count,
            rate_limited_count: t.rate_limited_count,
            duplicate_count: t.duplicate_count,
            session_rejected_count: t.session_rejected_count,
            active_sessions: t.sessions.items.len,
        };
    }
}

// ============================================================================
// 4. Zstd-Compressed Offline Dead-Letter Queue (`DeadLetterQueue`)
// ============================================================================

fn writeU32Le(buf: *OwnedBytes, val: u32): void! {
    let bytes: [4]u8 = undefined;
    std.mem.writeInt(u32, &bytes, val, .little);
    buf.appendSlice(bytes[0..]) catch return GatewayError.OutOfMemory;
}

fn readU32Le(src: []const u8, pos: *usize): u32! {
    if (pos.* + 4 > src.len) {
        return GatewayError.InvalidPayload;
    }
    const val = std.mem.readInt(u32, src[pos.* .. pos.* + 4][0..4], .little);
    pos.* += 4;
    return val;
}

fn encodeOutboundWire(alloc: std.mem.Allocator, env: OutboundEnvelope): []u8! {
    let raw = OwnedBytes.init(alloc);
    errdefer raw.deinit();

    raw.appendByte(@intFromEnum(env.channel)) catch return GatewayError.OutOfMemory;
    writeU32Le(&raw, env.chunks_total)?;
    writeU32Le(&raw, env.chunk_index)?;
    writeU32Le(&raw, env.thread_id.len as u32)?;
    raw.appendSlice(env.thread_id) catch return GatewayError.OutOfMemory;
    writeU32Le(&raw, env.reply_to_id.len as u32)?;
    raw.appendSlice(env.reply_to_id) catch return GatewayError.OutOfMemory;
    writeU32Le(&raw, env.text.len as u32)?;
    raw.appendSlice(env.text) catch return GatewayError.OutOfMemory;

    return raw.toOwnedSlice() catch return GatewayError.OutOfMemory;
}

fn decodeOutboundWire(alloc: std.mem.Allocator, tenant_id: []const u8, raw: []const u8): OutboundEnvelope! {
    if (raw.len < 1 + 4 * 5) {
        return GatewayError.InvalidPayload;
    }
    let pos: usize = 0;
    const ch = ChannelKind.fromU8(raw[pos])?;
    pos += 1;

    const chunks_total = readU32Le(raw, &pos)?;
    const chunk_index = readU32Le(raw, &pos)?;

    const thread_len = readU32Le(raw, &pos)? as usize;
    if (pos + thread_len > raw.len) return GatewayError.InvalidPayload;
    const thread_slice = raw[pos .. pos + thread_len];
    pos += thread_len;

    const reply_len = readU32Le(raw, &pos)? as usize;
    if (pos + reply_len > raw.len) return GatewayError.InvalidPayload;
    const reply_slice = raw[pos .. pos + reply_len];
    pos += reply_len;

    const text_len = readU32Le(raw, &pos)? as usize;
    if (pos + text_len != raw.len) return GatewayError.InvalidPayload;
    const text_slice = raw[pos .. pos + text_len];

    const owned_tid = unsafe { alloc.dupe(u8, tenant_id) } catch return GatewayError.OutOfMemory;
    errdefer unsafe { alloc.free(owned_tid); }
    const owned_thread = unsafe { alloc.dupe(u8, thread_slice) } catch return GatewayError.OutOfMemory;
    errdefer unsafe { alloc.free(owned_thread); }
    const owned_reply = unsafe { alloc.dupe(u8, reply_slice) } catch return GatewayError.OutOfMemory;
    errdefer unsafe { alloc.free(owned_reply); }
    const owned_text = unsafe { alloc.dupe(u8, text_slice) } catch return GatewayError.OutOfMemory;

    return OutboundEnvelope {
        tenant_id: owned_tid,
        channel: ch,
        thread_id: owned_thread,
        reply_to_id: owned_reply,
        text: owned_text,
        chunks_total: chunks_total,
        chunk_index: chunk_index,
    };
}

struct CompressedDlqEntry {
    tenant_id: []u8,
    compressed_payload: []u8,
    raw_bytes: usize,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.tenant_id.len > 0) {
                alloc.free(_.tenant_id);
            }
            if (_.compressed_payload.len > 0) {
                alloc.free(_.compressed_payload);
            }
        }
        _.tenant_id = "";
        _.compressed_payload = "";
        _.raw_bytes = 0;
    }
}

pub struct DeadLetterQueue {
    alloc: std.mem.Allocator,
    entries: ManagedVec<CompressedDlqEntry>,
    raw_bytes_total: usize = 0,
    compressed_bytes_total: usize = 0,
    zstd_level: i32 = DEFAULT_DLQ_ZSTD_LEVEL,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): DeadLetterQueue {
        return DeadLetterQueue.initWithLevel(alloc, DEFAULT_DLQ_ZSTD_LEVEL);
    }

    pub static fn initWithLevel(alloc: std.mem.Allocator, zstd_level: i32): DeadLetterQueue {
        return DeadLetterQueue {
            alloc: alloc,
            entries: ManagedVec<CompressedDlqEntry>.init(alloc),
            raw_bytes_total: 0,
            compressed_bytes_total: 0,
            zstd_level: zstd_level,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.entries.items.len) {
                _.entries.items[i].deinit(_.alloc);
                i += 1;
            }
            _.entries.deinit();
            _.raw_bytes_total = 0;
            _.compressed_bytes_total = 0;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn countForTenant(tenant_id: []const u8): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].tenant_id, tenant_id)) {
                total += 1;
            }
            i += 1;
        }
        return total;
    }

    pub fn totalRawBytes(): usize {
        return _.raw_bytes_total;
    }

    pub fn totalCompressedBytes(): usize {
        return _.compressed_bytes_total;
    }

    /// Serializes and Zstd-compresses `env` into the in-memory dead-letter queue.
    pub fn enqueue(*_, env: OutboundEnvelope): void! {
        if (env.tenant_id.len == 0) {
            return GatewayError.EmptyTenantId;
        }
        const raw = encodeOutboundWire(_.alloc, env)?;
        defer unsafe { _.alloc.free(raw); }

        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return GatewayError.CompressionFailed;
        };
        errdefer unsafe { _.alloc.free(compressed); }

        const owned_tid = unsafe { _.alloc.dupe(u8, env.tenant_id) } catch return GatewayError.OutOfMemory;
        errdefer unsafe { _.alloc.free(owned_tid); }

        _.entries.push(CompressedDlqEntry {
            tenant_id: owned_tid,
            compressed_payload: compressed,
            raw_bytes: raw.len,
        }) catch return GatewayError.OutOfMemory;

        _.raw_bytes_total += raw.len;
        _.compressed_bytes_total += compressed.len;
    }

    /// Drains and decompresses all queued envelopes belonging to `tenant_id` in FIFO order,
    /// leaving other tenants' queued messages untouched.
    /// Caller owns returned slice and must release it with `freeEnvelopes(alloc, drained)`.
    pub fn drainTenant(*_, alloc: std.mem.Allocator, tenant_id: []const u8): []OutboundEnvelope! {
        let out = ManagedVec<OutboundEnvelope>.init(alloc);
        errdefer {
            let oi: usize = 0;
            while (oi < out.items.len) {
                unsafe {
                    if (out.items[oi].tenant_id.len > 0) alloc.free(out.items[oi].tenant_id);
                    if (out.items[oi].thread_id.len > 0) alloc.free(out.items[oi].thread_id);
                    if (out.items[oi].reply_to_id.len > 0) alloc.free(out.items[oi].reply_to_id);
                    if (out.items[oi].text.len > 0) alloc.free(out.items[oi].text);
                }
                oi += 1;
            }
            out.deinit();
        }

        let kept = ManagedVec<CompressedDlqEntry>.init(_.alloc);
        errdefer kept.deinit();

        // Pre-reserve capacity for `kept` so the compaction step below is infallible.
        let kept_count: usize = 0;
        let ki: usize = 0;
        while (ki < _.entries.items.len) {
            if (!std.mem.eql(u8, _.entries.items[ki].tenant_id, tenant_id)) {
                kept_count += 1;
            }
            ki += 1;
        }
        kept.reserve(kept_count) catch return GatewayError.OutOfMemory;

        // First decompress all matching entries without mutating queue state so errors are atomic.
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].tenant_id, tenant_id)) {
                const raw = zstdDecompress(
                    alloc,
                    _.entries.items[i].compressed_payload,
                    DEFAULT_DLQ_MAX_DECOMPRESS_BYTES,
                ) catch return GatewayError.DecompressionFailed;
                defer unsafe { alloc.free(raw); }

                const env = decodeOutboundWire(alloc, _.entries.items[i].tenant_id, raw)?;
                out.push(env) catch {
                    unsafe {
                        if (env.tenant_id.len > 0) alloc.free(env.tenant_id);
                        if (env.thread_id.len > 0) alloc.free(env.thread_id);
                        if (env.reply_to_id.len > 0) alloc.free(env.reply_to_id);
                        if (env.text.len > 0) alloc.free(env.text);
                    }
                    return GatewayError.OutOfMemory;
                };
            }
            i += 1;
        }

        // Convert `out` to owned slice before mutating queue state so OOM cannot drop entries.
        const drained = unsafe { alloc.alloc(OutboundEnvelope, out.len) } catch return GatewayError.OutOfMemory;
        if (out.len > 0) {
            @memcpy(drained, out.items);
        }
        out.deinit();

        // Now infallibly compact queue in FIFO order, freeing drained entries.
        let j: usize = 0;
        while (j < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[j].tenant_id, tenant_id)) {
                _.raw_bytes_total -= _.entries.items[j].raw_bytes;
                _.compressed_bytes_total -= _.entries.items[j].compressed_payload.len;
                _.entries.items[j].deinit(_.alloc);
            } else {
                kept.appendAssumeCapacity(_.entries.items[j]);
            }
            j += 1;
        }

        _.entries.deinit();
        _.entries = kept;

        return drained;
    }
}

export * from "./agui.cp";
