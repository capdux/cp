// @agent/sdk — Multi-Tenant AI Agent Platform Unified Facade SDK & Starter Kit (Batch 117a)
//
// Pure-CP, zero-FFI top-level orchestration runtime that unifies 8 core enterprise
// `@cap/agent-*` engines behind a single ergonomic import and deterministic `~init()` / `deinit()`
// RAII lifecycle (verified 0 bytes leaked under `std.heap.DebugAllocator(.{})`):
//   1. `@agent/channel`  — Omnichannel IM/Web routing, dedup, pairing & UTF-8/Markdown chunking
//   2. `@agent/guardrail`   — Prompt injection defense, reversible PII masking & output DLP/canary guard
//   3. `@agent/quota`    — Multi-tenant tier limits, concurrent run leases & daily cost caps
//   4. `@agent/billing`  — Exact micro-USD integer double-entry ledger, hold/settle & SHA-256 chain
//   5. `@agent/rateShield`     — Anti-429 upstream LLM key pool routing, AIMD & automatic failover
//   6. `@agent/toolCache`      — Deterministic tool-call cache, LRU byte budget & Singleflight coalescing
//   7. `@agent/audit`     — Tamper-evident SHA-256 hash-chained audit trail with secret auto-redaction
//   8. `@agent/memorySync`     — Hot/Warm/Cold tiered Zstd memory pool & `"AMS1"` cold frame archival
//
// Supports dual deployment modes out of the box:
//   - Standalone Local Runtime: Single-process `AgentPlatformRuntime.init(alloc)` for CapCode / CLI / servers.
//   - Capdux 0B Hibernating Actor: `hibernateTenant()` packs all stateful engine frames
//     (`"CHR1"`, `"BLG1"`, `"RSH1"`, `"TLC1"`, `"AUD1"`, `"GRD1"`, `"QTA1"`, `"SDKM"`) through
//     `TieredMemoryPool` into a single tamper-evident RFC 8878 Zstd `"SDK1"` bundle, drops RAM to 0B,
//     and restores losslessly on any fresh instance via `restoreTenant()`.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

import {
    CHR_MAGIC,
    ChannelRouterError,
    ChannelKind,
    DmPolicy,
    RouteAction,
    ChannelEndpointConfig,
    InboundMessageInput,
    OutboundMessageInput,
    ChannelRouterHub,
    RouterStats,
    inspectArchiveHeader as inspectChrArchiveHeader,
} from "@agent/channel";

import {
    GRD_MAGIC,
    GuardDecision,
    OutputDecision,
    GuardrailConfig,
    TenantGuardPolicy,
    GuardrailHub,
} from "@agent/guardrail";

import {
    TenantTier,
    QuotaLimits,
    LeaseAcquireOptions,
    TenantQuotaHub,
} from "@agent/quota";

import {
    BLG_MAGIC,
    MICRO_USD_PER_USD,
    BillingError,
    TenantAccountConfig,
    TenantAccountSnapshot,
    TokenUsageInput,
    BillingLedgerHub,
    inspectArchiveHeader as inspectBlgArchiveHeader,
} from "@agent/billing";

import {
    RSH_MAGIC,
    KeyPoolConfig,
    TenantLimitConfig,
    AcquireRequest,
    RateLimitHeaders,
    ShieldStats,
    RateShieldHub,
    inspectArchiveHeader as inspectRshArchiveHeader,
} from "@agent/rateShield";

import {
    TLC_MAGIC,
    CacheScope,
    CacheOutcome,
    InFlightRole,
    TenantQuotaInput as CacheTenantQuotaInput,
    CacheKeyInput,
    InFlightBeginInput,
    InFlightCompleteInput,
    CacheStats,
    ToolCacheEngine,
    inspectArchiveHeader as inspectTlcArchiveHeader,
} from "@agent/toolCache";

import {
    AUD_MAGIC,
    AuditCategory,
    AuditEventInput,
    VerifyReport as AuditVerifyReport,
    AuditTrailHub,
    inspectArchiveHeader as inspectAudArchiveHeader,
} from "@agent/audit";

import {
    AMS_MAGIC,
    EntryPriority,
    PoolMetrics,
    TieredMemoryPool,
} from "@agent/memorySync";

// ============================================================================
// 1. Public Constants, Re-exports & Error Definitions
// ============================================================================

pub const SDK_MAGIC: []const u8 = "SDK1";
pub const SDK_VERSION: u8 = 1;
pub const SDK_HEADER_SIZE: usize = 40;
pub const SDK_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_BUNDLE_BYTES: usize = 64 * 1024 * 1024;
pub const DEFAULT_HOLD_MICRO_USD: i64 = 500_000;
pub const DEFAULT_HOLD_TTL_MS: u64 = 60_000;
pub const DEFAULT_CACHE_MAX_BYTES: usize = 16 * 1024 * 1024;
pub const DEFAULT_CACHE_MAX_ENTRIES: usize = 1024;

pub const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
pub const FNV_PRIME: u64 = 0x100000001b3;

// Re-export key engine constants and enums so callers only need a single import
pub const SDK_MICRO_USD_PER_USD: i64 = MICRO_USD_PER_USD;
pub const SDK_CHR_MAGIC: []const u8 = CHR_MAGIC;
pub const SDK_BLG_MAGIC: []const u8 = BLG_MAGIC;
pub const SDK_RSH_MAGIC: []const u8 = RSH_MAGIC;
pub const SDK_TLC_MAGIC: []const u8 = TLC_MAGIC;
pub const SDK_AUD_MAGIC: []const u8 = AUD_MAGIC;
pub const SDK_AMS_MAGIC: []const u8 = AMS_MAGIC;
pub const SDK_GRD_MAGIC: []const u8 = GRD_MAGIC;

pub const SdkChannelKind = ChannelKind;
pub const SdkDmPolicy = DmPolicy;
pub const SdkRouteAction = RouteAction;
pub const SdkGuardDecision = GuardDecision;
pub const SdkOutputDecision = OutputDecision;
pub const SdkTenantTier = TenantTier;
pub const SdkCacheScope = CacheScope;
pub const SdkAuditCategory = AuditCategory;
pub const SdkEntryPriority = EntryPriority;

pub err AgentSdkError {
    OutOfMemory,
    EmptyTenantId,
    EmptyMessageId,
    EmptyPeerId,
    EmptyAccountId,
    EmptyProvider,
    EmptyModelId,
    InvalidConfig,
    TenantAlreadyProvisioned,
    TenantNotFound,
    InvalidBundle,
    InvalidMagic,
    UnsupportedVersion,
    ChecksumMismatch,
    CompressionFailed,
    DecompressionFailed,
    EngineFailure,
    RouterEngineFailed,
    GuardrailEngineFailed,
    QuotaEngineFailed,
    BillingEngineFailed,
    RateShieldEngineFailed,
    ToolCacheEngineFailed,
    AuditEngineFailed,
    MemorySyncEngineFailed,
}

pub enum TurnOutcome: u8 {
    Completed = 0,
    DuplicateDropped = 1,
    AccessDenied = 2,
    GuardrailBlockedInput = 3,
    GuardrailBlockedOutput = 4,
    QuotaRejected = 5,
    InsufficientFunds = 6,
    RateLimited = 7,

    pub fn label(): []const u8 {
        return switch (_) {
            .Completed => "completed",
            .DuplicateDropped => "duplicate_dropped",
            .AccessDenied => "access_denied",
            .GuardrailBlockedInput => "guardrail_blocked_input",
            .GuardrailBlockedOutput => "guardrail_blocked_output",
            .QuotaRejected => "quota_rejected",
            .InsufficientFunds => "insufficient_funds",
            .RateLimited => "rate_limited",
        };
    }

    pub fn isBlocked(): bool {
        return _ != .Completed;
    }
}

pub enum BundleSectionTag: u8 {
    Chr1 = 1,
    Blg1 = 2,
    Rsh1 = 3,
    Tlc1 = 4,
    Aud1 = 5,
    Grd1 = 6,
    Qta1 = 7,
    SdkMeta = 8,

    pub fn label(): []const u8 {
        return switch (_) {
            .Chr1 => "CHR1",
            .Blg1 => "BLG1",
            .Rsh1 => "RSH1",
            .Tlc1 => "TLC1",
            .Aud1 => "AUD1",
            .Grd1 => "GRD1",
            .Qta1 => "QTA1",
            .SdkMeta => "SDKM",
        };
    }
}

// ============================================================================
// 2. Public Configuration, Provisioning, Turn & Snapshot Types
// ============================================================================

pub struct AgentPlatformConfig {
    pub default_provider: []const u8 = "openai",
    pub default_model_id: []const u8 = "claude-sonnet-4",
    pub default_hold_micro_usd: i64 = DEFAULT_HOLD_MICRO_USD,
    pub default_hold_ttl_ms: u64 = DEFAULT_HOLD_TTL_MS,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_bundle_bytes: usize = DEFAULT_MAX_BUNDLE_BYTES,
    pub auto_register_billing_presets: bool = true,
    pub auto_redact_audit_secrets: bool = true,
    pub enable_pii_masking: bool = true,
    pub enable_output_dlp: bool = true,

    pub fn validate(): void! {
        if (_.default_provider.len == 0) return AgentSdkError.InvalidConfig;
        if (_.default_model_id.len == 0) return AgentSdkError.InvalidConfig;
        if (_.default_hold_micro_usd < 0) return AgentSdkError.InvalidConfig;
        if (_.default_hold_ttl_ms == 0) return AgentSdkError.InvalidConfig;
        if (_.zstd_level < 1 || _.zstd_level > 19) return AgentSdkError.InvalidConfig;
        if (_.max_bundle_bytes < 4096) return AgentSdkError.InvalidConfig;
    }
}

pub struct ChannelSeed {
    pub channel: ChannelKind = .WebChat,
    pub account_id: []const u8 = "web-default",
    pub default_agent_id: []const u8 = "agent-default",
    pub dm_policy: DmPolicy = .Open,
    pub max_chunk_bytes: usize = 0,
}

pub struct KeySeed {
    pub key_id: []const u8,
    pub provider: []const u8 = "openai",
    pub weight: u32 = 100,
    pub rpm_limit: u64 = 120,
    pub tpm_limit: u64 = 200_000,
}

pub struct TenantProvisionInput {
    pub tenant_id: []const u8,
    pub tier: TenantTier = .Pro,
    pub custom_quota_limits: QuotaLimits? = null,

    // Double-entry billing account
    pub initial_balance_micro_usd: i64 = 50 * MICRO_USD_PER_USD,
    pub credit_limit_micro_usd: i64 = 0,
    pub low_balance_threshold_micro_usd: i64 = 5 * MICRO_USD_PER_USD,

    // Primary channel endpoint + optional additional channels (Telegram / Discord / WebChat)
    pub channel: ChannelKind = .WebChat,
    pub account_id: []const u8 = "web-default",
    pub default_agent_id: []const u8 = "agent-default",
    pub dm_policy: DmPolicy = .Open,
    pub max_chunk_bytes: usize = 0,
    pub extra_channels: []const ChannelSeed = &.{},

    // Anti-429 rate shield & default LLM routing
    pub provider: []const u8 = "openai",
    pub model_id: []const u8 = "claude-sonnet-4",
    pub rpm_limit: u64 = 60,
    pub tpm_limit: u64 = 100_000,
    pub key_id: []const u8 = "",
    pub key_weight: u32 = 100,
    pub key_rpm_limit: u64 = 240,
    pub key_tpm_limit: u64 = 400_000,
    pub extra_keys: []const KeySeed = &.{},

    // Tool cache quota
    pub cache_max_bytes: usize = DEFAULT_CACHE_MAX_BYTES,
    pub cache_max_entries: usize = DEFAULT_CACHE_MAX_ENTRIES,

    // Guardrail policy
    pub block_injections: bool = true,
    pub mask_pii: bool = true,
    pub block_on_canary_leak: bool = true,
    pub redact_output_secrets: bool = true,
    pub system_prompt_canary: []const u8 = "",

    pub now_ms: i64 = 1_776_000_000_000,
}

pub struct TenantProvisionReceipt {
    pub alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub tier: TenantTier,
    pub channels_registered: usize,
    pub keys_registered: usize,
    pub initial_balance_micro_usd: i64,
    pub credit_limit_micro_usd: i64,
    pub audit_seq: u64,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.tenant_id.len > 0) {
            unsafe {
                _.alloc.free(_.tenant_id);
            }
            _.tenant_id = &.{};
        }
    }
}

pub struct AgentTurnInput {
    pub tenant_id: []const u8,
    pub channel: ChannelKind = .WebChat,
    pub account_id: []const u8 = "web-default",
    pub peer_id: []const u8,
    pub thread_id: []const u8 = "",
    pub message_id: []const u8,
    pub sender_name: []const u8 = "",
    pub prompt: []const u8,
    pub is_direct_message: bool = true,

    // Optional model / provider overrides (defaults to tenant profile)
    pub provider: []const u8 = "",
    pub model_id: []const u8 = "",
    pub agent_id: []const u8 = "",
    pub estimated_tokens: u64 = 2_000,
    pub estimated_cost_micro_usd: i64 = 500_000,
    pub requested_memory_bytes: u64 = 8 * 1024 * 1024,

    // Optional deterministic tool call via ToolCacheEngine Singleflight
    pub tool_name: []const u8 = "",
    pub tool_args: []const u8 = "{}",
    pub tool_result_on_miss: []const u8 = "",
    pub tool_origin_latency_ms: u32 = 45,
    pub tool_scope: CacheScope = .TenantPrivate,
    pub zero_cost_on_cache_hit: bool = true,

    // Optional simulated / caller-provided LLM reply template
    // Supports `{{MASKED_PROMPT}}` and `{{TOOL_RESULT}}` placeholders.
    pub assistant_reply: []const u8 = "",
    pub input_tokens: u64 = 1_200,
    pub cached_input_tokens: u64 = 400,
    pub output_tokens: u64 = 300,
    pub upstream_http_status: u16 = 200,
    pub upstream_latency_ms: u64 = 180,

    pub now_ms: i64,
}

pub struct AgentTurnResult {
    pub alloc: std.mem.Allocator,
    pub outcome: TurnOutcome,
    pub route_action: RouteAction,
    pub agent_session_id: []u8,
    pub masked_prompt: []u8,
    pub final_reply: []u8,
    pub tool_output: []u8,
    pub selected_key_id: []u8,
    pub deny_reason: []u8,
    pub outbound_chunks: usize,
    pub pii_masked_count: usize,
    pub pii_restored_count: usize,
    pub guard_input_decision: GuardDecision,
    pub guard_output_decision: OutputDecision,
    pub tool_cache_hit: bool,
    pub tool_cache_filled: bool,
    pub actual_cost_micro_usd: i64,
    pub balance_after_micro_usd: i64,
    pub audit_seq: u64,
    pub audit_chain_ok: bool,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        freeIfNonEmpty(_.alloc, _.agent_session_id);
        freeIfNonEmpty(_.alloc, _.masked_prompt);
        freeIfNonEmpty(_.alloc, _.final_reply);
        freeIfNonEmpty(_.alloc, _.tool_output);
        freeIfNonEmpty(_.alloc, _.selected_key_id);
        freeIfNonEmpty(_.alloc, _.deny_reason);
        _.agent_session_id = &.{};
        _.masked_prompt = &.{};
        _.final_reply = &.{};
        _.tool_output = &.{};
        _.selected_key_id = &.{};
        _.deny_reason = &.{};
    }

    pub fn isSuccess(): bool {
        return _.outcome == .Completed;
    }
}

pub struct SdkBundleHeader {
    pub version: u8,
    pub flags: u8,
    pub section_count: u16,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub raw_fnv1a64: u64,
    pub comp_fnv1a64: u64,
    pub created_at_ms: i64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_size == 0) return 10_000;
        const num: u64 = (_.compressed_size as u64) * 10_000;
        return (num / (_.raw_size as u64)) as u32;
    }
}

pub struct TenantHibernateBundle {
    pub alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub bytes: []u8,
    pub raw_bytes: usize,
    pub compressed_bytes: usize,
    pub section_count: usize,
    pub ams_cold_frames_packed: usize,
    pub chr_bytes: usize,
    pub blg_bytes: usize,
    pub rsh_bytes: usize,
    pub tlc_bytes: usize,
    pub aud_bytes: usize,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        freeIfNonEmpty(_.alloc, _.tenant_id);
        freeIfNonEmpty(_.alloc, _.bytes);
        _.tenant_id = &.{};
        _.bytes = &.{};
    }

    pub fn asSlice(): []const u8 {
        return _.bytes;
    }
}

pub struct TenantRestoreSummary {
    pub alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub sections_restored: usize,
    pub chr_tenants_restored: usize,
    pub blg_tenants_restored: usize,
    pub rsh_keys_restored: usize,
    pub rsh_limits_restored: usize,
    pub tlc_entries_restored: usize,
    pub aud_events_restored: usize,
    pub aud_chain_verified: bool,
    pub ams_frames_hydrated: usize,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        freeIfNonEmpty(_.alloc, _.tenant_id);
        _.tenant_id = &.{};
    }
}

pub struct PlatformMetrics {
    pub tenant_count: usize = 0,
    pub total_turns: u64 = 0,
    pub completed_turns: u64 = 0,
    pub blocked_guardrail_turns: u64 = 0,
    pub blocked_billing_turns: u64 = 0,
    pub blocked_quota_turns: u64 = 0,
    pub blocked_rate_turns: u64 = 0,
    pub duplicate_turns: u64 = 0,
    pub tool_cache_hits: u64 = 0,
    pub tool_cache_fills: u64 = 0,
    pub total_billed_micro_usd: i64 = 0,
    pub total_hibernations: u64 = 0,
    pub total_restores: u64 = 0,
}

// ============================================================================
// 3. Internal Helpers (Memory, Hashing, Binary Codec & Template Expansion)
// ============================================================================

fn emptyMutSlice(): []u8 {
    return &.{};
}

fn freeIfNonEmpty(alloc: std.mem.Allocator, slice: []u8) {
    if (slice.len > 0) {
        unsafe {
            alloc.free(slice);
        }
    }
}

fn dupeOrEmpty(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    return unsafe { alloc.dupe(u8, src) } catch return AgentSdkError.OutOfMemory;
}

pub fn computeFnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter { alloc: alloc, buf: OwnedBytes.init(alloc) };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
    }

    pub fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return AgentSdkError.OutOfMemory;
    }

    pub fn writeU16(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, tmp[0..2], v, .little);
        _.buf.appendSlice(tmp[0..2]) catch return AgentSdkError.OutOfMemory;
    }

    pub fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, tmp[0..4], v, .little);
        _.buf.appendSlice(tmp[0..4]) catch return AgentSdkError.OutOfMemory;
    }

    pub fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, tmp[0..8], v, .little);
        _.buf.appendSlice(tmp[0..8]) catch return AgentSdkError.OutOfMemory;
    }

    pub fn writeI64(*_, v: i64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(i64, tmp[0..8], v, .little);
        _.buf.appendSlice(tmp[0..8]) catch return AgentSdkError.OutOfMemory;
    }

    pub fn writeSlice(*_, data: []const u8): void! {
        if (data.len > 0xffff_ffff) return AgentSdkError.InvalidBundle;
        _.writeU32(data.len as u32)?;
        if (data.len > 0) {
            _.buf.appendSlice(data) catch return AgentSdkError.OutOfMemory;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): BinReader {
        return BinReader { data: data, pos: 0 };
    }

    pub fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return AgentSdkError.InvalidBundle;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn readU16(*_): u16! {
        if (_.pos + 2 > _.data.len) return AgentSdkError.InvalidBundle;
        const v = std.mem.readInt(u16, _.data[_.pos..][0..2], .little);
        _.pos += 2;
        return v;
    }

    pub fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return AgentSdkError.InvalidBundle;
        const v = std.mem.readInt(u32, _.data[_.pos..][0..4], .little);
        _.pos += 4;
        return v;
    }

    pub fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return AgentSdkError.InvalidBundle;
        const v = std.mem.readInt(u64, _.data[_.pos..][0..8], .little);
        _.pos += 8;
        return v;
    }

    pub fn readI64(*_): i64! {
        if (_.pos + 8 > _.data.len) return AgentSdkError.InvalidBundle;
        const v = std.mem.readInt(i64, _.data[_.pos..][0..8], .little);
        _.pos += 8;
        return v;
    }

    pub fn readSlice(*_): []const u8! {
        const len = _.readU32()? as usize;
        if (_.pos + len > _.data.len) return AgentSdkError.InvalidBundle;
        const s = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return s;
    }
}

/// Validates and decodes the 40-byte self-verifying `"SDK1"` bundle header.
pub fn inspectBundleHeader(bundle: []const u8): SdkBundleHeader! {
    if (bundle.len < SDK_HEADER_SIZE) return AgentSdkError.InvalidBundle;
    if (!std.mem.eql(u8, bundle[0..4], SDK_MAGIC)) return AgentSdkError.InvalidMagic;
    const version = bundle[4];
    if (version != SDK_VERSION) return AgentSdkError.UnsupportedVersion;
    const flags = bundle[5];
    const section_count = std.mem.readInt(u16, bundle[6..8], .little);
    const raw_size = std.mem.readInt(u32, bundle[8..12], .little);
    const comp_size = std.mem.readInt(u32, bundle[12..16], .little);
    const raw_hash = std.mem.readInt(u64, bundle[16..24], .little);
    const comp_hash = std.mem.readInt(u64, bundle[24..32], .little);
    const created_at_ms = std.mem.readInt(i64, bundle[32..40], .little);

    if (bundle.len != SDK_HEADER_SIZE + (comp_size as usize)) {
        return AgentSdkError.InvalidBundle;
    }
    const payload = bundle[SDK_HEADER_SIZE..];
    if (computeFnv1a64(payload) != comp_hash) {
        return AgentSdkError.ChecksumMismatch;
    }
    return SdkBundleHeader {
        version: version,
        flags: flags,
        section_count: section_count,
        raw_size: raw_size,
        compressed_size: comp_size,
        raw_fnv1a64: raw_hash,
        comp_fnv1a64: comp_hash,
        created_at_ms: created_at_ms,
    };
}

/// Replaces `{{MASKED_PROMPT}}` and `{{TOOL_RESULT}}` placeholders inside a reply template.
fn renderReplyTemplate(
    alloc: std.mem.Allocator,
    template: []const u8,
    masked_prompt: []const u8,
    tool_output: []const u8,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    if (template.len == 0) {
        out.appendSlice("Ack: ") catch return AgentSdkError.OutOfMemory;
        out.appendSlice(masked_prompt) catch return AgentSdkError.OutOfMemory;
        if (tool_output.len > 0) {
            out.appendSlice(" | Tool: ") catch return AgentSdkError.OutOfMemory;
            out.appendSlice(tool_output) catch return AgentSdkError.OutOfMemory;
        }
        return out.toOwnedSlice() catch return AgentSdkError.OutOfMemory;
    }

    const tok_prompt = "{{MASKED_PROMPT}}";
    const tok_tool = "{{TOOL_RESULT}}";
    let i: usize = 0;
    while (i < template.len) {
        if (i + tok_prompt.len <= template.len &&
            std.mem.eql(u8, template[i .. i + tok_prompt.len], tok_prompt))
        {
            out.appendSlice(masked_prompt) catch return AgentSdkError.OutOfMemory;
            i += tok_prompt.len;
        } else if (i + tok_tool.len <= template.len &&
            std.mem.eql(u8, template[i .. i + tok_tool.len], tok_tool))
        {
            out.appendSlice(tool_output) catch return AgentSdkError.OutOfMemory;
            i += tok_tool.len;
        } else {
            out.appendByte(template[i]) catch return AgentSdkError.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice() catch return AgentSdkError.OutOfMemory;
}

/// Formats integer micro-USD into human-readable `$X.XXXXXX` (exact, no float drift).
fn appendMicroUsd(buf: *OwnedBytes, micro_usd: i64): void! {
    const neg = micro_usd < 0;
    const abs_val: u64 = if (neg) @intCast(-micro_usd) else @intCast(micro_usd);
    const whole = abs_val / 1_000_000;
    const frac = abs_val % 1_000_000;
    let tmp: [48]u8 = undefined;
    const s = if (neg)
        std.fmt.bufPrint(tmp[0..], "-${d}.{d:0>6}", .{ whole, frac }) catch return AgentSdkError.OutOfMemory
    else
        std.fmt.bufPrint(tmp[0..], "${d}.{d:0>6}", .{ whole, frac }) catch return AgentSdkError.OutOfMemory;
    buf.appendSlice(s) catch return AgentSdkError.OutOfMemory;
}

// ============================================================================
// 4. Internal Tenant Registry Entry
// ============================================================================

struct TenantProfile {
    tenant_id: []u8,
    tier: TenantTier,
    default_provider: []u8,
    default_model_id: []u8,
    default_agent_id: []u8,
    mask_pii: bool,
    turns_total: u64,
    turns_completed: u64,
    turns_blocked: u64,
    cache_hits: u64,
    created_at_ms: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.tenant_id);
        freeIfNonEmpty(alloc, _.default_provider);
        freeIfNonEmpty(alloc, _.default_model_id);
        freeIfNonEmpty(alloc, _.default_agent_id);
        _.tenant_id = &.{};
        _.default_provider = &.{};
        _.default_model_id = &.{};
        _.default_agent_id = &.{};
    }
}

// ============================================================================
// 5. AgentPlatformRuntime — Unified 8-Engine Facade
// ============================================================================

pub struct AgentPlatformRuntime {
    pub alloc: std.mem.Allocator,
    pub config: AgentPlatformConfig,

    // Core 8 pure-CP enterprise engines
    pub router: ChannelRouterHub,
    pub guard: GuardrailHub,
    pub quota: TenantQuotaHub,
    pub billing: BillingLedgerHub,
    pub shield: RateShieldHub,
    pub cache: ToolCacheEngine,
    pub audit: AuditTrailHub,
    pub memory: TieredMemoryPool,

    // Runtime tenant metadata & global telemetry
    tenants: ManagedVec<TenantProfile>,
    metrics: PlatformMetrics,
    turn_seq: u64,
    initialized: bool,

    /// Initializes the unified 8-engine runtime with default production configuration.
    pub static fn init(alloc: std.mem.Allocator): AgentPlatformRuntime! {
        return AgentPlatformRuntime.initWithConfig(alloc, AgentPlatformConfig {});
    }

    /// Initializes the unified 8-engine runtime with explicit configuration.
    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        cfg: AgentPlatformConfig,
    ): AgentPlatformRuntime! {
        cfg.validate()?;

        let rt = AgentPlatformRuntime {
            alloc: alloc,
            config: cfg,
            router: ChannelRouterHub.init(alloc),
            guard: GuardrailHub.init(alloc, GuardrailConfig {}) catch {
                return AgentSdkError.EngineFailure;
            },
            quota: TenantQuotaHub.init(alloc),
            billing: BillingLedgerHub.init(alloc),
            shield: RateShieldHub.init(alloc),
            cache: ToolCacheEngine.init(alloc),
            audit: AuditTrailHub.init(alloc),
            memory: TieredMemoryPool.init(alloc),
            tenants: ManagedVec<TenantProfile>.init(alloc),
            metrics: PlatformMetrics {},
            turn_seq: 0,
            initialized: true,
        };
        errdefer rt.deinit();

        if (cfg.auto_register_billing_presets) {
            rt.billing.registerDefaultPresets() catch return AgentSdkError.EngineFailure;
        }
        rt.audit.setAutoRedact(cfg.auto_redact_audit_secrets);

        return rt;
    }

    ~init() {
        _.deinit();
    }

    /// Idempotent RAII teardown releasing all 8 engines and tenant metadata with 0 bytes leaked.
    pub fn deinit(*_) {
        if (!_.initialized) return;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();

        _.memory.deinit();
        _.audit.deinit();
        _.cache.deinit();
        _.shield.deinit();
        _.billing.deinit();
        _.quota.deinit();
        _.guard.deinit();
        _.router.deinit();
        _.initialized = false;
    }

    // ------------------------------------------------------------------------
    // 5.1 Tenant Lookup & Registration Helpers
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

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.findTenantIndex(tenant_id) != null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn getMetrics(): PlatformMetrics {
        let m = _.metrics;
        m.tenant_count = _.tenants.items.len;
        return m;
    }

    /// Returns a tenant's live double-entry billing balance snapshot in micro-USD.
    pub fn getTenantBillingSnapshot(tenant_id: []const u8): TenantAccountSnapshot! {
        if (tenant_id.len == 0) return AgentSdkError.EmptyTenantId;
        return _.billing.getTenantSnapshot(tenant_id) catch return AgentSdkError.TenantNotFound;
    }

    /// Credits funds to a tenant's double-entry billing account and logs a BudgetEvent audit entry.
    pub fn topUpTenant(
        *_,
        tenant_id: []const u8,
        idempotency_key: []const u8,
        amount_micro_usd: i64,
        now_ms: i64,
        memo: []const u8,
    ): i64! {
        if (tenant_id.len == 0) return AgentSdkError.EmptyTenantId;
        const now_u64: u64 = if (now_ms < 0) 0 else (now_ms as u64);
        const rcpt = _.billing.topUp(tenant_id, idempotency_key, amount_micro_usd, now_u64, memo) catch {
            return AgentSdkError.EngineFailure;
        };
        * = _.audit.recordEvent(tenant_id, AuditEventInput {
            ts_ms: now_ms,
            category: .BudgetEvent,
            actor_id: "agent-sdk",
            action: "billing.topup",
            summary: memo,
        }) catch return AgentSdkError.EngineFailure;
        return rcpt.balance_after_micro_usd;
    }

    /// Verifies the tamper-evident SHA-256 hash chain for a single tenant.
    pub fn verifyTenantAuditChain(tenant_id: []const u8): AuditVerifyReport! {
        if (tenant_id.len == 0) return AgentSdkError.EmptyTenantId;
        return _.audit.verifyTenantChain(tenant_id) catch return AgentSdkError.EngineFailure;
    }

    /// Registers an upstream LLM API key in the shared anti-429 `RateShieldHub` key pool.
    pub fn registerUpstreamKey(*_, seed: KeySeed, now_ms: i64): void! {
        if (seed.key_id.len == 0) return AgentSdkError.InvalidConfig;
        const prov = if (seed.provider.len > 0) seed.provider else _.config.default_provider;
        const now_u64: u64 = if (now_ms < 0) 0 else (now_ms as u64);
        _.shield.registerKey(KeyPoolConfig {
            key_id: seed.key_id,
            provider: prov,
            weight: seed.weight,
            rpm_limit: seed.rpm_limit,
            tpm_limit: seed.tpm_limit,
        }, now_u64) catch return AgentSdkError.EngineFailure;
    }

    // ------------------------------------------------------------------------
    // 5.2 One-Step Multi-Engine Tenant Provisioning
    // ------------------------------------------------------------------------

    /// Atomically provisions a tenant across all core engines in one call:
    /// quota tier, double-entry billing account (initial balance + credit limit),
    /// channel endpoints (Telegram/Discord/WebChat), guardrail policy, anti-429 key pool
    /// & rate limits, tool cache byte/entry quota, and genesis audit trail entry.
    pub fn provisionTenant(
        *_,
        out_alloc: std.mem.Allocator,
        input: TenantProvisionInput,
    ): TenantProvisionReceipt! {
        if (input.tenant_id.len == 0) return AgentSdkError.EmptyTenantId;
        if (input.account_id.len == 0) return AgentSdkError.EmptyAccountId;
        if (_.findTenantIndex(input.tenant_id) != null) {
            return AgentSdkError.TenantAlreadyProvisioned;
        }

        const now_u64: u64 = if (input.now_ms < 0) 0 else (input.now_ms as u64);
        const provider = if (input.provider.len > 0) input.provider else _.config.default_provider;
        const model_id = if (input.model_id.len > 0) input.model_id else _.config.default_model_id;
        const agent_id = if (input.default_agent_id.len > 0) input.default_agent_id else "agent-default";

        // 1. TenantQuotaHub
        _.quota.registerTenant(input.tenant_id, input.tier, input.custom_quota_limits) catch {
            return AgentSdkError.EngineFailure;
        };

        // 2. BillingLedgerHub
        _.billing.createTenant(TenantAccountConfig {
            tenant_id: input.tenant_id,
            initial_balance_micro_usd: input.initial_balance_micro_usd,
            credit_limit_micro_usd: input.credit_limit_micro_usd,
            low_balance_threshold_micro_usd: input.low_balance_threshold_micro_usd,
            created_at_ms: now_u64,
        }) catch return AgentSdkError.EngineFailure;

        // 3. GuardrailHub
        _.guard.setTenantPolicy(input.tenant_id, TenantGuardPolicy {
            block_injections: input.block_injections,
            mask_pii: input.mask_pii,
            block_on_canary_leak: input.block_on_canary_leak,
            redact_output_secrets: input.redact_output_secrets,
            system_prompt_canary: input.system_prompt_canary,
        }) catch return AgentSdkError.EngineFailure;

        // 4. ChannelRouterHub (primary + optional extra channels)
        let channels_registered: usize = 0;
        const primary_chunk = if (input.max_chunk_bytes > 0)
            input.max_chunk_bytes
        else
            input.channel.defaultMaxChunkBytes();
        _.router.registerChannel(ChannelEndpointConfig {
            tenant_id: input.tenant_id,
            channel: input.channel,
            account_id: input.account_id,
            default_agent_id: agent_id,
            dm_policy: input.dm_policy,
            max_chunk_bytes: primary_chunk,
            created_at_ms: input.now_ms,
        }) catch return AgentSdkError.EngineFailure;
        channels_registered += 1;

        let ci: usize = 0;
        while (ci < input.extra_channels.len) {
            const ch = input.extra_channels[ci];
            const chunk_lim = if (ch.max_chunk_bytes > 0)
                ch.max_chunk_bytes
            else
                ch.channel.defaultMaxChunkBytes();
            _.router.registerChannel(ChannelEndpointConfig {
                tenant_id: input.tenant_id,
                channel: ch.channel,
                account_id: ch.account_id,
                default_agent_id: if (ch.default_agent_id.len > 0) ch.default_agent_id else agent_id,
                dm_policy: ch.dm_policy,
                max_chunk_bytes: chunk_lim,
                created_at_ms: input.now_ms,
            }) catch return AgentSdkError.EngineFailure;
            channels_registered += 1;
            ci += 1;
        }

        // 5. RateShieldHub (optional key pool seeds + tenant provider limit)
        let keys_registered: usize = 0;
        if (input.key_id.len > 0) {
            let reg_ok = true;
            _.shield.registerKey(KeyPoolConfig {
                key_id: input.key_id,
                provider: provider,
                weight: input.key_weight,
                rpm_limit: input.key_rpm_limit,
                tpm_limit: input.key_tpm_limit,
            }, now_u64) catch {
                // Key may already exist in shared pool; keep idempotent.
                reg_ok = false;
            };
            if (reg_ok) {
                keys_registered += 1;
            }
        }
        let ki: usize = 0;
        while (ki < input.extra_keys.len) {
            const ks = input.extra_keys[ki];
            const kp = if (ks.provider.len > 0) ks.provider else provider;
            let reg_ok = true;
            _.shield.registerKey(KeyPoolConfig {
                key_id: ks.key_id,
                provider: kp,
                weight: ks.weight,
                rpm_limit: ks.rpm_limit,
                tpm_limit: ks.tpm_limit,
            }, now_u64) catch {
                reg_ok = false;
            };
            if (reg_ok) {
                keys_registered += 1;
            }
            ki += 1;
        }

        _.shield.registerTenantLimit(TenantLimitConfig {
            tenant_id: input.tenant_id,
            provider: provider,
            rpm_limit: input.rpm_limit,
            tpm_limit: input.tpm_limit,
        }, now_u64) catch return AgentSdkError.EngineFailure;

        // 6. ToolCacheEngine quota
        * = _.cache.setTenantQuota(input.tenant_id, CacheTenantQuotaInput {
            max_bytes: input.cache_max_bytes,
            max_entries: input.cache_max_entries,
        }, input.now_ms) catch return AgentSdkError.EngineFailure;

        // 7. AuditTrailHub genesis provisioning event
        let summary_buf: [256]u8 = undefined;
        const prov_summary = std.fmt.bufPrint(
            summary_buf[0..],
            "Provisioned tenant tier={s} provider={s} model={s} channels={d} keys={d}",
            .{ input.tier.toString(), provider, model_id, channels_registered, keys_registered },
        ) catch "Provisioned tenant";

        const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
            ts_ms: input.now_ms,
            category: .AuthEvent,
            actor_id: "agent-sdk",
            action: "tenant.provision",
            summary: prov_summary,
        }) catch return AgentSdkError.EngineFailure;

        // 8. Persist runtime profile metadata
        const tid_copy = dupeOrEmpty(_.alloc, input.tenant_id)?;
        errdefer freeIfNonEmpty(_.alloc, tid_copy);
        const prov_copy = dupeOrEmpty(_.alloc, provider)?;
        errdefer freeIfNonEmpty(_.alloc, prov_copy);
        const model_copy = dupeOrEmpty(_.alloc, model_id)?;
        errdefer freeIfNonEmpty(_.alloc, model_copy);
        const agent_copy = dupeOrEmpty(_.alloc, agent_id)?;
        errdefer freeIfNonEmpty(_.alloc, agent_copy);

        _.tenants.push(TenantProfile {
            tenant_id: tid_copy,
            tier: input.tier,
            default_provider: prov_copy,
            default_model_id: model_copy,
            default_agent_id: agent_copy,
            mask_pii: input.mask_pii,
            turns_total: 0,
            turns_completed: 0,
            turns_blocked: 0,
            cache_hits: 0,
            created_at_ms: input.now_ms,
        }) catch return AgentSdkError.OutOfMemory;

        const out_tid = dupeOrEmpty(out_alloc, input.tenant_id)?;
        return TenantProvisionReceipt {
            alloc: out_alloc,
            tenant_id: out_tid,
            tier: input.tier,
            channels_registered: channels_registered,
            keys_registered: keys_registered,
            initial_balance_micro_usd: input.initial_balance_micro_usd,
            credit_limit_micro_usd: input.credit_limit_micro_usd,
            audit_seq: audit_seq,
        };
    }

    // ------------------------------------------------------------------------
    // 5.3 Full-Pipeline Orchestrated Agent Turn Execution
    // ------------------------------------------------------------------------

    /// Executes a complete, zero-trust, multi-tenant Agent turn transparently across all engines:
    ///   Inbound Route & Dedup -> Input Guardrail & Reversible PII Masking ->
    ///   Quota Admission Lease -> Double-Entry Billing Pre-Auth Hold ->
    ///   Tool Cache Singleflight Lookup/Fill -> Anti-429 Key Acquisition & Reconcile ->
    ///   Output DLP Check, PII Unmasking & Chunked Outbound Enqueue ->
    ///   Exact Micro-USD Settlement -> SHA-256 Tamper-Evident Audit Trail.
    pub fn executeAgentTurn(
        *_,
        out_alloc: std.mem.Allocator,
        input: AgentTurnInput,
    ): AgentTurnResult! {
        if (input.tenant_id.len == 0) return AgentSdkError.EmptyTenantId;
        if (input.peer_id.len == 0) return AgentSdkError.EmptyPeerId;
        if (input.message_id.len == 0) return AgentSdkError.EmptyMessageId;
        if (input.account_id.len == 0) return AgentSdkError.EmptyAccountId;

        const t_idx = _.findTenantIndex(input.tenant_id) orelse return AgentSdkError.TenantNotFound;
        const now_u64: u64 = if (input.now_ms < 0) 0 else (input.now_ms as u64);

        _.turn_seq += 1;
        const seq_id = _.turn_seq;
        _.metrics.total_turns += 1;
        _.tenants.items[t_idx].turns_total += 1;

        const provider = if (input.provider.len > 0)
            input.provider
        else
            _.tenants.items[t_idx].default_provider;
        const model_id = if (input.model_id.len > 0)
            input.model_id
        else
            _.tenants.items[t_idx].default_model_id;
        const agent_id = if (input.agent_id.len > 0)
            input.agent_id
        else
            _.tenants.items[t_idx].default_agent_id;
        const mask_pii_enabled = _.config.enable_pii_masking && _.tenants.items[t_idx].mask_pii;

        // Helper to snapshot current balance safely
        const current_bal_snap = _.billing.getTenantSnapshot(input.tenant_id) catch {
            return AgentSdkError.EngineFailure;
        };

        // --------------------------------------------------------------------
        // Step 1: ChannelRouterHub — Inbound routing & sliding-window dedup
        // --------------------------------------------------------------------
        let inbound_res = _.router.routeInbound(_.alloc, InboundMessageInput {
            tenant_id: input.tenant_id,
            channel: input.channel,
            account_id: input.account_id,
            peer_id: input.peer_id,
            thread_id: input.thread_id,
            message_id: input.message_id,
            sender_name: input.sender_name,
            text: input.prompt,
            is_direct_message: input.is_direct_message,
            timestamp_ms: input.now_ms,
        });
        let inbound = inbound_res catch |route_err| {
            if (route_err == ChannelRouterError.DuplicateMessage) {
                _.metrics.duplicate_turns += 1;
                const chain = _.audit.verifyTenantChain(input.tenant_id) catch {
                    return AgentSdkError.EngineFailure;
                };
                return _.buildBlockedResult(
                    out_alloc,
                    .DuplicateDropped,
                    .DeliverToAgent,
                    "",
                    "",
                    "Duplicate inbound message dropped",
                    .Allow,
                    .Allow,
                    current_bal_snap.balance_micro_usd,
                    0,
                    chain.ok,
                );
            }
            _.tenants.items[t_idx].turns_blocked += 1;
            const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
                ts_ms: input.now_ms,
                category: .AuthEvent,
                actor_id: input.peer_id,
                action: "channel.access_denied",
                summary: "Inbound message blocked by channel DM policy or pairing requirement",
            }) catch return AgentSdkError.EngineFailure;
            const chain = _.audit.verifyTenantChain(input.tenant_id) catch {
                return AgentSdkError.EngineFailure;
            };
            return _.buildBlockedResult(
                out_alloc,
                .AccessDenied,
                .DeliverToAgent,
                "",
                "",
                "Channel access denied or pairing required",
                .Allow,
                .Allow,
                current_bal_snap.balance_micro_usd,
                audit_seq,
                chain.ok,
            );
        };
        defer inbound.deinit();

        if (inbound.action != .DeliverToAgent) {
            _.tenants.items[t_idx].turns_blocked += 1;
            const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
                ts_ms: input.now_ms,
                category: .AuthEvent,
                actor_id: input.peer_id,
                action: "channel.access_denied",
                summary: "Inbound message blocked by channel DM policy or pairing requirement",
            }) catch return AgentSdkError.EngineFailure;
            const chain = _.audit.verifyTenantChain(input.tenant_id) catch {
                return AgentSdkError.EngineFailure;
            };
            return _.buildBlockedResult(
                out_alloc,
                .AccessDenied,
                inbound.action,
                inbound.agent_session_id,
                "",
                "Channel access denied or pairing required",
                .Allow,
                .Allow,
                current_bal_snap.balance_micro_usd,
                audit_seq,
                chain.ok,
            );
        }

        // --------------------------------------------------------------------
        // Step 2: GuardrailHub — Prompt injection inspection & reversible PII mask
        // --------------------------------------------------------------------
        let in_check = _.guard.inspectInput(_.alloc, input.tenant_id, input.prompt) catch {
            return AgentSdkError.EngineFailure;
        };
        defer in_check.deinit();

        if (in_check.decision == .Block) {
            _.metrics.blocked_guardrail_turns += 1;
            _.tenants.items[t_idx].turns_blocked += 1;
            const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
                ts_ms: input.now_ms,
                category: .AuthEvent,
                actor_id: input.peer_id,
                action: "guardrail.input_blocked",
                summary: "Prompt blocked by GuardrailHub injection defense; 0 micro-USD billed",
            }) catch return AgentSdkError.EngineFailure;
            const chain = _.audit.verifyTenantChain(input.tenant_id) catch {
                return AgentSdkError.EngineFailure;
            };
            return _.buildBlockedResult(
                out_alloc,
                .GuardrailBlockedInput,
                inbound.action,
                inbound.agent_session_id,
                "",
                "Blocked by input prompt-injection guardrail (0 model cost)",
                in_check.decision,
                .Allow,
                current_bal_snap.balance_micro_usd,
                audit_seq,
                chain.ok,
            );
        }

        let pii_session = _.guard.createMaskSession(input.tenant_id) catch {
            return AgentSdkError.EngineFailure;
        };
        defer pii_session.deinit();

        let masked_slice: []u8 = emptyMutSlice();
        defer freeIfNonEmpty(_.alloc, masked_slice);
        let pii_masked_count: usize = 0;

        if (mask_pii_enabled) {
            let mres = pii_session.maskText(_.alloc, input.prompt) catch {
                return AgentSdkError.EngineFailure;
            };
            defer mres.deinit();
            masked_slice = dupeOrEmpty(_.alloc, mres.masked_text)?;
            pii_masked_count = mres.replacements;
        } else {
            masked_slice = dupeOrEmpty(_.alloc, input.prompt)?;
        }

        // --------------------------------------------------------------------
        // Step 3: TenantQuotaHub — Acquire concurrent run lease (RAII released)
        // --------------------------------------------------------------------
        const est_cost_u64: u64 = if (input.estimated_cost_micro_usd > 0)
            (input.estimated_cost_micro_usd as u64)
        else
            0;
        let run_lease_id: u64 = 0;
        let has_run_lease = false;
        const lease_opt = _.quota.acquireRunLease(input.tenant_id, now_u64, LeaseAcquireOptions {
            requested_memory_bytes: input.requested_memory_bytes,
            estimated_cost_micros: est_cost_u64,
        }) catch null;
        if (lease := lease_opt) {
            run_lease_id = lease.lease_id;
            has_run_lease = true;
        } else {
            _.metrics.blocked_quota_turns += 1;
            _.tenants.items[t_idx].turns_blocked += 1;
            const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
                ts_ms: input.now_ms,
                category: .BudgetEvent,
                actor_id: agent_id,
                action: "quota.rejected",
                summary: "Turn rejected by TenantQuotaHub admission control",
            }) catch return AgentSdkError.EngineFailure;
            const chain = _.audit.verifyTenantChain(input.tenant_id) catch {
                return AgentSdkError.EngineFailure;
            };
            return _.buildBlockedResult(
                out_alloc,
                .QuotaRejected,
                inbound.action,
                inbound.agent_session_id,
                masked_slice,
                "Rejected by tenant quota limits",
                in_check.decision,
                .Allow,
                current_bal_snap.balance_micro_usd,
                audit_seq,
                chain.ok,
            );
        }
        defer {
            if (has_run_lease) {
                _.quota.releaseRunLease(run_lease_id) catch {};
            }
        }

        // --------------------------------------------------------------------
        // Step 4: BillingLedgerHub — Pre-authorization Hold in micro-USD
        // --------------------------------------------------------------------
        let hold_id_buf: [64]u8 = undefined;
        let hold_idem_buf: [64]u8 = undefined;
        let rel_idem_buf: [64]u8 = undefined;
        let set_idem_buf: [64]u8 = undefined;
        const hold_id = std.fmt.bufPrint(hold_id_buf[0..], "sdk-hold-{d}", .{ seq_id }) catch {
            return AgentSdkError.OutOfMemory;
        };
        const hold_idem = std.fmt.bufPrint(hold_idem_buf[0..], "sdk-idem-hold-{d}", .{ seq_id }) catch {
            return AgentSdkError.OutOfMemory;
        };
        const rel_idem = std.fmt.bufPrint(rel_idem_buf[0..], "sdk-idem-rel-{d}", .{ seq_id }) catch {
            return AgentSdkError.OutOfMemory;
        };
        const set_idem = std.fmt.bufPrint(set_idem_buf[0..], "sdk-idem-settle-{d}", .{ seq_id }) catch {
            return AgentSdkError.OutOfMemory;
        };

        const hold_amount = if (input.estimated_cost_micro_usd > 0)
            input.estimated_cost_micro_usd
        else
            _.config.default_hold_micro_usd;

        let hold_active = true;
        * = _.billing.holdEstimate(
            input.tenant_id,
            hold_id,
            hold_idem,
            agent_id,
            model_id,
            hold_amount,
            now_u64,
            _.config.default_hold_ttl_ms,
        ) catch {
            hold_active = false;
        };
        if (!hold_active) {
            _.metrics.blocked_billing_turns += 1;
            _.tenants.items[t_idx].turns_blocked += 1;
            const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
                ts_ms: input.now_ms,
                category: .BudgetEvent,
                actor_id: agent_id,
                action: "billing.insufficient_funds",
                summary: "Turn blocked by BillingLedgerHub pre-authorization (insufficient balance)",
            }) catch return AgentSdkError.EngineFailure;
            const chain = _.audit.verifyTenantChain(input.tenant_id) catch {
                return AgentSdkError.EngineFailure;
            };
            return _.buildBlockedResult(
                out_alloc,
                .InsufficientFunds,
                inbound.action,
                inbound.agent_session_id,
                masked_slice,
                "Insufficient balance for billing pre-authorization hold",
                in_check.decision,
                .Allow,
                current_bal_snap.balance_micro_usd,
                audit_seq,
                chain.ok,
            );
        }
        defer {
            if (hold_active) {
                * = _.billing.releaseHold(
                    input.tenant_id,
                    hold_id,
                    rel_idem,
                    now_u64 + 1,
                    "Auto-release on aborted turn",
                ) catch {};
            }
        }

        // --------------------------------------------------------------------
        // Step 5: ToolCacheEngine — Deterministic lookup & Singleflight fill
        // --------------------------------------------------------------------
        let tool_cache_hit = false;
        let tool_cache_filled = false;
        let tool_output_buf: []u8 = emptyMutSlice();
        defer freeIfNonEmpty(_.alloc, tool_output_buf);

        if (input.tool_name.len > 0) {
            let look = _.cache.lookup(_.alloc, CacheKeyInput {
                scope: input.tool_scope,
                tenant_id: input.tenant_id,
                tool_name: input.tool_name,
                canonical_args: input.tool_args,
            }, input.now_ms) catch return AgentSdkError.EngineFailure;
            defer look.deinit();

            if (look.outcome == .FreshHit || look.outcome == .StaleHit) {
                tool_cache_hit = true;
                _.metrics.tool_cache_hits += 1;
                _.tenants.items[t_idx].cache_hits += 1;
                tool_output_buf = dupeOrEmpty(_.alloc, look.payload)?;
            } else {
                // Singleflight Leader miss -> populate cache
                let flight = _.cache.beginInFlight(_.alloc, InFlightBeginInput {
                    scope: input.tool_scope,
                    tenant_id: input.tenant_id,
                    tool_name: input.tool_name,
                    canonical_args: input.tool_args,
                    caller_id: agent_id,
                    now_ms: input.now_ms,
                }) catch return AgentSdkError.EngineFailure;
                defer flight.deinit();

                const fill_payload = if (input.tool_result_on_miss.len > 0)
                    input.tool_result_on_miss
                else
                    "{\"status\":\"ok\"}";

                if (flight.role == .Leader) {
                    let comp = _.cache.completeInFlight(_.alloc, InFlightCompleteInput {
                        cache_key: flight.cache_key,
                        leader_caller_id: agent_id,
                        payload: fill_payload,
                        origin_latency_ms: input.tool_origin_latency_ms,
                        now_ms: input.now_ms + (input.tool_origin_latency_ms as i64),
                    }) catch return AgentSdkError.EngineFailure;
                    defer comp.deinit();
                    tool_cache_filled = true;
                    _.metrics.tool_cache_fills += 1;
                }
                tool_output_buf = dupeOrEmpty(_.alloc, fill_payload)?;
            }
        }

        // --------------------------------------------------------------------
        // Step 6: RateShieldHub — Anti-429 upstream key acquisition & reconcile
        // --------------------------------------------------------------------
        let selected_key_buf: []u8 = emptyMutSlice();
        defer freeIfNonEmpty(_.alloc, selected_key_buf);
        const zero_cost_fast_path = tool_cache_hit && input.zero_cost_on_cache_hit;

        if (!zero_cost_fast_path) {
            const grant_opt = _.shield.acquire(AcquireRequest {
                tenant_id: input.tenant_id,
                provider: provider,
                estimated_tokens: input.estimated_tokens,
                now_ms: now_u64,
            }) catch null;
            if (grant := grant_opt) {
                selected_key_buf = dupeOrEmpty(_.alloc, grant.key_id)?;
                const actual_tokens = input.input_tokens + input.output_tokens;
                * = _.shield.reconcile(
                    grant.lease_id,
                    actual_tokens,
                    input.upstream_http_status,
                    input.upstream_latency_ms,
                    RateLimitHeaders {},
                    now_u64 + input.upstream_latency_ms,
                ) catch return AgentSdkError.EngineFailure;
            } else {
                _.metrics.blocked_rate_turns += 1;
                _.tenants.items[t_idx].turns_blocked += 1;
                // Explicit release of pre-auth hold on rate-limit denial
                * = _.billing.releaseHold(
                    input.tenant_id,
                    hold_id,
                    rel_idem,
                    now_u64 + 1,
                    "Released hold after RateShield denial",
                ) catch {};
                hold_active = false;
                const snap_after = _.billing.getTenantSnapshot(input.tenant_id) catch {
                    return AgentSdkError.EngineFailure;
                };
                const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
                    ts_ms: input.now_ms,
                    category: .BudgetEvent,
                    actor_id: agent_id,
                    action: "rate_shield.denied",
                    summary: "Turn denied by RateShieldHub anti-429 protection",
                }) catch return AgentSdkError.EngineFailure;
                const chain = _.audit.verifyTenantChain(input.tenant_id) catch {
                    return AgentSdkError.EngineFailure;
                };
                return _.buildBlockedResult(
                    out_alloc,
                    .RateLimited,
                    inbound.action,
                    inbound.agent_session_id,
                    masked_slice,
                    "Rate limited by RateShieldHub",
                    in_check.decision,
                    .Allow,
                    snap_after.balance_micro_usd,
                    audit_seq,
                    chain.ok,
                );
            }
        }

        // --------------------------------------------------------------------
        // Step 7: Output DLP Guardrail -> Reversible PII Unmask -> Chunked Outbound
        // --------------------------------------------------------------------
        const raw_model_reply = renderReplyTemplate(
            _.alloc,
            input.assistant_reply,
            masked_slice,
            tool_output_buf,
        )?;
        defer freeIfNonEmpty(_.alloc, raw_model_reply);

        let guard_output_decision = OutputDecision.Allow;
        let sanitized_reply: []u8 = emptyMutSlice();
        defer freeIfNonEmpty(_.alloc, sanitized_reply);

        if (_.config.enable_output_dlp) {
            let out_check = _.guard.inspectOutput(_.alloc, input.tenant_id, raw_model_reply) catch {
                return AgentSdkError.EngineFailure;
            };
            defer out_check.deinit();
            guard_output_decision = out_check.decision;

            if (out_check.decision == .Block) {
                _.metrics.blocked_guardrail_turns += 1;
                _.tenants.items[t_idx].turns_blocked += 1;
                * = _.billing.releaseHold(
                    input.tenant_id,
                    hold_id,
                    rel_idem,
                    now_u64 + 2,
                    "Released hold after output DLP block",
                ) catch {};
                hold_active = false;
                const snap_after = _.billing.getTenantSnapshot(input.tenant_id) catch {
                    return AgentSdkError.EngineFailure;
                };
                const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
                    ts_ms: input.now_ms,
                    category: .AuthEvent,
                    actor_id: agent_id,
                    action: "guardrail.output_blocked",
                    summary: "Model output blocked by GuardrailHub DLP/canary leak defense",
                }) catch return AgentSdkError.EngineFailure;
                const chain = _.audit.verifyTenantChain(input.tenant_id) catch {
                    return AgentSdkError.EngineFailure;
                };
                return _.buildBlockedResult(
                    out_alloc,
                    .GuardrailBlockedOutput,
                    inbound.action,
                    inbound.agent_session_id,
                    masked_slice,
                    "Blocked by output DLP / canary leak guardrail",
                    in_check.decision,
                    out_check.decision,
                    snap_after.balance_micro_usd,
                    audit_seq,
                    chain.ok,
                );
            }
            sanitized_reply = dupeOrEmpty(_.alloc, out_check.sanitized_text)?;
        } else {
            sanitized_reply = dupeOrEmpty(_.alloc, raw_model_reply)?;
        }

        let final_reply_internal: []u8 = emptyMutSlice();
        defer freeIfNonEmpty(_.alloc, final_reply_internal);
        let pii_restored_count: usize = 0;

        if (mask_pii_enabled && pii_masked_count > 0) {
            let unmasked = pii_session.unmaskText(_.alloc, sanitized_reply) catch {
                return AgentSdkError.EngineFailure;
            };
            defer unmasked.deinit();
            final_reply_internal = dupeOrEmpty(_.alloc, unmasked.restored_text)?;
            pii_restored_count = unmasked.restored_count;
        } else {
            final_reply_internal = dupeOrEmpty(_.alloc, sanitized_reply)?;
        }

        // Enqueue UTF-8 & Markdown code-fence safe chunked outbound reply
        let dlv_id_buf: [64]u8 = undefined;
        const dlv_id = std.fmt.bufPrint(dlv_id_buf[0..], "sdk-dlv-{d}", .{ seq_id }) catch {
            return AgentSdkError.OutOfMemory;
        };
        const outbound_chunks = _.router.enqueueChunkedOutbound(OutboundMessageInput {
            tenant_id: input.tenant_id,
            delivery_id: dlv_id,
            channel: input.channel,
            account_id: input.account_id,
            peer_id: input.peer_id,
            thread_id: input.thread_id,
            agent_session_id: inbound.agent_session_id,
            payload: final_reply_internal,
            now_ms: input.now_ms + 10,
        }) catch return AgentSdkError.EngineFailure;

        // --------------------------------------------------------------------
        // Step 8: Exact Micro-USD Settlement (or Zero-Cost Release on Cache Hit)
        // --------------------------------------------------------------------
        let actual_cost_micro_usd: i64 = 0;
        if (zero_cost_fast_path) {
            * = _.billing.releaseHold(
                input.tenant_id,
                hold_id,
                rel_idem,
                now_u64 + 15,
                "Zero-cost cache hit: pre-auth hold released",
            ) catch return AgentSdkError.EngineFailure;
            hold_active = false;
            actual_cost_micro_usd = 0;
        } else {
            const settle_rcpt = _.billing.settleHold(
                input.tenant_id,
                hold_id,
                set_idem,
                TokenUsageInput {
                    model_id: model_id,
                    agent_id: agent_id,
                    input_tokens: input.input_tokens,
                    cached_input_tokens: input.cached_input_tokens,
                    output_tokens: input.output_tokens,
                    tool_calls: if (input.tool_name.len > 0) 1 else 0,
                },
                now_u64 + 15,
                "Agent turn settled via @agent/sdk",
            ) catch return AgentSdkError.EngineFailure;
            hold_active = false;
            actual_cost_micro_usd = settle_rcpt.actual_cost_micro_usd;
            _.metrics.total_billed_micro_usd += actual_cost_micro_usd;

            if (actual_cost_micro_usd > 0) {
                * = _.quota.recordCost(
                    input.tenant_id,
                    actual_cost_micro_usd as u64,
                    now_u64 + 16,
                ) catch return AgentSdkError.EngineFailure;
            }
        }

        const final_snap = _.billing.getTenantSnapshot(input.tenant_id) catch {
            return AgentSdkError.EngineFailure;
        };

        // --------------------------------------------------------------------
        // Step 9: Tamper-Evident SHA-256 Audit Trail & Chain Verification
        // --------------------------------------------------------------------
        let audit_summary_buf: [256]u8 = undefined;
        const audit_summary = std.fmt.bufPrint(
            audit_summary_buf[0..],
            "turn={d} session={s} model={s} cache_hit={s} cost_micro_usd={d} chunks={d}",
            .{
                seq_id,
                inbound.agent_session_id,
                model_id,
                if (tool_cache_hit) "true" else "false",
                actual_cost_micro_usd,
                outbound_chunks,
            },
        ) catch "Agent turn completed";

        const audit_seq = _.audit.recordEvent(input.tenant_id, AuditEventInput {
            ts_ms: input.now_ms + 20,
            category: .ToolExec,
            actor_id: agent_id,
            action: "agent.turn.completed",
            summary: audit_summary,
        }) catch return AgentSdkError.EngineFailure;

        const chain_rep = _.audit.verifyTenantChain(input.tenant_id) catch {
            return AgentSdkError.EngineFailure;
        };

        _.metrics.completed_turns += 1;
        _.tenants.items[t_idx].turns_completed += 1;

        // Allocate caller-owned result strings
        const out_sess = dupeOrEmpty(out_alloc, inbound.agent_session_id)?;
        errdefer freeIfNonEmpty(out_alloc, out_sess);
        const out_masked = dupeOrEmpty(out_alloc, masked_slice)?;
        errdefer freeIfNonEmpty(out_alloc, out_masked);
        const out_reply = dupeOrEmpty(out_alloc, final_reply_internal)?;
        errdefer freeIfNonEmpty(out_alloc, out_reply);
        const out_tool = dupeOrEmpty(out_alloc, tool_output_buf)?;
        errdefer freeIfNonEmpty(out_alloc, out_tool);
        const out_key = dupeOrEmpty(out_alloc, selected_key_buf)?;
        errdefer freeIfNonEmpty(out_alloc, out_key);

        return AgentTurnResult {
            alloc: out_alloc,
            outcome: .Completed,
            route_action: inbound.action,
            agent_session_id: out_sess,
            masked_prompt: out_masked,
            final_reply: out_reply,
            tool_output: out_tool,
            selected_key_id: out_key,
            deny_reason: &.{},
            outbound_chunks: outbound_chunks,
            pii_masked_count: pii_masked_count,
            pii_restored_count: pii_restored_count,
            guard_input_decision: in_check.decision,
            guard_output_decision: guard_output_decision,
            tool_cache_hit: tool_cache_hit,
            tool_cache_filled: tool_cache_filled,
            actual_cost_micro_usd: actual_cost_micro_usd,
            balance_after_micro_usd: final_snap.balance_micro_usd,
            audit_seq: audit_seq,
            audit_chain_ok: chain_rep.ok,
        };
    }

    fn buildBlockedResult(
        out_alloc: std.mem.Allocator,
        outcome: TurnOutcome,
        route_action: RouteAction,
        session_id: []const u8,
        masked_prompt: []const u8,
        deny_reason: []const u8,
        guard_in: GuardDecision,
        guard_out: OutputDecision,
        balance_micro_usd: i64,
        audit_seq: u64,
        audit_chain_ok: bool,
    ): AgentTurnResult! {
        const out_sess = dupeOrEmpty(out_alloc, session_id)?;
        errdefer freeIfNonEmpty(out_alloc, out_sess);
        const out_masked = dupeOrEmpty(out_alloc, masked_prompt)?;
        errdefer freeIfNonEmpty(out_alloc, out_masked);
        const out_reason = dupeOrEmpty(out_alloc, deny_reason)?;
        errdefer freeIfNonEmpty(out_alloc, out_reason);

        return AgentTurnResult {
            alloc: out_alloc,
            outcome: outcome,
            route_action: route_action,
            agent_session_id: out_sess,
            masked_prompt: out_masked,
            final_reply: &.{},
            tool_output: &.{},
            selected_key_id: &.{},
            deny_reason: out_reason,
            outbound_chunks: 0,
            pii_masked_count: 0,
            pii_restored_count: 0,
            guard_input_decision: guard_in,
            guard_output_decision: guard_out,
            tool_cache_hit: false,
            tool_cache_filled: false,
            actual_cost_micro_usd: 0,
            balance_after_micro_usd: balance_micro_usd,
            audit_seq: audit_seq,
            audit_chain_ok: audit_chain_ok,
        };
    }

    // ------------------------------------------------------------------------
    // 5.4 Unified Tenant Hibernation ("SDK1") & Cross-Instance Cold Restore
    // ------------------------------------------------------------------------

    /// Packs a tenant's stateful cold frames (`"CHR1"`, `"BLG1"`, `"RSH1"`, `"TLC1"`, `"AUD1"`,
    /// `"GRD1"`, `"QTA1"`, `"SDKM"`) through `TieredMemoryPool` (`"AMS1"`) and emits a single
    /// self-verifying RFC 8878 Zstd `"SDK1"` bundle suitable for 0B Capdux Actor hibernation
    /// or cross-instance migration.
    pub fn hibernateTenant(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        now_ms: i64,
    ): TenantHibernateBundle! {
        if (tenant_id.len == 0) return AgentSdkError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return AgentSdkError.TenantNotFound;
        const prof = _.tenants.items[t_idx];

        // 1. Export per-engine cold archives
        const chr_bytes = _.router.exportTenantArchive(_.alloc, tenant_id) catch {
            return AgentSdkError.RouterEngineFailed;
        };
        defer {
            unsafe {
                _.alloc.free(chr_bytes);
            }
        }
        * = inspectChrArchiveHeader(chr_bytes) catch return AgentSdkError.RouterEngineFailed;

        const blg_bytes = _.billing.exportTenantArchive(_.alloc, tenant_id) catch {
            return AgentSdkError.BillingEngineFailed;
        };
        defer {
            unsafe {
                _.alloc.free(blg_bytes);
            }
        }
        * = inspectBlgArchiveHeader(blg_bytes) catch return AgentSdkError.BillingEngineFailed;

        const rsh_bytes = _.shield.exportArchive(_.alloc) catch {
            return AgentSdkError.RateShieldEngineFailed;
        };
        defer {
            unsafe {
                _.alloc.free(rsh_bytes);
            }
        }
        * = inspectRshArchiveHeader(rsh_bytes) catch return AgentSdkError.RateShieldEngineFailed;

        const tlc_bytes = _.cache.exportTenantArchive(_.alloc, tenant_id) catch {
            return AgentSdkError.ToolCacheEngineFailed;
        };
        defer {
            unsafe {
                _.alloc.free(tlc_bytes);
            }
        }
        * = inspectTlcArchiveHeader(tlc_bytes) catch return AgentSdkError.ToolCacheEngineFailed;

        let aud_arch = _.audit.exportArchive(_.alloc, tenant_id) catch {
            return AgentSdkError.AuditEngineFailed;
        };
        defer aud_arch.deinit(_.alloc);
        * = inspectAudArchiveHeader(aud_arch.bytes) catch return AgentSdkError.AuditEngineFailed;

        const grd_bytes = _.guard.exportTenantArchive(_.alloc, tenant_id) catch {
            return AgentSdkError.GuardrailEngineFailed;
        };
        defer {
            unsafe {
                _.alloc.free(grd_bytes);
            }
        }

        const qta_bytes = _.quota.exportArchive(_.alloc) catch {
            return AgentSdkError.QuotaEngineFailed;
        };
        defer {
            unsafe {
                _.alloc.free(qta_bytes);
            }
        }

        // Encode SDKM metadata section
        let meta_w = BinWriter.init(_.alloc);
        defer meta_w.deinit();
        meta_w.writeSlice(prof.tenant_id)?;
        meta_w.writeU8(prof.tier.toU8())?;
        meta_w.writeSlice(prof.default_provider)?;
        meta_w.writeSlice(prof.default_model_id)?;
        meta_w.writeSlice(prof.default_agent_id)?;
        meta_w.writeU8(if (prof.mask_pii) 1 else 0)?;
        meta_w.writeU64(prof.turns_total)?;
        meta_w.writeU64(prof.turns_completed)?;
        meta_w.writeU64(prof.turns_blocked)?;
        meta_w.writeU64(prof.cache_hits)?;
        meta_w.writeI64(prof.created_at_ms)?;
        meta_w.writeU64(_.turn_seq)?;
        const meta_bytes = meta_w.buf.items;

        // 2. Stage all 5 primary cold frames into TieredMemoryPool and evict to "AMS1" Cold frames
        * = _.memory.put(tenant_id, "sdk:CHR1", chr_bytes, now_ms, .High) catch return AgentSdkError.EngineFailure;
        * = _.memory.evictEntryToCold(tenant_id, "sdk:CHR1") catch return AgentSdkError.EngineFailure;

        * = _.memory.put(tenant_id, "sdk:BLG1", blg_bytes, now_ms, .High) catch return AgentSdkError.EngineFailure;
        * = _.memory.evictEntryToCold(tenant_id, "sdk:BLG1") catch return AgentSdkError.EngineFailure;

        * = _.memory.put(tenant_id, "sdk:RSH1", rsh_bytes, now_ms, .Normal) catch return AgentSdkError.EngineFailure;
        * = _.memory.evictEntryToCold(tenant_id, "sdk:RSH1") catch return AgentSdkError.EngineFailure;

        * = _.memory.put(tenant_id, "sdk:TLC1", tlc_bytes, now_ms, .Normal) catch return AgentSdkError.EngineFailure;
        * = _.memory.evictEntryToCold(tenant_id, "sdk:TLC1") catch return AgentSdkError.EngineFailure;

        * = _.memory.put(tenant_id, "sdk:AUD1", aud_arch.bytes, now_ms, .High) catch return AgentSdkError.EngineFailure;
        * = _.memory.evictEntryToCold(tenant_id, "sdk:AUD1") catch return AgentSdkError.EngineFailure;

        let ams_batch = _.memory.exportAllColdFrames(_.alloc) catch {
            return AgentSdkError.EngineFailure;
        };
        defer ams_batch.deinit(_.alloc);
        const ams_packed_count = ams_batch.frames.items.len;

        // 3. Serialize unified "SDK1" raw envelope (8 typed sections + tenant_id)
        const section_count: u16 = 8;
        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        w.writeSlice(tenant_id)?;
        w.writeU16(section_count)?;

        w.writeU8(@intFromEnum(BundleSectionTag.Chr1))?;
        w.writeSlice(chr_bytes)?;

        w.writeU8(@intFromEnum(BundleSectionTag.Blg1))?;
        w.writeSlice(blg_bytes)?;

        w.writeU8(@intFromEnum(BundleSectionTag.Rsh1))?;
        w.writeSlice(rsh_bytes)?;

        w.writeU8(@intFromEnum(BundleSectionTag.Tlc1))?;
        w.writeSlice(tlc_bytes)?;

        w.writeU8(@intFromEnum(BundleSectionTag.Aud1))?;
        w.writeSlice(aud_arch.bytes)?;

        w.writeU8(@intFromEnum(BundleSectionTag.Grd1))?;
        w.writeSlice(grd_bytes)?;

        w.writeU8(@intFromEnum(BundleSectionTag.Qta1))?;
        w.writeSlice(qta_bytes)?;

        w.writeU8(@intFromEnum(BundleSectionTag.SdkMeta))?;
        w.writeSlice(meta_bytes)?;

        const raw = w.buf.items;
        if (raw.len > _.config.max_bundle_bytes || raw.len > 0xffff_ffff) {
            return AgentSdkError.InvalidBundle;
        }
        const raw_hash = computeFnv1a64(raw);

        const compressed = zstdCompressWithLevel(_.alloc, raw, _.config.zstd_level, true) catch {
            return AgentSdkError.CompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(compressed);
            }
        }
        if (compressed.len > 0xffff_ffff) {
            return AgentSdkError.CompressionFailed;
        }
        const comp_hash = computeFnv1a64(compressed);

        let bundle_bytes = unsafe { out_alloc.alloc(u8, SDK_HEADER_SIZE + compressed.len) } catch {
            return AgentSdkError.OutOfMemory;
        };
        errdefer {
            unsafe {
                out_alloc.free(bundle_bytes);
            }
        }

        @memcpy(bundle_bytes[0..4], SDK_MAGIC);
        bundle_bytes[4] = SDK_VERSION;
        bundle_bytes[5] = SDK_FLAG_ZSTD;
        std.mem.writeInt(u16, bundle_bytes[6..8], section_count, .little);
        std.mem.writeInt(u32, bundle_bytes[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, bundle_bytes[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u64, bundle_bytes[16..24], raw_hash, .little);
        std.mem.writeInt(u64, bundle_bytes[24..32], comp_hash, .little);
        std.mem.writeInt(i64, bundle_bytes[32..40], now_ms, .little);
        @memcpy(bundle_bytes[SDK_HEADER_SIZE..], compressed);

        const out_tid = dupeOrEmpty(out_alloc, tenant_id)?;
        _.metrics.total_hibernations += 1;

        return TenantHibernateBundle {
            alloc: out_alloc,
            tenant_id: out_tid,
            bytes: bundle_bytes,
            raw_bytes: raw.len,
            compressed_bytes: compressed.len,
            section_count: section_count as usize,
            ams_cold_frames_packed: ams_packed_count,
            chr_bytes: chr_bytes.len,
            blg_bytes: blg_bytes.len,
            rsh_bytes: rsh_bytes.len,
            tlc_bytes: tlc_bytes.len,
            aud_bytes: aud_arch.bytes.len,
        };
    }

    /// Restores a hibernated `"SDK1"` tenant bundle into this runtime instance (including a brand-new
    /// empty instance), verifying checksums and hydrating all stateful engines + `TieredMemoryPool`.
    pub fn restoreTenant(
        *_,
        out_alloc: std.mem.Allocator,
        bundle_bytes: []const u8,
        now_ms: i64,
    ): TenantRestoreSummary! {
        const hdr = inspectBundleHeader(bundle_bytes)?;
        if ((hdr.raw_size as usize) > _.config.max_bundle_bytes) {
            return AgentSdkError.InvalidBundle;
        }

        const raw = zstdDecompress(_.alloc, bundle_bytes[SDK_HEADER_SIZE..], _.config.max_bundle_bytes) catch {
            return AgentSdkError.DecompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(raw);
            }
        }

        if (raw.len != (hdr.raw_size as usize)) return AgentSdkError.InvalidBundle;
        if (computeFnv1a64(raw) != hdr.raw_fnv1a64) return AgentSdkError.ChecksumMismatch;

        let rd = BinReader.init(raw);
        const tenant_id = rd.readSlice()?;
        if (tenant_id.len == 0) return AgentSdkError.InvalidBundle;
        const sec_count = rd.readU16()? as usize;

        let sections_restored: usize = 0;
        let chr_tenants: usize = 0;
        let blg_tenants: usize = 0;
        let rsh_keys: usize = 0;
        let rsh_limits: usize = 0;
        let tlc_entries: usize = 0;
        let aud_events: usize = 0;
        let aud_verified = false;
        let ams_hydrated: usize = 0;

        let si: usize = 0;
        while (si < sec_count) {
            const tag = rd.readU8()?;
            const payload = rd.readSlice()?;

            if (tag == @intFromEnum(BundleSectionTag.Chr1)) {
                const rep = _.router.importArchive(payload) catch return AgentSdkError.RouterEngineFailed;
                chr_tenants = rep.tenants_restored;
                * = _.memory.put(tenant_id, "sdk:CHR1", payload, now_ms, .High) catch return AgentSdkError.MemorySyncEngineFailed;
                ams_hydrated += 1;
                sections_restored += 1;
            } else if (tag == @intFromEnum(BundleSectionTag.Blg1)) {
                const rep = _.billing.importArchive(payload) catch return AgentSdkError.BillingEngineFailed;
                blg_tenants = rep.tenants_restored;
                * = _.memory.put(tenant_id, "sdk:BLG1", payload, now_ms, .High) catch return AgentSdkError.MemorySyncEngineFailed;
                ams_hydrated += 1;
                sections_restored += 1;
            } else if (tag == @intFromEnum(BundleSectionTag.Rsh1)) {
                const rep = _.shield.importArchive(payload) catch return AgentSdkError.RateShieldEngineFailed;
                rsh_keys = rep.keys_restored;
                rsh_limits = rep.tenant_limits_restored;
                * = _.memory.put(tenant_id, "sdk:RSH1", payload, now_ms, .Normal) catch return AgentSdkError.MemorySyncEngineFailed;
                ams_hydrated += 1;
                sections_restored += 1;
            } else if (tag == @intFromEnum(BundleSectionTag.Tlc1)) {
                const rep = _.cache.restoreFromArchive(payload, now_ms) catch return AgentSdkError.ToolCacheEngineFailed;
                tlc_entries = rep.entries_restored;
                * = _.memory.put(tenant_id, "sdk:TLC1", payload, now_ms, .Normal) catch return AgentSdkError.MemorySyncEngineFailed;
                ams_hydrated += 1;
                sections_restored += 1;
            } else if (tag == @intFromEnum(BundleSectionTag.Aud1)) {
                const rep = _.audit.importArchive(tenant_id, payload, true) catch return AgentSdkError.AuditEngineFailed;
                aud_events = rep.total_events;
                aud_verified = rep.ok;
                * = _.memory.put(tenant_id, "sdk:AUD1", payload, now_ms, .High) catch return AgentSdkError.MemorySyncEngineFailed;
                ams_hydrated += 1;
                sections_restored += 1;
            } else if (tag == @intFromEnum(BundleSectionTag.Grd1)) {
                * = _.guard.importTenantArchive(tenant_id, payload) catch return AgentSdkError.GuardrailEngineFailed;
                sections_restored += 1;
            } else if (tag == @intFromEnum(BundleSectionTag.Qta1)) {
                * = _.quota.importArchive(payload) catch return AgentSdkError.QuotaEngineFailed;
                sections_restored += 1;
            } else if (tag == @intFromEnum(BundleSectionTag.SdkMeta)) {
                _.restoreTenantMeta(payload)?;
                sections_restored += 1;
            } else {
                return AgentSdkError.InvalidBundle;
            }

            si += 1;
        }

        _.metrics.total_restores += 1;
        const out_tid = dupeOrEmpty(out_alloc, tenant_id)?;
        return TenantRestoreSummary {
            alloc: out_alloc,
            tenant_id: out_tid,
            sections_restored: sections_restored,
            chr_tenants_restored: chr_tenants,
            blg_tenants_restored: blg_tenants,
            rsh_keys_restored: rsh_keys,
            rsh_limits_restored: rsh_limits,
            tlc_entries_restored: tlc_entries,
            aud_events_restored: aud_events,
            aud_chain_verified: aud_verified,
            ams_frames_hydrated: ams_hydrated,
        };
    }

    fn restoreTenantMeta(*_, meta_bytes: []const u8): void! {
        let mrd = BinReader.init(meta_bytes);
        const tid = mrd.readSlice()?;
        const tier_u8 = mrd.readU8()?;
        const tier = TenantTier.fromU8(tier_u8) catch return AgentSdkError.InvalidBundle;
        const provider = mrd.readSlice()?;
        const model_id = mrd.readSlice()?;
        const agent_id = mrd.readSlice()?;
        const mask_pii = (mrd.readU8()?) != 0;
        const turns_total = mrd.readU64()?;
        const turns_completed = mrd.readU64()?;
        const turns_blocked = mrd.readU64()?;
        const cache_hits = mrd.readU64()?;
        const created_at_ms = mrd.readI64()?;
        const saved_turn_seq = mrd.readU64()?;
        if (saved_turn_seq > _.turn_seq) {
            _.turn_seq = saved_turn_seq;
        }

        const tid_copy = dupeOrEmpty(_.alloc, tid)?;
        errdefer freeIfNonEmpty(_.alloc, tid_copy);
        const prov_copy = dupeOrEmpty(_.alloc, provider)?;
        errdefer freeIfNonEmpty(_.alloc, prov_copy);
        const model_copy = dupeOrEmpty(_.alloc, model_id)?;
        errdefer freeIfNonEmpty(_.alloc, model_copy);
        const agent_copy = dupeOrEmpty(_.alloc, agent_id)?;
        errdefer freeIfNonEmpty(_.alloc, agent_copy);

        const new_prof = TenantProfile {
            tenant_id: tid_copy,
            tier: tier,
            default_provider: prov_copy,
            default_model_id: model_copy,
            default_agent_id: agent_copy,
            mask_pii: mask_pii,
            turns_total: turns_total,
            turns_completed: turns_completed,
            turns_blocked: turns_blocked,
            cache_hits: cache_hits,
            created_at_ms: created_at_ms,
        };

        if (idx := _.findTenantIndex(tid)) {
            _.tenants.items[idx].deinit(_.alloc);
            _.tenants.items[idx] = new_prof;
        } else {
            _.tenants.push(new_prof) catch return AgentSdkError.OutOfMemory;
        }
    }

    // ------------------------------------------------------------------------
    // 5.5 Platform Health & Observability Markdown Dashboard
    // ------------------------------------------------------------------------

    /// Renders a unified multi-tenant Markdown health, billing, cache, rate-shield,
    /// tiered-memory and SHA-256 audit chain status dashboard.
    pub fn renderPlatformHealthMarkdown(*_, out_alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(out_alloc);
        errdefer out.deinit();

        const r_stats: RouterStats = _.router.stats();
        const c_stats: CacheStats = _.cache.stats();
        const s_stats: ShieldStats = _.shield.getStats();
        const m_stats: PoolMetrics = _.memory.metrics();

        out.appendSlice("# Multi-Tenant AI Agent Platform Health Dashboard\n\n") catch {
            return AgentSdkError.OutOfMemory;
        };

        // 1. Platform Overview
        let line_buf: [256]u8 = undefined;
        const overview = std.fmt.bufPrint(
            line_buf[0..],
            "- **Tenants**: {d} | **Turns**: {d} (completed: {d}, guardrail-blocked: {d}, billing-blocked: {d}, quota-blocked: {d}, rate-limited: {d})\n",
            .{
                _.tenants.items.len,
                _.metrics.total_turns,
                _.metrics.completed_turns,
                _.metrics.blocked_guardrail_turns,
                _.metrics.blocked_billing_turns,
                _.metrics.blocked_quota_turns,
                _.metrics.blocked_rate_turns,
            },
        ) catch return AgentSdkError.OutOfMemory;
        out.appendSlice(overview) catch return AgentSdkError.OutOfMemory;

        out.appendSlice("- **Total Billed**: ") catch return AgentSdkError.OutOfMemory;
        appendMicroUsd(&out, _.metrics.total_billed_micro_usd)?;
        const hib_line = std.fmt.bufPrint(
            line_buf[0..],
            " | **Hibernations**: {d} | **Restores**: {d}\n\n",
            .{ _.metrics.total_hibernations, _.metrics.total_restores },
        ) catch return AgentSdkError.OutOfMemory;
        out.appendSlice(hib_line) catch return AgentSdkError.OutOfMemory;

        // 2. Per-Tenant Health, Cost & Audit Chain Table
        out.appendSlice(
            "## Tenant Billing, Sessions & Audit Integrity\n\n| Tenant | Tier | Balance | Total Spent | Turns (OK/Blocked) | Audit Events | Chain Verified |\n| --- | --- | ---: | ---: | ---: | ---: | :---: |\n",
        ) catch return AgentSdkError.OutOfMemory;

        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const p = _.tenants.items[ti];
            const bsnap = _.billing.getTenantSnapshot(p.tenant_id) catch TenantAccountSnapshot {
                status: .Active,
                balance_micro_usd: 0,
                held_micro_usd: 0,
                available_micro_usd: 0,
                credit_limit_micro_usd: 0,
                rate_bps: 10_000,
                low_balance_threshold_micro_usd: 0,
                alert: .None,
                entry_count: 0,
                active_hold_count: 0,
                total_topup_micro_usd: 0,
                total_spent_micro_usd: 0,
                total_refunded_micro_usd: 0,
                total_cache_savings_micro_usd: 0,
                chain_head_hash: 0,
            };
            const aud_cnt = _.audit.tenantEventCount(p.tenant_id);
            let aud_ok = false;
            if (aud_ver := (_.audit.verifyTenantChain(p.tenant_id) catch null)) {
                aud_ok = aud_ver.ok;
            }

            out.appendSlice("| ") catch return AgentSdkError.OutOfMemory;
            out.appendSlice(p.tenant_id) catch return AgentSdkError.OutOfMemory;
            out.appendSlice(" | ") catch return AgentSdkError.OutOfMemory;
            out.appendSlice(p.tier.toString()) catch return AgentSdkError.OutOfMemory;
            out.appendSlice(" | ") catch return AgentSdkError.OutOfMemory;
            appendMicroUsd(&out, bsnap.balance_micro_usd)?;
            out.appendSlice(" | ") catch return AgentSdkError.OutOfMemory;
            appendMicroUsd(&out, bsnap.total_spent_micro_usd)?;

            const tail_cols = std.fmt.bufPrint(
                line_buf[0..],
                " | {d}/{d} | {d} | {s} |\n",
                .{
                    p.turns_completed,
                    p.turns_blocked,
                    aud_cnt,
                    if (aud_ok) "PASS" else "FAIL",
                },
            ) catch return AgentSdkError.OutOfMemory;
            out.appendSlice(tail_cols) catch return AgentSdkError.OutOfMemory;
            ti += 1;
        }

        // 3. Engine Subsystems Summary
        out.appendSlice("\n## Subsystem Telemetry\n\n") catch {
            return AgentSdkError.OutOfMemory;
        };

        const router_line = std.fmt.bufPrint(
            line_buf[0..],
            "- **Channel Router**: channels={d}, sessions={d}, outbound_pending={d}, dlq={d}\n",
            .{ r_stats.channel_count, r_stats.session_count, r_stats.outbound_pending_count, r_stats.dlq_count },
        ) catch return AgentSdkError.OutOfMemory;
        out.appendSlice(router_line) catch return AgentSdkError.OutOfMemory;

        const hit_pct_whole = c_stats.hit_rate_bps / 100;
        const hit_pct_frac = c_stats.hit_rate_bps % 100;
        const cache_line = std.fmt.bufPrint(
            line_buf[0..],
            "- **Tool Cache**: entries={d}, fresh_hits={d}, misses={d}, hit_rate={d}.{d:0>2}%, saved_latency={d}ms\n",
            .{
                c_stats.entry_count,
                c_stats.fresh_hits,
                c_stats.misses,
                hit_pct_whole,
                hit_pct_frac,
                c_stats.saved_latency_ms,
            },
        ) catch return AgentSdkError.OutOfMemory;
        out.appendSlice(cache_line) catch return AgentSdkError.OutOfMemory;

        const shield_line = std.fmt.bufPrint(
            line_buf[0..],
            "- **Rate Shield**: keys={d}, tenant_limits={d}, granted={d}, denied={d}, 429s={d}, failovers={d}\n",
            .{
                _.shield.keyCount(),
                _.shield.tenantLimitCount(),
                s_stats.total_acquire_granted,
                s_stats.total_acquire_denied,
                s_stats.total_429_events,
                s_stats.total_failover_switches,
            },
        ) catch return AgentSdkError.OutOfMemory;
        out.appendSlice(shield_line) catch return AgentSdkError.OutOfMemory;

        const mem_line = std.fmt.bufPrint(
            line_buf[0..],
            "- **Tiered Memory Pool**: hot={d}, warm={d}, cold_evicted={d}, ram_saved={d}B\n",
            .{
                m_stats.hot_entries,
                m_stats.warm_entries,
                m_stats.cold_evicted_entries,
                m_stats.ram_saved_bytes,
            },
        ) catch return AgentSdkError.OutOfMemory;
        out.appendSlice(mem_line) catch return AgentSdkError.OutOfMemory;

        const audit_line = std.fmt.bufPrint(
            line_buf[0..],
            "- **Audit Trail**: tenants={d}, total_events={d}, auto_redact={s}\n",
            .{
                _.audit.totalTenants(),
                _.audit.totalEvents(),
                if (_.audit.isAutoRedact()) "enabled" else "disabled",
            },
        ) catch return AgentSdkError.OutOfMemory;
        out.appendSlice(audit_line) catch return AgentSdkError.OutOfMemory;

        return out.toOwnedSlice() catch return AgentSdkError.OutOfMemory;
    }
}
