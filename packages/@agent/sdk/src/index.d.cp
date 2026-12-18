// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { CHR_MAGIC, ChannelRouterError, ChannelKind, DmPolicy, RouteAction, ChannelEndpointConfig, InboundMessageInput, OutboundMessageInput, ChannelRouterHub, RouterStats, inspectArchiveHeader as inspectChrArchiveHeader } from "@agent/channel";
import { GRD_MAGIC, GuardDecision, OutputDecision, GuardrailConfig, TenantGuardPolicy, GuardrailHub } from "@agent/guardrail";
import { TenantTier, QuotaLimits, LeaseAcquireOptions, TenantQuotaHub } from "@agent/quota";
import { BLG_MAGIC, MICRO_USD_PER_USD, BillingError, TenantAccountConfig, TenantAccountSnapshot, TokenUsageInput, BillingLedgerHub, inspectArchiveHeader as inspectBlgArchiveHeader } from "@agent/billing";
import { RSH_MAGIC, KeyPoolConfig, TenantLimitConfig, AcquireRequest, RateLimitHeaders, ShieldStats, RateShieldHub, inspectArchiveHeader as inspectRshArchiveHeader } from "@agent/rateShield";
import { TLC_MAGIC, CacheScope, CacheOutcome, InFlightRole, TenantQuotaInput as CacheTenantQuotaInput, CacheKeyInput, InFlightBeginInput, InFlightCompleteInput, CacheStats, ToolCacheEngine, inspectArchiveHeader as inspectTlcArchiveHeader } from "@agent/toolCache";
import { AUD_MAGIC, AuditCategory, AuditEventInput, VerifyReport as AuditVerifyReport, AuditTrailHub, inspectArchiveHeader as inspectAudArchiveHeader } from "@agent/audit";
import { AMS_MAGIC, EntryPriority, PoolMetrics, TieredMemoryPool } from "@agent/memorySync";
export error AgentSdkError { OutOfMemory, EmptyTenantId, EmptyMessageId, EmptyPeerId, EmptyAccountId, EmptyProvider, EmptyModelId, InvalidConfig, TenantAlreadyProvisioned, TenantNotFound, InvalidBundle, InvalidMagic, UnsupportedVersion, ChecksumMismatch, CompressionFailed, DecompressionFailed, EngineFailure, RouterEngineFailed, GuardrailEngineFailed, QuotaEngineFailed, BillingEngineFailed, RateShieldEngineFailed, ToolCacheEngineFailed, AuditEngineFailed, MemorySyncEngineFailed }

export enum TurnOutcome {
    Completed = 0,
    DuplicateDropped = 1,
    AccessDenied = 2,
    GuardrailBlockedInput = 3,
    GuardrailBlockedOutput = 4,
    QuotaRejected = 5,
    InsufficientFunds = 6,
    RateLimited = 7
}

export enum BundleSectionTag {
    Chr1 = 1,
    Blg1 = 2,
    Rsh1 = 3,
    Tlc1 = 4,
    Aud1 = 5,
    Grd1 = 6,
    Qta1 = 7,
    SdkMeta = 8
}

export class AgentPlatformConfig {
    default_provider: &[]u8,
    default_model_id: &[]u8,
    default_hold_micro_usd: i64,
    default_hold_ttl_ms: u64,
    zstd_level: i32,
    max_bundle_bytes: usize,
    auto_register_billing_presets: bool,
    auto_redact_audit_secrets: bool,
    enable_pii_masking: bool,
    enable_output_dlp: bool,
    fn validate(): !void;
}

export class ChannelSeed {
    channel: ChannelKind,
    account_id: &[]u8,
    default_agent_id: &[]u8,
    dm_policy: DmPolicy,
    max_chunk_bytes: usize,
}

export class KeySeed {
    key_id: &[]u8,
    provider: &[]u8,
    weight: u32,
    rpm_limit: u64,
    tpm_limit: u64,
}

export class TenantProvisionInput {
    tenant_id: &[]u8,
    tier: TenantTier,
    custom_quota_limits: QuotaLimits?,
    initial_balance_micro_usd: i64,
    credit_limit_micro_usd: i64,
    low_balance_threshold_micro_usd: i64,
    channel: ChannelKind,
    account_id: &[]u8,
    default_agent_id: &[]u8,
    dm_policy: DmPolicy,
    max_chunk_bytes: usize,
    extra_channels: &[]ChannelSeed,
    provider: &[]u8,
    model_id: &[]u8,
    rpm_limit: u64,
    tpm_limit: u64,
    key_id: &[]u8,
    key_weight: u32,
    key_rpm_limit: u64,
    key_tpm_limit: u64,
    extra_keys: &[]KeySeed,
    cache_max_bytes: usize,
    cache_max_entries: usize,
    block_injections: bool,
    mask_pii: bool,
    block_on_canary_leak: bool,
    redact_output_secrets: bool,
    system_prompt_canary: &[]u8,
    now_ms: i64,
}

export class TenantProvisionReceipt {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    tier: TenantTier,
    channels_registered: usize,
    keys_registered: usize,
    initial_balance_micro_usd: i64,
    credit_limit_micro_usd: i64,
    audit_seq: u64,
    fn __cp_deinit(_: &mut TenantProvisionReceipt);
    fn deinit(_: auto);
}

export class AgentTurnInput {
    tenant_id: &[]u8,
    channel: ChannelKind,
    account_id: &[]u8,
    peer_id: &[]u8,
    thread_id: &[]u8,
    message_id: &[]u8,
    sender_name: &[]u8,
    prompt: &[]u8,
    is_direct_message: bool,
    provider: &[]u8,
    model_id: &[]u8,
    agent_id: &[]u8,
    estimated_tokens: u64,
    estimated_cost_micro_usd: i64,
    requested_memory_bytes: u64,
    tool_name: &[]u8,
    tool_args: &[]u8,
    tool_result_on_miss: &[]u8,
    tool_origin_latency_ms: u32,
    tool_scope: CacheScope,
    zero_cost_on_cache_hit: bool,
    assistant_reply: &[]u8,
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    upstream_http_status: u16,
    upstream_latency_ms: u64,
    now_ms: i64,
}

export class AgentTurnResult {
    alloc: std.mem.Allocator,
    outcome: TurnOutcome,
    route_action: RouteAction,
    agent_session_id: []u8,
    masked_prompt: []u8,
    final_reply: []u8,
    tool_output: []u8,
    selected_key_id: []u8,
    deny_reason: []u8,
    outbound_chunks: usize,
    pii_masked_count: usize,
    pii_restored_count: usize,
    guard_input_decision: GuardDecision,
    guard_output_decision: OutputDecision,
    tool_cache_hit: bool,
    tool_cache_filled: bool,
    actual_cost_micro_usd: i64,
    balance_after_micro_usd: i64,
    audit_seq: u64,
    audit_chain_ok: bool,
    fn __cp_deinit(_: &mut AgentTurnResult);
    fn deinit(_: auto);
    fn isSuccess(): bool;
}

export class SdkBundleHeader {
    version: u8,
    flags: u8,
    section_count: u16,
    raw_size: u32,
    compressed_size: u32,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
    created_at_ms: i64,
    fn compressionRatioBps(): u32;
}

export class TenantHibernateBundle {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    bytes: []u8,
    raw_bytes: usize,
    compressed_bytes: usize,
    section_count: usize,
    ams_cold_frames_packed: usize,
    chr_bytes: usize,
    blg_bytes: usize,
    rsh_bytes: usize,
    tlc_bytes: usize,
    aud_bytes: usize,
    fn __cp_deinit(_: &mut TenantHibernateBundle);
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
}

export class TenantRestoreSummary {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    sections_restored: usize,
    chr_tenants_restored: usize,
    blg_tenants_restored: usize,
    rsh_keys_restored: usize,
    rsh_limits_restored: usize,
    tlc_entries_restored: usize,
    aud_events_restored: usize,
    aud_chain_verified: bool,
    ams_frames_hydrated: usize,
    fn __cp_deinit(_: &mut TenantRestoreSummary);
    fn deinit(_: auto);
}

export class PlatformMetrics {
    tenant_count: usize,
    total_turns: u64,
    completed_turns: u64,
    blocked_guardrail_turns: u64,
    blocked_billing_turns: u64,
    blocked_quota_turns: u64,
    blocked_rate_turns: u64,
    duplicate_turns: u64,
    tool_cache_hits: u64,
    tool_cache_fills: u64,
    total_billed_micro_usd: i64,
    total_hibernations: u64,
    total_restores: u64,
}

export fn emptyMutSlice(): []u8;
export fn freeIfNonEmpty(alloc: std.mem.Allocator, slice: []u8);
export fn dupeOrEmpty(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn computeFnv1a64(data: &[]u8): u64;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeI64(_: auto, v: i64): !void;
    fn writeSlice(_: auto, data: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU8(_: auto): !u8;
    fn readU16(_: auto): !u16;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
}

export fn inspectBundleHeader(bundle: &[]u8): !SdkBundleHeader;
export fn renderReplyTemplate(alloc: std.mem.Allocator, template: &[]u8, masked_prompt: &[]u8, tool_output: &[]u8): ![]u8;
export fn appendMicroUsd(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, micro_usd: i64): !void;
export class TenantProfile {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AgentPlatformRuntime {
    alloc: std.mem.Allocator,
    config: AgentPlatformConfig,
    router: ChannelRouterHub,
    guard: GuardrailHub,
    quota: TenantQuotaHub,
    billing: BillingLedgerHub,
    shield: RateShieldHub,
    cache: ToolCacheEngine,
    audit: AuditTrailHub,
    memory: TieredMemoryPool,
    tenants: std.ArrayListUnmanaged(TenantProfile),
    metrics: PlatformMetrics,
    turn_seq: u64,
    initialized: bool,
    fn init(alloc: std.mem.Allocator): !AgentPlatformRuntime;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: AgentPlatformConfig): !AgentPlatformRuntime;
    fn __cp_deinit(_: &mut AgentPlatformRuntime);
    fn deinit(_: auto);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn getMetrics(): PlatformMetrics;
    fn getTenantBillingSnapshot(tenant_id: &[]u8): !TenantAccountSnapshot;
    fn topUpTenant(_: auto, tenant_id: &[]u8, idempotency_key: &[]u8, amount_micro_usd: i64, now_ms: i64, memo: &[]u8): !i64;
    fn verifyTenantAuditChain(tenant_id: &[]u8): !AuditVerifyReport;
    fn registerUpstreamKey(_: auto, seed: KeySeed, now_ms: i64): !void;
    fn provisionTenant(_: auto, out_alloc: std.mem.Allocator, input: TenantProvisionInput): !TenantProvisionReceipt;
    fn executeAgentTurn(_: auto, out_alloc: std.mem.Allocator, input: AgentTurnInput): !AgentTurnResult;
    fn buildBlockedResult(out_alloc: std.mem.Allocator, outcome: TurnOutcome, route_action: RouteAction, session_id: &[]u8, masked_prompt: &[]u8, deny_reason: &[]u8, guard_in: GuardDecision, guard_out: OutputDecision, balance_micro_usd: i64, audit_seq: u64, audit_chain_ok: bool): !AgentTurnResult;
    fn hibernateTenant(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, now_ms: i64): !TenantHibernateBundle;
    fn restoreTenant(_: auto, out_alloc: std.mem.Allocator, bundle_bytes: &[]u8, now_ms: i64): !TenantRestoreSummary;
    fn restoreTenantMeta(_: auto, meta_bytes: &[]u8): !void;
    fn renderPlatformHealthMarkdown(_: auto, out_alloc: std.mem.Allocator): ![]u8;
}

