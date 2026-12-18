// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error FeatureFlagError { OutOfMemory, InvalidConfig, EmptyFlagKey, EmptyVariantKey, EmptySalt, EmptyTenantId, EmptyRuleId, EmptyAttributeKey, FlagAlreadyExists, FlagNotFound, FlagCapacityExceeded, DuplicateVariantKey, VariantNotFound, VariantCapacityExceeded, NoVariantsDefined, InvalidWeightSum, DuplicateRuleId, RuleNotFound, RuleCapacityExceeded, ConditionCapacityExceeded, InvalidRolloutBps, OverrideCapacityExceeded, PrerequisiteCapacityExceeded, DuplicatePrerequisite, InvalidPrerequisite, CyclicPrerequisite, MaxPrerequisiteDepthExceeded, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, UnsupportedArchiveFlags, ChecksumMismatch, CorruptArchive, ZstdError }

export enum TenantTier {
    Free = 0,
    Pro = 1,
    Enterprise = 2
}

export enum FlagStatus {
    Active = 0,
    Disabled = 1,
    Killed = 2
}

export enum MatchOp {
    Equals = 0,
    NotEquals = 1,
    InList = 2,
    NotInList = 3,
    Prefix = 4,
    Suffix = 5,
    Contains = 6,
    TierAtLeast = 7
}

export enum OverrideKind {
    AllowVariant = 0,
    Deny = 1
}

export enum EvalReason {
    KillSwitchGlobal = 0,
    KillSwitchTenant = 1,
    FlagDisabled = 2,
    PrerequisiteFailed = 3,
    TenantDenylist = 4,
    TenantOverride = 5,
    TargetingRule = 6,
    PercentageRollout = 7,
    DefaultFallback = 8,
    FlagNotFound = 9
}

export enum KillActionKind {
    KillGlobal = 0,
    RestoreGlobal = 1,
    KillTenant = 2,
    RestoreTenant = 3,
    KillAll = 4
}

export class EngineConfig {
    max_flags: usize,
    max_variants_per_flag: usize,
    max_rules_per_flag: usize,
    max_conditions_per_rule: usize,
    max_overrides_per_flag: usize,
    max_prerequisites_per_flag: usize,
    max_prereq_depth: usize,
    max_exposure_log: usize,
    max_kill_log: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class AttributeKv {
    key: &[]u8,
    value: &[]u8,
}

export class EvalContext {
    tenant_id: &[]u8,
    user_id: &[]u8,
    tier: TenantTier,
    region: &[]u8,
    attributes: &[]AttributeKv,
    now_ms: i64,
    record_exposure: bool,
}

export class VariantInput {
    key: &[]u8,
    payload: &[]u8,
    weight_bps: u32,
    description: &[]u8,
}

export class RuleConditionInput {
    attr_key: &[]u8,
    op: MatchOp,
    value: &[]u8,
}

export class TargetingRuleInput {
    rule_id: &[]u8,
    priority: i32,
    enabled: bool,
    conditions: &[]RuleConditionInput,
    serve_variant_key: &[]u8,
    rollout_bps: u32,
}

export class TenantOverrideInput {
    tenant_id: &[]u8,
    kind: OverrideKind,
    variant_key: &[]u8,
    reason: &[]u8,
    updated_at_ms: i64,
}

export class PrerequisiteInput {
    flag_key: &[]u8,
    required_variant_key: &[]u8,
}

export class FlagDefinitionInput {
    flag_key: &[]u8,
    description: &[]u8,
    salt: &[]u8,
    status: FlagStatus,
    default_variant_key: &[]u8,
    fallback_variant_key: &[]u8,
    rollout_bps: u32,
    variants: &[]VariantInput,
    now_ms: i64,
}

export class EvalDecision {
    alloc: std.mem.Allocator,
    flag_key: []u8,
    variant_key: []u8,
    payload: []u8,
    reason: EvalReason,
    matched_rule_id: []u8,
    bucket_bps: u32,
    flag_version: u64,
    is_fallback: bool,
    evaluated_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EvalDecision);
}

export class ExposureEventView {
    seq: u64,
    timestamp_ms: i64,
    tenant_id: []u8,
    user_id: []u8,
    flag_key: []u8,
    variant_key: []u8,
    reason: EvalReason,
    bucket_bps: u32,
    flag_version: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExposureEventList {
    alloc: std.mem.Allocator,
    items: []ExposureEventView,
    freed: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ExposureEventList);
}

export class KillSwitchEventView {
    seq: u64,
    timestamp_ms: i64,
    action: KillActionKind,
    flag_key: []u8,
    tenant_id: []u8,
    reason: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class KillSwitchEventList {
    alloc: std.mem.Allocator,
    items: []KillSwitchEventView,
    freed: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut KillSwitchEventList);
}

export class VariantStatView {
    key: []u8,
    weight_bps: u32,
    exposure_count: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FlagStatsView {
    alloc: std.mem.Allocator,
    flag_key: []u8,
    status: FlagStatus,
    version: u64,
    rollout_bps: u32,
    total_evaluations: u64,
    kill_switch_hits: u64,
    prereq_failures: u64,
    rule_hits: u64,
    override_hits: u64,
    rollout_hits: u64,
    fallback_hits: u64,
    active_tenant_kills: usize,
    variants: []VariantStatView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut FlagStatsView);
}

export class HubMetrics {
    flag_count: usize,
    active_flag_count: usize,
    killed_flag_count: usize,
    disabled_flag_count: usize,
    total_rules: usize,
    total_overrides: usize,
    total_prerequisites: usize,
    total_evaluations: u64,
    total_kill_switch_hits: u64,
    exposure_log_len: usize,
    kill_log_len: usize,
}

export class ArchiveHeader {
    magic: [4]u8,
    version: u8,
    flags: u8,
    raw_len: u64,
    compressed_len: u64,
    raw_checksum: u64,
    frame_checksum: u64,
    flag_count: u32,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    flags_restored: usize,
    rules_restored: usize,
    overrides_restored: usize,
    prerequisites_restored: usize,
    exposure_events_restored: usize,
    kill_events_restored: usize,
    raw_bytes: u64,
    compressed_bytes: u64,
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn splitMix64Mix(x_in: u64): u64;
export fn computeBucketBps(salt: &[]u8, flag_key: &[]u8, subject_key: &[]u8): u32;
export fn asciiToLower(c: u8): u8;
export fn asciiEqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn trimAsciiSpaces(s: &[]u8): &[]u8;
export fn matchCsvList(needle: &[]u8, csv: &[]u8): bool;
export fn resolveContextAttribute(ctx: EvalContext, attr_key: &[]u8): (&[]u8)?;
export fn evaluateCondition(ctx: EvalContext, attr_key: &[]u8, op: MatchOp, expected: &[]u8): bool;
export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export class VariantRecord {
    key: []u8,
    payload: []u8,
    weight_bps: u32,
    description: []u8,
    exposure_count: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RuleConditionRecord {
    attr_key: []u8,
    op: MatchOp,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TargetingRuleRecord {
    rule_id: []u8,
    priority: i32,
    enabled: bool,
    conditions: std.ArrayListUnmanaged(RuleConditionRecord),
    serve_variant_key: []u8,
    rollout_bps: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantOverrideRecord {
    tenant_id: []u8,
    kind: OverrideKind,
    variant_key: []u8,
    reason: []u8,
    updated_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantKillRecord {
    tenant_id: []u8,
    reason: []u8,
    killed_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PrerequisiteRecord {
    flag_key: []u8,
    required_variant_key: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExposureEventRecord {
    seq: u64,
    timestamp_ms: i64,
    tenant_id: []u8,
    user_id: []u8,
    flag_key: []u8,
    variant_key: []u8,
    reason: EvalReason,
    bucket_bps: u32,
    flag_version: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class KillSwitchEventRecord {
    seq: u64,
    timestamp_ms: i64,
    action: KillActionKind,
    flag_key: []u8,
    tenant_id: []u8,
    reason: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FlagRecord {
    flag_key: []u8,
    description: []u8,
    salt: []u8,
    status: FlagStatus,
    previous_status: FlagStatus,
    kill_reason: []u8,
    killed_at_ms: i64,
    version: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    default_variant_key: []u8,
    fallback_variant_key: []u8,
    rollout_bps: u32,
    variants: std.ArrayListUnmanaged(VariantRecord),
    rules: std.ArrayListUnmanaged(TargetingRuleRecord),
    overrides: std.ArrayListUnmanaged(TenantOverrideRecord),
    tenant_kills: std.ArrayListUnmanaged(TenantKillRecord),
    prerequisites: std.ArrayListUnmanaged(PrerequisiteRecord),
    total_evaluations: u64,
    kill_switch_hits: u64,
    prereq_failures: u64,
    rule_hits: u64,
    override_hits: u64,
    rollout_hits: u64,
    fallback_hits: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findVariantIndex(variant_key: &[]u8): usize?;
    fn findRuleIndex(rule_id: &[]u8): usize?;
    fn findOverrideIndex(tenant_id: &[]u8): usize?;
    fn findTenantKillIndex(tenant_id: &[]u8): usize?;
    fn findPrereqIndex(flag_key: &[]u8): usize?;
    fn selectVariantByBucket(bucket_bps: u32): usize;
}

export fn appendU8(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): !void;
export fn appendU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn appendI32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i32): !void;
export fn appendU64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn appendI64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn appendStr(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn appendU64Dec(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn appendBpsPercent(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, bps: u32): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32Le(_: auto): !u32;
    fn readI32Le(_: auto): !i32;
    fn readU64Le(_: auto): !u64;
    fn readI64Le(_: auto): !i64;
    fn readStrDup(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn computeFflFrameChecksum(frame: &[]u8): u64;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export fn serializeFlagRecord(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, flag: &FlagRecord, tenant_filter: (&[]u8)?): !void;
export fn deserializeFlagRecord(reader: &mut BinReader, alloc: std.mem.Allocator, config: EngineConfig): !FlagRecord;
export class InternalEvalHit {
    variant_index: usize,
    reason: EvalReason,
    matched_rule_id: &[]u8,
    bucket_bps: u32,
    is_fallback: bool,
}

export class FeatureFlagEngine {
    alloc: std.mem.Allocator,
    config: EngineConfig,
    flags: std.ArrayListUnmanaged(FlagRecord),
    exposure_log: std.ArrayListUnmanaged(ExposureEventRecord),
    kill_log: std.ArrayListUnmanaged(KillSwitchEventRecord),
    next_exposure_seq: u64,
    next_kill_seq: u64,
    freed: bool,
    fn init(alloc: std.mem.Allocator): !FeatureFlagEngine;
    fn initWithConfig(alloc: std.mem.Allocator, config: EngineConfig): !FeatureFlagEngine;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut FeatureFlagEngine);
    fn findFlagIndex(flag_key: &[]u8): usize?;
    fn hasFlag(flag_key: &[]u8): bool;
    fn flagCount(): usize;
    fn registerFlag(_: auto, input: FlagDefinitionInput): !u64;
    fn deleteFlag(_: auto, flag_key: &[]u8): !void;
    fn setFlagStatus(_: auto, flag_key: &[]u8, status: FlagStatus, now_ms: i64): !u64;
    fn setRolloutBps(_: auto, flag_key: &[]u8, rollout_bps: u32, now_ms: i64): !u64;
    fn updateVariantWeights(_: auto, flag_key: &[]u8, variant_keys: &[]&[]u8, weights_bps: &[]u32, now_ms: i64): !u64;
    fn rotateFlagSalt(_: auto, flag_key: &[]u8, new_salt: &[]u8, now_ms: i64): !u64;
    fn addTargetingRule(_: auto, flag_key: &[]u8, rule: TargetingRuleInput, now_ms: i64): !u64;
    fn removeTargetingRule(_: auto, flag_key: &[]u8, rule_id: &[]u8, now_ms: i64): !u64;
    fn setTargetingRuleEnabled(_: auto, flag_key: &[]u8, rule_id: &[]u8, enabled: bool, now_ms: i64): !u64;
    fn setTenantOverride(_: auto, flag_key: &[]u8, input: TenantOverrideInput): !u64;
    fn removeTenantOverride(_: auto, flag_key: &[]u8, tenant_id: &[]u8, now_ms: i64): !bool;
    fn canReachFlag(start_idx: usize, target_idx: usize, depth: usize): bool;
    fn addPrerequisite(_: auto, flag_key: &[]u8, prereq: PrerequisiteInput, now_ms: i64): !u64;
    fn removePrerequisite(_: auto, flag_key: &[]u8, prereq_flag_key: &[]u8, now_ms: i64): !bool;
    fn recordKillEvent(_: auto, action: KillActionKind, flag_key: &[]u8, tenant_id: &[]u8, reason: &[]u8, now_ms: i64): !void;
    fn emergencyKillFlag(_: auto, flag_key: &[]u8, reason: &[]u8, now_ms: i64): !u64;
    fn restoreFlag(_: auto, flag_key: &[]u8, now_ms: i64): !u64;
    fn emergencyKillTenantFlag(_: auto, flag_key: &[]u8, tenant_id: &[]u8, reason: &[]u8, now_ms: i64): !u64;
    fn restoreTenantFlag(_: auto, flag_key: &[]u8, tenant_id: &[]u8, now_ms: i64): !bool;
    fn emergencyKillAll(_: auto, reason: &[]u8, now_ms: i64): !usize;
    fn evaluateFlagInternal(flag_idx: usize, ctx: EvalContext, visited: &mut std.ArrayListUnmanaged(usize), depth: usize): !InternalEvalHit;
    fn recordExposure(_: auto, ctx: EvalContext, flag_key: &[]u8, variant_key: &[]u8, reason: EvalReason, bucket_bps: u32, flag_version: u64): !void;
    fn evaluate(_: auto, out_alloc: std.mem.Allocator, flag_key: &[]u8, ctx: EvalContext): !EvalDecision;
    fn getFlagStats(out_alloc: std.mem.Allocator, flag_key: &[]u8): !FlagStatsView;
    fn listExposures(out_alloc: std.mem.Allocator, flag_filter: (&[]u8)?, tenant_filter: (&[]u8)?, limit: usize): !ExposureEventList;
    fn listKillSwitchEvents(out_alloc: std.mem.Allocator, limit: usize): !KillSwitchEventList;
    fn getMetrics(): HubMetrics;
    fn renderMarkdownReport(out_alloc: std.mem.Allocator): ![]u8;
    fn encodeRawToFfl1Frame(out_alloc: std.mem.Allocator, raw: &[]u8, flag_count: u32, level: i32): ![]u8;
    fn serializeEngineState(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, tenant_filter: (&[]u8)?): !void;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, level: i32): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: &[]u8, level: i32): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !ArchiveImportReport;
}

