// @agent/flags — Pure-CP, zero-FFI multi-tenant AI Agent feature flags,
// deterministic FNV-1a64 progressive rollout & multivariate A/B/n experimentation,
// hierarchical targeting & prerequisite DAG cycle guard, millisecond global/tenant
// emergency kill-switch, exposure analytics, and RFC 8878 Zstd ("FFL1") cold archive
// engine for Capdux / CapClaw / CapCode production release governance.
//
// Architecture:
//   1. Deterministic FNV-1a64 + SplitMix64 Sticky Bucketing (`computeBucketBps`, 0..10000 bps):
//      - Supports `1% -> 10% -> 50% -> 100%` progressive rollout without bucket drift
//        (monotonic expansion: every tenant bucketed at 1% remains bucketed at 10%/50%/100%).
//      - Supports multivariate A/B/n weighted traffic splitting (e.g. `control: 5000 bps`,
//        `deepseek_v3: 3000 bps`, `claude_sonnet: 2000 bps`) with deterministic stickiness
//        per `(salt, flag_key, subject_key)`.
//   2. Hierarchical Targeting Rules & Prerequisite DAG Cycle Guard:
//      - Strict evaluation precedence:
//        `KillSwitchGlobal > KillSwitchTenant > FlagDisabled > PrerequisiteFailed >
//         TenantDenylist > TenantOverride > TargetingRule > PercentageRollout > DefaultFallback`.
//      - Supports targeting by tenant tier (`Free`/`Pro`/`Enterprise`), `region`, `tenant_id`,
//        `user_id`, and arbitrary custom `AttributeKv` attributes with rich operators
//        (`Equals`, `NotEquals`, `InList`, `NotInList`, `Prefix`, `Suffix`, `Contains`, `TierAtLeast`).
//      - Supports `prerequisite_flag` chains with write-time DFS cycle rejection
//        (`CyclicPrerequisite`) and eval-time visited-stack depth guards.
//   3. Millisecond Global & Tenant-Scoped Emergency Kill-Switch (`emergencyKillFlag` / `restoreFlag`):
//      - Instantly trips a faulty LLM provider or risky tool back to its safe fallback variant
//        globally, per-tenant, or hub-wide (`emergencyKillAll`), recording kill-switch & exposure
//        audit trails and rendering production Markdown ops reports (`renderMarkdownReport`).
//   4. RFC 8878 Zstd ("FFL1") Ruleset Snapshot & Cold Restore:
//      - 36-byte dual FNV-1a64 self-verifying `"FFL1"` frame compressed via `cap:pack`
//        `zstdCompressWithLevel`/`zstdDecompress`, supporting full & single-tenant export,
//        single-bit tamper detection (`ChecksumMismatch`), and atomic cross-instance restore.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const FFL_MAGIC: []const u8 = "FFL1";
pub const FFL_VERSION: u8 = 1;
pub const FFL_HEADER_SIZE: usize = 36;
pub const FFL_FLAG_ZSTD: u8 = 1;

pub const BPS_SCALE: u32 = 10_000;
pub const DEFAULT_MAX_FLAGS: usize = 1_024;
pub const DEFAULT_MAX_VARIANTS_PER_FLAG: usize = 32;
pub const DEFAULT_MAX_RULES_PER_FLAG: usize = 64;
pub const DEFAULT_MAX_CONDITIONS_PER_RULE: usize = 16;
pub const DEFAULT_MAX_OVERRIDES_PER_FLAG: usize = 4_096;
pub const DEFAULT_MAX_PREREQUISITES_PER_FLAG: usize = 16;
pub const DEFAULT_MAX_PREREQ_DEPTH: usize = 16;
pub const DEFAULT_MAX_EXPOSURE_LOG: usize = 10_000;
pub const DEFAULT_MAX_KILL_LOG: usize = 2_048;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Configuration
// ============================================================================

pub err FeatureFlagError {
    OutOfMemory,
    InvalidConfig,
    EmptyFlagKey,
    EmptyVariantKey,
    EmptySalt,
    EmptyTenantId,
    EmptyRuleId,
    EmptyAttributeKey,
    FlagAlreadyExists,
    FlagNotFound,
    FlagCapacityExceeded,
    DuplicateVariantKey,
    VariantNotFound,
    VariantCapacityExceeded,
    NoVariantsDefined,
    InvalidWeightSum,
    DuplicateRuleId,
    RuleNotFound,
    RuleCapacityExceeded,
    ConditionCapacityExceeded,
    InvalidRolloutBps,
    OverrideCapacityExceeded,
    PrerequisiteCapacityExceeded,
    DuplicatePrerequisite,
    InvalidPrerequisite,
    CyclicPrerequisite,
    MaxPrerequisiteDepthExceeded,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    UnsupportedArchiveFlags,
    ChecksumMismatch,
    CorruptArchive,
    ZstdError,
}

pub enum TenantTier: u8 {
    Free = 0,
    Pro = 1,
    Enterprise = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            TenantTier.Free => "free",
            TenantTier.Pro => "pro",
            TenantTier.Enterprise => "enterprise",
        };
    }

    pub fn rank(): u8 {
        return @intFromEnum(_);
    }

    pub static fn fromU8(v: u8): TenantTier! {
        return switch (v) {
            0 => TenantTier.Free,
            1 => TenantTier.Pro,
            2 => TenantTier.Enterprise,
            else => error.CorruptArchive,
        };
    }

    pub static fn fromStr(s: []const u8): TenantTier? {
        if (asciiEqlIgnoreCase(s, "free")) {
            return TenantTier.Free;
        }
        if (asciiEqlIgnoreCase(s, "pro")) {
            return TenantTier.Pro;
        }
        if (asciiEqlIgnoreCase(s, "enterprise")) {
            return TenantTier.Enterprise;
        }
        return null;
    }
}

pub enum FlagStatus: u8 {
    Active = 0,
    Disabled = 1,
    Killed = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            FlagStatus.Active => "active",
            FlagStatus.Disabled => "disabled",
            FlagStatus.Killed => "killed",
        };
    }

    pub static fn fromU8(v: u8): FlagStatus! {
        return switch (v) {
            0 => FlagStatus.Active,
            1 => FlagStatus.Disabled,
            2 => FlagStatus.Killed,
            else => error.CorruptArchive,
        };
    }
}

pub enum MatchOp: u8 {
    Equals = 0,
    NotEquals = 1,
    InList = 2,
    NotInList = 3,
    Prefix = 4,
    Suffix = 5,
    Contains = 6,
    TierAtLeast = 7,

    pub fn asStr(): []const u8 {
        return switch (_) {
            MatchOp.Equals => "equals",
            MatchOp.NotEquals => "not_equals",
            MatchOp.InList => "in_list",
            MatchOp.NotInList => "not_in_list",
            MatchOp.Prefix => "prefix",
            MatchOp.Suffix => "suffix",
            MatchOp.Contains => "contains",
            MatchOp.TierAtLeast => "tier_at_least",
        };
    }

    pub static fn fromU8(v: u8): MatchOp! {
        return switch (v) {
            0 => MatchOp.Equals,
            1 => MatchOp.NotEquals,
            2 => MatchOp.InList,
            3 => MatchOp.NotInList,
            4 => MatchOp.Prefix,
            5 => MatchOp.Suffix,
            6 => MatchOp.Contains,
            7 => MatchOp.TierAtLeast,
            else => error.CorruptArchive,
        };
    }
}

pub enum OverrideKind: u8 {
    AllowVariant = 0,
    Deny = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            OverrideKind.AllowVariant => "allow_variant",
            OverrideKind.Deny => "deny",
        };
    }

    pub static fn fromU8(v: u8): OverrideKind! {
        return switch (v) {
            0 => OverrideKind.AllowVariant,
            1 => OverrideKind.Deny,
            else => error.CorruptArchive,
        };
    }
}

pub enum EvalReason: u8 {
    KillSwitchGlobal = 0,
    KillSwitchTenant = 1,
    FlagDisabled = 2,
    PrerequisiteFailed = 3,
    TenantDenylist = 4,
    TenantOverride = 5,
    TargetingRule = 6,
    PercentageRollout = 7,
    DefaultFallback = 8,
    FlagNotFound = 9,

    pub fn asStr(): []const u8 {
        return switch (_) {
            EvalReason.KillSwitchGlobal => "kill_switch_global",
            EvalReason.KillSwitchTenant => "kill_switch_tenant",
            EvalReason.FlagDisabled => "flag_disabled",
            EvalReason.PrerequisiteFailed => "prerequisite_failed",
            EvalReason.TenantDenylist => "tenant_denylist",
            EvalReason.TenantOverride => "tenant_override",
            EvalReason.TargetingRule => "targeting_rule",
            EvalReason.PercentageRollout => "percentage_rollout",
            EvalReason.DefaultFallback => "default_fallback",
            EvalReason.FlagNotFound => "flag_not_found",
        };
    }

    pub static fn fromU8(v: u8): EvalReason! {
        return switch (v) {
            0 => EvalReason.KillSwitchGlobal,
            1 => EvalReason.KillSwitchTenant,
            2 => EvalReason.FlagDisabled,
            3 => EvalReason.PrerequisiteFailed,
            4 => EvalReason.TenantDenylist,
            5 => EvalReason.TenantOverride,
            6 => EvalReason.TargetingRule,
            7 => EvalReason.PercentageRollout,
            8 => EvalReason.DefaultFallback,
            9 => EvalReason.FlagNotFound,
            else => error.CorruptArchive,
        };
    }
}

pub enum KillActionKind: u8 {
    KillGlobal = 0,
    RestoreGlobal = 1,
    KillTenant = 2,
    RestoreTenant = 3,
    KillAll = 4,

    pub fn asStr(): []const u8 {
        return switch (_) {
            KillActionKind.KillGlobal => "kill_global",
            KillActionKind.RestoreGlobal => "restore_global",
            KillActionKind.KillTenant => "kill_tenant",
            KillActionKind.RestoreTenant => "restore_tenant",
            KillActionKind.KillAll => "kill_all",
        };
    }

    pub static fn fromU8(v: u8): KillActionKind! {
        return switch (v) {
            0 => KillActionKind.KillGlobal,
            1 => KillActionKind.RestoreGlobal,
            2 => KillActionKind.KillTenant,
            3 => KillActionKind.RestoreTenant,
            4 => KillActionKind.KillAll,
            else => error.CorruptArchive,
        };
    }
}

pub struct EngineConfig {
    pub max_flags: usize = DEFAULT_MAX_FLAGS,
    pub max_variants_per_flag: usize = DEFAULT_MAX_VARIANTS_PER_FLAG,
    pub max_rules_per_flag: usize = DEFAULT_MAX_RULES_PER_FLAG,
    pub max_conditions_per_rule: usize = DEFAULT_MAX_CONDITIONS_PER_RULE,
    pub max_overrides_per_flag: usize = DEFAULT_MAX_OVERRIDES_PER_FLAG,
    pub max_prerequisites_per_flag: usize = DEFAULT_MAX_PREREQUISITES_PER_FLAG,
    pub max_prereq_depth: usize = DEFAULT_MAX_PREREQ_DEPTH,
    pub max_exposure_log: usize = DEFAULT_MAX_EXPOSURE_LOG,
    pub max_kill_log: usize = DEFAULT_MAX_KILL_LOG,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_flags == 0 or
            _.max_variants_per_flag == 0 or
            _.max_rules_per_flag == 0 or
            _.max_conditions_per_rule == 0 or
            _.max_overrides_per_flag == 0 or
            _.max_prerequisites_per_flag == 0 or
            _.max_prereq_depth == 0 or
            _.max_archive_bytes < FFL_HEADER_SIZE)
        {
            return error.InvalidConfig;
        }
        if (_.zstd_level < 1 or _.zstd_level > 19) {
            return error.InvalidConfig;
        }
    }
}

// ============================================================================
// 2. Public Input / Output & View Structures (Deterministic RAII)
// ============================================================================

pub struct AttributeKv {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct EvalContext {
    pub tenant_id: []const u8,
    pub user_id: []const u8 = "",
    pub tier: TenantTier = TenantTier.Free,
    pub region: []const u8 = "",
    pub attributes: []const AttributeKv = &.{},
    pub now_ms: i64 = 0,
    pub record_exposure: bool = true,
}

pub struct VariantInput {
    pub key: []const u8,
    pub payload: []const u8 = "",
    pub weight_bps: u32 = 0,
    pub description: []const u8 = "",
}

pub struct RuleConditionInput {
    pub attr_key: []const u8,
    pub op: MatchOp,
    pub value: []const u8,
}

pub struct TargetingRuleInput {
    pub rule_id: []const u8,
    pub priority: i32 = 100,
    pub enabled: bool = true,
    pub conditions: []const RuleConditionInput = &.{},
    pub serve_variant_key: []const u8 = "",
    pub rollout_bps: u32 = BPS_SCALE,
}

pub struct TenantOverrideInput {
    pub tenant_id: []const u8,
    pub kind: OverrideKind,
    pub variant_key: []const u8 = "",
    pub reason: []const u8 = "",
    pub updated_at_ms: i64 = 0,
}

pub struct PrerequisiteInput {
    pub flag_key: []const u8,
    pub required_variant_key: []const u8,
}

pub struct FlagDefinitionInput {
    pub flag_key: []const u8,
    pub description: []const u8 = "",
    pub salt: []const u8,
    pub status: FlagStatus = FlagStatus.Active,
    pub default_variant_key: []const u8,
    pub fallback_variant_key: []const u8 = "",
    pub rollout_bps: u32 = BPS_SCALE,
    pub variants: []const VariantInput,
    pub now_ms: i64 = 0,
}

pub struct EvalDecision {
    alloc: std.mem.Allocator,
    pub flag_key: []u8,
    pub variant_key: []u8,
    pub payload: []u8,
    pub reason: EvalReason,
    pub matched_rule_id: []u8,
    pub bucket_bps: u32,
    pub flag_version: u64,
    pub is_fallback: bool,
    pub evaluated_at_ms: i64,
    freed: bool,

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        unsafe { _.alloc.free(_.flag_key); }
        unsafe { _.alloc.free(_.variant_key); }
        unsafe { _.alloc.free(_.payload); }
        unsafe { _.alloc.free(_.matched_rule_id); }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct ExposureEventView {
    pub seq: u64,
    pub timestamp_ms: i64,
    pub tenant_id: []u8,
    pub user_id: []u8,
    pub flag_key: []u8,
    pub variant_key: []u8,
    pub reason: EvalReason,
    pub bucket_bps: u32,
    pub flag_version: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.user_id); }
        unsafe { alloc.free(_.flag_key); }
        unsafe { alloc.free(_.variant_key); }
    }
}

pub struct ExposureEventList {
    alloc: std.mem.Allocator,
    pub items: []ExposureEventView,
    freed: bool,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(_.alloc);
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct KillSwitchEventView {
    pub seq: u64,
    pub timestamp_ms: i64,
    pub action: KillActionKind,
    pub flag_key: []u8,
    pub tenant_id: []u8,
    pub reason: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.flag_key); }
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.reason); }
    }
}

pub struct KillSwitchEventList {
    alloc: std.mem.Allocator,
    pub items: []KillSwitchEventView,
    freed: bool,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(_.alloc);
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct VariantStatView {
    pub key: []u8,
    pub weight_bps: u32,
    pub exposure_count: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
    }
}

pub struct FlagStatsView {
    alloc: std.mem.Allocator,
    pub flag_key: []u8,
    pub status: FlagStatus,
    pub version: u64,
    pub rollout_bps: u32,
    pub total_evaluations: u64,
    pub kill_switch_hits: u64,
    pub prereq_failures: u64,
    pub rule_hits: u64,
    pub override_hits: u64,
    pub rollout_hits: u64,
    pub fallback_hits: u64,
    pub active_tenant_kills: usize,
    pub variants: []VariantStatView,
    freed: bool,

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        unsafe { _.alloc.free(_.flag_key); }
        let i: usize = 0;
        while (i < _.variants.len) {
            _.variants[i].deinit(_.alloc);
            i += 1;
        }
        unsafe { _.alloc.free(_.variants); }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct HubMetrics {
    pub flag_count: usize,
    pub active_flag_count: usize,
    pub killed_flag_count: usize,
    pub disabled_flag_count: usize,
    pub total_rules: usize,
    pub total_overrides: usize,
    pub total_prerequisites: usize,
    pub total_evaluations: u64,
    pub total_kill_switch_hits: u64,
    pub exposure_log_len: usize,
    pub kill_log_len: usize,
}

pub struct ArchiveHeader {
    pub magic: [4]u8,
    pub version: u8,
    pub flags: u8,
    pub raw_len: u64,
    pub compressed_len: u64,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub flag_count: u32,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) {
            return BPS_SCALE;
        }
        const scaled = (_.compressed_len * @as(u64, BPS_SCALE)) / _.raw_len;
        if (scaled > @as(u64, BPS_SCALE * 10)) {
            return BPS_SCALE * 10;
        }
        return @as(u32, @intCast(scaled));
    }
}

pub struct ArchiveImportReport {
    pub flags_restored: usize,
    pub rules_restored: usize,
    pub overrides_restored: usize,
    pub prerequisites_restored: usize,
    pub exposure_events_restored: usize,
    pub kill_events_restored: usize,
    pub raw_bytes: u64,
    pub compressed_bytes: u64,
}

// ============================================================================
// 3. Deterministic FNV-1a64 + SplitMix64 Sticky Bucketing & Helpers
// ============================================================================

pub fn computeFnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]);
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]);
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

fn splitMix64Mix(x_in: u64): u64 {
    let z: u64 = x_in +% 0x9e3779b97f4a7c15;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Computes a deterministic sticky bucket in `[0, 10000)` basis points for
/// `(salt, flag_key, subject_key)` using FNV-1a64 followed by SplitMix64 avalanche
/// mixing. Guaranteed monotonic under progressive rollout expansion (`bucket < rollout_bps`).
pub fn computeBucketBps(salt: []const u8, flag_key: []const u8, subject_key: []const u8): u32 {
    let h: u64 = FNV_OFFSET_BASIS;
    h = fnv1a64Update(h, salt);
    h = fnv1a64Update(h, ":");
    h = fnv1a64Update(h, flag_key);
    h = fnv1a64Update(h, ":");
    h = fnv1a64Update(h, subject_key);
    const mixed = splitMix64Mix(h);
    return @as(u32, @intCast(mixed % @as(u64, BPS_SCALE)));
}

fn asciiToLower(c: u8): u8 {
    if (c >= 'A' and c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (asciiToLower(a[i]) != asciiToLower(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn trimAsciiSpaces(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and (s[start] == ' ' or s[start] == '\t' or s[start] == '\r' or s[start] == '\n')) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start and (s[end - 1] == ' ' or s[end - 1] == '\t' or s[end - 1] == '\r' or s[end - 1] == '\n')) {
        end -= 1;
    }
    return s[start..end];
}

fn matchCsvList(needle: []const u8, csv: []const u8): bool {
    let pos: usize = 0;
    while (pos <= csv.len) {
        let next = pos;
        while (next < csv.len and csv[next] != ',') {
            next += 1;
        }
        const token = trimAsciiSpaces(csv[pos..next]);
        if (token.len > 0 and std.mem.eql(u8, needle, token)) {
            return true;
        }
        if (next >= csv.len) {
            break;
        }
        pos = next + 1;
    }
    return false;
}

fn resolveContextAttribute(ctx: EvalContext, attr_key: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, attr_key, "tenant_id")) {
        return ctx.tenant_id;
    }
    if (std.mem.eql(u8, attr_key, "user_id")) {
        return ctx.user_id;
    }
    if (std.mem.eql(u8, attr_key, "tier")) {
        return ctx.tier.asStr();
    }
    if (std.mem.eql(u8, attr_key, "region")) {
        return ctx.region;
    }
    let i: usize = 0;
    while (i < ctx.attributes.len) {
        if (std.mem.eql(u8, ctx.attributes[i].key, attr_key)) {
            return ctx.attributes[i].value;
        }
        i += 1;
    }
    return null;
}

pub fn evaluateCondition(ctx: EvalContext, attr_key: []const u8, op: MatchOp, expected: []const u8): bool {
    if (op == MatchOp.TierAtLeast) {
        const req_tier = TenantTier.fromStr(trimAsciiSpaces(expected)) orelse return false;
        return ctx.tier.rank() >= req_tier.rank();
    }

    const actual_opt = resolveContextAttribute(ctx, attr_key);
    const actual = actual_opt orelse {
        return op == MatchOp.NotEquals or op == MatchOp.NotInList;
    };

    return switch (op) {
        MatchOp.Equals => std.mem.eql(u8, actual, expected),
        MatchOp.NotEquals => !std.mem.eql(u8, actual, expected),
        MatchOp.InList => matchCsvList(actual, expected),
        MatchOp.NotInList => !matchCsvList(actual, expected),
        MatchOp.Prefix => std.mem.startsWith(u8, actual, expected),
        MatchOp.Suffix => std.mem.endsWith(u8, actual, expected),
        MatchOp.Contains => std.mem.indexOf(u8, actual, expected) != null,
        MatchOp.TierAtLeast => false,
    };
}

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return unsafe { alloc.dupe(u8, s) } catch return error.OutOfMemory;
}

// ============================================================================
// 4. Internal Storage Models (Explicit Allocator, Zero-Leak)
// ============================================================================

struct VariantRecord {
    key: []u8,
    payload: []u8,
    weight_bps: u32,
    description: []u8,
    exposure_count: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.payload); }
        unsafe { alloc.free(_.description); }
    }
}

struct RuleConditionRecord {
    attr_key: []u8,
    op: MatchOp,
    value: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.attr_key); }
        unsafe { alloc.free(_.value); }
    }
}

struct TargetingRuleRecord {
    rule_id: []u8,
    priority: i32,
    enabled: bool,
    conditions: ManagedVec<RuleConditionRecord>,
    serve_variant_key: []u8,
    rollout_bps: u32,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.rule_id); }
        let i: usize = 0;
        while (i < _.conditions.items.len) {
            _.conditions.items[i].deinit(alloc);
            i += 1;
        }
        _.conditions.deinit();
        unsafe { alloc.free(_.serve_variant_key); }
    }
}

struct TenantOverrideRecord {
    tenant_id: []u8,
    kind: OverrideKind,
    variant_key: []u8,
    reason: []u8,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.variant_key); }
        unsafe { alloc.free(_.reason); }
    }
}

struct TenantKillRecord {
    tenant_id: []u8,
    reason: []u8,
    killed_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.reason); }
    }
}

struct PrerequisiteRecord {
    flag_key: []u8,
    required_variant_key: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.flag_key); }
        unsafe { alloc.free(_.required_variant_key); }
    }
}

struct ExposureEventRecord {
    seq: u64,
    timestamp_ms: i64,
    tenant_id: []u8,
    user_id: []u8,
    flag_key: []u8,
    variant_key: []u8,
    reason: EvalReason,
    bucket_bps: u32,
    flag_version: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.user_id); }
        unsafe { alloc.free(_.flag_key); }
        unsafe { alloc.free(_.variant_key); }
    }
}

struct KillSwitchEventRecord {
    seq: u64,
    timestamp_ms: i64,
    action: KillActionKind,
    flag_key: []u8,
    tenant_id: []u8,
    reason: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.flag_key); }
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.reason); }
    }
}

struct FlagRecord {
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
    variants: ManagedVec<VariantRecord>,
    rules: ManagedVec<TargetingRuleRecord>,
    overrides: ManagedVec<TenantOverrideRecord>,
    tenant_kills: ManagedVec<TenantKillRecord>,
    prerequisites: ManagedVec<PrerequisiteRecord>,
    total_evaluations: u64,
    kill_switch_hits: u64,
    prereq_failures: u64,
    rule_hits: u64,
    override_hits: u64,
    rollout_hits: u64,
    fallback_hits: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.flag_key); }
        unsafe { alloc.free(_.description); }
        unsafe { alloc.free(_.salt); }
        unsafe { alloc.free(_.kill_reason); }
        unsafe { alloc.free(_.default_variant_key); }
        unsafe { alloc.free(_.fallback_variant_key); }

        let i: usize = 0;
        while (i < _.variants.items.len) {
            _.variants.items[i].deinit(alloc);
            i += 1;
        }
        _.variants.deinit();

        let r: usize = 0;
        while (r < _.rules.items.len) {
            _.rules.items[r].deinit(alloc);
            r += 1;
        }
        _.rules.deinit();

        let o: usize = 0;
        while (o < _.overrides.items.len) {
            _.overrides.items[o].deinit(alloc);
            o += 1;
        }
        _.overrides.deinit();

        let k: usize = 0;
        while (k < _.tenant_kills.items.len) {
            _.tenant_kills.items[k].deinit(alloc);
            k += 1;
        }
        _.tenant_kills.deinit();

        let p: usize = 0;
        while (p < _.prerequisites.items.len) {
            _.prerequisites.items[p].deinit(alloc);
            p += 1;
        }
        _.prerequisites.deinit();
    }

    fn findVariantIndex(variant_key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.variants.items.len) {
            if (std.mem.eql(u8, _.variants.items[i].key, variant_key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findRuleIndex(rule_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            if (std.mem.eql(u8, _.rules.items[i].rule_id, rule_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findOverrideIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.overrides.items.len) {
            if (std.mem.eql(u8, _.overrides.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findTenantKillIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenant_kills.items.len) {
            if (std.mem.eql(u8, _.tenant_kills.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findPrereqIndex(flag_key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.prerequisites.items.len) {
            if (std.mem.eql(u8, _.prerequisites.items[i].flag_key, flag_key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn selectVariantByBucket(bucket_bps: u32): usize {
        let cumulative: u32 = 0;
        let i: usize = 0;
        while (i < _.variants.items.len) {
            const w = _.variants.items[i].weight_bps;
            if (w > 0) {
                cumulative += w;
                if (bucket_bps < cumulative) {
                    return i;
                }
            }
            i += 1;
        }
        return _.findVariantIndex(_.default_variant_key) orelse 0;
    }
}

// ============================================================================
// 5. Binary Serialization & "FFL1" Frame Verification Helpers
// ============================================================================

fn appendU8(buf: *OwnedBytes, alloc: std.mem.Allocator, v: u8): void! {
    buf.appendByte(v) catch return error.OutOfMemory;
}

fn appendU32Le(buf: *OwnedBytes, alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, v, .little);
    buf.appendSlice(&tmp) catch return error.OutOfMemory;
}

fn appendI32Le(buf: *OwnedBytes, alloc: std.mem.Allocator, v: i32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(i32, &tmp, v, .little);
    buf.appendSlice(&tmp) catch return error.OutOfMemory;
}

fn appendU64Le(buf: *OwnedBytes, alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(u64, &tmp, v, .little);
    buf.appendSlice(&tmp) catch return error.OutOfMemory;
}

fn appendI64Le(buf: *OwnedBytes, alloc: std.mem.Allocator, v: i64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(i64, &tmp, v, .little);
    buf.appendSlice(&tmp) catch return error.OutOfMemory;
}

fn appendStr(buf: *OwnedBytes, alloc: std.mem.Allocator, s: []const u8): void! {
    appendU32Le(buf, alloc, @as(u32, @intCast(s.len)))?;
    if (s.len > 0) {
        buf.appendSlice(s) catch return error.OutOfMemory;
    }
}

fn appendU64Dec(buf: *OwnedBytes, alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return error.OutOfMemory;
    buf.appendSlice(s) catch return error.OutOfMemory;
}

fn appendBpsPercent(buf: *OwnedBytes, alloc: std.mem.Allocator, bps: u32): void! {
    const whole = bps / 100;
    const frac = bps % 100;
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}.{d:0>2}%", .{ whole, frac }) catch return error.OutOfMemory;
    buf.appendSlice(s) catch return error.OutOfMemory;
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readI32Le(*_): i32! {
        if (_.pos + 4 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = std.mem.readInt(i32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64Le(*_): i64! {
        if (_.pos + 8 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readStrDup(*_, alloc: std.mem.Allocator): []u8! {
        const len = @as(usize, _.readU32Le()?);
        if (_.pos + len > _.data.len) {
            return error.CorruptArchive;
        }
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return dupSlice(alloc, slice);
    }
}

fn computeFflFrameChecksum(frame: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < frame.len) {
        const b: u8 = if (i >= 24 and i < 32) 0 else frame[i];
        h ^= @as(u64, b);
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

/// Parses and validates the 36-byte `"FFL1"` dual FNV-1a64 archive header without
/// decompressing the payload. Detects any single-bit tamper in header or compressed body.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < FFL_HEADER_SIZE) {
        return error.ArchiveTooSmall;
    }
    if (!std.mem.eql(u8, archive[0..4], FFL_MAGIC)) {
        return error.InvalidArchiveMagic;
    }
    const ver = archive[4];
    if (ver != FFL_VERSION) {
        return error.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    if (flags != FFL_FLAG_ZSTD) {
        return error.UnsupportedArchiveFlags;
    }

    const raw_len = @as(u64, std.mem.readInt(u32, archive[8..12][0..4], .little));
    const comp_len = @as(u64, std.mem.readInt(u32, archive[12..16][0..4], .little));
    const raw_checksum = std.mem.readInt(u64, archive[16..24][0..8], .little);
    const frame_checksum = std.mem.readInt(u64, archive[24..32][0..8], .little);
    const flag_count = std.mem.readInt(u32, archive[32..36][0..4], .little);

    if (@as(u64, archive.len) != @as(u64, FFL_HEADER_SIZE) + comp_len) {
        return error.CorruptArchive;
    }
    const actual_frame_checksum = computeFflFrameChecksum(archive);
    if (actual_frame_checksum != frame_checksum) {
        return error.ChecksumMismatch;
    }

    let magic_arr: [4]u8 = undefined;
    @memcpy(&magic_arr, archive[0..4]);

    return ArchiveHeader {
        magic: magic_arr,
        version: ver,
        flags: flags,
        raw_len: raw_len,
        compressed_len: comp_len,
        raw_checksum: raw_checksum,
        frame_checksum: frame_checksum,
        flag_count: flag_count,
    };
}

fn serializeFlagRecord(
    buf: *OwnedBytes,
    alloc: std.mem.Allocator,
    flag: *const FlagRecord,
    tenant_filter: ([]const u8)?,
): void! {
    appendStr(buf, alloc, flag.flag_key)?;
    appendStr(buf, alloc, flag.description)?;
    appendStr(buf, alloc, flag.salt)?;
    appendU8(buf, alloc, @intFromEnum(flag.status))?;
    appendU8(buf, alloc, @intFromEnum(flag.previous_status))?;
    appendStr(buf, alloc, flag.kill_reason)?;
    appendI64Le(buf, alloc, flag.killed_at_ms)?;
    appendU64Le(buf, alloc, flag.version)?;
    appendI64Le(buf, alloc, flag.created_at_ms)?;
    appendI64Le(buf, alloc, flag.updated_at_ms)?;
    appendStr(buf, alloc, flag.default_variant_key)?;
    appendStr(buf, alloc, flag.fallback_variant_key)?;
    appendU32Le(buf, alloc, flag.rollout_bps)?;

    // Variants
    appendU32Le(buf, alloc, @as(u32, @intCast(flag.variants.items.len)))?;
    let vi: usize = 0;
    while (vi < flag.variants.items.len) {
        const v = &flag.variants.items[vi];
        appendStr(buf, alloc, v.key)?;
        appendStr(buf, alloc, v.payload)?;
        appendU32Le(buf, alloc, v.weight_bps)?;
        appendStr(buf, alloc, v.description)?;
        appendU64Le(buf, alloc, v.exposure_count)?;
        vi += 1;
    }

    // Targeting rules
    appendU32Le(buf, alloc, @as(u32, @intCast(flag.rules.items.len)))?;
    let ri: usize = 0;
    while (ri < flag.rules.items.len) {
        const r = &flag.rules.items[ri];
        appendStr(buf, alloc, r.rule_id)?;
        appendI32Le(buf, alloc, r.priority)?;
        appendU8(buf, alloc, if (r.enabled) 1 else 0)?;
        appendStr(buf, alloc, r.serve_variant_key)?;
        appendU32Le(buf, alloc, r.rollout_bps)?;
        appendU32Le(buf, alloc, @as(u32, @intCast(r.conditions.items.len)))?;
        let ci: usize = 0;
        while (ci < r.conditions.items.len) {
            const c = &r.conditions.items[ci];
            appendStr(buf, alloc, c.attr_key)?;
            appendU8(buf, alloc, @intFromEnum(c.op))?;
            appendStr(buf, alloc, c.value)?;
            ci += 1;
        }
        ri += 1;
    }

    // Tenant overrides (optionally filtered to a single tenant)
    let ov_count: u32 = 0;
    let oi: usize = 0;
    while (oi < flag.overrides.items.len) {
        if (tf := tenant_filter) {
            if (std.mem.eql(u8, flag.overrides.items[oi].tenant_id, tf)) {
                ov_count += 1;
            }
        } else {
            ov_count += 1;
        }
        oi += 1;
    }
    appendU32Le(buf, alloc, ov_count)?;
    oi = 0;
    while (oi < flag.overrides.items.len) {
        const o = &flag.overrides.items[oi];
        const include = if (tf := tenant_filter) std.mem.eql(u8, o.tenant_id, tf) else true;
        if (include) {
            appendStr(buf, alloc, o.tenant_id)?;
            appendU8(buf, alloc, @intFromEnum(o.kind))?;
            appendStr(buf, alloc, o.variant_key)?;
            appendStr(buf, alloc, o.reason)?;
            appendI64Le(buf, alloc, o.updated_at_ms)?;
        }
        oi += 1;
    }

    // Tenant kills (optionally filtered to a single tenant)
    let tk_count: u32 = 0;
    let ki: usize = 0;
    while (ki < flag.tenant_kills.items.len) {
        if (tf := tenant_filter) {
            if (std.mem.eql(u8, flag.tenant_kills.items[ki].tenant_id, tf)) {
                tk_count += 1;
            }
        } else {
            tk_count += 1;
        }
        ki += 1;
    }
    appendU32Le(buf, alloc, tk_count)?;
    ki = 0;
    while (ki < flag.tenant_kills.items.len) {
        const tk = &flag.tenant_kills.items[ki];
        const include = if (tf := tenant_filter) std.mem.eql(u8, tk.tenant_id, tf) else true;
        if (include) {
            appendStr(buf, alloc, tk.tenant_id)?;
            appendStr(buf, alloc, tk.reason)?;
            appendI64Le(buf, alloc, tk.killed_at_ms)?;
        }
        ki += 1;
    }

    // Prerequisites
    appendU32Le(buf, alloc, @as(u32, @intCast(flag.prerequisites.items.len)))?;
    let pi: usize = 0;
    while (pi < flag.prerequisites.items.len) {
        const p = &flag.prerequisites.items[pi];
        appendStr(buf, alloc, p.flag_key)?;
        appendStr(buf, alloc, p.required_variant_key)?;
        pi += 1;
    }

    // Telemetry counters
    appendU64Le(buf, alloc, flag.total_evaluations)?;
    appendU64Le(buf, alloc, flag.kill_switch_hits)?;
    appendU64Le(buf, alloc, flag.prereq_failures)?;
    appendU64Le(buf, alloc, flag.rule_hits)?;
    appendU64Le(buf, alloc, flag.override_hits)?;
    appendU64Le(buf, alloc, flag.rollout_hits)?;
    appendU64Le(buf, alloc, flag.fallback_hits)?;
}

fn deserializeFlagRecord(
    reader: *BinReader,
    alloc: std.mem.Allocator,
    config: EngineConfig,
): FlagRecord! {
    const flag_key = reader.readStrDup(alloc)?;
    errdefer unsafe { alloc.free(flag_key); }
    if (flag_key.len == 0) {
        return error.CorruptArchive;
    }
    const description = reader.readStrDup(alloc)?;
    errdefer unsafe { alloc.free(description); }
    const salt = reader.readStrDup(alloc)?;
    errdefer unsafe { alloc.free(salt); }
    if (salt.len == 0) {
        return error.CorruptArchive;
    }
    const status = FlagStatus.fromU8(reader.readU8()?)?;
    const previous_status = FlagStatus.fromU8(reader.readU8()?)?;
    const kill_reason = reader.readStrDup(alloc)?;
    errdefer unsafe { alloc.free(kill_reason); }
    const killed_at_ms = reader.readI64Le()?;
    const version = reader.readU64Le()?;
    const created_at_ms = reader.readI64Le()?;
    const updated_at_ms = reader.readI64Le()?;
    const default_variant_key = reader.readStrDup(alloc)?;
    errdefer unsafe { alloc.free(default_variant_key); }
    const fallback_variant_key = reader.readStrDup(alloc)?;
    errdefer unsafe { alloc.free(fallback_variant_key); }
    const rollout_bps = reader.readU32Le()?;
    if (rollout_bps > BPS_SCALE) {
        return error.CorruptArchive;
    }

    let variants = ManagedVec<VariantRecord>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < variants.items.len) {
            variants.items[k].deinit(alloc);
            k += 1;
        }
        variants.deinit();
    }
    const var_cnt = @as(usize, reader.readU32Le()?);
    if (var_cnt == 0 or var_cnt > config.max_variants_per_flag) {
        return error.CorruptArchive;
    }
    let vi: usize = 0;
    while (vi < var_cnt) {
        const vk = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(vk); }
        const vp = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(vp); }
        const vw = reader.readU32Le()?;
        const vd = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(vd); }
        const ve = reader.readU64Le()?;
        variants.push(VariantRecord {
            key: vk,
            payload: vp,
            weight_bps: vw,
            description: vd,
            exposure_count: ve,
        }) catch return error.OutOfMemory;
        vi += 1;
    }

    let rules = ManagedVec<TargetingRuleRecord>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < rules.items.len) {
            rules.items[k].deinit(alloc);
            k += 1;
        }
        rules.deinit();
    }
    const rule_cnt = @as(usize, reader.readU32Le()?);
    if (rule_cnt > config.max_rules_per_flag) {
        return error.CorruptArchive;
    }
    let ri: usize = 0;
    while (ri < rule_cnt) {
        const rid = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(rid); }
        const prio = reader.readI32Le()?;
        const en_byte = reader.readU8()?;
        if (en_byte > 1) {
            return error.CorruptArchive;
        }
        const serve_vk = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(serve_vk); }
        const r_bps = reader.readU32Le()?;
        if (r_bps > BPS_SCALE) {
            return error.CorruptArchive;
        }
        const cond_cnt = @as(usize, reader.readU32Le()?);
        if (cond_cnt > config.max_conditions_per_rule) {
            return error.CorruptArchive;
        }
        let conds = ManagedVec<RuleConditionRecord>.init(alloc);
        errdefer {
            let ck: usize = 0;
            while (ck < conds.items.len) {
                conds.items[ck].deinit(alloc);
                ck += 1;
            }
            conds.deinit();
        }
        let ci: usize = 0;
        while (ci < cond_cnt) {
            const ak = reader.readStrDup(alloc)?;
            errdefer unsafe { alloc.free(ak); }
            const op = MatchOp.fromU8(reader.readU8()?)?;
            const cv = reader.readStrDup(alloc)?;
            errdefer unsafe { alloc.free(cv); }
            conds.push(RuleConditionRecord {
                attr_key: ak,
                op: op,
                value: cv,
            }) catch return error.OutOfMemory;
            ci += 1;
        }
        rules.push(TargetingRuleRecord {
            rule_id: rid,
            priority: prio,
            enabled: en_byte == 1,
            conditions: conds,
            serve_variant_key: serve_vk,
            rollout_bps: r_bps,
        }) catch return error.OutOfMemory;
        ri += 1;
    }

    let overrides = ManagedVec<TenantOverrideRecord>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < overrides.items.len) {
            overrides.items[k].deinit(alloc);
            k += 1;
        }
        overrides.deinit();
    }
    const ov_cnt = @as(usize, reader.readU32Le()?);
    if (ov_cnt > config.max_overrides_per_flag) {
        return error.CorruptArchive;
    }
    let oi: usize = 0;
    while (oi < ov_cnt) {
        const tid = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(tid); }
        const kind = OverrideKind.fromU8(reader.readU8()?)?;
        const vk = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(vk); }
        const rsn = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(rsn); }
        const upd = reader.readI64Le()?;
        overrides.push(TenantOverrideRecord {
            tenant_id: tid,
            kind: kind,
            variant_key: vk,
            reason: rsn,
            updated_at_ms: upd,
        }) catch return error.OutOfMemory;
        oi += 1;
    }

    let tenant_kills = ManagedVec<TenantKillRecord>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < tenant_kills.items.len) {
            tenant_kills.items[k].deinit(alloc);
            k += 1;
        }
        tenant_kills.deinit();
    }
    const tk_cnt = @as(usize, reader.readU32Le()?);
    if (tk_cnt > config.max_overrides_per_flag) {
        return error.CorruptArchive;
    }
    let ki: usize = 0;
    while (ki < tk_cnt) {
        const tid = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(tid); }
        const rsn = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(rsn); }
        const kat = reader.readI64Le()?;
        tenant_kills.push(TenantKillRecord {
            tenant_id: tid,
            reason: rsn,
            killed_at_ms: kat,
        }) catch return error.OutOfMemory;
        ki += 1;
    }

    let prerequisites = ManagedVec<PrerequisiteRecord>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < prerequisites.items.len) {
            prerequisites.items[k].deinit(alloc);
            k += 1;
        }
        prerequisites.deinit();
    }
    const pr_cnt = @as(usize, reader.readU32Le()?);
    if (pr_cnt > config.max_prerequisites_per_flag) {
        return error.CorruptArchive;
    }
    let pi: usize = 0;
    while (pi < pr_cnt) {
        const pfk = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(pfk); }
        const pvk = reader.readStrDup(alloc)?;
        errdefer unsafe { alloc.free(pvk); }
        prerequisites.push(PrerequisiteRecord {
            flag_key: pfk,
            required_variant_key: pvk,
        }) catch return error.OutOfMemory;
        pi += 1;
    }

    const total_evals = reader.readU64Le()?;
    const kill_hits = reader.readU64Le()?;
    const prereq_fails = reader.readU64Le()?;
    const rule_hits = reader.readU64Le()?;
    const ov_hits = reader.readU64Le()?;
    const rollout_hits = reader.readU64Le()?;
    const fallback_hits = reader.readU64Le()?;

    return FlagRecord {
        flag_key: flag_key,
        description: description,
        salt: salt,
        status: status,
        previous_status: previous_status,
        kill_reason: kill_reason,
        killed_at_ms: killed_at_ms,
        version: version,
        created_at_ms: created_at_ms,
        updated_at_ms: updated_at_ms,
        default_variant_key: default_variant_key,
        fallback_variant_key: fallback_variant_key,
        rollout_bps: rollout_bps,
        variants: variants,
        rules: rules,
        overrides: overrides,
        tenant_kills: tenant_kills,
        prerequisites: prerequisites,
        total_evaluations: total_evals,
        kill_switch_hits: kill_hits,
        prereq_failures: prereq_fails,
        rule_hits: rule_hits,
        override_hits: ov_hits,
        rollout_hits: rollout_hits,
        fallback_hits: fallback_hits,
    };
}

// ============================================================================
// 6. Multi-Tenant FeatureFlagEngine (Core Runtime)
// ============================================================================

struct InternalEvalHit {
    variant_index: usize,
    reason: EvalReason,
    matched_rule_id: []const u8,
    bucket_bps: u32,
    is_fallback: bool,
}

pub struct FeatureFlagEngine {
    alloc: std.mem.Allocator,
    config: EngineConfig,
    flags: ManagedVec<FlagRecord>,
    exposure_log: ManagedVec<ExposureEventRecord>,
    kill_log: ManagedVec<KillSwitchEventRecord>,
    next_exposure_seq: u64,
    next_kill_seq: u64,
    freed: bool,

    pub static fn init(alloc: std.mem.Allocator): FeatureFlagEngine! {
        return FeatureFlagEngine.initWithConfig(alloc, EngineConfig {});
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: EngineConfig): FeatureFlagEngine! {
        config.validate()?;
        return FeatureFlagEngine {
            alloc: alloc,
            config: config,
            flags: ManagedVec<FlagRecord>.init(alloc),
            exposure_log: ManagedVec<ExposureEventRecord>.init(alloc),
            kill_log: ManagedVec<KillSwitchEventRecord>.init(alloc),
            next_exposure_seq: 1,
            next_kill_seq: 1,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        let i: usize = 0;
        while (i < _.flags.items.len) {
            _.flags.items[i].deinit(_.alloc);
            i += 1;
        }
        _.flags.deinit();

        let e: usize = 0;
        while (e < _.exposure_log.items.len) {
            _.exposure_log.items[e].deinit(_.alloc);
            e += 1;
        }
        _.exposure_log.deinit();

        let k: usize = 0;
        while (k < _.kill_log.items.len) {
            _.kill_log.items[k].deinit(_.alloc);
            k += 1;
        }
        _.kill_log.deinit();

        _.freed = true;
    }

    ~init() {
        _.deinit();
    }

    fn findFlagIndex(flag_key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.flags.items.len) {
            if (std.mem.eql(u8, _.flags.items[i].flag_key, flag_key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn hasFlag(flag_key: []const u8): bool {
        return _.findFlagIndex(flag_key) != null;
    }

    pub fn flagCount(): usize {
        return _.flags.items.len;
    }

    // ------------------------------------------------------------------------
    // 6.1 Flag Definition, Progressive Rollout & Variant Weight Management
    // ------------------------------------------------------------------------

    pub fn registerFlag(*_, input: FlagDefinitionInput): u64! {
        if (input.flag_key.len == 0) {
            return error.EmptyFlagKey;
        }
        if (input.salt.len == 0) {
            return error.EmptySalt;
        }
        if (input.default_variant_key.len == 0) {
            return error.EmptyVariantKey;
        }
        if (input.rollout_bps > BPS_SCALE) {
            return error.InvalidRolloutBps;
        }
        if (input.variants.len == 0) {
            return error.NoVariantsDefined;
        }
        if (input.variants.len > _.config.max_variants_per_flag) {
            return error.VariantCapacityExceeded;
        }
        if (_.findFlagIndex(input.flag_key) != null) {
            return error.FlagAlreadyExists;
        }
        if (_.flags.items.len >= _.config.max_flags) {
            return error.FlagCapacityExceeded;
        }

        const fb_key = if (input.fallback_variant_key.len > 0) input.fallback_variant_key else input.default_variant_key;

        // Validate variants: non-empty keys, no duplicates, weight sum <= 10000, default & fallback exist
        let weight_sum: u64 = 0;
        let has_default = false;
        let has_fallback = false;
        let vi: usize = 0;
        while (vi < input.variants.len) {
            const v = input.variants[vi];
            if (v.key.len == 0) {
                return error.EmptyVariantKey;
            }
            let vj: usize = 0;
            while (vj < vi) {
                if (std.mem.eql(u8, input.variants[vj].key, v.key)) {
                    return error.DuplicateVariantKey;
                }
                vj += 1;
            }
            weight_sum += @as(u64, v.weight_bps);
            if (std.mem.eql(u8, v.key, input.default_variant_key)) {
                has_default = true;
            }
            if (std.mem.eql(u8, v.key, fb_key)) {
                has_fallback = true;
            }
            vi += 1;
        }
        if (weight_sum > @as(u64, BPS_SCALE)) {
            return error.InvalidWeightSum;
        }
        if (!has_default or !has_fallback) {
            return error.VariantNotFound;
        }

        // Allocate owned strings & variant list
        const fkey_dup = dupSlice(_.alloc, input.flag_key)?;
        errdefer unsafe { _.alloc.free(fkey_dup); }
        const desc_dup = dupSlice(_.alloc, input.description)?;
        errdefer unsafe { _.alloc.free(desc_dup); }
        const salt_dup = dupSlice(_.alloc, input.salt)?;
        errdefer unsafe { _.alloc.free(salt_dup); }
        const kill_reason_dup = dupSlice(_.alloc, "")?;
        errdefer unsafe { _.alloc.free(kill_reason_dup); }
        const def_vk_dup = dupSlice(_.alloc, input.default_variant_key)?;
        errdefer unsafe { _.alloc.free(def_vk_dup); }
        const fb_vk_dup = dupSlice(_.alloc, fb_key)?;
        errdefer unsafe { _.alloc.free(fb_vk_dup); }

        let variants_list = ManagedVec<VariantRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < variants_list.items.len) {
                variants_list.items[k].deinit(_.alloc);
                k += 1;
            }
            variants_list.deinit();
        }

        vi = 0;
        while (vi < input.variants.len) {
            const v = input.variants[vi];
            const vk = dupSlice(_.alloc, v.key)?;
            errdefer unsafe { _.alloc.free(vk); }
            const vp = dupSlice(_.alloc, v.payload)?;
            errdefer unsafe { _.alloc.free(vp); }
            const vd = dupSlice(_.alloc, v.description)?;
            errdefer unsafe { _.alloc.free(vd); }
            variants_list.push(VariantRecord {
                key: vk,
                payload: vp,
                weight_bps: v.weight_bps,
                description: vd,
                exposure_count: 0,
            }) catch return error.OutOfMemory;
            vi += 1;
        }

        _.flags.push(FlagRecord {
            flag_key: fkey_dup,
            description: desc_dup,
            salt: salt_dup,
            status: input.status,
            previous_status: input.status,
            kill_reason: kill_reason_dup,
            killed_at_ms: 0,
            version: 1,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
            default_variant_key: def_vk_dup,
            fallback_variant_key: fb_vk_dup,
            rollout_bps: input.rollout_bps,
            variants: variants_list,
            rules: ManagedVec<TargetingRuleRecord>.init(_.alloc),
            overrides: ManagedVec<TenantOverrideRecord>.init(_.alloc),
            tenant_kills: ManagedVec<TenantKillRecord>.init(_.alloc),
            prerequisites: ManagedVec<PrerequisiteRecord>.init(_.alloc),
            total_evaluations: 0,
            kill_switch_hits: 0,
            prereq_failures: 0,
            rule_hits: 0,
            override_hits: 0,
            rollout_hits: 0,
            fallback_hits: 0,
        }) catch return error.OutOfMemory;

        return 1;
    }

    pub fn deleteFlag(*_, flag_key: []const u8): void! {
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let removed = _.flags.orderedRemove(idx).?;
        removed.deinit(_.alloc);
    }

    pub fn setFlagStatus(*_, flag_key: []const u8, status: FlagStatus, now_ms: i64): u64! {
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        f.status = status;
        if (status != FlagStatus.Killed) {
            f.previous_status = status;
        }
        f.version += 1;
        f.updated_at_ms = now_ms;
        return f.version;
    }

    pub fn setRolloutBps(*_, flag_key: []const u8, rollout_bps: u32, now_ms: i64): u64! {
        if (rollout_bps > BPS_SCALE) {
            return error.InvalidRolloutBps;
        }
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        f.rollout_bps = rollout_bps;
        f.version += 1;
        f.updated_at_ms = now_ms;
        return f.version;
    }

    pub fn updateVariantWeights(
        *_,
        flag_key: []const u8,
        variant_keys: []const []const u8,
        weights_bps: []const u32,
        now_ms: i64,
    ): u64! {
        if (variant_keys.len != weights_bps.len or variant_keys.len == 0) {
            return error.InvalidConfig;
        }
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];

        let sum: u64 = 0;
        let i: usize = 0;
        while (i < variant_keys.len) {
            if (f.findVariantIndex(variant_keys[i]) == null) {
                return error.VariantNotFound;
            }
            sum += @as(u64, weights_bps[i]);
            i += 1;
        }
        if (sum > @as(u64, BPS_SCALE)) {
            return error.InvalidWeightSum;
        }

        // Zero all weights then apply specified weights
        let vi: usize = 0;
        while (vi < f.variants.items.len) {
            f.variants.items[vi].weight_bps = 0;
            vi += 1;
        }
        i = 0;
        while (i < variant_keys.len) {
            const vidx = f.findVariantIndex(variant_keys[i]) orelse return error.VariantNotFound;
            f.variants.items[vidx].weight_bps = weights_bps[i];
            i += 1;
        }
        f.version += 1;
        f.updated_at_ms = now_ms;
        return f.version;
    }

    pub fn rotateFlagSalt(*_, flag_key: []const u8, new_salt: []const u8, now_ms: i64): u64! {
        if (new_salt.len == 0) {
            return error.EmptySalt;
        }
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        const dup_salt = dupSlice(_.alloc, new_salt)?;
        unsafe { _.alloc.free(f.salt); }
        f.salt = dup_salt;
        f.version += 1;
        f.updated_at_ms = now_ms;
        return f.version;
    }

    // ------------------------------------------------------------------------
    // 6.2 Targeting Rules (Hierarchical Priority Evaluation)
    // ------------------------------------------------------------------------

    pub fn addTargetingRule(*_, flag_key: []const u8, rule: TargetingRuleInput, now_ms: i64): u64! {
        if (rule.rule_id.len == 0) {
            return error.EmptyRuleId;
        }
        if (rule.rollout_bps > BPS_SCALE) {
            return error.InvalidRolloutBps;
        }
        if (rule.conditions.len > _.config.max_conditions_per_rule) {
            return error.ConditionCapacityExceeded;
        }
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];

        if (f.findRuleIndex(rule.rule_id) != null) {
            return error.DuplicateRuleId;
        }
        if (f.rules.items.len >= _.config.max_rules_per_flag) {
            return error.RuleCapacityExceeded;
        }
        if (rule.serve_variant_key.len > 0 and f.findVariantIndex(rule.serve_variant_key) == null) {
            return error.VariantNotFound;
        }

        let ci: usize = 0;
        while (ci < rule.conditions.len) {
            if (rule.conditions[ci].attr_key.len == 0) {
                return error.EmptyAttributeKey;
            }
            ci += 1;
        }

        const rid_dup = dupSlice(_.alloc, rule.rule_id)?;
        errdefer unsafe { _.alloc.free(rid_dup); }
        const serve_dup = dupSlice(_.alloc, rule.serve_variant_key)?;
        errdefer unsafe { _.alloc.free(serve_dup); }

        let cond_list = ManagedVec<RuleConditionRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < cond_list.items.len) {
                cond_list.items[k].deinit(_.alloc);
                k += 1;
            }
            cond_list.deinit();
        }

        ci = 0;
        while (ci < rule.conditions.len) {
            const c = rule.conditions[ci];
            const ak = dupSlice(_.alloc, c.attr_key)?;
            errdefer unsafe { _.alloc.free(ak); }
            const cv = dupSlice(_.alloc, c.value)?;
            errdefer unsafe { _.alloc.free(cv); }
            cond_list.push(RuleConditionRecord {
                attr_key: ak,
                op: c.op,
                value: cv,
            }) catch return error.OutOfMemory;
            ci += 1;
        }

        const rec = TargetingRuleRecord {
            rule_id: rid_dup,
            priority: rule.priority,
            enabled: rule.enabled,
            conditions: cond_list,
            serve_variant_key: serve_dup,
            rollout_bps: rule.rollout_bps,
        };

        // Insert sorted by ascending priority (stable: ties append after existing)
        let insert_pos: usize = f.rules.items.len;
        let ri: usize = 0;
        while (ri < f.rules.items.len) {
            if (rule.priority < f.rules.items[ri].priority) {
                insert_pos = ri;
                break;
            }
            ri += 1;
        }
        f.rules.insert(_.alloc, insert_pos, rec) catch return error.OutOfMemory;
        f.version += 1;
        f.updated_at_ms = now_ms;
        return f.version;
    }

    pub fn removeTargetingRule(*_, flag_key: []const u8, rule_id: []const u8, now_ms: i64): u64! {
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        const ridx = f.findRuleIndex(rule_id) orelse return error.RuleNotFound;
        let removed = f.rules.orderedRemove(ridx).?;
        removed.deinit(_.alloc);
        f.version += 1;
        f.updated_at_ms = now_ms;
        return f.version;
    }

    pub fn setTargetingRuleEnabled(*_, flag_key: []const u8, rule_id: []const u8, enabled: bool, now_ms: i64): u64! {
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        const ridx = f.findRuleIndex(rule_id) orelse return error.RuleNotFound;
        f.rules.items[ridx].enabled = enabled;
        f.version += 1;
        f.updated_at_ms = now_ms;
        return f.version;
    }

    // ------------------------------------------------------------------------
    // 6.3 Tenant Explicit Allowlist / Denylist Overrides
    // ------------------------------------------------------------------------

    pub fn setTenantOverride(*_, flag_key: []const u8, input: TenantOverrideInput): u64! {
        if (input.tenant_id.len == 0) {
            return error.EmptyTenantId;
        }
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];

        if (input.kind == OverrideKind.AllowVariant) {
            if (input.variant_key.len == 0) {
                return error.EmptyVariantKey;
            }
            if (f.findVariantIndex(input.variant_key) == null) {
                return error.VariantNotFound;
            }
        }

        const vk_dup = dupSlice(_.alloc, if (input.kind == OverrideKind.AllowVariant) input.variant_key else "")?;
        errdefer unsafe { _.alloc.free(vk_dup); }
        const rsn_dup = dupSlice(_.alloc, input.reason)?;
        errdefer unsafe { _.alloc.free(rsn_dup); }

        if (oidx := f.findOverrideIndex(input.tenant_id)) {
            let ov = &f.overrides.items[oidx];
            ov.kind = input.kind;
            unsafe { _.alloc.free(ov.variant_key); }
            ov.variant_key = vk_dup;
            unsafe { _.alloc.free(ov.reason); }
            ov.reason = rsn_dup;
            ov.updated_at_ms = input.updated_at_ms;
        } else {
            if (f.overrides.items.len >= _.config.max_overrides_per_flag) {
                return error.OverrideCapacityExceeded;
            }
            const tid_dup = dupSlice(_.alloc, input.tenant_id)?;
            errdefer unsafe { _.alloc.free(tid_dup); }
            f.overrides.push(TenantOverrideRecord {
                tenant_id: tid_dup,
                kind: input.kind,
                variant_key: vk_dup,
                reason: rsn_dup,
                updated_at_ms: input.updated_at_ms,
            }) catch return error.OutOfMemory;
        }

        f.version += 1;
        f.updated_at_ms = input.updated_at_ms;
        return f.version;
    }

    pub fn removeTenantOverride(*_, flag_key: []const u8, tenant_id: []const u8, now_ms: i64): bool! {
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        const oidx = f.findOverrideIndex(tenant_id) orelse return false;
        let removed = f.overrides.orderedRemove(oidx).?;
        removed.deinit(_.alloc);
        f.version += 1;
        f.updated_at_ms = now_ms;
        return true;
    }

    // ------------------------------------------------------------------------
    // 6.4 Prerequisite Chains & DFS Cycle Detection (`CyclicPrerequisite`)
    // ------------------------------------------------------------------------

    fn canReachFlag(start_idx: usize, target_idx: usize, depth: usize): bool {
        if (start_idx == target_idx) {
            return true;
        }
        if (depth >= _.config.max_prereq_depth) {
            return true;
        }
        const f = &_.flags.items[start_idx];
        let i: usize = 0;
        while (i < f.prerequisites.items.len) {
            if (next_idx := _.findFlagIndex(f.prerequisites.items[i].flag_key)) {
                if (_.canReachFlag(next_idx, target_idx, depth + 1)) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    pub fn addPrerequisite(*_, flag_key: []const u8, prereq: PrerequisiteInput, now_ms: i64): u64! {
        if (prereq.flag_key.len == 0) {
            return error.EmptyFlagKey;
        }
        if (prereq.required_variant_key.len == 0) {
            return error.EmptyVariantKey;
        }
        const fidx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        const pidx = _.findFlagIndex(prereq.flag_key) orelse return error.InvalidPrerequisite;

        // Direct self-cycle or transitive cycle check (adding edge fidx -> pidx)
        if (fidx == pidx or _.canReachFlag(pidx, fidx, 0)) {
            return error.CyclicPrerequisite;
        }

        if (_.flags.items[pidx].findVariantIndex(prereq.required_variant_key) == null) {
            return error.VariantNotFound;
        }

        let f = &_.flags.items[fidx];
        if (f.findPrereqIndex(prereq.flag_key) != null) {
            return error.DuplicatePrerequisite;
        }
        if (f.prerequisites.items.len >= _.config.max_prerequisites_per_flag) {
            return error.PrerequisiteCapacityExceeded;
        }

        const pfk_dup = dupSlice(_.alloc, prereq.flag_key)?;
        errdefer unsafe { _.alloc.free(pfk_dup); }
        const pvk_dup = dupSlice(_.alloc, prereq.required_variant_key)?;
        errdefer unsafe { _.alloc.free(pvk_dup); }

        f.prerequisites.push(PrerequisiteRecord {
            flag_key: pfk_dup,
            required_variant_key: pvk_dup,
        }) catch return error.OutOfMemory;

        f.version += 1;
        f.updated_at_ms = now_ms;
        return f.version;
    }

    pub fn removePrerequisite(*_, flag_key: []const u8, prereq_flag_key: []const u8, now_ms: i64): bool! {
        const fidx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[fidx];
        const pidx = f.findPrereqIndex(prereq_flag_key) orelse return false;
        let removed = f.prerequisites.orderedRemove(pidx).?;
        removed.deinit(_.alloc);
        f.version += 1;
        f.updated_at_ms = now_ms;
        return true;
    }

    // ------------------------------------------------------------------------
    // 6.5 Millisecond Global, Tenant & Hub-Wide Emergency Kill-Switch
    // ------------------------------------------------------------------------

    fn recordKillEvent(
        *_,
        action: KillActionKind,
        flag_key: []const u8,
        tenant_id: []const u8,
        reason: []const u8,
        now_ms: i64,
    ): void! {
        if (_.config.max_kill_log == 0) {
            return;
        }
        const fkd = dupSlice(_.alloc, flag_key)?;
        errdefer unsafe { _.alloc.free(fkd); }
        const tid = dupSlice(_.alloc, tenant_id)?;
        errdefer unsafe { _.alloc.free(tid); }
        const rsn = dupSlice(_.alloc, reason)?;
        errdefer unsafe { _.alloc.free(rsn); }

        if (_.kill_log.items.len >= _.config.max_kill_log) {
            let oldest = _.kill_log.orderedRemove(0).?;
            oldest.deinit(_.alloc);
        }

        const seq = _.next_kill_seq;
        _.next_kill_seq += 1;

        _.kill_log.push(KillSwitchEventRecord {
            seq: seq,
            timestamp_ms: now_ms,
            action: action,
            flag_key: fkd,
            tenant_id: tid,
            reason: rsn,
        }) catch return error.OutOfMemory;
    }

    pub fn emergencyKillFlag(*_, flag_key: []const u8, reason: []const u8, now_ms: i64): u64! {
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        const rsn_dup = dupSlice(_.alloc, reason)?;
        errdefer unsafe { _.alloc.free(rsn_dup); }

        if (f.status != FlagStatus.Killed) {
            f.previous_status = f.status;
        }
        f.status = FlagStatus.Killed;
        unsafe { _.alloc.free(f.kill_reason); }
        f.kill_reason = rsn_dup;
        f.killed_at_ms = now_ms;
        f.version += 1;
        f.updated_at_ms = now_ms;

        _.recordKillEvent(KillActionKind.KillGlobal, flag_key, "", reason, now_ms)?;
        return f.version;
    }

    pub fn restoreFlag(*_, flag_key: []const u8, now_ms: i64): u64! {
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        const empty_rsn = dupSlice(_.alloc, "")?;
        errdefer unsafe { _.alloc.free(empty_rsn); }

        const target_status = if (f.previous_status == FlagStatus.Killed) FlagStatus.Active else f.previous_status;
        f.status = target_status;
        unsafe { _.alloc.free(f.kill_reason); }
        f.kill_reason = empty_rsn;
        f.killed_at_ms = 0;
        f.version += 1;
        f.updated_at_ms = now_ms;

        _.recordKillEvent(KillActionKind.RestoreGlobal, flag_key, "", "restored", now_ms)?;
        return f.version;
    }

    pub fn emergencyKillTenantFlag(
        *_,
        flag_key: []const u8,
        tenant_id: []const u8,
        reason: []const u8,
        now_ms: i64,
    ): u64! {
        if (tenant_id.len == 0) {
            return error.EmptyTenantId;
        }
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        const rsn_dup = dupSlice(_.alloc, reason)?;
        errdefer unsafe { _.alloc.free(rsn_dup); }

        if (kidx := f.findTenantKillIndex(tenant_id)) {
            let tk = &f.tenant_kills.items[kidx];
            unsafe { _.alloc.free(tk.reason); }
            tk.reason = rsn_dup;
            tk.killed_at_ms = now_ms;
        } else {
            if (f.tenant_kills.items.len >= _.config.max_overrides_per_flag) {
                return error.OverrideCapacityExceeded;
            }
            const tid_dup = dupSlice(_.alloc, tenant_id)?;
            errdefer unsafe { _.alloc.free(tid_dup); }
            f.tenant_kills.push(TenantKillRecord {
                tenant_id: tid_dup,
                reason: rsn_dup,
                killed_at_ms: now_ms,
            }) catch return error.OutOfMemory;
        }

        f.version += 1;
        f.updated_at_ms = now_ms;
        _.recordKillEvent(KillActionKind.KillTenant, flag_key, tenant_id, reason, now_ms)?;
        return f.version;
    }

    pub fn restoreTenantFlag(*_, flag_key: []const u8, tenant_id: []const u8, now_ms: i64): bool! {
        const idx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        let f = &_.flags.items[idx];
        const kidx = f.findTenantKillIndex(tenant_id) orelse return false;
        let removed = f.tenant_kills.orderedRemove(kidx).?;
        removed.deinit(_.alloc);
        f.version += 1;
        f.updated_at_ms = now_ms;
        _.recordKillEvent(KillActionKind.RestoreTenant, flag_key, tenant_id, "tenant_restored", now_ms)?;
        return true;
    }

    pub fn emergencyKillAll(*_, reason: []const u8, now_ms: i64): usize! {
        let killed: usize = 0;
        let i: usize = 0;
        while (i < _.flags.items.len) {
            let f = &_.flags.items[i];
            if (f.status != FlagStatus.Killed) {
                const rsn_dup = dupSlice(_.alloc, reason)?;
                f.previous_status = f.status;
                f.status = FlagStatus.Killed;
                unsafe { _.alloc.free(f.kill_reason); }
                f.kill_reason = rsn_dup;
                f.killed_at_ms = now_ms;
                f.version += 1;
                f.updated_at_ms = now_ms;
                killed += 1;
            }
            i += 1;
        }
        _.recordKillEvent(KillActionKind.KillAll, "*", "", reason, now_ms)?;
        return killed;
    }

    // ------------------------------------------------------------------------
    // 6.6 Core Evaluation Engine (Strict Precedence & Exposure Logging)
    // ------------------------------------------------------------------------

    fn evaluateFlagInternal(
        flag_idx: usize,
        ctx: EvalContext,
        visited: *ManagedVec<usize>,
        depth: usize,
    ): InternalEvalHit! {
        if (depth > _.config.max_prereq_depth) {
            return error.MaxPrerequisiteDepthExceeded;
        }
        let vi: usize = 0;
        while (vi < visited.items.len) {
            if (visited.items[vi] == flag_idx) {
                return error.CyclicPrerequisite;
            }
            vi += 1;
        }

        const f = &_.flags.items[flag_idx];
        const subject_key = if (ctx.user_id.len > 0) ctx.user_id else ctx.tenant_id;
        const bucket_bps = computeBucketBps(f.salt, f.flag_key, subject_key);
        const fb_idx = f.findVariantIndex(f.fallback_variant_key) orelse 0;
        const def_idx = f.findVariantIndex(f.default_variant_key) orelse 0;

        // Precedence 1: Global Kill-Switch
        if (f.status == FlagStatus.Killed) {
            return InternalEvalHit {
                variant_index: fb_idx,
                reason: EvalReason.KillSwitchGlobal,
                matched_rule_id: "",
                bucket_bps: bucket_bps,
                is_fallback: true,
            };
        }

        // Precedence 2: Tenant-Scoped Kill-Switch
        if (f.findTenantKillIndex(ctx.tenant_id) != null) {
            return InternalEvalHit {
                variant_index: fb_idx,
                reason: EvalReason.KillSwitchTenant,
                matched_rule_id: "",
                bucket_bps: bucket_bps,
                is_fallback: true,
            };
        }

        // Precedence 3: Flag Disabled
        if (f.status == FlagStatus.Disabled) {
            return InternalEvalHit {
                variant_index: def_idx,
                reason: EvalReason.FlagDisabled,
                matched_rule_id: "",
                bucket_bps: bucket_bps,
                is_fallback: true,
            };
        }

        // Precedence 4: Prerequisite Flag Chain
        if (f.prerequisites.items.len > 0) {
            visited.push(flag_idx) catch return error.OutOfMemory;
            defer {
                * = visited.pop();
            }
            let pi: usize = 0;
            while (pi < f.prerequisites.items.len) {
                const pr = &f.prerequisites.items[pi];
                const pidx = _.findFlagIndex(pr.flag_key) orelse {
                    return InternalEvalHit {
                        variant_index: fb_idx,
                        reason: EvalReason.PrerequisiteFailed,
                        matched_rule_id: "",
                        bucket_bps: bucket_bps,
                        is_fallback: true,
                    };
                };
                const pre_hit = _.evaluateFlagInternal(pidx, ctx, visited, depth + 1)?;
                const pre_flag = &_.flags.items[pidx];
                const pre_variant_key = pre_flag.variants.items[pre_hit.variant_index].key;
                if (pre_hit.reason == EvalReason.KillSwitchGlobal or
                    pre_hit.reason == EvalReason.KillSwitchTenant or
                    pre_hit.reason == EvalReason.FlagDisabled or
                    !std.mem.eql(u8, pre_variant_key, pr.required_variant_key))
                {
                    return InternalEvalHit {
                        variant_index: fb_idx,
                        reason: EvalReason.PrerequisiteFailed,
                        matched_rule_id: "",
                        bucket_bps: bucket_bps,
                        is_fallback: true,
                    };
                }
                pi += 1;
            }
        }

        // Precedence 5 & 6: Tenant Explicit Denylist > Tenant Explicit AllowVariant Override
        if (oidx := f.findOverrideIndex(ctx.tenant_id)) {
            const ov = &f.overrides.items[oidx];
            if (ov.kind == OverrideKind.Deny) {
                return InternalEvalHit {
                    variant_index: fb_idx,
                    reason: EvalReason.TenantDenylist,
                    matched_rule_id: "",
                    bucket_bps: bucket_bps,
                    is_fallback: true,
                };
            }
            if (vidx := f.findVariantIndex(ov.variant_key)) {
                return InternalEvalHit {
                    variant_index: vidx,
                    reason: EvalReason.TenantOverride,
                    matched_rule_id: "",
                    bucket_bps: bucket_bps,
                    is_fallback: false,
                };
            }
        }

        // Precedence 7: Hierarchical Targeting Rules (sorted ascending by priority)
        let ri: usize = 0;
        while (ri < f.rules.items.len) {
            const r = &f.rules.items[ri];
            if (r.enabled) {
                let all_match = true;
                let ci: usize = 0;
                while (ci < r.conditions.items.len) {
                    const c = &r.conditions.items[ci];
                    if (!evaluateCondition(ctx, c.attr_key, c.op, c.value)) {
                        all_match = false;
                        break;
                    }
                    ci += 1;
                }
                if (all_match and r.rollout_bps > 0 and bucket_bps < r.rollout_bps) {
                    const chosen_idx = if (r.serve_variant_key.len > 0)
                        (f.findVariantIndex(r.serve_variant_key) orelse def_idx)
                    else
                        f.selectVariantByBucket(bucket_bps);
                    return InternalEvalHit {
                        variant_index: chosen_idx,
                        reason: EvalReason.TargetingRule,
                        matched_rule_id: r.rule_id,
                        bucket_bps: bucket_bps,
                        is_fallback: false,
                    };
                }
            }
            ri += 1;
        }

        // Precedence 8: Global Progressive Rollout & Multivariate A/B/n Weighted Split
        if (f.rollout_bps > 0 and bucket_bps < f.rollout_bps) {
            const chosen_idx = f.selectVariantByBucket(bucket_bps);
            return InternalEvalHit {
                variant_index: chosen_idx,
                reason: EvalReason.PercentageRollout,
                matched_rule_id: "",
                bucket_bps: bucket_bps,
                is_fallback: false,
            };
        }

        // Precedence 9: Default Variant Fallback
        return InternalEvalHit {
            variant_index: def_idx,
            reason: EvalReason.DefaultFallback,
            matched_rule_id: "",
            bucket_bps: bucket_bps,
            is_fallback: true,
        };
    }

    fn recordExposure(
        *_,
        ctx: EvalContext,
        flag_key: []const u8,
        variant_key: []const u8,
        reason: EvalReason,
        bucket_bps: u32,
        flag_version: u64,
    ): void! {
        if (_.config.max_exposure_log == 0) {
            return;
        }
        const tid = dupSlice(_.alloc, ctx.tenant_id)?;
        errdefer unsafe { _.alloc.free(tid); }
        const uid = dupSlice(_.alloc, ctx.user_id)?;
        errdefer unsafe { _.alloc.free(uid); }
        const fkd = dupSlice(_.alloc, flag_key)?;
        errdefer unsafe { _.alloc.free(fkd); }
        const vkd = dupSlice(_.alloc, variant_key)?;
        errdefer unsafe { _.alloc.free(vkd); }

        if (_.exposure_log.items.len >= _.config.max_exposure_log) {
            let oldest = _.exposure_log.orderedRemove(0).?;
            oldest.deinit(_.alloc);
        }

        const seq = _.next_exposure_seq;
        _.next_exposure_seq += 1;

        _.exposure_log.push(ExposureEventRecord {
            seq: seq,
            timestamp_ms: ctx.now_ms,
            tenant_id: tid,
            user_id: uid,
            flag_key: fkd,
            variant_key: vkd,
            reason: reason,
            bucket_bps: bucket_bps,
            flag_version: flag_version,
        }) catch return error.OutOfMemory;
    }

    pub fn evaluate(*_, out_alloc: std.mem.Allocator, flag_key: []const u8, ctx: EvalContext): EvalDecision! {
        if (ctx.tenant_id.len == 0) {
            return error.EmptyTenantId;
        }
        const fidx = _.findFlagIndex(flag_key) orelse {
            const fkd = dupSlice(out_alloc, flag_key)?;
            errdefer unsafe { out_alloc.free(fkd); }
            const vkd = dupSlice(out_alloc, "")?;
            errdefer unsafe { out_alloc.free(vkd); }
            const pld = dupSlice(out_alloc, "")?;
            errdefer unsafe { out_alloc.free(pld); }
            const rid = dupSlice(out_alloc, "")?;
            return EvalDecision {
                alloc: out_alloc,
                flag_key: fkd,
                variant_key: vkd,
                payload: pld,
                reason: EvalReason.FlagNotFound,
                matched_rule_id: rid,
                bucket_bps: 0,
                flag_version: 0,
                is_fallback: true,
                evaluated_at_ms: ctx.now_ms,
                freed: false,
            };
        };

        let visited = ManagedVec<usize>.init(_.alloc);
        defer visited.deinit();

        const hit = _.evaluateFlagInternal(fidx, ctx, &visited, 0)?;

        let f = &_.flags.items[fidx];
        let v = &f.variants.items[hit.variant_index];
        f.total_evaluations += 1;
        v.exposure_count += 1;

        switch (hit.reason) {
            EvalReason.KillSwitchGlobal, EvalReason.KillSwitchTenant => {
                f.kill_switch_hits += 1;
            },
            EvalReason.PrerequisiteFailed => {
                f.prereq_failures += 1;
            },
            EvalReason.TargetingRule => {
                f.rule_hits += 1;
            },
            EvalReason.TenantOverride, EvalReason.TenantDenylist => {
                f.override_hits += 1;
            },
            EvalReason.PercentageRollout => {
                f.rollout_hits += 1;
            },
            else => {
                f.fallback_hits += 1;
            },
        }

        if (ctx.record_exposure) {
            _.recordExposure(ctx, f.flag_key, v.key, hit.reason, hit.bucket_bps, f.version)?;
        }

        const fkd = dupSlice(out_alloc, f.flag_key)?;
        errdefer unsafe { out_alloc.free(fkd); }
        const vkd = dupSlice(out_alloc, v.key)?;
        errdefer unsafe { out_alloc.free(vkd); }
        const pld = dupSlice(out_alloc, v.payload)?;
        errdefer unsafe { out_alloc.free(pld); }
        const rid = dupSlice(out_alloc, hit.matched_rule_id)?;

        return EvalDecision {
            alloc: out_alloc,
            flag_key: fkd,
            variant_key: vkd,
            payload: pld,
            reason: hit.reason,
            matched_rule_id: rid,
            bucket_bps: hit.bucket_bps,
            flag_version: f.version,
            is_fallback: hit.is_fallback,
            evaluated_at_ms: ctx.now_ms,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 6.7 Analytics, Audit Queries & Markdown Ops Reporting
    // ------------------------------------------------------------------------

    pub fn getFlagStats(out_alloc: std.mem.Allocator, flag_key: []const u8): FlagStatsView! {
        const fidx = _.findFlagIndex(flag_key) orelse return error.FlagNotFound;
        const f = &_.flags.items[fidx];

        const fkd = dupSlice(out_alloc, f.flag_key)?;
        errdefer unsafe { out_alloc.free(fkd); }

        let vlist = unsafe { out_alloc.alloc(VariantStatView, f.variants.items.len) } catch return error.OutOfMemory;
        let initialized: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < initialized) {
                vlist[k].deinit(out_alloc);
                k += 1;
            }
            unsafe { out_alloc.free(vlist); }
        }

        let i: usize = 0;
        while (i < f.variants.items.len) {
            const v = &f.variants.items[i];
            const vk = dupSlice(out_alloc, v.key)?;
            vlist[i] = VariantStatView {
                key: vk,
                weight_bps: v.weight_bps,
                exposure_count: v.exposure_count,
            };
            initialized += 1;
            i += 1;
        }

        return FlagStatsView {
            alloc: out_alloc,
            flag_key: fkd,
            status: f.status,
            version: f.version,
            rollout_bps: f.rollout_bps,
            total_evaluations: f.total_evaluations,
            kill_switch_hits: f.kill_switch_hits,
            prereq_failures: f.prereq_failures,
            rule_hits: f.rule_hits,
            override_hits: f.override_hits,
            rollout_hits: f.rollout_hits,
            fallback_hits: f.fallback_hits,
            active_tenant_kills: f.tenant_kills.items.len,
            variants: vlist,
            freed: false,
        };
    }

    pub fn listExposures(
        out_alloc: std.mem.Allocator,
        flag_filter: ([]const u8)?,
        tenant_filter: ([]const u8)?,
        limit: usize,
    ): ExposureEventList! {
        let matched: usize = 0;
        let i: usize = 0;
        while (i < _.exposure_log.items.len) {
            const ev = &_.exposure_log.items[i];
            const ok_f = if (ff := flag_filter) std.mem.eql(u8, ev.flag_key, ff) else true;
            const ok_t = if (tf := tenant_filter) std.mem.eql(u8, ev.tenant_id, tf) else true;
            if (ok_f and ok_t) {
                matched += 1;
                if (limit > 0 and matched >= limit) {
                    break;
                }
            }
            i += 1;
        }

        let items = unsafe { out_alloc.alloc(ExposureEventView, matched) } catch return error.OutOfMemory;
        let filled: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < filled) {
                items[k].deinit(out_alloc);
                k += 1;
            }
            unsafe { out_alloc.free(items); }
        }

        i = 0;
        while (i < _.exposure_log.items.len and filled < matched) {
            const ev = &_.exposure_log.items[i];
            const ok_f = if (ff := flag_filter) std.mem.eql(u8, ev.flag_key, ff) else true;
            const ok_t = if (tf := tenant_filter) std.mem.eql(u8, ev.tenant_id, tf) else true;
            if (ok_f and ok_t) {
                const tid = dupSlice(out_alloc, ev.tenant_id)?;
                errdefer unsafe { out_alloc.free(tid); }
                const uid = dupSlice(out_alloc, ev.user_id)?;
                errdefer unsafe { out_alloc.free(uid); }
                const fkd = dupSlice(out_alloc, ev.flag_key)?;
                errdefer unsafe { out_alloc.free(fkd); }
                const vkd = dupSlice(out_alloc, ev.variant_key)?;
                items[filled] = ExposureEventView {
                    seq: ev.seq,
                    timestamp_ms: ev.timestamp_ms,
                    tenant_id: tid,
                    user_id: uid,
                    flag_key: fkd,
                    variant_key: vkd,
                    reason: ev.reason,
                    bucket_bps: ev.bucket_bps,
                    flag_version: ev.flag_version,
                };
                filled += 1;
            }
            i += 1;
        }

        return ExposureEventList {
            alloc: out_alloc,
            items: items,
            freed: false,
        };
    }

    pub fn listKillSwitchEvents(out_alloc: std.mem.Allocator, limit: usize): KillSwitchEventList! {
        const count = if (limit > 0 and limit < _.kill_log.items.len) limit else _.kill_log.items.len;
        const start = _.kill_log.items.len - count;

        let items = unsafe { out_alloc.alloc(KillSwitchEventView, count) } catch return error.OutOfMemory;
        let filled: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < filled) {
                items[k].deinit(out_alloc);
                k += 1;
            }
            unsafe { out_alloc.free(items); }
        }

        let i: usize = start;
        while (i < _.kill_log.items.len) {
            const ev = &_.kill_log.items[i];
            const fkd = dupSlice(out_alloc, ev.flag_key)?;
            errdefer unsafe { out_alloc.free(fkd); }
            const tid = dupSlice(out_alloc, ev.tenant_id)?;
            errdefer unsafe { out_alloc.free(tid); }
            const rsn = dupSlice(out_alloc, ev.reason)?;
            items[filled] = KillSwitchEventView {
                seq: ev.seq,
                timestamp_ms: ev.timestamp_ms,
                action: ev.action,
                flag_key: fkd,
                tenant_id: tid,
                reason: rsn,
            };
            filled += 1;
            i += 1;
        }

        return KillSwitchEventList {
            alloc: out_alloc,
            items: items,
            freed: false,
        };
    }

    pub fn getMetrics(): HubMetrics {
        let active: usize = 0;
        let killed: usize = 0;
        let disabled: usize = 0;
        let total_rules: usize = 0;
        let total_overrides: usize = 0;
        let total_prereqs: usize = 0;
        let total_evals: u64 = 0;
        let total_kills: u64 = 0;

        let i: usize = 0;
        while (i < _.flags.items.len) {
            const f = &_.flags.items[i];
            switch (f.status) {
                FlagStatus.Active => active += 1,
                FlagStatus.Disabled => disabled += 1,
                FlagStatus.Killed => killed += 1,
            }
            total_rules += f.rules.items.len;
            total_overrides += f.overrides.items.len;
            total_prereqs += f.prerequisites.items.len;
            total_evals += f.total_evaluations;
            total_kills += f.kill_switch_hits;
            i += 1;
        }

        return HubMetrics {
            flag_count: _.flags.items.len,
            active_flag_count: active,
            killed_flag_count: killed,
            disabled_flag_count: disabled,
            total_rules: total_rules,
            total_overrides: total_overrides,
            total_prerequisites: total_prereqs,
            total_evaluations: total_evals,
            total_kill_switch_hits: total_kills,
            exposure_log_len: _.exposure_log.items.len,
            kill_log_len: _.kill_log.items.len,
        };
    }

    pub fn renderMarkdownReport(out_alloc: std.mem.Allocator): []u8! {
        let buf = OwnedBytes.init(out_alloc);
        errdefer buf.deinit();

        const m = _.getMetrics();
        buf.appendSlice("# Agent Feature Flags & Experimentation Report\n\n") catch return error.OutOfMemory;
        buf.appendSlice("- **Total Flags**: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, m.flag_count))?;
        buf.appendSlice(" (active: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, m.active_flag_count))?;
        buf.appendSlice(", killed: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, m.killed_flag_count))?;
        buf.appendSlice(", disabled: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, m.disabled_flag_count))?;
        buf.appendSlice(")\n") catch return error.OutOfMemory;

        buf.appendSlice("- **Total Evaluations**: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, m.total_evaluations)?;
        buf.appendSlice(" | **Kill-Switch Hits**: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, m.total_kill_switch_hits)?;
        buf.appendSlice(" | **Exposures Logged**: ") catch return error.OutOfMemory;
        appendU64Dec(&buf, out_alloc, @as(u64, m.exposure_log_len))?;
        buf.appendSlice("\n\n") catch return error.OutOfMemory;

        buf.appendSlice("## Flag Inventory & Exposure Breakdown\n\n") catch return error.OutOfMemory;
        buf.appendSlice("| Flag | Status | Ver | Rollout | Evals | Kills | Variants (Exposures) |\n") catch return error.OutOfMemory;
        buf.appendSlice("| --- | --- | --- | --- | --- | --- | --- |\n") catch return error.OutOfMemory;

        let i: usize = 0;
        while (i < _.flags.items.len) {
            const f = &_.flags.items[i];
            buf.appendSlice("| `") catch return error.OutOfMemory;
            buf.appendSlice(f.flag_key) catch return error.OutOfMemory;
            buf.appendSlice("` | ") catch return error.OutOfMemory;
            buf.appendSlice(f.status.asStr()) catch return error.OutOfMemory;
            buf.appendSlice(" | v") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, f.version)?;
            buf.appendSlice(" | ") catch return error.OutOfMemory;
            appendBpsPercent(&buf, out_alloc, f.rollout_bps)?;
            buf.appendSlice(" | ") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, f.total_evaluations)?;
            buf.appendSlice(" | ") catch return error.OutOfMemory;
            appendU64Dec(&buf, out_alloc, f.kill_switch_hits)?;
            buf.appendSlice(" | ") catch return error.OutOfMemory;

            let vi: usize = 0;
            while (vi < f.variants.items.len) {
                if (vi > 0) {
                    buf.appendSlice(", ") catch return error.OutOfMemory;
                }
                const v = &f.variants.items[vi];
                buf.appendSlice(v.key) catch return error.OutOfMemory;
                buf.appendSlice("=") catch return error.OutOfMemory;
                appendU64Dec(&buf, out_alloc, v.exposure_count)?;
                vi += 1;
            }
            buf.appendSlice(" |\n") catch return error.OutOfMemory;
            i += 1;
        }

        if (_.kill_log.items.len > 0) {
            buf.appendSlice("\n## Recent Kill-Switch Audit Events\n\n") catch return error.OutOfMemory;
            buf.appendSlice("| Seq | Action | Flag | Tenant | Reason |\n") catch return error.OutOfMemory;
            buf.appendSlice("| --- | --- | --- | --- | --- |\n") catch return error.OutOfMemory;
            let ki: usize = 0;
            while (ki < _.kill_log.items.len) {
                const ke = &_.kill_log.items[ki];
                buf.appendSlice("| ") catch return error.OutOfMemory;
                appendU64Dec(&buf, out_alloc, ke.seq)?;
                buf.appendSlice(" | ") catch return error.OutOfMemory;
                buf.appendSlice(ke.action.asStr()) catch return error.OutOfMemory;
                buf.appendSlice(" | `") catch return error.OutOfMemory;
                buf.appendSlice(ke.flag_key) catch return error.OutOfMemory;
                buf.appendSlice("` | ") catch return error.OutOfMemory;
                buf.appendSlice(if (ke.tenant_id.len > 0) ke.tenant_id else "*") catch return error.OutOfMemory;
                buf.appendSlice(" | ") catch return error.OutOfMemory;
                buf.appendSlice(ke.reason) catch return error.OutOfMemory;
                buf.appendSlice(" |\n") catch return error.OutOfMemory;
                ki += 1;
            }
        }

        return buf.toOwnedSlice() catch return error.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 6.8 RFC 8878 Zstd ("FFL1") Ruleset Snapshot Export & Atomic Cold Restore
    // ------------------------------------------------------------------------

    fn encodeRawToFfl1Frame(
        out_alloc: std.mem.Allocator,
        raw: []const u8,
        flag_count: u32,
        level: i32,
    ): []u8! {
        const raw_checksum = computeFnv1a64(raw);
        const compressed = zstdCompressWithLevel(out_alloc, raw, level, true) catch return error.ZstdError;
        defer unsafe { out_alloc.free(compressed); }

        const total_len = FFL_HEADER_SIZE + compressed.len;
        if (total_len > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }

        let frame = unsafe { out_alloc.alloc(u8, total_len) } catch return error.OutOfMemory;
        errdefer unsafe { out_alloc.free(frame); }

        @memcpy(frame[0..4], FFL_MAGIC);
        frame[4] = FFL_VERSION;
        frame[5] = FFL_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12][0..4], @as(u32, @intCast(raw.len)), .little);
        std.mem.writeInt(u32, frame[12..16][0..4], @as(u32, @intCast(compressed.len)), .little);
        std.mem.writeInt(u64, frame[16..24][0..8], raw_checksum, .little);
        std.mem.writeInt(u64, frame[24..32][0..8], 0, .little);
        std.mem.writeInt(u32, frame[32..36][0..4], flag_count, .little);
        if (compressed.len > 0) {
            @memcpy(frame[FFL_HEADER_SIZE..], compressed);
        }

        const frame_checksum = computeFflFrameChecksum(frame);
        std.mem.writeInt(u64, frame[24..32][0..8], frame_checksum, .little);
        return frame;
    }

    fn serializeEngineState(
        buf: *OwnedBytes,
        alloc: std.mem.Allocator,
        tenant_filter: ([]const u8)?,
    ): void! {
        appendU64Le(buf, alloc, _.next_exposure_seq)?;
        appendU64Le(buf, alloc, _.next_kill_seq)?;

        appendU32Le(buf, alloc, @as(u32, @intCast(_.flags.items.len)))?;
        let fi: usize = 0;
        while (fi < _.flags.items.len) {
            serializeFlagRecord(buf, alloc, &_.flags.items[fi], tenant_filter)?;
            fi += 1;
        }

        // Exposure log (optionally filtered by tenant)
        let exp_count: u32 = 0;
        let ei: usize = 0;
        while (ei < _.exposure_log.items.len) {
            if (tf := tenant_filter) {
                if (std.mem.eql(u8, _.exposure_log.items[ei].tenant_id, tf)) {
                    exp_count += 1;
                }
            } else {
                exp_count += 1;
            }
            ei += 1;
        }
        appendU32Le(buf, alloc, exp_count)?;
        ei = 0;
        while (ei < _.exposure_log.items.len) {
            const ev = &_.exposure_log.items[ei];
            const include = if (tf := tenant_filter) std.mem.eql(u8, ev.tenant_id, tf) else true;
            if (include) {
                appendU64Le(buf, alloc, ev.seq)?;
                appendI64Le(buf, alloc, ev.timestamp_ms)?;
                appendStr(buf, alloc, ev.tenant_id)?;
                appendStr(buf, alloc, ev.user_id)?;
                appendStr(buf, alloc, ev.flag_key)?;
                appendStr(buf, alloc, ev.variant_key)?;
                appendU8(buf, alloc, @intFromEnum(ev.reason))?;
                appendU32Le(buf, alloc, ev.bucket_bps)?;
                appendU64Le(buf, alloc, ev.flag_version)?;
            }
            ei += 1;
        }

        // Kill-switch log (global events + optionally filtered tenant events)
        let kill_count: u32 = 0;
        let ki: usize = 0;
        while (ki < _.kill_log.items.len) {
            const ke = &_.kill_log.items[ki];
            const include = if (tf := tenant_filter)
                (ke.tenant_id.len == 0 or std.mem.eql(u8, ke.tenant_id, tf))
            else
                true;
            if (include) {
                kill_count += 1;
            }
            ki += 1;
        }
        appendU32Le(buf, alloc, kill_count)?;
        ki = 0;
        while (ki < _.kill_log.items.len) {
            const ke = &_.kill_log.items[ki];
            const include = if (tf := tenant_filter)
                (ke.tenant_id.len == 0 or std.mem.eql(u8, ke.tenant_id, tf))
            else
                true;
            if (include) {
                appendU64Le(buf, alloc, ke.seq)?;
                appendI64Le(buf, alloc, ke.timestamp_ms)?;
                appendU8(buf, alloc, @intFromEnum(ke.action))?;
                appendStr(buf, alloc, ke.flag_key)?;
                appendStr(buf, alloc, ke.tenant_id)?;
                appendStr(buf, alloc, ke.reason)?;
            }
            ki += 1;
        }
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(out_alloc, _.config.zstd_level);
    }

    pub fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, level: i32): []u8! {
        let raw = OwnedBytes.init(out_alloc);
        defer raw.deinit();
        _.serializeEngineState(&raw, out_alloc, null)?;
        return _.encodeRawToFfl1Frame(out_alloc, raw.items, @as(u32, @intCast(_.flags.items.len)), level);
    }

    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(out_alloc, tenant_id, _.config.zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: []const u8, level: i32): []u8! {
        if (tenant_id.len == 0) {
            return error.EmptyTenantId;
        }
        let raw = OwnedBytes.init(out_alloc);
        defer raw.deinit();
        _.serializeEngineState(&raw, out_alloc, tenant_id)?;
        return _.encodeRawToFfl1Frame(out_alloc, raw.items, @as(u32, @intCast(_.flags.items.len)), level);
    }

    pub fn importArchive(*_, archive: []const u8): ArchiveImportReport! {
        if (archive.len > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }
        const hdr = inspectArchiveHeader(archive)?;
        if (hdr.raw_len > @as(u64, _.config.max_archive_bytes)) {
            return error.ArchiveTooLarge;
        }

        const comp_payload = archive[FFL_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch return error.ZstdError;
        defer unsafe { _.alloc.free(raw); }

        if (@as(u64, raw.len) != hdr.raw_len) {
            return error.CorruptArchive;
        }
        const actual_raw_checksum = computeFnv1a64(raw);
        if (actual_raw_checksum != hdr.raw_checksum) {
            return error.ChecksumMismatch;
        }

        // Decode into staged buffers first for atomic all-or-nothing restore
        let reader = BinReader { data: raw, pos: 0 };
        const next_exp_seq = reader.readU64Le()?;
        const next_kill_seq = reader.readU64Le()?;

        const flag_cnt = @as(usize, reader.readU32Le()?);
        if (flag_cnt > _.config.max_flags) {
            return error.FlagCapacityExceeded;
        }

        let staged_flags = ManagedVec<FlagRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged_flags.items.len) {
                staged_flags.items[k].deinit(_.alloc);
                k += 1;
            }
            staged_flags.deinit();
        }

        let total_rules: usize = 0;
        let total_overrides: usize = 0;
        let total_prereqs: usize = 0;

        let fi: usize = 0;
        while (fi < flag_cnt) {
            let frec = deserializeFlagRecord(&reader, _.alloc, _.config)?;
            total_rules += frec.rules.items.len;
            total_overrides += frec.overrides.items.len;
            total_prereqs += frec.prerequisites.items.len;
            staged_flags.push(frec) catch {
                frec.deinit(_.alloc);
                return error.OutOfMemory;
            };
            fi += 1;
        }

        const exp_cnt = @as(usize, reader.readU32Le()?);
        if (exp_cnt > _.config.max_exposure_log) {
            return error.CorruptArchive;
        }
        let staged_exposures = ManagedVec<ExposureEventRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged_exposures.items.len) {
                staged_exposures.items[k].deinit(_.alloc);
                k += 1;
            }
            staged_exposures.deinit();
        }
        let ei: usize = 0;
        while (ei < exp_cnt) {
            const seq = reader.readU64Le()?;
            const ts = reader.readI64Le()?;
            const tid = reader.readStrDup(_.alloc)?;
            errdefer unsafe { _.alloc.free(tid); }
            const uid = reader.readStrDup(_.alloc)?;
            errdefer unsafe { _.alloc.free(uid); }
            const fkd = reader.readStrDup(_.alloc)?;
            errdefer unsafe { _.alloc.free(fkd); }
            const vkd = reader.readStrDup(_.alloc)?;
            errdefer unsafe { _.alloc.free(vkd); }
            const rsn = EvalReason.fromU8(reader.readU8()?)?;
            const bkt = reader.readU32Le()?;
            const fver = reader.readU64Le()?;
            staged_exposures.push(ExposureEventRecord {
                seq: seq,
                timestamp_ms: ts,
                tenant_id: tid,
                user_id: uid,
                flag_key: fkd,
                variant_key: vkd,
                reason: rsn,
                bucket_bps: bkt,
                flag_version: fver,
            }) catch return error.OutOfMemory;
            ei += 1;
        }

        const kill_cnt = @as(usize, reader.readU32Le()?);
        if (kill_cnt > _.config.max_kill_log) {
            return error.CorruptArchive;
        }
        let staged_kills = ManagedVec<KillSwitchEventRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged_kills.items.len) {
                staged_kills.items[k].deinit(_.alloc);
                k += 1;
            }
            staged_kills.deinit();
        }
        let ki: usize = 0;
        while (ki < kill_cnt) {
            const seq = reader.readU64Le()?;
            const ts = reader.readI64Le()?;
            const act = KillActionKind.fromU8(reader.readU8()?)?;
            const fkd = reader.readStrDup(_.alloc)?;
            errdefer unsafe { _.alloc.free(fkd); }
            const tid = reader.readStrDup(_.alloc)?;
            errdefer unsafe { _.alloc.free(tid); }
            const rsn = reader.readStrDup(_.alloc)?;
            errdefer unsafe { _.alloc.free(rsn); }
            staged_kills.push(KillSwitchEventRecord {
                seq: seq,
                timestamp_ms: ts,
                action: act,
                flag_key: fkd,
                tenant_id: tid,
                reason: rsn,
            }) catch return error.OutOfMemory;
            ki += 1;
        }

        if (reader.pos != raw.len) {
            return error.CorruptArchive;
        }

        // Atomic swap: free existing state and adopt staged state
        let old_fi: usize = 0;
        while (old_fi < _.flags.items.len) {
            _.flags.items[old_fi].deinit(_.alloc);
            old_fi += 1;
        }
        _.flags.deinit();
        _.flags = staged_flags;

        let old_ei: usize = 0;
        while (old_ei < _.exposure_log.items.len) {
            _.exposure_log.items[old_ei].deinit(_.alloc);
            old_ei += 1;
        }
        _.exposure_log.deinit();
        _.exposure_log = staged_exposures;

        let old_ki: usize = 0;
        while (old_ki < _.kill_log.items.len) {
            _.kill_log.items[old_ki].deinit(_.alloc);
            old_ki += 1;
        }
        _.kill_log.deinit();
        _.kill_log = staged_kills;

        _.next_exposure_seq = next_exp_seq;
        _.next_kill_seq = next_kill_seq;

        return ArchiveImportReport {
            flags_restored: flag_cnt,
            rules_restored: total_rules,
            overrides_restored: total_overrides,
            prerequisites_restored: total_prereqs,
            exposure_events_restored: exp_cnt,
            kill_events_restored: kill_cnt,
            raw_bytes: hdr.raw_len,
            compressed_bytes: hdr.compressed_len,
        };
    }
}
