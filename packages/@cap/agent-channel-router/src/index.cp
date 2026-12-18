// @cap/agent-channel-router — Pure-CP, zero-FFI multi-tenant AI Agent omnichannel
// IM/Web gateway router & session binding engine.
//
// Architecture:
//   1. Omnichannel Normalization & Slash Command Parser (`ChannelKind`,
//      `InboundMessageInput`, `NormalizedEnvelope`, `parseSlashCommand`):
//      - Normalizes heterogeneous inbound messages from Telegram, Discord, Slack,
//        WhatsApp, WebChat, Email, and CustomWebhook into a unified envelope.
//      - Zero-allocation slash command parser supporting `/new`, `/reset`, `/model`,
//        `/stop`, `/status`, custom `/cmd`, and `@bot` command suffixes.
//   2. Multi-Tenant Channel Registry, Access Control & Sliding-Window Dedup
//      (`ChannelRouterHub`):
//      - Per-tenant channel endpoint registration (`registerChannel`), enable/disable,
//        DM policies (`Open`, `Pairing`, `AllowlistOnly`), sender allowlist/denylist,
//        deterministic human-friendly Pairing Code issuance & redemption
//        (`issuePairingCode` / `redeemPairingCode`).
//      - Sliding-window `(channel, account_id, message_id)` deduplication preventing
//        webhook retry storms (`DuplicateMessage`).
//   3. Deterministic Sticky Session Routing (`routeInbound`, `rebindSession`,
//      `resetSession`, `lookupSession`):
//      - Deterministically binds `(tenant_id, channel, account_id, peer_id, thread_id)`
//        to a stable `agent_session_id` with automatic `/reset` & `/new` rotation
//        and hot session rebinding across agents.
//   4. UTF-8 & Markdown Code-Fence Aware Smart Chunker (`chunkMessageForChannel`,
//      `chunkMessageWithLimit`):
//      - Respects per-channel byte limits (Telegram 4096B, Discord 2000B, Slack 3000B,
//        WhatsApp 4096B, WebChat 16384B, Email 65536B, Webhook 32768B).
//      - Never splits multi-byte UTF-8 codepoints; prefers paragraph/newline/space
//        boundaries; automatically closes open Markdown ``` fences at chunk boundaries
//        and re-opens them with the original language tag in the next chunk.
//   5. Outbound Delivery Queue, Exponential Backoff Retry & Dead-Letter Queue
//      (`enqueueOutbound`, `enqueueChunkedOutbound`, `pollDueDeliveries`, `ackDelivery`,
//      `failDelivery`, `listDeadLetters`, `replayDeadLetter`, `purgeDeadLetter`):
//      - Idempotent delivery enqueueing, exponential backoff with configurable cap,
//        automatic DLQ transition on max attempts, and manual DLQ replay.
//   6. RFC 8878 Zstd ("CHR1") State Archive & Lossless Cold Restore (`exportArchive`,
//      `exportTenantArchive`, `importArchive`, `inspectArchiveHeader`):
//      - 36-byte dual FNV-1a64 self-verifying `"CHR1"` frame compressed via `cap:pack`.
//      - Single-bit tamper detection (`ChecksumMismatch`) and atomic staging restore.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const CHR_MAGIC: []const u8 = "CHR1";
pub const CHR_VERSION: u8 = 1;
pub const CHR_HEADER_SIZE: usize = 36;
pub const CHR_FLAG_ZSTD: u8 = 1;

pub const TELEGRAM_MAX_BYTES: usize = 4096;
pub const DISCORD_MAX_BYTES: usize = 2000;
pub const SLACK_MAX_BYTES: usize = 3000;
pub const WHATSAPP_MAX_BYTES: usize = 4096;
pub const WEBCHAT_MAX_BYTES: usize = 16384;
pub const EMAIL_MAX_BYTES: usize = 65536;
pub const WEBHOOK_MAX_BYTES: usize = 32768;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_TENANTS: usize = 4_096;
pub const DEFAULT_MAX_CHANNELS_PER_TENANT: usize = 256;
pub const DEFAULT_MAX_SESSIONS_PER_TENANT: usize = 16_384;
pub const DEFAULT_MAX_DEDUP_WINDOW_PER_TENANT: usize = 8_192;
pub const DEFAULT_DEDUP_TTL_MS: i64 = 300_000;
pub const DEFAULT_PAIRING_TTL_MS: i64 = 900_000;
pub const DEFAULT_MAX_DELIVERY_ATTEMPTS: u32 = 5;
pub const DEFAULT_BASE_RETRY_BACKOFF_MS: i64 = 1_000;
pub const DEFAULT_MAX_RETRY_BACKOFF_MS: i64 = 60_000;
pub const DEFAULT_MAX_OUTBOUND_PER_TENANT: usize = 8_192;
pub const DEFAULT_MAX_DLQ_PER_TENANT: usize = 4_096;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;
const PAIRING_ALPHABET: []const u8 = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";

pub err ChannelRouterError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyAccountId,
    EmptyPeerId,
    EmptyMessageId,
    EmptySessionId,
    EmptyAgentId,
    EmptyDeliveryId,
    EmptyPairingCode,
    EmptyPayload,
    TenantAlreadyExists,
    TenantNotFound,
    TenantCapacityExceeded,
    ChannelAlreadyExists,
    ChannelNotFound,
    ChannelDisabled,
    ChannelCapacityExceeded,
    AccessDenied,
    SenderBlocked,
    PairingRequired,
    PairingCodeNotFound,
    PairingCodeExpired,
    PairingCodeAlreadyUsed,
    DuplicateMessage,
    SessionNotFound,
    SessionCapacityExceeded,
    InvalidChunkLimit,
    DeliveryNotFound,
    DeliveryAlreadyFinalized,
    OutboundCapacityExceeded,
    DeadLetterNotFound,
    DlqCapacityExceeded,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
}

// ============================================================================
// 1. Public Enums, Configurations & Data Contracts
// ============================================================================

pub enum ChannelKind {
    Telegram,
    Discord,
    Slack,
    WhatsApp,
    WebChat,
    Email,
    Webhook,

    pub fn toU8(): u8 {
        return switch (_) {
            .Telegram => 0,
            .Discord => 1,
            .Slack => 2,
            .WhatsApp => 3,
            .WebChat => 4,
            .Email => 5,
            .Webhook => 6,
        };
    }

    pub static fn fromU8(v: u8): ChannelKind! {
        return switch (v) {
            0 => .Telegram,
            1 => .Discord,
            2 => .Slack,
            3 => .WhatsApp,
            4 => .WebChat,
            5 => .Email,
            6 => .Webhook,
            else => ChannelRouterError.InvalidArchive,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Telegram => "telegram",
            .Discord => "discord",
            .Slack => "slack",
            .WhatsApp => "whatsapp",
            .WebChat => "webchat",
            .Email => "email",
            .Webhook => "webhook",
        };
    }

    pub fn defaultMaxChunkBytes(): usize {
        return switch (_) {
            .Telegram => TELEGRAM_MAX_BYTES,
            .Discord => DISCORD_MAX_BYTES,
            .Slack => SLACK_MAX_BYTES,
            .WhatsApp => WHATSAPP_MAX_BYTES,
            .WebChat => WEBCHAT_MAX_BYTES,
            .Email => EMAIL_MAX_BYTES,
            .Webhook => WEBHOOK_MAX_BYTES,
        };
    }
}

pub enum DmPolicy {
    Open,
    Pairing,
    AllowlistOnly,

    pub fn toU8(): u8 {
        return switch (_) {
            .Open => 0,
            .Pairing => 1,
            .AllowlistOnly => 2,
        };
    }

    pub static fn fromU8(v: u8): DmPolicy! {
        return switch (v) {
            0 => .Open,
            1 => .Pairing,
            2 => .AllowlistOnly,
            else => ChannelRouterError.InvalidArchive,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Open => "open",
            .Pairing => "pairing",
            .AllowlistOnly => "allowlist_only",
        };
    }
}

pub enum AccessListKind {
    Allow,
    Deny,

    pub fn toU8(): u8 {
        return switch (_) {
            .Allow => 0,
            .Deny => 1,
        };
    }

    pub static fn fromU8(v: u8): AccessListKind! {
        return switch (v) {
            0 => .Allow,
            1 => .Deny,
            else => ChannelRouterError.InvalidArchive,
        };
    }
}

pub enum SlashCommandKind {
    None,
    New,
    Reset,
    Model,
    Stop,
    Status,
    Custom,

    pub fn toU8(): u8 {
        return switch (_) {
            .None => 0,
            .New => 1,
            .Reset => 2,
            .Model => 3,
            .Stop => 4,
            .Status => 5,
            .Custom => 6,
        };
    }

    pub static fn fromU8(v: u8): SlashCommandKind! {
        return switch (v) {
            0 => .None,
            1 => .New,
            2 => .Reset,
            3 => .Model,
            4 => .Stop,
            5 => .Status,
            6 => .Custom,
            else => ChannelRouterError.InvalidArchive,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .None => "none",
            .New => "new",
            .Reset => "reset",
            .Model => "model",
            .Stop => "stop",
            .Status => "status",
            .Custom => "custom",
        };
    }
}

pub enum RouteAction {
    DeliverToAgent,
    SessionReset,
    SessionNew,
    ModelSwitch,
    StopRun,
    StatusQuery,

    pub fn name(): []const u8 {
        return switch (_) {
            .DeliverToAgent => "deliver_to_agent",
            .SessionReset => "session_reset",
            .SessionNew => "session_new",
            .ModelSwitch => "model_switch",
            .StopRun => "stop_run",
            .StatusQuery => "status_query",
        };
    }
}

pub enum DeliveryStatus {
    Pending,
    InFlight,
    Delivered,
    DeadLettered,

    pub fn toU8(): u8 {
        return switch (_) {
            .Pending => 0,
            .InFlight => 1,
            .Delivered => 2,
            .DeadLettered => 3,
        };
    }

    pub static fn fromU8(v: u8): DeliveryStatus! {
        return switch (v) {
            0 => .Pending,
            1 => .InFlight,
            2 => .Delivered,
            3 => .DeadLettered,
            else => ChannelRouterError.InvalidArchive,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Pending => "pending",
            .InFlight => "in_flight",
            .Delivered => "delivered",
            .DeadLettered => "dead_lettered",
        };
    }
}

pub struct ChannelRouterConfig {
    pub max_tenants: usize = DEFAULT_MAX_TENANTS,
    pub max_channels_per_tenant: usize = DEFAULT_MAX_CHANNELS_PER_TENANT,
    pub max_sessions_per_tenant: usize = DEFAULT_MAX_SESSIONS_PER_TENANT,
    pub max_dedup_window_per_tenant: usize = DEFAULT_MAX_DEDUP_WINDOW_PER_TENANT,
    pub dedup_ttl_ms: i64 = DEFAULT_DEDUP_TTL_MS,
    pub pairing_ttl_ms: i64 = DEFAULT_PAIRING_TTL_MS,
    pub max_delivery_attempts: u32 = DEFAULT_MAX_DELIVERY_ATTEMPTS,
    pub base_retry_backoff_ms: i64 = DEFAULT_BASE_RETRY_BACKOFF_MS,
    pub max_retry_backoff_ms: i64 = DEFAULT_MAX_RETRY_BACKOFF_MS,
    pub max_outbound_per_tenant: usize = DEFAULT_MAX_OUTBOUND_PER_TENANT,
    pub max_dlq_per_tenant: usize = DEFAULT_MAX_DLQ_PER_TENANT,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
}

pub struct ChannelEndpointConfig {
    pub tenant_id: []const u8,
    pub channel: ChannelKind,
    pub account_id: []const u8,
    pub default_agent_id: []const u8,
    pub dm_policy: DmPolicy = .Pairing,
    pub max_chunk_bytes: usize = 0,
    pub enabled: bool = true,
    pub created_at_ms: i64 = 0,
}

pub struct InboundMessageInput {
    pub tenant_id: []const u8,
    pub channel: ChannelKind,
    pub account_id: []const u8,
    pub peer_id: []const u8,
    pub thread_id: []const u8 = "",
    pub message_id: []const u8,
    pub sender_name: []const u8 = "",
    pub text: []const u8,
    pub is_direct_message: bool = true,
    pub timestamp_ms: i64,
    pub metadata_json: []const u8 = "",
}

pub struct OutboundMessageInput {
    pub tenant_id: []const u8,
    pub delivery_id: []const u8,
    pub channel: ChannelKind,
    pub account_id: []const u8,
    pub peer_id: []const u8,
    pub thread_id: []const u8 = "",
    pub agent_session_id: []const u8 = "",
    pub payload: []const u8,
    pub now_ms: i64,
    pub max_attempts: u32 = 0,
}

pub struct SlashCommand {
    pub kind: SlashCommandKind,
    pub name: []const u8,
    pub args: []const u8,
}

pub struct NormalizedEnvelope {
    alloc: std.mem.Allocator,
    released: bool,
    pub tenant_id: []u8,
    pub channel: ChannelKind,
    pub account_id: []u8,
    pub peer_id: []u8,
    pub thread_id: []u8,
    pub message_id: []u8,
    pub sender_name: []u8,
    pub text: []u8,
    pub normalized_text: []u8,
    pub is_direct_message: bool,
    pub timestamp_ms: i64,
    pub metadata_json: []u8,
    pub command_kind: SlashCommandKind,
    pub command_name: []u8,
    pub command_args: []u8,
    pub route_key_hash: u64,

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.alloc.free(_.tenant_id);
        _.alloc.free(_.account_id);
        _.alloc.free(_.peer_id);
        _.alloc.free(_.thread_id);
        _.alloc.free(_.message_id);
        _.alloc.free(_.sender_name);
        _.alloc.free(_.text);
        _.alloc.free(_.normalized_text);
        _.alloc.free(_.metadata_json);
        _.alloc.free(_.command_name);
        _.alloc.free(_.command_args);
    }

    ~init() {
        _.deinit();
    }
}

pub struct RouteDecision {
    alloc: std.mem.Allocator,
    released: bool,
    pub action: RouteAction,
    pub is_new_session: bool,
    pub session_rotated: bool,
    pub previous_session_id: []u8,
    pub agent_session_id: []u8,
    pub agent_id: []u8,
    pub route_key_hash: u64,
    pub generation: u32,
    pub envelope: NormalizedEnvelope,

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.alloc.free(_.previous_session_id);
        _.alloc.free(_.agent_session_id);
        _.alloc.free(_.agent_id);
        _.envelope.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct SessionSnapshot {
    alloc: std.mem.Allocator,
    released: bool,
    pub tenant_id: []u8,
    pub channel: ChannelKind,
    pub account_id: []u8,
    pub peer_id: []u8,
    pub thread_id: []u8,
    pub agent_session_id: []u8,
    pub agent_id: []u8,
    pub route_key_hash: u64,
    pub generation: u32,
    pub message_count: u64,
    pub created_at_ms: i64,
    pub last_active_ms: i64,

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.alloc.free(_.tenant_id);
        _.alloc.free(_.account_id);
        _.alloc.free(_.peer_id);
        _.alloc.free(_.thread_id);
        _.alloc.free(_.agent_session_id);
        _.alloc.free(_.agent_id);
    }

    ~init() {
        _.deinit();
    }
}

pub struct PairingTicket {
    alloc: std.mem.Allocator,
    released: bool,
    pub code: []u8,
    pub tenant_id: []u8,
    pub channel: ChannelKind,
    pub account_id: []u8,
    pub peer_id: []u8,
    pub created_at_ms: i64,
    pub expires_at_ms: i64,

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.alloc.free(_.code);
        _.alloc.free(_.tenant_id);
        _.alloc.free(_.account_id);
        _.alloc.free(_.peer_id);
    }

    ~init() {
        _.deinit();
    }
}

pub struct ChunkResult {
    alloc: std.mem.Allocator,
    released: bool,
    pub channel: ChannelKind,
    pub max_bytes: usize,
    pub chunks: std.ArrayListUnmanaged([]u8),

    pub fn count(): usize {
        return _.chunks.items.len;
    }

    pub fn at(idx: usize): []const u8 {
        return _.chunks.items[idx];
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.chunks.items.len) {
            _.alloc.free(_.chunks.items[i]);
            i += 1;
        }
        _.chunks.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
    }
}

pub struct DeliveryView {
    pub delivery_id: []u8,
    pub tenant_id: []u8,
    pub channel: ChannelKind,
    pub account_id: []u8,
    pub peer_id: []u8,
    pub thread_id: []u8,
    pub agent_session_id: []u8,
    pub payload: []u8,
    pub status: DeliveryStatus,
    pub attempt_count: u32,
    pub max_attempts: u32,
    pub next_attempt_at_ms: i64,
    pub created_at_ms: i64,
    pub updated_at_ms: i64,
    pub last_error: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.delivery_id);
        alloc.free(_.tenant_id);
        alloc.free(_.account_id);
        alloc.free(_.peer_id);
        alloc.free(_.thread_id);
        alloc.free(_.agent_session_id);
        alloc.free(_.payload);
        alloc.free(_.last_error);
    }
}

pub struct DeliveryBatch {
    alloc: std.mem.Allocator,
    released: bool,
    pub items: std.ArrayListUnmanaged(DeliveryView),

    pub fn count(): usize {
        return _.items.items.len;
    }

    pub fn at(idx: usize): DeliveryView {
        return _.items.items[idx];
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(_.alloc);
            i += 1;
        }
        _.items.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
    }
}

pub struct DeliveryFailResult {
    pub moved_to_dlq: bool,
    pub attempt_count: u32,
    pub max_attempts: u32,
    pub next_attempt_at_ms: i64,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub tenant_count: u16,
    pub session_count: u16,
    pub raw_fnv1a64: u64,
    pub comp_fnv1a64: u64,
}

pub struct RestoreReport {
    pub tenants_restored: usize,
    pub channels_restored: usize,
    pub sessions_restored: usize,
    pub access_rules_restored: usize,
    pub pairing_codes_restored: usize,
    pub dedup_entries_restored: usize,
    pub outbound_restored: usize,
    pub dlq_restored: usize,
    pub raw_bytes: usize,
    pub compressed_bytes: usize,
}

pub struct RouterStats {
    pub tenant_count: usize,
    pub channel_count: usize,
    pub session_count: usize,
    pub access_rule_count: usize,
    pub pairing_code_count: usize,
    pub dedup_entry_count: usize,
    pub outbound_pending_count: usize,
    pub outbound_inflight_count: usize,
    pub outbound_delivered_count: usize,
    pub dlq_count: usize,
}

// ============================================================================
// 2. Low-Level Utilities (FNV-1a64, String/UTF-8 Helpers, Binary Codec)
// ============================================================================

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64Update(h_in: u64, data: []const u8): u64 {
    let h: u64 = h_in;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64UpdateByte(h_in: u64, b: u8): u64 {
    let h: u64 = h_in ^ (b as u64);
    h *%= FNV_PRIME;
    return h;
}

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): []u8! {
    const out = alloc.alloc(u8, s.len) catch {
        return ChannelRouterError.OutOfMemory;
    };
    if (s.len > 0) {
        @memcpy(out, s);
    }
    return out;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len) {
        const c = s[start];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            start += 1;
        } else {
            break;
        }
    }
    let end: usize = s.len;
    while (end > start) {
        const c = s[end - 1];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            end -= 1;
        } else {
            break;
        }
    }
    return s[start..end];
}

fn asciiLowerEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}

pub fn computeRouteKeyHash(
    tenant_id: []const u8,
    channel: ChannelKind,
    account_id: []const u8,
    peer_id: []const u8,
    thread_id: []const u8,
): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    h = fnv1a64Update(h, tenant_id);
    h = fnv1a64UpdateByte(h, 0x1f);
    h = fnv1a64UpdateByte(h, channel.toU8());
    h = fnv1a64UpdateByte(h, 0x1f);
    h = fnv1a64Update(h, account_id);
    h = fnv1a64UpdateByte(h, 0x1f);
    h = fnv1a64Update(h, peer_id);
    h = fnv1a64UpdateByte(h, 0x1f);
    h = fnv1a64Update(h, thread_id);
    return h;
}

fn formatDeterministicSessionId(
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    route_key_hash: u64,
    generation: u32,
): []u8! {
    const t_hash = fnv1a64(tenant_id);
    const t32: u32 = @truncate(t_hash);
    const r48: u64 = route_key_hash & 0x0000_ffff_ffff_ffff;
    return std.fmt.allocPrint(alloc, "sess_{x:0>8}_{x:0>12}_g{d}", .{ t32, r48, generation }) catch {
        return ChannelRouterError.OutOfMemory;
    };
}

fn formatDeterministicPairingCode(
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    channel: ChannelKind,
    account_id: []const u8,
    peer_id: []const u8,
    now_ms: i64,
    seq: u64,
): []u8! {
    let h: u64 = FNV_OFFSET_BASIS;
    h = fnv1a64Update(h, "PAIR1");
    h = fnv1a64Update(h, tenant_id);
    h = fnv1a64UpdateByte(h, channel.toU8());
    h = fnv1a64Update(h, account_id);
    h = fnv1a64Update(h, peer_id);
    let ts_bytes: [8]u8 = undefined;
    std.mem.writeInt(i64, &ts_bytes, now_ms, .little);
    h = fnv1a64Update(h, &ts_bytes);
    let seq_bytes: [8]u8 = undefined;
    std.mem.writeInt(u64, &seq_bytes, seq, .little);
    h = fnv1a64Update(h, &seq_bytes);

    let out = alloc.alloc(u8, 9) catch {
        return ChannelRouterError.OutOfMemory;
    };
    let v = h;
    let i: usize = 0;
    while (i < 4) {
        out[i] = PAIRING_ALPHABET[@as(usize, @intCast(v & 31))];
        v >>= 5;
        i += 1;
    }
    out[4] = '-';
    i = 0;
    while (i < 4) {
        out[5 + i] = PAIRING_ALPHABET[@as(usize, @intCast(v & 31))];
        v >>= 5;
        i += 1;
    }
    return out;
}

// Binary writer/reader for deterministic CHR1 serialization
fn writeU8(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): void! {
    buf.append(alloc, v) catch {
        return ChannelRouterError.OutOfMemory;
    };
}

fn writeU16LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u16): void! {
    let tmp: [2]u8 = undefined;
    std.mem.writeInt(u16, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return ChannelRouterError.OutOfMemory;
    };
}

fn writeU32LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return ChannelRouterError.OutOfMemory;
    };
}

fn writeU64LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(u64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return ChannelRouterError.OutOfMemory;
    };
}

fn writeI64LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(i64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return ChannelRouterError.OutOfMemory;
    };
}

fn writeStr(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    if (s.len > std.math.maxInt(u32)) return ChannelRouterError.InvalidArchive;
    writeU32LE(buf, alloc, @intCast(s.len))?;
    if (s.len > 0) {
        buf.appendSlice(alloc, s) catch {
            return ChannelRouterError.OutOfMemory;
        };
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return ChannelRouterError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16LE(*_): u16! {
        if (_.pos + 2 > _.data.len) return ChannelRouterError.InvalidArchive;
        const v = std.mem.readInt(u16, _.data[_.pos .. _.pos + 2][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32LE(*_): u32! {
        if (_.pos + 4 > _.data.len) return ChannelRouterError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64LE(*_): u64! {
        if (_.pos + 8 > _.data.len) return ChannelRouterError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64LE(*_): i64! {
        if (_.pos + 8 > _.data.len) return ChannelRouterError.InvalidArchive;
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readStrOwned(*_, alloc: std.mem.Allocator): []u8! {
        const len = (_.readU32LE()?) as usize;
        if (_.pos + len > _.data.len) return ChannelRouterError.InvalidArchive;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return dupSlice(alloc, slice);
    }
}

// ============================================================================
// 3. Slash Command Parser & Envelope Normalization
// ============================================================================

/// Zero-allocation slash command parser.
/// Recognizes `/new`, `/reset`, `/model`, `/stop`, `/status`, and custom `/cmd`.
/// Handles leading whitespace and Telegram-style `/reset@bot_name args`.
pub fn parseSlashCommand(text: []const u8): SlashCommand {
    const trimmed = trimAscii(text);
    if (trimmed.len < 2 || trimmed[0] != '/') {
        return SlashCommand {
            kind: .None,
            name: "",
            args: "",
        };
    }

    // Extract command token up to first whitespace
    let end: usize = 1;
    while (end < trimmed.len) {
        const c = trimmed[end];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') break;
        end += 1;
    }

    const raw_token = trimmed[1..end];
    if (raw_token.len == 0) {
        return SlashCommand {
            kind: .None,
            name: "",
            args: "",
        };
    }

    // Strip optional @botname suffix
    let cmd_end: usize = raw_token.len;
    let i: usize = 0;
    while (i < raw_token.len) {
        if (raw_token[i] == '@') {
            cmd_end = i;
            break;
        }
        i += 1;
    }
    const cmd_name = raw_token[0..cmd_end];
    if (cmd_name.len == 0) {
        return SlashCommand {
            kind: .None,
            name: "",
            args: "",
        };
    }

    // Validate command token characters (alphanumeric, '-', '_')
    let k: usize = 0;
    while (k < cmd_name.len) {
        const c = cmd_name[k];
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_' || c == '-';
        if (!ok) {
            return SlashCommand {
                kind: .None,
                name: "",
                args: "",
            };
        }
        k += 1;
    }

    const args = if (end < trimmed.len) trimAscii(trimmed[end..]) else "";

    let kind: SlashCommandKind = .Custom;
    if (asciiLowerEq(cmd_name, "new")) {
        kind = .New;
    } else if (asciiLowerEq(cmd_name, "reset")) {
        kind = .Reset;
    } else if (asciiLowerEq(cmd_name, "model")) {
        kind = .Model;
    } else if (asciiLowerEq(cmd_name, "stop")) {
        kind = .Stop;
    } else if (asciiLowerEq(cmd_name, "status")) {
        kind = .Status;
    }

    return SlashCommand {
        kind: kind,
        name: cmd_name,
        args: args,
    };
}

pub fn normalizeInboundMessage(alloc: std.mem.Allocator, input: InboundMessageInput): NormalizedEnvelope! {
    if (input.tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
    if (input.account_id.len == 0) return ChannelRouterError.EmptyAccountId;
    if (input.peer_id.len == 0) return ChannelRouterError.EmptyPeerId;
    if (input.message_id.len == 0) return ChannelRouterError.EmptyMessageId;

    const trimmed = trimAscii(input.text);
    const cmd = parseSlashCommand(trimmed);
    const rhash = computeRouteKeyHash(
        input.tenant_id,
        input.channel,
        input.account_id,
        input.peer_id,
        input.thread_id,
    );

    const tenant_id = dupSlice(alloc, input.tenant_id)?;
    errdefer alloc.free(tenant_id);
    const account_id = dupSlice(alloc, input.account_id)?;
    errdefer alloc.free(account_id);
    const peer_id = dupSlice(alloc, input.peer_id)?;
    errdefer alloc.free(peer_id);
    const thread_id = dupSlice(alloc, input.thread_id)?;
    errdefer alloc.free(thread_id);
    const message_id = dupSlice(alloc, input.message_id)?;
    errdefer alloc.free(message_id);
    const sender_name = dupSlice(alloc, input.sender_name)?;
    errdefer alloc.free(sender_name);
    const text = dupSlice(alloc, input.text)?;
    errdefer alloc.free(text);
    const normalized_text = dupSlice(alloc, trimmed)?;
    errdefer alloc.free(normalized_text);
    const metadata_json = dupSlice(alloc, input.metadata_json)?;
    errdefer alloc.free(metadata_json);
    const command_name = dupSlice(alloc, cmd.name)?;
    errdefer alloc.free(command_name);
    const command_args = dupSlice(alloc, cmd.args)?;

    return NormalizedEnvelope {
        alloc: alloc,
        released: false,
        tenant_id: tenant_id,
        channel: input.channel,
        account_id: account_id,
        peer_id: peer_id,
        thread_id: thread_id,
        message_id: message_id,
        sender_name: sender_name,
        text: text,
        normalized_text: normalized_text,
        is_direct_message: input.is_direct_message,
        timestamp_ms: input.timestamp_ms,
        metadata_json: metadata_json,
        command_kind: cmd.kind,
        command_name: command_name,
        command_args: command_args,
        route_key_hash: rhash,
    };
}

// ============================================================================
// 4. UTF-8 & Markdown Code-Fence Aware Smart Chunker
// ============================================================================

fn utf8SequenceLen(first_byte: u8): usize {
    if (first_byte < 0x80) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    if ((first_byte & 0xF8) == 0xF0) return 4;
    return 1;
}

/// Floors `candidate` down to a valid UTF-8 codepoint boundary in `text[start..]`
/// so that `text[start..result]` never splits a multi-byte UTF-8 sequence.
fn floorUtf8Boundary(text: []const u8, start: usize, candidate: usize): usize {
    if (candidate >= text.len) return text.len;
    if (candidate <= start) return start;

    let pos = candidate;
    // Step back over any UTF-8 continuation bytes (10xxxxxx) at `pos`
    while (pos > start && (text[pos] & 0xC0) == 0x80) {
        pos -= 1;
    }

    // If pos is still > start, verify the codepoint ending just before `pos` is complete
    if (pos > start) {
        let lead = pos - 1;
        while (lead > start && (text[lead] & 0xC0) == 0x80) {
            lead -= 1;
        }
        const seq_len = utf8SequenceLen(text[lead]);
        if (lead + seq_len > pos) {
            // Incomplete sequence at the end; back up to `lead`
            pos = lead;
        }
    }

    if (pos == start) {
        // Ensure forward progress by at least one complete codepoint if possible
        const seq_len = utf8SequenceLen(text[start]);
        if (start + seq_len <= text.len) {
            return start + seq_len;
        }
        return text.len;
    }
    return pos;
}

struct FenceState {
    in_fence: bool,
    lang_buf: [32]u8,
    lang_len: usize,

    fn lang(): []const u8 {
        return _.lang_buf[0.._.lang_len];
    }

    fn setLang(*_, s: []const u8) {
        const trimmed = trimAscii(s);
        let n = trimmed.len;
        if (n > 32) n = 32;
        // Stop at first whitespace in info string (e.g. ```zig title="x")
        let i: usize = 0;
        while (i < n) {
            const c = trimmed[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '`') {
                n = i;
                break;
            }
            i += 1;
        }
        if (n > 0) {
            @memcpy(_.lang_buf[0..n], trimmed[0..n]);
        }
        _.lang_len = n;
    }

    fn clearLang(*_) {
        _.lang_len = 0;
    }
}

/// Scans `slice` line-by-line and updates Markdown triple-backtick fence state.
fn updateFenceState(state: *FenceState, slice: []const u8) {
    let i: usize = 0;
    while (i < slice.len) {
        let line_end = i;
        while (line_end < slice.len && slice[line_end] != '\n') {
            line_end += 1;
        }
        let line = slice[i..line_end];
        if (line.len > 0 && line[line.len - 1] == '\r') {
            line = line[0 .. line.len - 1];
        }

        // Skip up to 3 leading spaces per CommonMark spec
        let p: usize = 0;
        while (p < line.len && p < 3 && line[p] == ' ') {
            p += 1;
        }
        if (p + 3 <= line.len &&
            line[p] == '`' &&
            line[p + 1] == '`' &&
            line[p + 2] == '`')
        {
            const rest = line[p + 3 ..];
            if (!state.in_fence) {
                state.in_fence = true;
                state.setLang(rest);
            } else {
                // Closing fence if remaining characters are only backticks or whitespace
                let only_close = true;
                let j: usize = 0;
                while (j < rest.len) {
                    const c = rest[j];
                    if (c != '`' && c != ' ' && c != '\t') {
                        only_close = false;
                        break;
                    }
                    j += 1;
                }
                if (only_close) {
                    state.in_fence = false;
                    state.clearLang();
                }
            }
        }

        i = if (line_end < slice.len) line_end + 1 else slice.len;
    }
}

fn findBestSplitPoint(
    text: []const u8,
    start: usize,
    budget: usize,
    in_fence: bool,
): usize {
    const raw_max = if (start + budget < text.len) start + budget else text.len;
    if (raw_max >= text.len) return text.len;

    const safe_end = floorUtf8Boundary(text, start, raw_max);
    if (safe_end <= start) return safe_end;

    const span = safe_end - start;

    // 1. Outside code fences, prefer paragraph boundary (`\n\n`) in upper 2/3 of chunk
    if (!in_fence && span >= 32) {
        const min_para = start + (span / 3);
        let idx = safe_end;
        while (idx > min_para + 1) {
            if (text[idx - 1] == '\n' && text[idx - 2] == '\n') {
                return idx;
            }
            idx -= 1;
        }
    }

    // 2. Prefer line boundary (`\n`) in upper 3/4 of chunk
    if (span >= 16) {
        const min_nl = start + (span / 4);
        let idx = safe_end;
        while (idx > min_nl) {
            if (text[idx - 1] == '\n') {
                return idx;
            }
            idx -= 1;
        }
    }

    // 3. Outside code fences, prefer space boundary in upper half of chunk
    if (!in_fence && span >= 16) {
        const min_sp = start + (span / 2);
        let idx = safe_end;
        while (idx > min_sp) {
            if (text[idx - 1] == ' ') {
                return idx;
            }
            idx -= 1;
        }
    }

    // 4. Fallback to exact UTF-8 safe boundary
    return safe_end;
}

/// Splits `text` into chunks respecting `channel.defaultMaxChunkBytes()`.
pub fn chunkMessageForChannel(
    alloc: std.mem.Allocator,
    channel: ChannelKind,
    text: []const u8,
): ChunkResult! {
    return chunkMessageWithLimit(alloc, channel, text, channel.defaultMaxChunkBytes());
}

/// Splits `text` into chunks with an explicit maximum byte limit per chunk.
/// Guarantees:
///   - Every chunk has `chunk.len <= max_bytes`.
///   - Never splits inside a multi-byte UTF-8 character.
///   - Automatically closes open Markdown ``` fences at chunk boundaries and
///     re-opens them with the original language tag in the subsequent chunk.
pub fn chunkMessageWithLimit(
    alloc: std.mem.Allocator,
    channel: ChannelKind,
    text: []const u8,
    max_bytes: usize,
): ChunkResult! {
    if (max_bytes < 16) return ChannelRouterError.InvalidChunkLimit;

    let res = ChunkResult {
        alloc: alloc,
        released: false,
        channel: channel,
        max_bytes: max_bytes,
        chunks: .empty,
    };
    errdefer res.deinit();

    if (text.len == 0) {
        return res;
    }

    if (text.len <= max_bytes) {
        const copy = dupSlice(alloc, text)?;
        errdefer alloc.free(copy);
        res.chunks.append(alloc, copy) catch {
            return ChannelRouterError.OutOfMemory;
        };
        return res;
    }

    let fence = FenceState {
        in_fence: false,
        lang_buf: undefined,
        lang_len: 0,
    };

    let pos: usize = 0;
    while (pos < text.len) {
        const opened_in_fence = fence.in_fence;
        let open_lang_buf: [32]u8 = undefined;
        let open_lang_len: usize = 0;
        if (opened_in_fence) {
            open_lang_len = fence.lang_len;
            if (open_lang_len > 0) {
                @memcpy(open_lang_buf[0..open_lang_len], fence.lang_buf[0..open_lang_len]);
            }
        }

        // Prefix if continuing an open code fence: "```" + lang + "\n"
        const prefix_len: usize = if (opened_in_fence) (3 + open_lang_len + 1) else 0;
        // Reserve up to 4 bytes ("\n```") in case we end mid-fence and must close it
        const close_reserve: usize = 4;

        let budget: usize = 0;
        if (max_bytes > prefix_len + close_reserve + 4) {
            budget = max_bytes - prefix_len - close_reserve;
        } else if (max_bytes > prefix_len + 4) {
            budget = max_bytes - prefix_len;
        } else {
            // Extreme small limit fallback: drop fence continuation overhead
            budget = max_bytes;
        }

        const remaining = text.len - pos;
        let split_end: usize = text.len;
        if (remaining > budget) {
            // Check if the entire remainder fits without closing fence (because it's the final chunk!)
            if (prefix_len + remaining <= max_bytes) {
                split_end = text.len;
            } else {
                split_end = findBestSplitPoint(text, pos, budget, opened_in_fence);
                if (split_end <= pos) {
                    split_end = floorUtf8Boundary(text, pos, pos + budget);
                }
            }
        }

        const body = text[pos..split_end];
        updateFenceState(&fence, body);
        const need_close = fence.in_fence && (split_end < text.len);

        let chunk_buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer chunk_buf.deinit(alloc);

        if (opened_in_fence && max_bytes > prefix_len + close_reserve + 4) {
            chunk_buf.appendSlice(alloc, "```") catch {
                return ChannelRouterError.OutOfMemory;
            };
            if (open_lang_len > 0) {
                chunk_buf.appendSlice(alloc, open_lang_buf[0..open_lang_len]) catch {
                    return ChannelRouterError.OutOfMemory;
                };
            }
            chunk_buf.append(alloc, '\n') catch {
                return ChannelRouterError.OutOfMemory;
            };
        }

        chunk_buf.appendSlice(alloc, body) catch {
            return ChannelRouterError.OutOfMemory;
        };

        if (need_close) {
            const need_nl = body.len > 0 && body[body.len - 1] != '\n';
            const close_bytes: usize = if (need_nl) 4 else 3;
            if (chunk_buf.items.len + close_bytes <= max_bytes) {
                if (need_nl) {
                    chunk_buf.append(alloc, '\n') catch {
                        return ChannelRouterError.OutOfMemory;
                    };
                }
                chunk_buf.appendSlice(alloc, "```") catch {
                    return ChannelRouterError.OutOfMemory;
                };
            }
        }

        const owned = chunk_buf.toOwnedSlice(alloc) catch {
            return ChannelRouterError.OutOfMemory;
        };
        errdefer alloc.free(owned);
        res.chunks.append(alloc, owned) catch {
            return ChannelRouterError.OutOfMemory;
        };

        pos = split_end;
    }

    return res;
}

// ============================================================================
// 5. Internal Tenant State Structures
// ============================================================================

struct ChannelEndpoint {
    channel: ChannelKind,
    account_id: []u8,
    default_agent_id: []u8,
    dm_policy: DmPolicy,
    max_chunk_bytes: usize,
    enabled: bool,
    created_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.account_id);
        alloc.free(_.default_agent_id);
    }
}

struct AccessRule {
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    kind: AccessListKind,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.account_id);
        alloc.free(_.peer_id);
    }
}

struct PairingRecord {
    code: []u8,
    channel: ChannelKind,
    account_id: []u8,
    peer_id: []u8,
    created_at_ms: i64,
    expires_at_ms: i64,
    redeemed: bool,
    redeemed_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.code);
        alloc.free(_.account_id);
        alloc.free(_.peer_id);
    }
}

struct DedupEntry {
    channel: ChannelKind,
    account_id: []u8,
    message_id: []u8,
    seen_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.account_id);
        alloc.free(_.message_id);
    }
}

struct SessionBinding {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.account_id);
        alloc.free(_.peer_id);
        alloc.free(_.thread_id);
        alloc.free(_.agent_session_id);
        alloc.free(_.agent_id);
    }
}

struct OutboundDelivery {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.delivery_id);
        alloc.free(_.account_id);
        alloc.free(_.peer_id);
        alloc.free(_.thread_id);
        alloc.free(_.agent_session_id);
        alloc.free(_.payload);
        alloc.free(_.last_error);
    }

    fn toView(out_alloc: std.mem.Allocator, tenant_id: []const u8): DeliveryView! {
        const delivery_id = dupSlice(out_alloc, _.delivery_id)?;
        errdefer out_alloc.free(delivery_id);
        const t_id = dupSlice(out_alloc, tenant_id)?;
        errdefer out_alloc.free(t_id);
        const account_id = dupSlice(out_alloc, _.account_id)?;
        errdefer out_alloc.free(account_id);
        const peer_id = dupSlice(out_alloc, _.peer_id)?;
        errdefer out_alloc.free(peer_id);
        const thread_id = dupSlice(out_alloc, _.thread_id)?;
        errdefer out_alloc.free(thread_id);
        const agent_session_id = dupSlice(out_alloc, _.agent_session_id)?;
        errdefer out_alloc.free(agent_session_id);
        const payload = dupSlice(out_alloc, _.payload)?;
        errdefer out_alloc.free(payload);
        const last_error = dupSlice(out_alloc, _.last_error)?;

        return DeliveryView {
            delivery_id: delivery_id,
            tenant_id: t_id,
            channel: _.channel,
            account_id: account_id,
            peer_id: peer_id,
            thread_id: thread_id,
            agent_session_id: agent_session_id,
            payload: payload,
            status: _.status,
            attempt_count: _.attempt_count,
            max_attempts: _.max_attempts,
            next_attempt_at_ms: _.next_attempt_at_ms,
            created_at_ms: _.created_at_ms,
            updated_at_ms: _.updated_at_ms,
            last_error: last_error,
        };
    }
}

struct TenantRouterState {
    tenant_id: []u8,
    pairing_seq: u64,
    channels: std.ArrayListUnmanaged(ChannelEndpoint),
    access_rules: std.ArrayListUnmanaged(AccessRule),
    pairing_codes: std.ArrayListUnmanaged(PairingRecord),
    dedup_window: std.ArrayListUnmanaged(DedupEntry),
    sessions: std.ArrayListUnmanaged(SessionBinding),
    outbound: std.ArrayListUnmanaged(OutboundDelivery),
    dlq: std.ArrayListUnmanaged(OutboundDelivery),

    static fn init(alloc: std.mem.Allocator, tenant_id: []const u8): TenantRouterState! {
        const owned_tid = dupSlice(alloc, tenant_id)?;
        return TenantRouterState {
            tenant_id: owned_tid,
            pairing_seq: 0,
            channels: .empty,
            access_rules: .empty,
            pairing_codes: .empty,
            dedup_window: .empty,
            sessions: .empty,
            outbound: .empty,
            dlq: .empty,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.tenant_id);

        let i: usize = 0;
        while (i < _.channels.items.len) {
            _.channels.items[i].deinit(alloc);
            i += 1;
        }
        _.channels.deinit(alloc);

        i = 0;
        while (i < _.access_rules.items.len) {
            _.access_rules.items[i].deinit(alloc);
            i += 1;
        }
        _.access_rules.deinit(alloc);

        i = 0;
        while (i < _.pairing_codes.items.len) {
            _.pairing_codes.items[i].deinit(alloc);
            i += 1;
        }
        _.pairing_codes.deinit(alloc);

        i = 0;
        while (i < _.dedup_window.items.len) {
            _.dedup_window.items[i].deinit(alloc);
            i += 1;
        }
        _.dedup_window.deinit(alloc);

        i = 0;
        while (i < _.sessions.items.len) {
            _.sessions.items[i].deinit(alloc);
            i += 1;
        }
        _.sessions.deinit(alloc);

        i = 0;
        while (i < _.outbound.items.len) {
            _.outbound.items[i].deinit(alloc);
            i += 1;
        }
        _.outbound.deinit(alloc);

        i = 0;
        while (i < _.dlq.items.len) {
            _.dlq.items[i].deinit(alloc);
            i += 1;
        }
        _.dlq.deinit(alloc);
    }

    fn findChannelIndex(channel: ChannelKind, account_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.channels.items.len) {
            const c = _.channels.items[i];
            if (c.channel == channel && std.mem.eql(u8, c.account_id, account_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findAccessRuleIndex(channel: ChannelKind, account_id: []const u8, peer_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.access_rules.items.len) {
            const r = _.access_rules.items[i];
            if (r.channel == channel &&
                std.mem.eql(u8, r.account_id, account_id) &&
                std.mem.eql(u8, r.peer_id, peer_id))
            {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findSessionIndex(
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        thread_id: []const u8,
    ): usize? {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            const s = _.sessions.items[i];
            if (s.channel == channel &&
                std.mem.eql(u8, s.account_id, account_id) &&
                std.mem.eql(u8, s.peer_id, peer_id) &&
                std.mem.eql(u8, s.thread_id, thread_id))
            {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findOutboundIndex(delivery_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.outbound.items.len) {
            if (std.mem.eql(u8, _.outbound.items[i].delivery_id, delivery_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findDlqIndex(delivery_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.dlq.items.len) {
            if (std.mem.eql(u8, _.dlq.items[i].delivery_id, delivery_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn upsertAccessRule(
        *_,
        alloc: std.mem.Allocator,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        kind: AccessListKind,
        now_ms: i64,
    ): void! {
        if (idx := _.findAccessRuleIndex(channel, account_id, peer_id)) {
            _.access_rules.items[idx].kind = kind;
            _.access_rules.items[idx].updated_at_ms = now_ms;
            return;
        }
        const acc = dupSlice(alloc, account_id)?;
        errdefer alloc.free(acc);
        const peer = dupSlice(alloc, peer_id)?;
        errdefer alloc.free(peer);
        _.access_rules.append(alloc, AccessRule {
            channel: channel,
            account_id: acc,
            peer_id: peer,
            kind: kind,
            updated_at_ms: now_ms,
        }) catch {
            return ChannelRouterError.OutOfMemory;
        };
    }

    fn pruneExpiredDedup(*_, alloc: std.mem.Allocator, now_ms: i64, dedup_ttl_ms: i64) {
        if (dedup_ttl_ms <= 0) return;
        const cutoff = now_ms - dedup_ttl_ms;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.dedup_window.items.len) {
            if (_.dedup_window.items[read_idx].seen_at_ms > cutoff) {
                if (write_idx != read_idx) {
                    _.dedup_window.items[write_idx] = _.dedup_window.items[read_idx];
                }
                write_idx += 1;
            } else {
                _.dedup_window.items[read_idx].deinit(alloc);
            }
            read_idx += 1;
        }
        _.dedup_window.items.len = write_idx;
    }

    fn checkAndRecordDedup(
        *_,
        alloc: std.mem.Allocator,
        channel: ChannelKind,
        account_id: []const u8,
        message_id: []const u8,
        now_ms: i64,
        dedup_ttl_ms: i64,
        max_window: usize,
    ): void! {
        _.pruneExpiredDedup(alloc, now_ms, dedup_ttl_ms);

        let i: usize = 0;
        while (i < _.dedup_window.items.len) {
            const d = _.dedup_window.items[i];
            if (d.channel == channel &&
                std.mem.eql(u8, d.account_id, account_id) &&
                std.mem.eql(u8, d.message_id, message_id))
            {
                return ChannelRouterError.DuplicateMessage;
            }
            i += 1;
        }

        // Enforce sliding window capacity by evicting oldest entry
        while (_.dedup_window.items.len >= max_window && _.dedup_window.items.len > 0) {
            _.dedup_window.items[0].deinit(alloc);
            let k: usize = 1;
            while (k < _.dedup_window.items.len) {
                _.dedup_window.items[k - 1] = _.dedup_window.items[k];
                k += 1;
            }
            _.dedup_window.items.len -= 1;
        }

        const acc = dupSlice(alloc, account_id)?;
        errdefer alloc.free(acc);
        const mid = dupSlice(alloc, message_id)?;
        errdefer alloc.free(mid);

        _.dedup_window.append(alloc, DedupEntry {
            channel: channel,
            account_id: acc,
            message_id: mid,
            seen_at_ms: now_ms,
        }) catch {
            return ChannelRouterError.OutOfMemory;
        };
    }
}

// ============================================================================
// 6. Zero-Allocation CHR1 Archive Header Inspection
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < CHR_HEADER_SIZE) return ChannelRouterError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], CHR_MAGIC)) return ChannelRouterError.InvalidArchive;

    const version = archive[4];
    if (version != CHR_VERSION) return ChannelRouterError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & CHR_FLAG_ZSTD) == 0) return ChannelRouterError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const comp_size = std.mem.readInt(u32, archive[12..16], .little);
    const tenant_count = std.mem.readInt(u16, archive[16..18], .little);
    const session_count = std.mem.readInt(u16, archive[18..20], .little);
    const raw_hash = std.mem.readInt(u64, archive[20..28], .little);
    const comp_hash = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != CHR_HEADER_SIZE + (comp_size as usize)) {
        return ChannelRouterError.InvalidArchive;
    }

    const payload = archive[CHR_HEADER_SIZE..];
    if (fnv1a64(payload) != comp_hash) {
        return ChannelRouterError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: comp_size,
        tenant_count: tenant_count,
        session_count: session_count,
        raw_fnv1a64: raw_hash,
        comp_fnv1a64: comp_hash,
    };
}

// ============================================================================
// 7. Multi-Tenant Channel Router & Session Binding Hub (`ChannelRouterHub`)
// ============================================================================

pub struct ChannelRouterHub {
    alloc: std.mem.Allocator,
    released: bool,
    config: ChannelRouterConfig,
    tenants: std.ArrayListUnmanaged(TenantRouterState),

    pub static fn init(alloc: std.mem.Allocator): ChannelRouterHub {
        return ChannelRouterHub {
            alloc: alloc,
            released: false,
            config: ChannelRouterConfig {},
            tenants: .empty,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: ChannelRouterConfig): ChannelRouterHub! {
        if (cfg.max_tenants == 0 ||
            cfg.max_channels_per_tenant == 0 ||
            cfg.max_sessions_per_tenant == 0 ||
            cfg.max_dedup_window_per_tenant == 0 ||
            cfg.max_delivery_attempts == 0 ||
            cfg.base_retry_backoff_ms <= 0 ||
            cfg.max_retry_backoff_ms < cfg.base_retry_backoff_ms ||
            cfg.max_outbound_per_tenant == 0 ||
            cfg.max_dlq_per_tenant == 0 ||
            cfg.max_archive_bytes < CHR_HEADER_SIZE)
        {
            return ChannelRouterError.InvalidConfig;
        }
        if (cfg.zstd_level < 1 || cfg.zstd_level > 22) {
            return ChannelRouterError.InvalidZstdLevel;
        }
        return ChannelRouterHub {
            alloc: alloc,
            released: false,
            config: cfg,
            tenants: .empty,
        };
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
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

    fn ensureTenant(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return ChannelRouterError.TenantCapacityExceeded;
        }
        let t = TenantRouterState.init(_.alloc, tenant_id)?;
        errdefer t.deinit(_.alloc);
        _.tenants.append(_.alloc, t) catch {
            return ChannelRouterError.OutOfMemory;
        };
        return _.tenants.items.len - 1;
    }

    // ------------------------------------------------------------------------
    // 7.1 Channel Registration & Access Control
    // ------------------------------------------------------------------------

    pub fn registerChannel(*_, cfg: ChannelEndpointConfig): void! {
        if (cfg.tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (cfg.account_id.len == 0) return ChannelRouterError.EmptyAccountId;
        if (cfg.default_agent_id.len == 0) return ChannelRouterError.EmptyAgentId;
        if (cfg.max_chunk_bytes != 0 && cfg.max_chunk_bytes < 16) {
            return ChannelRouterError.InvalidChunkLimit;
        }

        const t_idx = _.ensureTenant(cfg.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        if (tenant.findChannelIndex(cfg.channel, cfg.account_id) != null) {
            return ChannelRouterError.ChannelAlreadyExists;
        }
        if (tenant.channels.items.len >= _.config.max_channels_per_tenant) {
            return ChannelRouterError.ChannelCapacityExceeded;
        }

        const acc = dupSlice(_.alloc, cfg.account_id)?;
        errdefer _.alloc.free(acc);
        const agent = dupSlice(_.alloc, cfg.default_agent_id)?;
        errdefer _.alloc.free(agent);

        const effective_chunk = if (cfg.max_chunk_bytes == 0) cfg.channel.defaultMaxChunkBytes() else cfg.max_chunk_bytes;
        tenant.channels.append(_.alloc, ChannelEndpoint {
            channel: cfg.channel,
            account_id: acc,
            default_agent_id: agent,
            dm_policy: cfg.dm_policy,
            max_chunk_bytes: effective_chunk,
            enabled: cfg.enabled,
            created_at_ms: cfg.created_at_ms,
        }) catch {
            return ChannelRouterError.OutOfMemory;
        };
    }

    pub fn setChannelEnabled(
        *_,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        enabled: bool,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const c_idx = tenant.findChannelIndex(channel, account_id) orelse return ChannelRouterError.ChannelNotFound;
        tenant.channels.items[c_idx].enabled = enabled;
    }

    pub fn setChannelDmPolicy(
        *_,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        dm_policy: DmPolicy,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const c_idx = tenant.findChannelIndex(channel, account_id) orelse return ChannelRouterError.ChannelNotFound;
        tenant.channels.items[c_idx].dm_policy = dm_policy;
    }

    pub fn allowPeer(
        *_,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (account_id.len == 0) return ChannelRouterError.EmptyAccountId;
        if (peer_id.len == 0) return ChannelRouterError.EmptyPeerId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        if (tenant.findChannelIndex(channel, account_id) == null) {
            return ChannelRouterError.ChannelNotFound;
        }
        tenant.upsertAccessRule(_.alloc, channel, account_id, peer_id, .Allow, now_ms)?;
    }

    pub fn denyPeer(
        *_,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (account_id.len == 0) return ChannelRouterError.EmptyAccountId;
        if (peer_id.len == 0) return ChannelRouterError.EmptyPeerId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        if (tenant.findChannelIndex(channel, account_id) == null) {
            return ChannelRouterError.ChannelNotFound;
        }
        tenant.upsertAccessRule(_.alloc, channel, account_id, peer_id, .Deny, now_ms)?;
    }

    pub fn removeAccessRule(
        *_,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
    ): bool! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const r_idx = tenant.findAccessRuleIndex(channel, account_id, peer_id) orelse return false;
        tenant.access_rules.items[r_idx].deinit(_.alloc);
        let k = r_idx + 1;
        while (k < tenant.access_rules.items.len) {
            tenant.access_rules.items[k - 1] = tenant.access_rules.items[k];
            k += 1;
        }
        tenant.access_rules.items.len -= 1;
        return true;
    }

    pub fn isPeerAllowed(
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
    ): bool {
        const t_idx = _.findTenantIndex(tenant_id) orelse return false;
        const tenant = _.tenants.items[t_idx];
        const r_idx = tenant.findAccessRuleIndex(channel, account_id, peer_id) orelse return false;
        return tenant.access_rules.items[r_idx].kind == .Allow;
    }

    // ------------------------------------------------------------------------
    // 7.2 Pairing Code Issuance & Redemption
    // ------------------------------------------------------------------------

    /// Issues a deterministic human-friendly pairing code (e.g. `K7M9-P3Q2`) for a
    /// tenant channel endpoint. If `peer_id` is non-empty, the code is bound to that
    /// specific peer; if empty, any peer presenting the code can redeem it.
    pub fn issuePairingCode(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        now_ms: i64,
        ttl_ms: i64,
    ): PairingTicket! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (account_id.len == 0) return ChannelRouterError.EmptyAccountId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        if (tenant.findChannelIndex(channel, account_id) == null) {
            return ChannelRouterError.ChannelNotFound;
        }

        const effective_ttl = if (ttl_ms > 0) ttl_ms else _.config.pairing_ttl_ms;
        const expires_at = now_ms + effective_ttl;
        tenant.pairing_seq += 1;
        const seq = tenant.pairing_seq;

        const code_internal = formatDeterministicPairingCode(
            _.alloc,
            tenant_id,
            channel,
            account_id,
            peer_id,
            now_ms,
            seq,
        )?;
        errdefer _.alloc.free(code_internal);

        const acc_internal = dupSlice(_.alloc, account_id)?;
        errdefer _.alloc.free(acc_internal);
        const peer_internal = dupSlice(_.alloc, peer_id)?;
        errdefer _.alloc.free(peer_internal);

        tenant.pairing_codes.append(_.alloc, PairingRecord {
            code: code_internal,
            channel: channel,
            account_id: acc_internal,
            peer_id: peer_internal,
            created_at_ms: now_ms,
            expires_at_ms: expires_at,
            redeemed: false,
            redeemed_at_ms: 0,
        }) catch {
            return ChannelRouterError.OutOfMemory;
        };

        const out_code = dupSlice(out_alloc, code_internal)?;
        errdefer out_alloc.free(out_code);
        const out_tid = dupSlice(out_alloc, tenant_id)?;
        errdefer out_alloc.free(out_tid);
        const out_acc = dupSlice(out_alloc, account_id)?;
        errdefer out_alloc.free(out_acc);
        const out_peer = dupSlice(out_alloc, peer_id)?;

        return PairingTicket {
            alloc: out_alloc,
            released: false,
            code: out_code,
            tenant_id: out_tid,
            channel: channel,
            account_id: out_acc,
            peer_id: out_peer,
            created_at_ms: now_ms,
            expires_at_ms: expires_at,
        };
    }

    /// Redeems a pairing code for `peer_id`, automatically adding `peer_id` to
    /// the channel endpoint's allowlist upon success.
    pub fn redeemPairingCode(
        *_,
        tenant_id: []const u8,
        code: []const u8,
        peer_id: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (code.len == 0) return ChannelRouterError.EmptyPairingCode;
        if (peer_id.len == 0) return ChannelRouterError.EmptyPeerId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];

        let found_idx: usize? = null;
        let i: usize = 0;
        while (i < tenant.pairing_codes.items.len) {
            if (asciiLowerEq(tenant.pairing_codes.items[i].code, code)) {
                found_idx = i;
                break;
            }
            i += 1;
        }

        const idx = found_idx orelse return ChannelRouterError.PairingCodeNotFound;
        let rec = &tenant.pairing_codes.items[idx];
        if (rec.redeemed) return ChannelRouterError.PairingCodeAlreadyUsed;
        if (now_ms > rec.expires_at_ms) return ChannelRouterError.PairingCodeExpired;
        if (rec.peer_id.len > 0 && !std.mem.eql(u8, rec.peer_id, peer_id)) {
            return ChannelRouterError.AccessDenied;
        }

        // Check if peer is explicitly denied
        if (r_idx := tenant.findAccessRuleIndex(rec.channel, rec.account_id, peer_id)) {
            if (tenant.access_rules.items[r_idx].kind == .Deny) {
                return ChannelRouterError.SenderBlocked;
            }
        }

        tenant.upsertAccessRule(_.alloc, rec.channel, rec.account_id, peer_id, .Allow, now_ms)?;
        rec.redeemed = true;
        rec.redeemed_at_ms = now_ms;
    }

    // ------------------------------------------------------------------------
    // 7.3 Inbound Routing, Sticky Session Binding & Slash Commands
    // ------------------------------------------------------------------------

    pub fn routeInbound(
        *_,
        out_alloc: std.mem.Allocator,
        input: InboundMessageInput,
    ): RouteDecision! {
        if (input.tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (input.account_id.len == 0) return ChannelRouterError.EmptyAccountId;
        if (input.peer_id.len == 0) return ChannelRouterError.EmptyPeerId;
        if (input.message_id.len == 0) return ChannelRouterError.EmptyMessageId;

        const t_idx = _.findTenantIndex(input.tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];

        const c_idx = tenant.findChannelIndex(input.channel, input.account_id) orelse return ChannelRouterError.ChannelNotFound;
        const endpoint = tenant.channels.items[c_idx];
        if (!endpoint.enabled) return ChannelRouterError.ChannelDisabled;

        // 1. Access control enforcement
        const rule_idx = tenant.findAccessRuleIndex(input.channel, input.account_id, input.peer_id);
        if (ri := rule_idx) {
            if (tenant.access_rules.items[ri].kind == .Deny) {
                return ChannelRouterError.SenderBlocked;
            }
        }

        if (input.is_direct_message) {
            switch (endpoint.dm_policy) {
                .Open => {},
                .AllowlistOnly => {
                    if (rule_idx == null) return ChannelRouterError.AccessDenied;
                },
                .Pairing => {
                    if (rule_idx == null) return ChannelRouterError.PairingRequired;
                },
            }
        }

        // 2. Sliding-window duplicate message protection
        tenant.checkAndRecordDedup(
            _.alloc,
            input.channel,
            input.account_id,
            input.message_id,
            input.timestamp_ms,
            _.config.dedup_ttl_ms,
            _.config.max_dedup_window_per_tenant,
        )?;

        // 3. Compute deterministic route key & parse slash command (zero-allocation)
        const rhash = computeRouteKeyHash(
            input.tenant_id,
            input.channel,
            input.account_id,
            input.peer_id,
            input.thread_id,
        );
        const cmd = parseSlashCommand(input.text);

        // 4. Resolve or create sticky session binding
        let is_new_session = false;
        let session_rotated = false;
        let prev_sid_owned = dupSlice(out_alloc, "")?;
        errdefer out_alloc.free(prev_sid_owned);

        let s_idx: usize = 0;
        if (existing_idx := tenant.findSessionIndex(input.channel, input.account_id, input.peer_id, input.thread_id)) {
            s_idx = existing_idx;
        } else {
            if (tenant.sessions.items.len >= _.config.max_sessions_per_tenant) {
                return ChannelRouterError.SessionCapacityExceeded;
            }
            const new_sid = formatDeterministicSessionId(_.alloc, input.tenant_id, rhash, 1)?;
            errdefer _.alloc.free(new_sid);
            const acc = dupSlice(_.alloc, input.account_id)?;
            errdefer _.alloc.free(acc);
            const peer = dupSlice(_.alloc, input.peer_id)?;
            errdefer _.alloc.free(peer);
            const thread = dupSlice(_.alloc, input.thread_id)?;
            errdefer _.alloc.free(thread);
            const agent = dupSlice(_.alloc, endpoint.default_agent_id)?;
            errdefer _.alloc.free(agent);

            tenant.sessions.append(_.alloc, SessionBinding {
                channel: input.channel,
                account_id: acc,
                peer_id: peer,
                thread_id: thread,
                agent_session_id: new_sid,
                agent_id: agent,
                route_key_hash: rhash,
                generation: 1,
                message_count: 0,
                created_at_ms: input.timestamp_ms,
                last_active_ms: input.timestamp_ms,
            }) catch {
                return ChannelRouterError.OutOfMemory;
            };
            s_idx = tenant.sessions.items.len - 1;
            is_new_session = true;
        }

        let sess = &tenant.sessions.items[s_idx];

        // 5. Handle slash commands that mutate session lifecycle
        let action: RouteAction = .DeliverToAgent;
        switch (cmd.kind) {
            .Reset => {
                action = .SessionReset;
                if (!is_new_session) {
                    const old_copy = dupSlice(out_alloc, sess.agent_session_id)?;
                    out_alloc.free(prev_sid_owned);
                    prev_sid_owned = old_copy;

                    const next_gen = sess.generation + 1;
                    const rotated_sid = formatDeterministicSessionId(_.alloc, input.tenant_id, sess.route_key_hash, next_gen)?;
                    _.alloc.free(sess.agent_session_id);
                    sess.agent_session_id = rotated_sid;
                    sess.generation = next_gen;
                    sess.message_count = 0;
                    session_rotated = true;
                }
            },
            .New => {
                action = .SessionNew;
                if (!is_new_session) {
                    const old_copy = dupSlice(out_alloc, sess.agent_session_id)?;
                    out_alloc.free(prev_sid_owned);
                    prev_sid_owned = old_copy;

                    const next_gen = sess.generation + 1;
                    const rotated_sid = formatDeterministicSessionId(_.alloc, input.tenant_id, sess.route_key_hash, next_gen)?;
                    _.alloc.free(sess.agent_session_id);
                    sess.agent_session_id = rotated_sid;
                    sess.generation = next_gen;
                    sess.message_count = 0;
                    session_rotated = true;
                }
            },
            .Model => {
                action = .ModelSwitch;
            },
            .Stop => {
                action = .StopRun;
            },
            .Status => {
                action = .StatusQuery;
            },
            .None, .Custom => {
                action = .DeliverToAgent;
            },
        }

        sess.message_count += 1;
        sess.last_active_ms = input.timestamp_ms;

        const out_sid = dupSlice(out_alloc, sess.agent_session_id)?;
        errdefer out_alloc.free(out_sid);
        const out_agent = dupSlice(out_alloc, sess.agent_id)?;
        errdefer out_alloc.free(out_agent);

        return RouteDecision {
            alloc: out_alloc,
            released: false,
            action: action,
            is_new_session: is_new_session,
            session_rotated: session_rotated,
            previous_session_id: prev_sid_owned,
            agent_session_id: out_sid,
            agent_id: out_agent,
            route_key_hash: sess.route_key_hash,
            generation: sess.generation,
            envelope: normalizeInboundMessage(out_alloc, input)?,
        };
    }

    /// Hot-migrates an existing route binding to a target `agent_session_id`
    /// (and optionally a new `agent_id` when non-empty).
    pub fn rebindSession(
        *_,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        thread_id: []const u8,
        new_agent_session_id: []const u8,
        new_agent_id: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (new_agent_session_id.len == 0) return ChannelRouterError.EmptySessionId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const s_idx = tenant.findSessionIndex(channel, account_id, peer_id, thread_id) orelse return ChannelRouterError.SessionNotFound;

        const sid_copy = dupSlice(_.alloc, new_agent_session_id)?;
        errdefer _.alloc.free(sid_copy);

        let agent_copy: ([]u8)? = null;
        if (new_agent_id.len > 0) {
            agent_copy = dupSlice(_.alloc, new_agent_id)?;
        }

        let sess = &tenant.sessions.items[s_idx];
        _.alloc.free(sess.agent_session_id);
        sess.agent_session_id = sid_copy;
        if (ac := agent_copy) {
            _.alloc.free(sess.agent_id);
            sess.agent_id = ac;
        }
        sess.last_active_ms = now_ms;
    }

    /// Programmatically rotates a route's session to the next deterministic generation
    /// and returns the newly minted `agent_session_id` allocated with `out_alloc`.
    pub fn resetSession(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        thread_id: []const u8,
        now_ms: i64,
    ): []u8! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const s_idx = tenant.findSessionIndex(channel, account_id, peer_id, thread_id) orelse return ChannelRouterError.SessionNotFound;

        let sess = &tenant.sessions.items[s_idx];
        const next_gen = sess.generation + 1;
        const rotated_sid = formatDeterministicSessionId(_.alloc, tenant_id, sess.route_key_hash, next_gen)?;
        errdefer _.alloc.free(rotated_sid);

        const out_sid = dupSlice(out_alloc, rotated_sid)?;

        _.alloc.free(sess.agent_session_id);
        sess.agent_session_id = rotated_sid;
        sess.generation = next_gen;
        sess.message_count = 0;
        sess.last_active_ms = now_ms;
        return out_sid;
    }

    pub fn hasSession(
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        thread_id: []const u8,
    ): bool {
        const t_idx = _.findTenantIndex(tenant_id) orelse return false;
        return _.tenants.items[t_idx].findSessionIndex(channel, account_id, peer_id, thread_id) != null;
    }

    pub fn lookupSession(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        channel: ChannelKind,
        account_id: []const u8,
        peer_id: []const u8,
        thread_id: []const u8,
    ): SessionSnapshot! {
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        const tenant = _.tenants.items[t_idx];
        const s_idx = tenant.findSessionIndex(channel, account_id, peer_id, thread_id) orelse return ChannelRouterError.SessionNotFound;
        const s = tenant.sessions.items[s_idx];

        const tid = dupSlice(out_alloc, tenant_id)?;
        errdefer out_alloc.free(tid);
        const acc = dupSlice(out_alloc, s.account_id)?;
        errdefer out_alloc.free(acc);
        const peer = dupSlice(out_alloc, s.peer_id)?;
        errdefer out_alloc.free(peer);
        const thread = dupSlice(out_alloc, s.thread_id)?;
        errdefer out_alloc.free(thread);
        const sid = dupSlice(out_alloc, s.agent_session_id)?;
        errdefer out_alloc.free(sid);
        const aid = dupSlice(out_alloc, s.agent_id)?;

        return SessionSnapshot {
            alloc: out_alloc,
            released: false,
            tenant_id: tid,
            channel: s.channel,
            account_id: acc,
            peer_id: peer,
            thread_id: thread,
            agent_session_id: sid,
            agent_id: aid,
            route_key_hash: s.route_key_hash,
            generation: s.generation,
            message_count: s.message_count,
            created_at_ms: s.created_at_ms,
            last_active_ms: s.last_active_ms,
        };
    }

    // ------------------------------------------------------------------------
    // 7.4 Outbound Delivery Queue, Exponential Backoff Retry & DLQ
    // ------------------------------------------------------------------------

    /// Idempotently enqueues an outbound delivery. Returns `true` if newly enqueued,
    /// or `false` if `delivery_id` already exists in the tenant's outbound queue or DLQ.
    pub fn enqueueOutbound(*_, input: OutboundMessageInput): bool! {
        if (input.tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (input.delivery_id.len == 0) return ChannelRouterError.EmptyDeliveryId;
        if (input.account_id.len == 0) return ChannelRouterError.EmptyAccountId;
        if (input.peer_id.len == 0) return ChannelRouterError.EmptyPeerId;
        if (input.payload.len == 0) return ChannelRouterError.EmptyPayload;

        const t_idx = _.findTenantIndex(input.tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];

        // Idempotency check across active outbound queue and DLQ
        if (tenant.findOutboundIndex(input.delivery_id) != null ||
            tenant.findDlqIndex(input.delivery_id) != null)
        {
            return false;
        }

        if (tenant.outbound.items.len >= _.config.max_outbound_per_tenant) {
            return ChannelRouterError.OutboundCapacityExceeded;
        }

        const did = dupSlice(_.alloc, input.delivery_id)?;
        errdefer _.alloc.free(did);
        const acc = dupSlice(_.alloc, input.account_id)?;
        errdefer _.alloc.free(acc);
        const peer = dupSlice(_.alloc, input.peer_id)?;
        errdefer _.alloc.free(peer);
        const thread = dupSlice(_.alloc, input.thread_id)?;
        errdefer _.alloc.free(thread);
        const sid = dupSlice(_.alloc, input.agent_session_id)?;
        errdefer _.alloc.free(sid);
        const payload = dupSlice(_.alloc, input.payload)?;
        errdefer _.alloc.free(payload);
        const last_err = dupSlice(_.alloc, "")?;
        errdefer _.alloc.free(last_err);

        const max_att = if (input.max_attempts == 0) _.config.max_delivery_attempts else input.max_attempts;

        tenant.outbound.append(_.alloc, OutboundDelivery {
            delivery_id: did,
            channel: input.channel,
            account_id: acc,
            peer_id: peer,
            thread_id: thread,
            agent_session_id: sid,
            payload: payload,
            status: .Pending,
            attempt_count: 0,
            max_attempts: max_att,
            next_attempt_at_ms: input.now_ms,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
            last_error: last_err,
        }) catch {
            return ChannelRouterError.OutOfMemory;
        };
        return true;
    }

    /// Automatically chunks `input.payload` according to the channel's byte limit
    /// (preserving UTF-8 & Markdown code fences) and enqueues each chunk with
    /// deterministic IDs `<delivery_id>#1`, `<delivery_id>#2`, ...
    pub fn enqueueChunkedOutbound(*_, input: OutboundMessageInput): usize! {
        if (input.tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (input.delivery_id.len == 0) return ChannelRouterError.EmptyDeliveryId;
        if (input.payload.len == 0) return ChannelRouterError.EmptyPayload;

        const t_idx = _.findTenantIndex(input.tenant_id) orelse return ChannelRouterError.TenantNotFound;
        const tenant = _.tenants.items[t_idx];
        let max_bytes = input.channel.defaultMaxChunkBytes();
        if (c_idx := tenant.findChannelIndex(input.channel, input.account_id)) {
            max_bytes = tenant.channels.items[c_idx].max_chunk_bytes;
        }

        let chunked = chunkMessageWithLimit(_.alloc, input.channel, input.payload, max_bytes)?;
        defer chunked.deinit();

        let enqueued: usize = 0;
        let i: usize = 0;
        while (i < chunked.count()) {
            const sub_id = if (chunked.count() == 1)
                dupSlice(_.alloc, input.delivery_id)?
            else
                std.fmt.allocPrint(_.alloc, "{s}#{d}", .{ input.delivery_id, i + 1 }) catch {
                    return ChannelRouterError.OutOfMemory;
                };
            defer _.alloc.free(sub_id);

            const added = _.enqueueOutbound(OutboundMessageInput {
                tenant_id: input.tenant_id,
                delivery_id: sub_id,
                channel: input.channel,
                account_id: input.account_id,
                peer_id: input.peer_id,
                thread_id: input.thread_id,
                agent_session_id: input.agent_session_id,
                payload: chunked.at(i),
                now_ms: input.now_ms,
                max_attempts: input.max_attempts,
            })?;
            if (added) enqueued += 1;
            i += 1;
        }
        return enqueued;
    }

    /// Polls up to `limit` pending outbound deliveries whose `next_attempt_at_ms <= now_ms`,
    /// transitioning each to `InFlight` and incrementing its `attempt_count`.
    pub fn pollDueDeliveries(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        now_ms: i64,
        limit: usize,
    ): DeliveryBatch! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];

        let batch = DeliveryBatch {
            alloc: out_alloc,
            released: false,
            items: .empty,
        };
        errdefer batch.deinit();

        if (limit == 0) return batch;

        let i: usize = 0;
        while (i < tenant.outbound.items.len && batch.items.items.len < limit) {
            let item = &tenant.outbound.items[i];
            if (item.status == .Pending && item.next_attempt_at_ms <= now_ms) {
                item.status = .InFlight;
                item.attempt_count += 1;
                item.updated_at_ms = now_ms;

                let view = item.toView(out_alloc, tenant_id)?;
                errdefer view.deinit(out_alloc);
                batch.items.append(out_alloc, view) catch {
                    return ChannelRouterError.OutOfMemory;
                };
            }
            i += 1;
        }

        return batch;
    }

    /// Acknowledges successful delivery of an outbound message.
    pub fn ackDelivery(
        *_,
        tenant_id: []const u8,
        delivery_id: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (delivery_id.len == 0) return ChannelRouterError.EmptyDeliveryId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const idx = tenant.findOutboundIndex(delivery_id) orelse return ChannelRouterError.DeliveryNotFound;

        let item = &tenant.outbound.items[idx];
        if (item.status == .Delivered || item.status == .DeadLettered) {
            return ChannelRouterError.DeliveryAlreadyFinalized;
        }
        item.status = .Delivered;
        item.updated_at_ms = now_ms;
    }

    fn computeBackoffMs(attempt_count: u32): i64 {
        let shift: u6 = if (attempt_count > 1) @intCast(@min(attempt_count - 1, 20)) else 0;
        let factor: i64 = @as(i64, 1) << shift;
        let delay: i64 = _.config.base_retry_backoff_ms *| factor;
        if (delay > _.config.max_retry_backoff_ms || delay < 0) {
            delay = _.config.max_retry_backoff_ms;
        }
        return delay;
    }

    /// Marks an outbound delivery attempt as failed. Applies exponential backoff
    /// and reschedules as `Pending`, or transitions to the tenant's Dead-Letter Queue
    /// when `attempt_count >= max_attempts`.
    pub fn failDelivery(
        *_,
        tenant_id: []const u8,
        delivery_id: []const u8,
        err_reason: []const u8,
        now_ms: i64,
    ): DeliveryFailResult! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (delivery_id.len == 0) return ChannelRouterError.EmptyDeliveryId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const idx = tenant.findOutboundIndex(delivery_id) orelse return ChannelRouterError.DeliveryNotFound;

        let item = &tenant.outbound.items[idx];
        if (item.status == .Delivered || item.status == .DeadLettered) {
            return ChannelRouterError.DeliveryAlreadyFinalized;
        }

        const reason_copy = dupSlice(_.alloc, err_reason)?;
        _.alloc.free(item.last_error);
        item.last_error = reason_copy;
        item.updated_at_ms = now_ms;

        if (item.attempt_count >= item.max_attempts) {
            if (tenant.dlq.items.len >= _.config.max_dlq_per_tenant) {
                return ChannelRouterError.DlqCapacityExceeded;
            }
            const att = item.attempt_count;
            const max_att = item.max_attempts;
            item.status = .DeadLettered;
            item.next_attempt_at_ms = 0;

            const moved = tenant.outbound.items[idx];
            // Reserve space in DLQ before removing from outbound
            tenant.dlq.append(_.alloc, moved) catch {
                return ChannelRouterError.OutOfMemory;
            };
            let k = idx + 1;
            while (k < tenant.outbound.items.len) {
                tenant.outbound.items[k - 1] = tenant.outbound.items[k];
                k += 1;
            }
            tenant.outbound.items.len -= 1;

            return DeliveryFailResult {
                moved_to_dlq: true,
                attempt_count: att,
                max_attempts: max_att,
                next_attempt_at_ms: 0,
            };
        }

        const delay = _.computeBackoffMs(item.attempt_count);
        item.status = .Pending;
        item.next_attempt_at_ms = now_ms + delay;
        return DeliveryFailResult {
            moved_to_dlq: false,
            attempt_count: item.attempt_count,
            max_attempts: item.max_attempts,
            next_attempt_at_ms: item.next_attempt_at_ms,
        };
    }

    pub fn listDeadLetters(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): DeliveryBatch! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        const tenant = _.tenants.items[t_idx];

        let batch = DeliveryBatch {
            alloc: out_alloc,
            released: false,
            items: .empty,
        };
        errdefer batch.deinit();

        let i: usize = 0;
        while (i < tenant.dlq.items.len) {
            let view = tenant.dlq.items[i].toView(out_alloc, tenant_id)?;
            errdefer view.deinit(out_alloc);
            batch.items.append(out_alloc, view) catch {
                return ChannelRouterError.OutOfMemory;
            };
            i += 1;
        }
        return batch;
    }

    /// Replays a dead-lettered message back into the active outbound queue with
    /// `attempt_count = 0`, `status = .Pending`, and `next_attempt_at_ms = now_ms`.
    pub fn replayDeadLetter(
        *_,
        tenant_id: []const u8,
        delivery_id: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (delivery_id.len == 0) return ChannelRouterError.EmptyDeliveryId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const idx = tenant.findDlqIndex(delivery_id) orelse return ChannelRouterError.DeadLetterNotFound;

        if (tenant.outbound.items.len >= _.config.max_outbound_per_tenant) {
            return ChannelRouterError.OutboundCapacityExceeded;
        }

        let item = tenant.dlq.items[idx];
        item.status = .Pending;
        item.attempt_count = 0;
        item.next_attempt_at_ms = now_ms;
        item.updated_at_ms = now_ms;

        tenant.outbound.append(_.alloc, item) catch {
            return ChannelRouterError.OutOfMemory;
        };

        let k = idx + 1;
        while (k < tenant.dlq.items.len) {
            tenant.dlq.items[k - 1] = tenant.dlq.items[k];
            k += 1;
        }
        tenant.dlq.items.len -= 1;
    }

    pub fn purgeDeadLetter(
        *_,
        tenant_id: []const u8,
        delivery_id: []const u8,
    ): void! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        if (delivery_id.len == 0) return ChannelRouterError.EmptyDeliveryId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const idx = tenant.findDlqIndex(delivery_id) orelse return ChannelRouterError.DeadLetterNotFound;

        tenant.dlq.items[idx].deinit(_.alloc);
        let k = idx + 1;
        while (k < tenant.dlq.items.len) {
            tenant.dlq.items[k - 1] = tenant.dlq.items[k];
            k += 1;
        }
        tenant.dlq.items.len -= 1;
    }

    // ------------------------------------------------------------------------
    // 7.5 Observability & Stats
    // ------------------------------------------------------------------------

    pub fn stats(): RouterStats {
        let s = RouterStats {
            tenant_count: _.tenants.items.len,
            channel_count: 0,
            session_count: 0,
            access_rule_count: 0,
            pairing_code_count: 0,
            dedup_entry_count: 0,
            outbound_pending_count: 0,
            outbound_inflight_count: 0,
            outbound_delivered_count: 0,
            dlq_count: 0,
        };
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const t = _.tenants.items[ti];
            s.channel_count += t.channels.items.len;
            s.session_count += t.sessions.items.len;
            s.access_rule_count += t.access_rules.items.len;
            s.pairing_code_count += t.pairing_codes.items.len;
            s.dedup_entry_count += t.dedup_window.items.len;
            s.dlq_count += t.dlq.items.len;

            let oi: usize = 0;
            while (oi < t.outbound.items.len) {
                switch (t.outbound.items[oi].status) {
                    .Pending => s.outbound_pending_count += 1,
                    .InFlight => s.outbound_inflight_count += 1,
                    .Delivered => s.outbound_delivered_count += 1,
                    .DeadLettered => {},
                }
                oi += 1;
            }
            ti += 1;
        }
        return s;
    }

    // ------------------------------------------------------------------------
    // 7.6 RFC 8878 Zstd ("CHR1") State Archive & Lossless Restore
    // ------------------------------------------------------------------------

    static fn encodeDelivery(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, d: OutboundDelivery): void! {
        writeStr(buf, alloc, d.delivery_id)?;
        writeU8(buf, alloc, d.channel.toU8())?;
        writeStr(buf, alloc, d.account_id)?;
        writeStr(buf, alloc, d.peer_id)?;
        writeStr(buf, alloc, d.thread_id)?;
        writeStr(buf, alloc, d.agent_session_id)?;
        writeStr(buf, alloc, d.payload)?;
        writeU8(buf, alloc, d.status.toU8())?;
        writeU32LE(buf, alloc, d.attempt_count)?;
        writeU32LE(buf, alloc, d.max_attempts)?;
        writeI64LE(buf, alloc, d.next_attempt_at_ms)?;
        writeI64LE(buf, alloc, d.created_at_ms)?;
        writeI64LE(buf, alloc, d.updated_at_ms)?;
        writeStr(buf, alloc, d.last_error)?;
    }

    static fn decodeDelivery(r: *BinReader, alloc: std.mem.Allocator): OutboundDelivery! {
        const delivery_id = r.readStrOwned(alloc)?;
        errdefer alloc.free(delivery_id);
        const ch = ChannelKind.fromU8(r.readU8()?)?;
        const account_id = r.readStrOwned(alloc)?;
        errdefer alloc.free(account_id);
        const peer_id = r.readStrOwned(alloc)?;
        errdefer alloc.free(peer_id);
        const thread_id = r.readStrOwned(alloc)?;
        errdefer alloc.free(thread_id);
        const agent_session_id = r.readStrOwned(alloc)?;
        errdefer alloc.free(agent_session_id);
        const payload = r.readStrOwned(alloc)?;
        errdefer alloc.free(payload);
        const status = DeliveryStatus.fromU8(r.readU8()?)?;
        const attempt_count = r.readU32LE()?;
        const max_attempts = r.readU32LE()?;
        const next_attempt_at_ms = r.readI64LE()?;
        const created_at_ms = r.readI64LE()?;
        const updated_at_ms = r.readI64LE()?;
        const last_error = r.readStrOwned(alloc)?;

        return OutboundDelivery {
            delivery_id: delivery_id,
            channel: ch,
            account_id: account_id,
            peer_id: peer_id,
            thread_id: thread_id,
            agent_session_id: agent_session_id,
            payload: payload,
            status: status,
            attempt_count: attempt_count,
            max_attempts: max_attempts,
            next_attempt_at_ms: next_attempt_at_ms,
            created_at_ms: created_at_ms,
            updated_at_ms: updated_at_ms,
            last_error: last_error,
        };
    }

    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: ([]const u8)?): []u8! {
        let raw: std.ArrayListUnmanaged(u8) = .empty;
        errdefer raw.deinit(out_alloc);

        // Count matching tenants
        let t_count: u16 = 0;
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            if (ft := filter_tenant) {
                if (std.mem.eql(u8, _.tenants.items[ti].tenant_id, ft)) {
                    t_count += 1;
                }
            } else {
                t_count += 1;
            }
            ti += 1;
        }

        writeU16LE(&raw, out_alloc, t_count)?;

        ti = 0;
        while (ti < _.tenants.items.len) {
            const t = _.tenants.items[ti];
            let include = true;
            if (ft := filter_tenant) {
                include = std.mem.eql(u8, t.tenant_id, ft);
            }
            if (include) {
                writeStr(&raw, out_alloc, t.tenant_id)?;
                writeU64LE(&raw, out_alloc, t.pairing_seq)?;

                // Channels
                writeU32LE(&raw, out_alloc, @intCast(t.channels.items.len))?;
                let i: usize = 0;
                while (i < t.channels.items.len) {
                    const c = t.channels.items[i];
                    writeU8(&raw, out_alloc, c.channel.toU8())?;
                    writeStr(&raw, out_alloc, c.account_id)?;
                    writeStr(&raw, out_alloc, c.default_agent_id)?;
                    writeU8(&raw, out_alloc, c.dm_policy.toU8())?;
                    writeU32LE(&raw, out_alloc, @intCast(c.max_chunk_bytes))?;
                    writeU8(&raw, out_alloc, if (c.enabled) 1 else 0)?;
                    writeI64LE(&raw, out_alloc, c.created_at_ms)?;
                    i += 1;
                }

                // Access rules
                writeU32LE(&raw, out_alloc, @intCast(t.access_rules.items.len))?;
                i = 0;
                while (i < t.access_rules.items.len) {
                    const r = t.access_rules.items[i];
                    writeU8(&raw, out_alloc, r.channel.toU8())?;
                    writeStr(&raw, out_alloc, r.account_id)?;
                    writeStr(&raw, out_alloc, r.peer_id)?;
                    writeU8(&raw, out_alloc, r.kind.toU8())?;
                    writeI64LE(&raw, out_alloc, r.updated_at_ms)?;
                    i += 1;
                }

                // Pairing codes
                writeU32LE(&raw, out_alloc, @intCast(t.pairing_codes.items.len))?;
                i = 0;
                while (i < t.pairing_codes.items.len) {
                    const p = t.pairing_codes.items[i];
                    writeStr(&raw, out_alloc, p.code)?;
                    writeU8(&raw, out_alloc, p.channel.toU8())?;
                    writeStr(&raw, out_alloc, p.account_id)?;
                    writeStr(&raw, out_alloc, p.peer_id)?;
                    writeI64LE(&raw, out_alloc, p.created_at_ms)?;
                    writeI64LE(&raw, out_alloc, p.expires_at_ms)?;
                    writeU8(&raw, out_alloc, if (p.redeemed) 1 else 0)?;
                    writeI64LE(&raw, out_alloc, p.redeemed_at_ms)?;
                    i += 1;
                }

                // Dedup window
                writeU32LE(&raw, out_alloc, @intCast(t.dedup_window.items.len))?;
                i = 0;
                while (i < t.dedup_window.items.len) {
                    const d = t.dedup_window.items[i];
                    writeU8(&raw, out_alloc, d.channel.toU8())?;
                    writeStr(&raw, out_alloc, d.account_id)?;
                    writeStr(&raw, out_alloc, d.message_id)?;
                    writeI64LE(&raw, out_alloc, d.seen_at_ms)?;
                    i += 1;
                }

                // Sessions
                writeU32LE(&raw, out_alloc, @intCast(t.sessions.items.len))?;
                i = 0;
                while (i < t.sessions.items.len) {
                    const s = t.sessions.items[i];
                    writeU8(&raw, out_alloc, s.channel.toU8())?;
                    writeStr(&raw, out_alloc, s.account_id)?;
                    writeStr(&raw, out_alloc, s.peer_id)?;
                    writeStr(&raw, out_alloc, s.thread_id)?;
                    writeStr(&raw, out_alloc, s.agent_session_id)?;
                    writeStr(&raw, out_alloc, s.agent_id)?;
                    writeU64LE(&raw, out_alloc, s.route_key_hash)?;
                    writeU32LE(&raw, out_alloc, s.generation)?;
                    writeU64LE(&raw, out_alloc, s.message_count)?;
                    writeI64LE(&raw, out_alloc, s.created_at_ms)?;
                    writeI64LE(&raw, out_alloc, s.last_active_ms)?;
                    i += 1;
                }

                // Outbound deliveries
                writeU32LE(&raw, out_alloc, @intCast(t.outbound.items.len))?;
                i = 0;
                while (i < t.outbound.items.len) {
                    ChannelRouterHub.encodeDelivery(&raw, out_alloc, t.outbound.items[i])?;
                    i += 1;
                }

                // DLQ
                writeU32LE(&raw, out_alloc, @intCast(t.dlq.items.len))?;
                i = 0;
                while (i < t.dlq.items.len) {
                    ChannelRouterHub.encodeDelivery(&raw, out_alloc, t.dlq.items[i])?;
                    i += 1;
                }
            }
            ti += 1;
        }

        return raw.toOwnedSlice(out_alloc) catch {
            return ChannelRouterError.OutOfMemory;
        };
    }

    fn buildArchiveFrame(
        out_alloc: std.mem.Allocator,
        raw: []const u8,
        tenant_count: u16,
        session_count: u16,
        zstd_level: i32,
    ): []u8! {
        if (zstd_level < 1 || zstd_level > 22) return ChannelRouterError.InvalidZstdLevel;
        if (raw.len > _.config.max_archive_bytes || raw.len > std.math.maxInt(u32)) {
            return ChannelRouterError.InvalidArchive;
        }

        const compressed = zstdCompressWithLevel(out_alloc, raw, zstd_level, true) catch {
            return ChannelRouterError.CompressionFailed;
        };
        defer out_alloc.free(compressed);

        if (compressed.len > std.math.maxInt(u32)) return ChannelRouterError.CompressionFailed;

        const raw_hash = fnv1a64(raw);
        const comp_hash = fnv1a64(compressed);

        let frame = out_alloc.alloc(u8, CHR_HEADER_SIZE + compressed.len) catch {
            return ChannelRouterError.OutOfMemory;
        };
        @memcpy(frame[0..4], CHR_MAGIC);
        frame[4] = CHR_VERSION;
        frame[5] = CHR_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], @intCast(raw.len), .little);
        std.mem.writeInt(u32, frame[12..16], @intCast(compressed.len), .little);
        std.mem.writeInt(u16, frame[16..18], tenant_count, .little);
        std.mem.writeInt(u16, frame[18..20], session_count, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        if (compressed.len > 0) {
            @memcpy(frame[CHR_HEADER_SIZE..], compressed);
        }
        return frame;
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(out_alloc, _.config.zstd_level);
    }

    pub fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): []u8! {
        const raw = _.encodeRawPayload(out_alloc, null)?;
        defer out_alloc.free(raw);
        const st = _.stats();
        const sess_u16: u16 = if (st.session_count > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(st.session_count);
        return _.buildArchiveFrame(out_alloc, raw, @intCast(_.tenants.items.len), sess_u16, zstd_level);
    }

    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(out_alloc, tenant_id, _.config.zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        zstd_level: i32,
    ): []u8! {
        if (tenant_id.len == 0) return ChannelRouterError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ChannelRouterError.TenantNotFound;
        const raw = _.encodeRawPayload(out_alloc, tenant_id)?;
        defer out_alloc.free(raw);
        const s_cnt = _.tenants.items[t_idx].sessions.items.len;
        const sess_u16: u16 = if (s_cnt > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(s_cnt);
        return _.buildArchiveFrame(out_alloc, raw, 1, sess_u16, zstd_level);
    }

    /// Atomically imports a `"CHR1"` archive into this hub. Existing tenants with
    /// matching `tenant_id` are replaced cleanly; other tenants remain untouched.
    /// Any corruption or tamper error leaves live hub state completely unmodified.
    pub fn importArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.config.max_archive_bytes) {
            return ChannelRouterError.InvalidArchive;
        }

        const comp_payload = archive[CHR_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch {
            return ChannelRouterError.DecompressionFailed;
        };
        defer _.alloc.free(raw);

        if (raw.len != (hdr.raw_size as usize)) {
            return ChannelRouterError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return ChannelRouterError.ChecksumMismatch;
        }

        let staged_tenants: std.ArrayListUnmanaged(TenantRouterState) = .empty;
        errdefer {
            let si: usize = 0;
            while (si < staged_tenants.items.len) {
                staged_tenants.items[si].deinit(_.alloc);
                si += 1;
            }
            staged_tenants.deinit(_.alloc);
        }

        let report = RestoreReport {
            tenants_restored: 0,
            channels_restored: 0,
            sessions_restored: 0,
            access_rules_restored: 0,
            pairing_codes_restored: 0,
            dedup_entries_restored: 0,
            outbound_restored: 0,
            dlq_restored: 0,
            raw_bytes: raw.len,
            compressed_bytes: comp_payload.len,
        };

        let r = BinReader { data: raw, pos: 0 };
        const t_count = (r.readU16LE()?) as usize;

        let ti: usize = 0;
        while (ti < t_count) {
            const tid = r.readStrOwned(_.alloc)?;
            defer _.alloc.free(tid);
            if (tid.len == 0) return ChannelRouterError.InvalidArchive;

            let t = TenantRouterState.init(_.alloc, tid)?;
            errdefer t.deinit(_.alloc);
            t.pairing_seq = r.readU64LE()?;

            // Channels
            const ch_count = (r.readU32LE()?) as usize;
            let i: usize = 0;
            while (i < ch_count) {
                const ch = ChannelKind.fromU8(r.readU8()?)?;
                const acc = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(acc);
                const aid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(aid);
                const pol = DmPolicy.fromU8(r.readU8()?)?;
                const max_cb = (r.readU32LE()?) as usize;
                const enabled = (r.readU8()?) != 0;
                const created = r.readI64LE()?;
                t.channels.append(_.alloc, ChannelEndpoint {
                    channel: ch,
                    account_id: acc,
                    default_agent_id: aid,
                    dm_policy: pol,
                    max_chunk_bytes: max_cb,
                    enabled: enabled,
                    created_at_ms: created,
                }) catch {
                    return ChannelRouterError.OutOfMemory;
                };
                report.channels_restored += 1;
                i += 1;
            }

            // Access rules
            const ar_count = (r.readU32LE()?) as usize;
            i = 0;
            while (i < ar_count) {
                const ch = ChannelKind.fromU8(r.readU8()?)?;
                const acc = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(acc);
                const peer = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(peer);
                const kind = AccessListKind.fromU8(r.readU8()?)?;
                const updated = r.readI64LE()?;
                t.access_rules.append(_.alloc, AccessRule {
                    channel: ch,
                    account_id: acc,
                    peer_id: peer,
                    kind: kind,
                    updated_at_ms: updated,
                }) catch {
                    return ChannelRouterError.OutOfMemory;
                };
                report.access_rules_restored += 1;
                i += 1;
            }

            // Pairing codes
            const pc_count = (r.readU32LE()?) as usize;
            i = 0;
            while (i < pc_count) {
                const code = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(code);
                const ch = ChannelKind.fromU8(r.readU8()?)?;
                const acc = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(acc);
                const peer = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(peer);
                const created = r.readI64LE()?;
                const expires = r.readI64LE()?;
                const redeemed = (r.readU8()?) != 0;
                const redeemed_at = r.readI64LE()?;
                t.pairing_codes.append(_.alloc, PairingRecord {
                    code: code,
                    channel: ch,
                    account_id: acc,
                    peer_id: peer,
                    created_at_ms: created,
                    expires_at_ms: expires,
                    redeemed: redeemed,
                    redeemed_at_ms: redeemed_at,
                }) catch {
                    return ChannelRouterError.OutOfMemory;
                };
                report.pairing_codes_restored += 1;
                i += 1;
            }

            // Dedup window
            const dd_count = (r.readU32LE()?) as usize;
            i = 0;
            while (i < dd_count) {
                const ch = ChannelKind.fromU8(r.readU8()?)?;
                const acc = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(acc);
                const mid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(mid);
                const seen = r.readI64LE()?;
                t.dedup_window.append(_.alloc, DedupEntry {
                    channel: ch,
                    account_id: acc,
                    message_id: mid,
                    seen_at_ms: seen,
                }) catch {
                    return ChannelRouterError.OutOfMemory;
                };
                report.dedup_entries_restored += 1;
                i += 1;
            }

            // Sessions
            const ss_count = (r.readU32LE()?) as usize;
            i = 0;
            while (i < ss_count) {
                const ch = ChannelKind.fromU8(r.readU8()?)?;
                const acc = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(acc);
                const peer = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(peer);
                const thread = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(thread);
                const sid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(sid);
                const aid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(aid);
                const rhash = r.readU64LE()?;
                const gen = r.readU32LE()?;
                const mcnt = r.readU64LE()?;
                const created = r.readI64LE()?;
                const last_act = r.readI64LE()?;
                t.sessions.append(_.alloc, SessionBinding {
                    channel: ch,
                    account_id: acc,
                    peer_id: peer,
                    thread_id: thread,
                    agent_session_id: sid,
                    agent_id: aid,
                    route_key_hash: rhash,
                    generation: gen,
                    message_count: mcnt,
                    created_at_ms: created,
                    last_active_ms: last_act,
                }) catch {
                    return ChannelRouterError.OutOfMemory;
                };
                report.sessions_restored += 1;
                i += 1;
            }

            // Outbound
            const ob_count = (r.readU32LE()?) as usize;
            i = 0;
            while (i < ob_count) {
                let d = ChannelRouterHub.decodeDelivery(&r, _.alloc)?;
                errdefer d.deinit(_.alloc);
                t.outbound.append(_.alloc, d) catch {
                    return ChannelRouterError.OutOfMemory;
                };
                report.outbound_restored += 1;
                i += 1;
            }

            // DLQ
            const dlq_count = (r.readU32LE()?) as usize;
            i = 0;
            while (i < dlq_count) {
                let d = ChannelRouterHub.decodeDelivery(&r, _.alloc)?;
                errdefer d.deinit(_.alloc);
                t.dlq.append(_.alloc, d) catch {
                    return ChannelRouterError.OutOfMemory;
                };
                report.dlq_restored += 1;
                i += 1;
            }

            staged_tenants.append(_.alloc, t) catch {
                return ChannelRouterError.OutOfMemory;
            };
            report.tenants_restored += 1;
            ti += 1;
        }

        if (r.pos != raw.len) {
            return ChannelRouterError.InvalidArchive;
        }

        // Commit staged tenants into live hub (replace matching tenant_id or append)
        let si: usize = 0;
        while (si < staged_tenants.items.len) {
            const incoming = staged_tenants.items[si];
            if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = incoming;
            } else {
                if (_.tenants.items.len >= _.config.max_tenants) {
                    // Clean up remaining uncommitted staged tenants before returning error
                    let rem = si;
                    while (rem < staged_tenants.items.len) {
                        staged_tenants.items[rem].deinit(_.alloc);
                        rem += 1;
                    }
                    staged_tenants.deinit(_.alloc);
                    return ChannelRouterError.TenantCapacityExceeded;
                }
                _.tenants.append(_.alloc, incoming) catch {
                    let rem = si;
                    while (rem < staged_tenants.items.len) {
                        staged_tenants.items[rem].deinit(_.alloc);
                        rem += 1;
                    }
                    staged_tenants.deinit(_.alloc);
                    return ChannelRouterError.OutOfMemory;
                };
            }
            si += 1;
        }
        staged_tenants.deinit(_.alloc);

        return report;
    }
}
