// @agent/rbac — Pure-CP, zero-FFI multi-tenant enterprise RBAC + ABAC +
// Agent least-privilege time-bounded delegation authorization engine with wildcard
// permission subsumption, cyclic role inheritance detection, explicit-deny precedence,
// explainable DecisionTrace, Markdown operations reporting, and RFC 8878 Zstd ("RBP1")
// cold archive & lossless recovery for Capdux / CapClaw / CapCode.
//
// Architecture:
//   1. Multi-Tenant Hierarchical RBAC (`Role` + `inheritRole`):
//      - Tenant-isolated roles with wildcard allow & deny permissions (`workspace:*`,
//        `tool:read_*`, `billing:view`, `*:*`).
//      - Write-time iterative DFS cycle detection (`CyclicRoleInheritance`) and bounded
//        inheritance depth (`InheritanceDepthExceeded`).
//      - Explicit deny always overrides allow across both RBAC and ABAC layers.
//   2. Attribute-Based Access Control (`PolicyCondition` + `AbacRule`):
//      - Evaluates Subject, Resource, and Environment attributes using 13 operators
//        (`Equals`, `NotEquals`, `Prefix`, `Suffix`, `Contains`, `InList`, `NotInList`,
//        `GreaterThan`, `GreaterOrEqual`, `LessThan`, `LessOrEqual`, `Exists`, `NotExists`).
//      - Produces an explainable `DecisionTrace` (`allowed`, `effect`, `reason`,
//        `matched_rule_id`, `matched_role_id`, `matched_grant_id`, `explanation`).
//   3. Agent Least-Privilege Time-Bounded Delegation (`issueDelegatedGrant` /
//      `verifyDelegatedAction` / `revokeDelegatedGrant`):
//      - Enforces strict wildcard permission & resource subsumption (`isPermissionSubsetOf`):
//        any attempt to delegate beyond the delegator's effective permissions or parent
//        grant immediately fails with `PrivilegeEscalationDenied`.
//      - Supports chained sub-delegation with max depth enforcement (`DelegationDepthExceeded`),
//        TTL clamping to parent expiry, millisecond-accurate expiration, instant cascading
//        revocation, and live dynamic ABAC ExplicitDeny + root-delegator privilege checks.
//   4. RFC 8878 Zstd ("RBP1") Cold Archive & Atomic Lossless Recovery:
//      - 36-byte dual FNV-1a64 self-verifying `"RBP1"` binary frame compressed via `cap:pack`
//        `zstdCompressWithLevel` / `zstdDecompress`.
//      - Supports full-engine and single-tenant privacy-isolated export, single-bit tamper
//        detection (`ChecksumMismatch`), and atomic staged cross-instance restore with 0-leak `errdefer`.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const RBP_MAGIC: []const u8 = "RBP1";
pub const RBP_VERSION: u8 = 1;
pub const RBP_HEADER_SIZE: usize = 36;
pub const RBP_FLAG_ZSTD: u8 = 1;

// Default engine limits
pub const DEFAULT_MAX_TENANTS: usize = 1_024;
pub const DEFAULT_MAX_ROLES_PER_TENANT: usize = 512;
pub const DEFAULT_MAX_PRINCIPALS_PER_TENANT: usize = 8_192;
pub const DEFAULT_MAX_RULES_PER_TENANT: usize = 1_024;
pub const DEFAULT_MAX_GRANTS_PER_TENANT: usize = 4_096;
pub const DEFAULT_MAX_INHERITANCE_DEPTH: usize = 16;
pub const DEFAULT_MAX_DELEGATION_DEPTH: u8 = 4;
pub const DEFAULT_MAX_GRANT_TTL_MS: i64 = 30 * 24 * 60 * 60 * 1_000; // 30 days
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Configuration
// ============================================================================

pub err RbacPolicyError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyRoleId,
    EmptyPrincipalId,
    EmptyPermission,
    EmptyRuleId,
    EmptyGrantId,
    EmptyAttributeKey,
    EmptyAction,
    InvalidPermissionPattern,
    InvalidTtl,
    InvalidDelegationDepth,
    InvalidConditionValue,
    TenantNotFound,
    TenantAlreadyExists,
    TenantCapacityExceeded,
    RoleNotFound,
    RoleAlreadyExists,
    RoleCapacityExceeded,
    CyclicRoleInheritance,
    InheritanceDepthExceeded,
    PrincipalNotFound,
    PrincipalAlreadyExists,
    PrincipalCapacityExceeded,
    RuleNotFound,
    RuleAlreadyExists,
    RuleCapacityExceeded,
    GrantNotFound,
    GrantAlreadyExists,
    GrantCapacityExceeded,
    GrantExpired,
    GrantRevoked,
    DelegationDepthExceeded,
    PrivilegeEscalationDenied,
    CrossTenantAccessDenied,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    UnsupportedArchiveFlags,
    ChecksumMismatch,
    CorruptArchive,
    ZstdError,
}

pub enum PolicyEffect: u8 {
    Allow = 0,
    Deny = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Allow => "Allow",
            .Deny => "Deny",
        };
    }

    pub static fn fromU8(v: u8): PolicyEffect! {
        return switch (v) {
            0 => .Allow,
            1 => .Deny,
            else => error.CorruptArchive,
        };
    }
}

pub enum DecisionReason: u8 {
    AllowedByAbacRule = 0,
    AllowedByRolePermission = 1,
    AllowedByDelegatedGrant = 2,
    DeniedByExplicitAbacRule = 3,
    DeniedByRoleExplicitDeny = 4,
    DeniedByDefaultImplicit = 5,
    DeniedTenantNotFound = 6,
    DeniedPrincipalNotFound = 7,
    DeniedPrincipalDisabled = 8,
    DeniedCrossTenant = 9,
    DeniedGrantNotFound = 10,
    DeniedGrantRevoked = 11,
    DeniedGrantExpired = 12,
    DeniedGrantScopeMismatch = 13,
    DeniedGrantAgentMismatch = 14,
    DeniedGrantResourceMismatch = 15,
    DeniedDelegatorLostPrivilege = 16,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .AllowedByAbacRule => "AllowedByAbacRule",
            .AllowedByRolePermission => "AllowedByRolePermission",
            .AllowedByDelegatedGrant => "AllowedByDelegatedGrant",
            .DeniedByExplicitAbacRule => "DeniedByExplicitAbacRule",
            .DeniedByRoleExplicitDeny => "DeniedByRoleExplicitDeny",
            .DeniedByDefaultImplicit => "DeniedByDefaultImplicit",
            .DeniedTenantNotFound => "DeniedTenantNotFound",
            .DeniedPrincipalNotFound => "DeniedPrincipalNotFound",
            .DeniedPrincipalDisabled => "DeniedPrincipalDisabled",
            .DeniedCrossTenant => "DeniedCrossTenant",
            .DeniedGrantNotFound => "DeniedGrantNotFound",
            .DeniedGrantRevoked => "DeniedGrantRevoked",
            .DeniedGrantExpired => "DeniedGrantExpired",
            .DeniedGrantScopeMismatch => "DeniedGrantScopeMismatch",
            .DeniedGrantAgentMismatch => "DeniedGrantAgentMismatch",
            .DeniedGrantResourceMismatch => "DeniedGrantResourceMismatch",
            .DeniedDelegatorLostPrivilege => "DeniedDelegatorLostPrivilege",
        };
    }

    pub static fn fromU8(v: u8): DecisionReason! {
        return switch (v) {
            0 => .AllowedByAbacRule,
            1 => .AllowedByRolePermission,
            2 => .AllowedByDelegatedGrant,
            3 => .DeniedByExplicitAbacRule,
            4 => .DeniedByRoleExplicitDeny,
            5 => .DeniedByDefaultImplicit,
            6 => .DeniedTenantNotFound,
            7 => .DeniedPrincipalNotFound,
            8 => .DeniedPrincipalDisabled,
            9 => .DeniedCrossTenant,
            10 => .DeniedGrantNotFound,
            11 => .DeniedGrantRevoked,
            12 => .DeniedGrantExpired,
            13 => .DeniedGrantScopeMismatch,
            14 => .DeniedGrantAgentMismatch,
            15 => .DeniedGrantResourceMismatch,
            16 => .DeniedDelegatorLostPrivilege,
            else => error.CorruptArchive,
        };
    }
}

pub enum AttrScope: u8 {
    Subject = 0,
    Resource = 1,
    Environment = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Subject => "Subject",
            .Resource => "Resource",
            .Environment => "Environment",
        };
    }

    pub static fn fromU8(v: u8): AttrScope! {
        return switch (v) {
            0 => .Subject,
            1 => .Resource,
            2 => .Environment,
            else => error.CorruptArchive,
        };
    }
}

pub enum ConditionOp: u8 {
    Equals = 0,
    NotEquals = 1,
    Prefix = 2,
    Suffix = 3,
    Contains = 4,
    InList = 5,
    NotInList = 6,
    GreaterThan = 7,
    GreaterOrEqual = 8,
    LessThan = 9,
    LessOrEqual = 10,
    Exists = 11,
    NotExists = 12,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Equals => "==",
            .NotEquals => "!=",
            .Prefix => "starts_with",
            .Suffix => "ends_with",
            .Contains => "contains",
            .InList => "in",
            .NotInList => "not_in",
            .GreaterThan => ">",
            .GreaterOrEqual => ">=",
            .LessThan => "<",
            .LessOrEqual => "<=",
            .Exists => "exists",
            .NotExists => "not_exists",
        };
    }

    pub static fn fromU8(v: u8): ConditionOp! {
        return switch (v) {
            0 => .Equals,
            1 => .NotEquals,
            2 => .Prefix,
            3 => .Suffix,
            4 => .Contains,
            5 => .InList,
            6 => .NotInList,
            7 => .GreaterThan,
            8 => .GreaterOrEqual,
            9 => .LessThan,
            10 => .LessOrEqual,
            11 => .Exists,
            12 => .NotExists,
            else => error.CorruptArchive,
        };
    }
}

pub enum PrincipalKind: u8 {
    Human = 0,
    Service = 1,
    Agent = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Human => "Human",
            .Service => "Service",
            .Agent => "Agent",
        };
    }

    pub static fn fromU8(v: u8): PrincipalKind! {
        return switch (v) {
            0 => .Human,
            1 => .Service,
            2 => .Agent,
            else => error.CorruptArchive,
        };
    }
}

pub enum GrantStatus: u8 {
    Active = 0,
    Revoked = 1,
    Expired = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Active => "Active",
            .Revoked => "Revoked",
            .Expired => "Expired",
        };
    }

    pub static fn fromU8(v: u8): GrantStatus! {
        return switch (v) {
            0 => .Active,
            1 => .Revoked,
            2 => .Expired,
            else => error.CorruptArchive,
        };
    }
}

pub struct PolicyEngineConfig {
    max_tenants: usize = DEFAULT_MAX_TENANTS,
    max_roles_per_tenant: usize = DEFAULT_MAX_ROLES_PER_TENANT,
    max_principals_per_tenant: usize = DEFAULT_MAX_PRINCIPALS_PER_TENANT,
    max_rules_per_tenant: usize = DEFAULT_MAX_RULES_PER_TENANT,
    max_grants_per_tenant: usize = DEFAULT_MAX_GRANTS_PER_TENANT,
    max_inheritance_depth: usize = DEFAULT_MAX_INHERITANCE_DEPTH,
    max_delegation_depth: u8 = DEFAULT_MAX_DELEGATION_DEPTH,
    max_grant_ttl_ms: i64 = DEFAULT_MAX_GRANT_TTL_MS,
    default_zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_tenants == 0 or
            _.max_roles_per_tenant == 0 or
            _.max_principals_per_tenant == 0 or
            _.max_rules_per_tenant == 0 or
            _.max_grants_per_tenant == 0 or
            _.max_inheritance_depth == 0 or
            _.max_delegation_depth == 0 or
            _.max_grant_ttl_ms <= 0 or
            _.max_archive_bytes < RBP_HEADER_SIZE)
        {
            return error.InvalidConfig;
        }
        if (_.default_zstd_level < 1 or _.default_zstd_level > 19) {
            return error.InvalidConfig;
        }
    }
}

// ============================================================================
// 2. Public Input, Decision & View Types
// ============================================================================

pub struct AttrKv {
    key: []const u8,
    value: []const u8,
}

pub struct PolicyCondition {
    scope: AttrScope,
    key: []const u8,
    op: ConditionOp,
    value: []const u8 = "",
}

pub struct RoleInput {
    tenant_id: []const u8,
    role_id: []const u8,
    description: []const u8 = "",
    allow_permissions: []const []const u8 = &.{},
    deny_permissions: []const []const u8 = &.{},
    now_ms: i64 = 0,
}

pub struct PrincipalInput {
    tenant_id: []const u8,
    principal_id: []const u8,
    kind: PrincipalKind = .Human,
    enabled: bool = true,
    roles: []const []const u8 = &.{},
    attributes: []const AttrKv = &.{},
    now_ms: i64 = 0,
}

pub struct AbacRuleInput {
    tenant_id: []const u8,
    rule_id: []const u8,
    description: []const u8 = "",
    effect: PolicyEffect = .Allow,
    priority: u32 = 100,
    enabled: bool = true,
    action_pattern: []const u8,
    resource_pattern: []const u8 = "*",
    role_filter: []const u8 = "",
    conditions: []const PolicyCondition = &.{},
    now_ms: i64 = 0,
}

pub struct AccessRequest {
    tenant_id: []const u8,
    principal_id: []const u8,
    action: []const u8,
    resource: []const u8 = "*",
    resource_tenant_id: []const u8 = "",
    subject_attrs: []const AttrKv = &.{},
    resource_attrs: []const AttrKv = &.{},
    env_attrs: []const AttrKv = &.{},
    now_ms: i64 = 0,
}

pub struct DelegatedGrantInput {
    grant_id: []const u8,
    tenant_id: []const u8,
    delegator_id: []const u8,
    agent_id: []const u8,
    parent_grant_id: []const u8 = "",
    permissions: []const []const u8,
    resource_scope: []const u8 = "*",
    max_sub_delegation_depth: u8 = 0,
    ttl_ms: i64,
    now_ms: i64,
    justification: []const u8 = "",
}

pub struct DelegatedActionRequest {
    tenant_id: []const u8,
    grant_id: []const u8,
    agent_id: []const u8,
    action: []const u8,
    resource: []const u8 = "*",
    resource_tenant_id: []const u8 = "",
    subject_attrs: []const AttrKv = &.{},
    resource_attrs: []const AttrKv = &.{},
    env_attrs: []const AttrKv = &.{},
    now_ms: i64,
}

pub struct RevocationReport {
    revoked_count: usize,
    cascaded_children: usize,
}

pub struct DecisionTrace {
    alloc: std.mem.Allocator,
    allowed: bool,
    effect: PolicyEffect,
    reason: DecisionReason,
    matched_rule_id: []u8,
    matched_role_id: []u8,
    matched_grant_id: []u8,
    explanation: []u8,
    evaluated_rules: usize,
    matched_rules: usize,
    effective_role_count: usize,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.matched_rule_id); }
        unsafe { _.alloc.free(_.matched_role_id); }
        unsafe { _.alloc.free(_.matched_grant_id); }
        unsafe { _.alloc.free(_.explanation); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct RoleView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    role_id: []u8,
    description: []u8,
    allow_permissions: [][]u8,
    deny_permissions: [][]u8,
    parent_roles: [][]u8,
    created_at_ms: i64,
    updated_at_ms: i64,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.role_id); }
        unsafe { _.alloc.free(_.description); }
        freeStringSlice(_.alloc, _.allow_permissions);
        freeStringSlice(_.alloc, _.deny_permissions);
        freeStringSlice(_.alloc, _.parent_roles);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct RoleList {
    alloc: std.mem.Allocator,
    items: []RoleView,
    deinitialized: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct EffectivePermissionSet {
    alloc: std.mem.Allocator,
    roles: [][]u8,
    allow_permissions: [][]u8,
    deny_permissions: [][]u8,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        freeStringSlice(_.alloc, _.roles);
        freeStringSlice(_.alloc, _.allow_permissions);
        freeStringSlice(_.alloc, _.deny_permissions);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct DelegatedGrantView {
    alloc: std.mem.Allocator,
    grant_id: []u8,
    tenant_id: []u8,
    delegator_id: []u8,
    root_delegator_id: []u8,
    agent_id: []u8,
    parent_grant_id: []u8,
    permissions: [][]u8,
    resource_scope: []u8,
    depth: u8,
    max_sub_delegation_depth: u8,
    issued_at_ms: i64,
    expires_at_ms: i64,
    status: GrantStatus,
    revoked_at_ms: i64,
    revoke_reason: []u8,
    justification: []u8,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.grant_id); }
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.delegator_id); }
        unsafe { _.alloc.free(_.root_delegator_id); }
        unsafe { _.alloc.free(_.agent_id); }
        unsafe { _.alloc.free(_.parent_grant_id); }
        freeStringSlice(_.alloc, _.permissions);
        unsafe { _.alloc.free(_.resource_scope); }
        unsafe { _.alloc.free(_.revoke_reason); }
        unsafe { _.alloc.free(_.justification); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct DelegatedGrantList {
    alloc: std.mem.Allocator,
    items: []DelegatedGrantView,
    deinitialized: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct TenantPolicyStatsView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    role_count: usize,
    principal_count: usize,
    abac_rule_count: usize,
    grant_count: usize,
    active_grant_count: usize,
    revoked_grant_count: usize,
    evaluations: u64,
    allows: u64,
    denies: u64,
    explicit_deny_overrides: u64,
    delegated_allows: u64,
    delegated_denies: u64,
    privilege_escalation_blocks: u64,
    cyclic_inheritance_blocks: u64,
    cross_tenant_blocks: u64,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.tenant_id); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct EngineMetrics {
    tenant_count: usize,
    total_roles: usize,
    total_principals: usize,
    total_abac_rules: usize,
    total_grants: usize,
    active_grants: usize,
    revoked_grants: usize,
    total_evaluations: u64,
    total_allows: u64,
    total_denies: u64,
    explicit_deny_overrides: u64,
    delegated_allows: u64,
    delegated_denies: u64,
    privilege_escalation_blocks: u64,
    cyclic_inheritance_blocks: u64,
    cross_tenant_blocks: u64,
}

pub struct ArchiveHeader {
    version: u8,
    flags: u8,
    tenant_count: u32,
    raw_len: u32,
    compressed_len: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) return 10_000;
        const scaled: u64 = (@as(u64, _.compressed_len) * 10_000) / @as(u64, _.raw_len);
        return @as(u32, @intCast(scaled));
    }
}

pub struct ArchiveImportReport {
    tenants_imported: usize,
    roles_imported: usize,
    principals_imported: usize,
    rules_imported: usize,
    grants_imported: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

// ============================================================================
// 3. Pure Utility Functions (FNV-1a64, Glob/Subsumption, ABAC, Frame Header)
// ============================================================================

pub fn computeFnv1a64(data: []const u8): u64 {
    let hash: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        hash ^= @as(u64, data[i]);
        hash *%= FNV_PRIME;
        i += 1;
    }
    return hash;
}

pub fn validatePermissionPattern(pattern: []const u8): void! {
    if (pattern.len == 0) {
        return error.EmptyPermission;
    }
    let i: usize = 0;
    while (i < pattern.len) {
        const ch = pattern[i];
        if (ch <= 0x20 or ch == 0x7f) {
            return error.InvalidPermissionPattern;
        }
        i += 1;
    }
}

/// Zero-allocation iterative glob matcher supporting arbitrary `*` wildcards.
pub fn matchPermission(pattern: []const u8, candidate: []const u8): bool {
    let pi: usize = 0;
    let ci: usize = 0;
    let star_pi: usize = pattern.len;
    let match_ci: usize = 0;

    while (ci < candidate.len) {
        if (pi < pattern.len and pattern[pi] == '*') {
            star_pi = pi;
            match_ci = ci;
            pi += 1;
        } else if (pi < pattern.len and pattern[pi] == candidate[ci]) {
            pi += 1;
            ci += 1;
        } else if (star_pi < pattern.len) {
            pi = star_pi + 1;
            match_ci += 1;
            ci = match_ci;
        } else {
            return false;
        }
    }

    while (pi < pattern.len and pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

/// Sound wildcard subsumption check: returns true iff every string matched by
/// `requested` is guaranteed to be matched by `granted`.
/// - Literal chars in `granted` match only identical literal chars in `requested`
///   (they NEVER match `*` in `requested`, preventing wildcard escalation).
/// - `*` in `granted` matches zero or more literal OR `*` chars in `requested`.
pub fn isPermissionSubsetOf(requested: []const u8, granted: []const u8): bool {
    if (requested.len == 0 or granted.len == 0) return false;

    let gi: usize = 0;
    let ri: usize = 0;
    let star_gi: usize = granted.len;
    let match_ri: usize = 0;

    while (ri < requested.len) {
        if (gi < granted.len and granted[gi] == '*') {
            star_gi = gi;
            match_ri = ri;
            gi += 1;
        } else if (gi < granted.len and requested[ri] != '*' and granted[gi] == requested[ri]) {
            gi += 1;
            ri += 1;
        } else if (star_gi < granted.len) {
            gi = star_gi + 1;
            match_ri += 1;
            ri = match_ri;
        } else {
            return false;
        }
    }

    while (gi < granted.len and granted[gi] == '*') {
        gi += 1;
    }
    return gi == granted.len;
}

fn containsInCommaList(csv_list: []const u8, needle: []const u8): bool {
    let start: usize = 0;
    let i: usize = 0;
    while (i <= csv_list.len) {
        if (i == csv_list.len or csv_list[i] == ',') {
            let s = start;
            let e = i;
            while (s < e and csv_list[s] == ' ') s += 1;
            while (e > s and csv_list[e - 1] == ' ') e -= 1;
            if (std.mem.eql(u8, csv_list[s..e], needle)) {
                return true;
            }
            start = i + 1;
        }
        i += 1;
    }
    return false;
}

fn parseI64Strict(s: []const u8): i64? {
    const trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (trimmed.len == 0) return null;
    return std.fmt.parseInt(i64, trimmed, 10) catch null;
}

pub fn evaluateCondition(cond: PolicyCondition, actual_value: ([]const u8)?): bool {
    return switch (cond.op) {
        .Exists => actual_value != null,
        .NotExists => actual_value == null,
        .Equals => {
            const val = actual_value orelse return false;
            return std.mem.eql(u8, val, cond.value);
        },
        .NotEquals => {
            const val = actual_value orelse return true;
            return !std.mem.eql(u8, val, cond.value);
        },
        .Prefix => {
            const val = actual_value orelse return false;
            return std.mem.startsWith(u8, val, cond.value);
        },
        .Suffix => {
            const val = actual_value orelse return false;
            return std.mem.endsWith(u8, val, cond.value);
        },
        .Contains => {
            const val = actual_value orelse return false;
            return std.mem.indexOf(u8, val, cond.value) != null;
        },
        .InList => {
            const val = actual_value orelse return false;
            return containsInCommaList(cond.value, val);
        },
        .NotInList => {
            const val = actual_value orelse return true;
            return !containsInCommaList(cond.value, val);
        },
        .GreaterThan => {
            const val = actual_value orelse return false;
            const lhs = parseI64Strict(val) orelse return false;
            const rhs = parseI64Strict(cond.value) orelse return false;
            return lhs > rhs;
        },
        .GreaterOrEqual => {
            const val = actual_value orelse return false;
            const lhs = parseI64Strict(val) orelse return false;
            const rhs = parseI64Strict(cond.value) orelse return false;
            return lhs >= rhs;
        },
        .LessThan => {
            const val = actual_value orelse return false;
            const lhs = parseI64Strict(val) orelse return false;
            const rhs = parseI64Strict(cond.value) orelse return false;
            return lhs < rhs;
        },
        .LessOrEqual => {
            const val = actual_value orelse return false;
            const lhs = parseI64Strict(val) orelse return false;
            const rhs = parseI64Strict(cond.value) orelse return false;
            return lhs <= rhs;
        },
    };
}

fn readU16LeSlice(buf: []const u8): u16 {
    return @as(u16, buf[0]) | (@as(u16, buf[1]) << 8);
}

fn readU32LeSlice(buf: []const u8): u32 {
    return @as(u32, buf[0]) |
        (@as(u32, buf[1]) << 8) |
        (@as(u32, buf[2]) << 16) |
        (@as(u32, buf[3]) << 24);
}

fn readU64LeSlice(buf: []const u8): u64 {
    return @as(u64, buf[0]) |
        (@as(u64, buf[1]) << 8) |
        (@as(u64, buf[2]) << 16) |
        (@as(u64, buf[3]) << 24) |
        (@as(u64, buf[4]) << 32) |
        (@as(u64, buf[5]) << 40) |
        (@as(u64, buf[6]) << 48) |
        (@as(u64, buf[7]) << 56);
}

fn writeU16LeSlice(buf: []u8, v: u16) {
    buf[0] = @as(u8, @truncate(v));
    buf[1] = @as(u8, @truncate(v >> 8));
}

fn writeU32LeSlice(buf: []u8, v: u32) {
    buf[0] = @as(u8, @truncate(v));
    buf[1] = @as(u8, @truncate(v >> 8));
    buf[2] = @as(u8, @truncate(v >> 16));
    buf[3] = @as(u8, @truncate(v >> 24));
}

fn writeU64LeSlice(buf: []u8, v: u64) {
    buf[0] = @as(u8, @truncate(v));
    buf[1] = @as(u8, @truncate(v >> 8));
    buf[2] = @as(u8, @truncate(v >> 16));
    buf[3] = @as(u8, @truncate(v >> 24));
    buf[4] = @as(u8, @truncate(v >> 32));
    buf[5] = @as(u8, @truncate(v >> 40));
    buf[6] = @as(u8, @truncate(v >> 48));
    buf[7] = @as(u8, @truncate(v >> 56));
}

/// Inspects and cryptographically verifies the 36-byte `"RBP1"` Zstd archive header
/// and compressed payload FNV-1a64 checksum without decompressing.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < RBP_HEADER_SIZE) {
        return error.ArchiveTooSmall;
    }
    if (!std.mem.eql(u8, archive[0..4], RBP_MAGIC)) {
        return error.InvalidArchiveMagic;
    }
    const version = archive[4];
    if (version != RBP_VERSION) {
        return error.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    if ((flags & RBP_FLAG_ZSTD) == 0 or (flags & ~RBP_FLAG_ZSTD) != 0) {
        return error.UnsupportedArchiveFlags;
    }
    const reserved = readU16LeSlice(archive[6..8]);
    if (reserved != 0) {
        return error.CorruptArchive;
    }
    const tenant_count = readU32LeSlice(archive[8..12]);
    const raw_len = readU32LeSlice(archive[12..16]);
    const compressed_len = readU32LeSlice(archive[16..20]);
    const raw_fnv64 = readU64LeSlice(archive[20..28]);
    const compressed_fnv64 = readU64LeSlice(archive[28..36]);

    const payload = archive[RBP_HEADER_SIZE..];
    if (payload.len != @as(usize, compressed_len)) {
        return error.CorruptArchive;
    }
    if (computeFnv1a64(payload) != compressed_fnv64) {
        return error.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        tenant_count: tenant_count,
        raw_len: raw_len,
        compressed_len: compressed_len,
        raw_fnv64: raw_fnv64,
        compressed_fnv64: compressed_fnv64,
    };
}

// ============================================================================
// 4. Internal Helpers, Owned Storage & Binary Codec
// ============================================================================

fn dupStr(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return unsafe { alloc.dupe(u8, s) } catch return error.OutOfMemory;
}

fn freeStringSlice(alloc: std.mem.Allocator, list: [][]u8) {
    let i: usize = 0;
    while (i < list.len) {
        unsafe { alloc.free(list[i]); }
        i += 1;
    }
    unsafe { alloc.free(list); }
}

fn freeStringArrayList(alloc: std.mem.Allocator, list: *ManagedVec<[]u8>) {
    let i: usize = 0;
    while (i < list.items.len) {
        unsafe { alloc.free(list.items[i]); }
        i += 1;
    }
    list.deinit();
}

fn cloneOwnedStringSlice(alloc: std.mem.Allocator, src: []const []u8): [][]u8! {
    let out = unsafe { alloc.alloc([]u8, src.len) } catch return error.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < built) {
            unsafe { alloc.free(out[k]); }
            k += 1;
        }
        unsafe { alloc.free(out); }
    }

    while (built < src.len) {
        out[built] = dupStr(alloc, src[built])?;
        built += 1;
    }
    return out;
}

fn containsStr(list: []const []u8, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], needle)) return true;
        i += 1;
    }
    return false;
}

fn appendUniqueStr(alloc: std.mem.Allocator, list: *ManagedVec<[]u8>, value: []const u8): bool! {
    if (containsStr(list.items, value)) return false;
    const copy = dupStr(alloc, value)?;
    errdefer { unsafe { alloc.free(copy); } }
    list.push(copy) catch return error.OutOfMemory;
    return true;
}

fn removeStrInPlace(alloc: std.mem.Allocator, list: *ManagedVec<[]u8>, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.items.len) {
        if (std.mem.eql(u8, list.items[i], needle)) {
            unsafe { alloc.free(list.items[i]); }
            * = list.orderedRemove(i);
            return true;
        }
        i += 1;
    }
    return false;
}

fn findAttrInSlice(attrs: []const AttrKv, key: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < attrs.len) {
        if (std.mem.eql(u8, attrs[i].key, key)) {
            return attrs[i].value;
        }
        i += 1;
    }
    return null;
}

struct AttrKvOwned {
    key: []u8,
    value: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

struct PolicyConditionOwned {
    scope: AttrScope,
    key: []u8,
    op: ConditionOp,
    value: []u8,

    fn asRef(): PolicyCondition {
        return PolicyCondition {
            scope: _.scope,
            key: _.key,
            op: _.op,
            value: _.value,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

struct RoleEntry {
    role_id: []u8,
    description: []u8,
    allow_permissions: ManagedVec<[]u8>,
    deny_permissions: ManagedVec<[]u8>,
    parent_roles: ManagedVec<[]u8>,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.role_id); }
        unsafe { alloc.free(_.description); }
        freeStringArrayList(alloc, &_.allow_permissions);
        freeStringArrayList(alloc, &_.deny_permissions);
        freeStringArrayList(alloc, &_.parent_roles);
    }
}

struct PrincipalEntry {
    principal_id: []u8,
    kind: PrincipalKind,
    enabled: bool,
    roles: ManagedVec<[]u8>,
    attributes: ManagedVec<AttrKvOwned>,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn findAttr(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            if (std.mem.eql(u8, _.attributes.items[i].key, key)) {
                return _.attributes.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.principal_id); }
        freeStringArrayList(alloc, &_.roles);
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            _.attributes.items[i].deinit(alloc);
            i += 1;
        }
        _.attributes.deinit();
    }
}

struct AbacRuleEntry {
    rule_id: []u8,
    description: []u8,
    effect: PolicyEffect,
    priority: u32,
    enabled: bool,
    action_pattern: []u8,
    resource_pattern: []u8,
    role_filter: []u8,
    conditions: ManagedVec<PolicyConditionOwned>,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.rule_id); }
        unsafe { alloc.free(_.description); }
        unsafe { alloc.free(_.action_pattern); }
        unsafe { alloc.free(_.resource_pattern); }
        unsafe { alloc.free(_.role_filter); }
        let i: usize = 0;
        while (i < _.conditions.items.len) {
            _.conditions.items[i].deinit(alloc);
            i += 1;
        }
        _.conditions.deinit();
    }
}

struct DelegatedGrantEntry {
    grant_id: []u8,
    delegator_id: []u8,
    root_delegator_id: []u8,
    agent_id: []u8,
    parent_grant_id: []u8,
    permissions: ManagedVec<[]u8>,
    resource_scope: []u8,
    depth: u8,
    max_sub_delegation_depth: u8,
    issued_at_ms: i64,
    expires_at_ms: i64,
    status: GrantStatus,
    revoked_at_ms: i64,
    revoke_reason: []u8,
    justification: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.grant_id); }
        unsafe { alloc.free(_.delegator_id); }
        unsafe { alloc.free(_.root_delegator_id); }
        unsafe { alloc.free(_.agent_id); }
        unsafe { alloc.free(_.parent_grant_id); }
        freeStringArrayList(alloc, &_.permissions);
        unsafe { alloc.free(_.resource_scope); }
        unsafe { alloc.free(_.revoke_reason); }
        unsafe { alloc.free(_.justification); }
    }
}

struct TenantSpace {
    tenant_id: []u8,
    roles: ManagedVec<RoleEntry>,
    principals: ManagedVec<PrincipalEntry>,
    rules: ManagedVec<AbacRuleEntry>,
    grants: ManagedVec<DelegatedGrantEntry>,
    evaluations: u64,
    allows: u64,
    denies: u64,
    explicit_deny_overrides: u64,
    delegated_allows: u64,
    delegated_denies: u64,
    privilege_escalation_blocks: u64,
    cyclic_inheritance_blocks: u64,
    cross_tenant_blocks: u64,

    fn findRoleIndex(role_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.roles.items.len) {
            if (std.mem.eql(u8, _.roles.items[i].role_id, role_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findPrincipalIndex(principal_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.principals.items.len) {
            if (std.mem.eql(u8, _.principals.items[i].principal_id, principal_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findRuleIndex(rule_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            if (std.mem.eql(u8, _.rules.items[i].rule_id, rule_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findGrantIndex(grant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.grants.items.len) {
            if (std.mem.eql(u8, _.grants.items[i].grant_id, grant_id)) return i;
            i += 1;
        }
        return null;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        let i: usize = 0;
        while (i < _.roles.items.len) {
            _.roles.items[i].deinit(alloc);
            i += 1;
        }
        _.roles.deinit();

        let j: usize = 0;
        while (j < _.principals.items.len) {
            _.principals.items[j].deinit(alloc);
            j += 1;
        }
        _.principals.deinit();

        let k: usize = 0;
        while (k < _.rules.items.len) {
            _.rules.items[k].deinit(alloc);
            k += 1;
        }
        _.rules.deinit();

        let g: usize = 0;
        while (g < _.grants.items.len) {
            _.grants.items[g].deinit(alloc);
            g += 1;
        }
        _.grants.deinit();
    }
}

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter {
            alloc: alloc,
            buf: OwnedBytes.init(alloc),
        };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return error.OutOfMemory;
    }

    fn writeBool(*_, v: bool): void! {
        _.writeU8(if (v) 1 else 0)?;
    }

    fn writeU32Le(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        writeU32LeSlice(&tmp, v);
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeU64Le(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        writeU64LeSlice(&tmp, v);
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeI64Le(*_, v: i64): void! {
        _.writeU64Le(@as(u64, @bitCast(v)))?;
    }

    fn writeStr(*_, s: []const u8): void! {
        _.writeU32Le(@as(u32, @intCast(s.len)))?;
        _.buf.appendSlice(s) catch return error.OutOfMemory;
    }

    fn writeStrList(*_, list: []const []u8): void! {
        _.writeU32Le(@as(u32, @intCast(list.len)))?;
        let i: usize = 0;
        while (i < list.len) {
            _.writeStr(list[i])?;
            i += 1;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): BinReader {
        return BinReader {
            data: data,
            pos: 0,
        };
    }

    fn remaining(): usize {
        return _.data.len - _.pos;
    }

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return error.CorruptArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readBool(*_): bool! {
        const b = _.readU8()?;
        if (b == 0) return false;
        if (b == 1) return true;
        return error.CorruptArchive;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) return error.CorruptArchive;
        const v = readU32LeSlice(_.data[_.pos .. _.pos + 4]);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) return error.CorruptArchive;
        const v = readU64LeSlice(_.data[_.pos .. _.pos + 8]);
        _.pos += 8;
        return v;
    }

    fn readI64Le(*_): i64! {
        const u = _.readU64Le()?;
        return @as(i64, @bitCast(u));
    }

    fn readStrAlloc(*_, alloc: std.mem.Allocator): []u8! {
        const len = @as(usize, _.readU32Le()?);
        if (len > _.remaining()) return error.CorruptArchive;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return dupStr(alloc, slice);
    }

    fn readStrListAlloc(*_, alloc: std.mem.Allocator, max_items: usize): ManagedVec<[]u8>! {
        const count = @as(usize, _.readU32Le()?);
        if (count > max_items) return error.CorruptArchive;
        let list = ManagedVec<[]u8>.init(alloc);
        errdefer freeStringArrayList(alloc, &list);

        let i: usize = 0;
        while (i < count) {
            const s = _.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(s); } }
            list.push(s) catch return error.OutOfMemory;
            i += 1;
        }
        return list;
    }
}

// ============================================================================
// 5. RbacPolicyEngine — Multi-Tenant RBAC + ABAC + Least-Privilege Delegation
// ============================================================================

struct EffectiveResolution {
    roles: ManagedVec<[]u8>,
    allow_perms: ManagedVec<[]u8>,
    allow_role_sources: ManagedVec<[]u8>,
    deny_perms: ManagedVec<[]u8>,
    deny_role_sources: ManagedVec<[]u8>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeStringArrayList(alloc, &_.roles);
        freeStringArrayList(alloc, &_.allow_perms);
        freeStringArrayList(alloc, &_.allow_role_sources);
        freeStringArrayList(alloc, &_.deny_perms);
        freeStringArrayList(alloc, &_.deny_role_sources);
    }
}

pub struct RbacPolicyEngine {
    alloc: std.mem.Allocator,
    config: PolicyEngineConfig,
    tenants: ManagedVec<TenantSpace>,
    global_evaluations: u64,
    global_allows: u64,
    global_denies: u64,
    global_explicit_deny_overrides: u64,
    global_delegated_allows: u64,
    global_delegated_denies: u64,
    global_privilege_escalation_blocks: u64,
    global_cyclic_inheritance_blocks: u64,
    global_cross_tenant_blocks: u64,
    deinitialized: bool,

    pub static fn init(alloc: std.mem.Allocator): RbacPolicyEngine! {
        return RbacPolicyEngine.initWithConfig(alloc, PolicyEngineConfig {});
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: PolicyEngineConfig): RbacPolicyEngine! {
        config.validate()?;
        return RbacPolicyEngine {
            alloc: alloc,
            config: config,
            tenants: ManagedVec<TenantSpace>.init(alloc),
            global_evaluations: 0,
            global_allows: 0,
            global_denies: 0,
            global_explicit_deny_overrides: 0,
            global_delegated_allows: 0,
            global_delegated_denies: 0,
            global_privilege_escalation_blocks: 0,
            global_cyclic_inheritance_blocks: 0,
            global_cross_tenant_blocks: 0,
            deinitialized: false,
        };
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }

    // ------------------------------------------------------------------------
    // 5.1 Tenant Management
    // ------------------------------------------------------------------------

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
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

    pub fn ensureTenant(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (_.findTenantIndex(tenant_id) != null) return;
        if (_.tenants.items.len >= _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }
        const tid_copy = dupStr(_.alloc, tenant_id)?;
        errdefer { unsafe { _.alloc.free(tid_copy); } }

        const space = TenantSpace {
            tenant_id: tid_copy,
            roles: ManagedVec<RoleEntry>.init(_.alloc),
            principals: ManagedVec<PrincipalEntry>.init(_.alloc),
            rules: ManagedVec<AbacRuleEntry>.init(_.alloc),
            grants: ManagedVec<DelegatedGrantEntry>.init(_.alloc),
            evaluations: 0,
            allows: 0,
            denies: 0,
            explicit_deny_overrides: 0,
            delegated_allows: 0,
            delegated_denies: 0,
            privilege_escalation_blocks: 0,
            cyclic_inheritance_blocks: 0,
            cross_tenant_blocks: 0,
        };
        _.tenants.push(space) catch return error.OutOfMemory;
    }

    pub fn removeTenant(*_, tenant_id: []const u8): bool {
        const idx = _.findTenantIndex(tenant_id) orelse return false;
        _.tenants.items[idx].deinit(_.alloc);
        * = _.tenants.orderedRemove(idx);
        return true;
    }

    // ------------------------------------------------------------------------
    // 5.2 Hierarchical RBAC Management (Role + inheritRole + Cycle Detection)
    // ------------------------------------------------------------------------

    pub fn defineRole(*_, input: RoleInput): void! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        if (input.role_id.len == 0) return error.EmptyRoleId;

        let i: usize = 0;
        while (i < input.allow_permissions.len) {
            validatePermissionPattern(input.allow_permissions[i])?;
            i += 1;
        }
        i = 0;
        while (i < input.deny_permissions.len) {
            validatePermissionPattern(input.deny_permissions[i])?;
            i += 1;
        }

        _.ensureTenant(input.tenant_id)?;
        const tidx = _.findTenantIndex(input.tenant_id).?;
        let tenant = &_.tenants.items[tidx];

        if (tenant.findRoleIndex(input.role_id) != null) {
            return error.RoleAlreadyExists;
        }
        if (tenant.roles.items.len >= _.config.max_roles_per_tenant) {
            return error.RoleCapacityExceeded;
        }

        const rid = dupStr(_.alloc, input.role_id)?;
        errdefer { unsafe { _.alloc.free(rid); } }
        const desc = dupStr(_.alloc, input.description)?;
        errdefer { unsafe { _.alloc.free(desc); } }

        let allows = ManagedVec<[]u8>.init(_.alloc);
        errdefer freeStringArrayList(_.alloc, &allows);
        i = 0;
        while (i < input.allow_permissions.len) {
            * = appendUniqueStr(_.alloc, &allows, input.allow_permissions[i])?;
            i += 1;
        }

        let denies = ManagedVec<[]u8>.init(_.alloc);
        errdefer freeStringArrayList(_.alloc, &denies);
        i = 0;
        while (i < input.deny_permissions.len) {
            * = appendUniqueStr(_.alloc, &denies, input.deny_permissions[i])?;
            i += 1;
        }

        const entry = RoleEntry {
            role_id: rid,
            description: desc,
            allow_permissions: allows,
            deny_permissions: denies,
            parent_roles: ManagedVec<[]u8>.init(_.alloc),
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
        };
        tenant.roles.push(entry) catch return error.OutOfMemory;
        allows = ManagedVec<[]u8>.init(_.alloc);
        denies = ManagedVec<[]u8>.init(_.alloc);
    }

    pub fn grantRolePermission(*_, tenant_id: []const u8, role_id: []const u8, permission: []const u8, now_ms: i64): void! {
        validatePermissionPattern(permission)?;
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const ridx = tenant.findRoleIndex(role_id) orelse return error.RoleNotFound;
        * = appendUniqueStr(_.alloc, &tenant.roles.items[ridx].allow_permissions, permission)?;
        tenant.roles.items[ridx].updated_at_ms = now_ms;
    }

    pub fn denyRolePermission(*_, tenant_id: []const u8, role_id: []const u8, permission: []const u8, now_ms: i64): void! {
        validatePermissionPattern(permission)?;
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const ridx = tenant.findRoleIndex(role_id) orelse return error.RoleNotFound;
        * = appendUniqueStr(_.alloc, &tenant.roles.items[ridx].deny_permissions, permission)?;
        tenant.roles.items[ridx].updated_at_ms = now_ms;
    }

    pub fn revokeRolePermission(*_, tenant_id: []const u8, role_id: []const u8, permission: []const u8, now_ms: i64): bool! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const ridx = tenant.findRoleIndex(role_id) orelse return error.RoleNotFound;
        const rem_allow = removeStrInPlace(_.alloc, &tenant.roles.items[ridx].allow_permissions, permission);
        const rem_deny = removeStrInPlace(_.alloc, &tenant.roles.items[ridx].deny_permissions, permission);
        if (rem_allow or rem_deny) {
            tenant.roles.items[ridx].updated_at_ms = now_ms;
            return true;
        }
        return false;
    }

    /// Computes whether `target_role_id` is reachable from `start_role_id` via `parent_roles` edges
    /// and measures the maximum inheritance depth starting from `start_role_id`.
    fn checkInheritanceReachAndDepth(
        tenant: *const TenantSpace,
        start_role_id: []const u8,
        target_role_id: []const u8,
    ): struct { reaches_target: bool, max_depth: usize }! {
        let stack_ids = ManagedVec<[]const u8>.init(_.alloc);
        defer stack_ids.deinit();
        let stack_depths = ManagedVec<usize>.init(_.alloc);
        defer stack_depths.deinit();
        let visited = ManagedVec<[]const u8>.init(_.alloc);
        defer visited.deinit();

        stack_ids.push(start_role_id) catch return error.OutOfMemory;
        stack_depths.push(1) catch return error.OutOfMemory;

        let max_depth: usize = 1;

        while (stack_ids.items.len > 0) {
            const cur = stack_ids.items[stack_ids.items.len - 1];
            const cur_depth = stack_depths.items[stack_depths.items.len - 1];
            * = stack_ids.pop();
            * = stack_depths.pop();

            if (std.mem.eql(u8, cur, target_role_id)) {
                return .{ .reaches_target = true, .max_depth = cur_depth };
            }
            if (cur_depth > max_depth) {
                max_depth = cur_depth;
            }

            let seen = false;
            let vi: usize = 0;
            while (vi < visited.items.len) {
                if (std.mem.eql(u8, visited.items[vi], cur)) {
                    seen = true;
                    break;
                }
                vi += 1;
            }
            if (seen) continue;
            visited.push(cur) catch return error.OutOfMemory;

            if (ridx := tenant.findRoleIndex(cur)) {
                const role = &tenant.roles.items[ridx];
                let pi: usize = 0;
                while (pi < role.parent_roles.items.len) {
                    stack_ids.push(role.parent_roles.items[pi]) catch return error.OutOfMemory;
                    stack_depths.push(cur_depth + 1) catch return error.OutOfMemory;
                    pi += 1;
                }
            }
        }

        return .{ .reaches_target = false, .max_depth = max_depth };
    }

    /// Declares `child_role_id` inherits all allow and deny permissions from `parent_role_id`.
    /// Performs write-time DFS cycle detection (`CyclicRoleInheritance`) and enforces
    /// `config.max_inheritance_depth` (`InheritanceDepthExceeded`).
    pub fn inheritRole(*_, tenant_id: []const u8, child_role_id: []const u8, parent_role_id: []const u8, now_ms: i64): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (child_role_id.len == 0 or parent_role_id.len == 0) return error.EmptyRoleId;

        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];

        const child_idx = tenant.findRoleIndex(child_role_id) orelse return error.RoleNotFound;
        if (tenant.findRoleIndex(parent_role_id) == null) return error.RoleNotFound;

        // Direct self-inheritance cycle check
        if (std.mem.eql(u8, child_role_id, parent_role_id)) {
            tenant.cyclic_inheritance_blocks += 1;
            _.global_cyclic_inheritance_blocks += 1;
            return error.CyclicRoleInheritance;
        }

        // Idempotent if already directly inherited
        if (containsStr(tenant.roles.items[child_idx].parent_roles.items, parent_role_id)) {
            return;
        }

        // Transitive cycle check: if `parent_role_id` can already reach `child_role_id`,
        // adding `child -> parent` would create a cycle!
        const probe = _.checkInheritanceReachAndDepth(tenant, parent_role_id, child_role_id)?;
        if (probe.reaches_target) {
            tenant.cyclic_inheritance_blocks += 1;
            _.global_cyclic_inheritance_blocks += 1;
            return error.CyclicRoleInheritance;
        }
        if (probe.max_depth + 1 > _.config.max_inheritance_depth) {
            return error.InheritanceDepthExceeded;
        }

        * = appendUniqueStr(_.alloc, &tenant.roles.items[child_idx].parent_roles, parent_role_id)?;
        tenant.roles.items[child_idx].updated_at_ms = now_ms;
    }

    pub fn uninheritRole(*_, tenant_id: []const u8, child_role_id: []const u8, parent_role_id: []const u8, now_ms: i64): bool! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const child_idx = tenant.findRoleIndex(child_role_id) orelse return error.RoleNotFound;
        const removed = removeStrInPlace(_.alloc, &tenant.roles.items[child_idx].parent_roles, parent_role_id);
        if (removed) {
            tenant.roles.items[child_idx].updated_at_ms = now_ms;
        }
        return removed;
    }

    pub fn deleteRole(*_, tenant_id: []const u8, role_id: []const u8): bool! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const ridx = tenant.findRoleIndex(role_id) orelse return false;

        // Clean up references in other roles' parent_roles and principals' roles
        let i: usize = 0;
        while (i < tenant.roles.items.len) {
            if (i != ridx) {
                * = removeStrInPlace(_.alloc, &tenant.roles.items[i].parent_roles, role_id);
            }
            i += 1;
        }
        let p: usize = 0;
        while (p < tenant.principals.items.len) {
            * = removeStrInPlace(_.alloc, &tenant.principals.items[p].roles, role_id);
            p += 1;
        }

        tenant.roles.items[ridx].deinit(_.alloc);
        * = tenant.roles.orderedRemove(ridx);
        return true;
    }

    static fn buildRoleView(alloc: std.mem.Allocator, tenant_id: []const u8, role: *const RoleEntry): RoleView! {
        const tid = dupStr(alloc, tenant_id)?;
        errdefer { unsafe { alloc.free(tid); } }
        const rid = dupStr(alloc, role.role_id)?;
        errdefer { unsafe { alloc.free(rid); } }
        const desc = dupStr(alloc, role.description)?;
        errdefer { unsafe { alloc.free(desc); } }
        const allows = cloneOwnedStringSlice(alloc, role.allow_permissions.items)?;
        errdefer freeStringSlice(alloc, allows);
        const denies = cloneOwnedStringSlice(alloc, role.deny_permissions.items)?;
        errdefer freeStringSlice(alloc, denies);
        const parents = cloneOwnedStringSlice(alloc, role.parent_roles.items)?;
        errdefer freeStringSlice(alloc, parents);

        return RoleView {
            alloc: alloc,
            tenant_id: tid,
            role_id: rid,
            description: desc,
            allow_permissions: allows,
            deny_permissions: denies,
            parent_roles: parents,
            created_at_ms: role.created_at_ms,
            updated_at_ms: role.updated_at_ms,
            deinitialized: false,
        };
    }

    pub fn getRole(alloc: std.mem.Allocator, tenant_id: []const u8, role_id: []const u8): RoleView! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const tenant = &_.tenants.items[tidx];
        const ridx = tenant.findRoleIndex(role_id) orelse return error.RoleNotFound;
        return RbacPolicyEngine.buildRoleView(alloc, tenant.tenant_id, &tenant.roles.items[ridx]);
    }

    pub fn listRoles(alloc: std.mem.Allocator, tenant_id: []const u8): RoleList! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const tenant = &_.tenants.items[tidx];
        let items = unsafe { alloc.alloc(RoleView, tenant.roles.items.len) } catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                items[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(items); }
        }

        while (built < tenant.roles.items.len) {
            items[built] = RbacPolicyEngine.buildRoleView(alloc, tenant.tenant_id, &tenant.roles.items[built])?;
            built += 1;
        }
        return RoleList {
            alloc: alloc,
            items: items,
            deinitialized: false,
        };
    }

    // ------------------------------------------------------------------------
    // 5.3 Principal Management & Effective Permission Resolution
    // ------------------------------------------------------------------------

    pub fn registerPrincipal(*_, input: PrincipalInput): void! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        if (input.principal_id.len == 0) return error.EmptyPrincipalId;

        let i: usize = 0;
        while (i < input.attributes.len) {
            if (input.attributes[i].key.len == 0) return error.EmptyAttributeKey;
            i += 1;
        }

        _.ensureTenant(input.tenant_id)?;
        const tidx = _.findTenantIndex(input.tenant_id).?;
        let tenant = &_.tenants.items[tidx];

        if (tenant.findPrincipalIndex(input.principal_id) != null) {
            return error.PrincipalAlreadyExists;
        }
        if (tenant.principals.items.len >= _.config.max_principals_per_tenant) {
            return error.PrincipalCapacityExceeded;
        }

        // Validate all initial roles exist in this tenant
        i = 0;
        while (i < input.roles.len) {
            if (tenant.findRoleIndex(input.roles[i]) == null) {
                return error.RoleNotFound;
            }
            i += 1;
        }

        const pid = dupStr(_.alloc, input.principal_id)?;
        errdefer { unsafe { _.alloc.free(pid); } }

        let roles = ManagedVec<[]u8>.init(_.alloc);
        errdefer freeStringArrayList(_.alloc, &roles);
        i = 0;
        while (i < input.roles.len) {
            * = appendUniqueStr(_.alloc, &roles, input.roles[i])?;
            i += 1;
        }

        let attrs = ManagedVec<AttrKvOwned>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < attrs.items.len) {
                attrs.items[k].deinit(_.alloc);
                k += 1;
            }
            attrs.deinit();
        }
        i = 0;
        while (i < input.attributes.len) {
            const ak = dupStr(_.alloc, input.attributes[i].key)?;
            errdefer { unsafe { _.alloc.free(ak); } }
            const av = dupStr(_.alloc, input.attributes[i].value)?;
            errdefer { unsafe { _.alloc.free(av); } }
            attrs.push(AttrKvOwned { key: ak, value: av }) catch return error.OutOfMemory;
            i += 1;
        }

        const entry = PrincipalEntry {
            principal_id: pid,
            kind: input.kind,
            enabled: input.enabled,
            roles: roles,
            attributes: attrs,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
        };
        tenant.principals.push(entry) catch return error.OutOfMemory;
        roles = ManagedVec<[]u8>.init(_.alloc);
        attrs = ManagedVec<AttrKvOwned>.init(_.alloc);
    }

    pub fn setPrincipalEnabled(*_, tenant_id: []const u8, principal_id: []const u8, enabled: bool, now_ms: i64): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const pidx = tenant.findPrincipalIndex(principal_id) orelse return error.PrincipalNotFound;
        tenant.principals.items[pidx].enabled = enabled;
        tenant.principals.items[pidx].updated_at_ms = now_ms;
    }

    pub fn assignRole(*_, tenant_id: []const u8, principal_id: []const u8, role_id: []const u8, now_ms: i64): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const pidx = tenant.findPrincipalIndex(principal_id) orelse return error.PrincipalNotFound;
        if (tenant.findRoleIndex(role_id) == null) return error.RoleNotFound;
        * = appendUniqueStr(_.alloc, &tenant.principals.items[pidx].roles, role_id)?;
        tenant.principals.items[pidx].updated_at_ms = now_ms;
    }

    pub fn unassignRole(*_, tenant_id: []const u8, principal_id: []const u8, role_id: []const u8, now_ms: i64): bool! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const pidx = tenant.findPrincipalIndex(principal_id) orelse return error.PrincipalNotFound;
        const removed = removeStrInPlace(_.alloc, &tenant.principals.items[pidx].roles, role_id);
        if (removed) {
            tenant.principals.items[pidx].updated_at_ms = now_ms;
        }
        return removed;
    }

    pub fn setPrincipalAttribute(*_, tenant_id: []const u8, principal_id: []const u8, key: []const u8, value: []const u8, now_ms: i64): void! {
        if (key.len == 0) return error.EmptyAttributeKey;
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const pidx = tenant.findPrincipalIndex(principal_id) orelse return error.PrincipalNotFound;
        let principal = &tenant.principals.items[pidx];

        let i: usize = 0;
        while (i < principal.attributes.items.len) {
            if (std.mem.eql(u8, principal.attributes.items[i].key, key)) {
                const new_val = dupStr(_.alloc, value)?;
                unsafe { _.alloc.free(principal.attributes.items[i].value); }
                principal.attributes.items[i].value = new_val;
                principal.updated_at_ms = now_ms;
                return;
            }
            i += 1;
        }

        const ak = dupStr(_.alloc, key)?;
        errdefer { unsafe { _.alloc.free(ak); } }
        const av = dupStr(_.alloc, value)?;
        errdefer { unsafe { _.alloc.free(av); } }
        principal.attributes.push(AttrKvOwned { key: ak, value: av }) catch return error.OutOfMemory;
        principal.updated_at_ms = now_ms;
    }

    fn resolvePrincipalInternal(tenant: *const TenantSpace, principal: *const PrincipalEntry): EffectiveResolution! {
        let res = EffectiveResolution {
            roles: ManagedVec<[]u8>.init(_.alloc),
            allow_perms: ManagedVec<[]u8>.init(_.alloc),
            allow_role_sources: ManagedVec<[]u8>.init(_.alloc),
            deny_perms: ManagedVec<[]u8>.init(_.alloc),
            deny_role_sources: ManagedVec<[]u8>.init(_.alloc),
        };
        errdefer res.deinit(_.alloc);

        let queue = ManagedVec<[]const u8>.init(_.alloc);
        defer queue.deinit();

        let i: usize = 0;
        while (i < principal.roles.items.len) {
            queue.push(principal.roles.items[i]) catch return error.OutOfMemory;
            i += 1;
        }

        let head: usize = 0;
        while (head < queue.items.len) {
            const role_id = queue.items[head];
            head += 1;

            if (containsStr(res.roles.items, role_id)) continue;
            const ridx = tenant.findRoleIndex(role_id) orelse continue;
            const role = &tenant.roles.items[ridx];

            * = appendUniqueStr(_.alloc, &res.roles, role.role_id)?;

            let a: usize = 0;
            while (a < role.allow_permissions.items.len) {
                const perm_copy = dupStr(_.alloc, role.allow_permissions.items[a])?;
                errdefer { unsafe { _.alloc.free(perm_copy); } }
                const src_copy = dupStr(_.alloc, role.role_id)?;
                errdefer { unsafe { _.alloc.free(src_copy); } }
                res.allow_perms.push(perm_copy) catch return error.OutOfMemory;
                res.allow_role_sources.push(src_copy) catch return error.OutOfMemory;
                a += 1;
            }

            let d: usize = 0;
            while (d < role.deny_permissions.items.len) {
                const perm_copy = dupStr(_.alloc, role.deny_permissions.items[d])?;
                errdefer { unsafe { _.alloc.free(perm_copy); } }
                const src_copy = dupStr(_.alloc, role.role_id)?;
                errdefer { unsafe { _.alloc.free(src_copy); } }
                res.deny_perms.push(perm_copy) catch return error.OutOfMemory;
                res.deny_role_sources.push(src_copy) catch return error.OutOfMemory;
                d += 1;
            }

            let p: usize = 0;
            while (p < role.parent_roles.items.len) {
                queue.push(role.parent_roles.items[p]) catch return error.OutOfMemory;
                p += 1;
            }
        }

        return res;
    }

    pub fn resolveEffectivePermissions(alloc: std.mem.Allocator, tenant_id: []const u8, principal_id: []const u8): EffectivePermissionSet! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const tenant = &_.tenants.items[tidx];
        const pidx = tenant.findPrincipalIndex(principal_id) orelse return error.PrincipalNotFound;
        const principal = &tenant.principals.items[pidx];

        let internal = _.resolvePrincipalInternal(tenant, principal)?;
        defer internal.deinit(_.alloc);

        const roles = cloneOwnedStringSlice(alloc, internal.roles.items)?;
        errdefer freeStringSlice(alloc, roles);

        // Deduplicate allow/deny permissions in the public view
        let uniq_allow = ManagedVec<[]u8>.init(alloc);
        defer freeStringArrayList(alloc, &uniq_allow);
        let i: usize = 0;
        while (i < internal.allow_perms.items.len) {
            * = appendUniqueStr(alloc, &uniq_allow, internal.allow_perms.items[i])?;
            i += 1;
        }
        const allow_slice = cloneOwnedStringSlice(alloc, uniq_allow.items)?;
        errdefer freeStringSlice(alloc, allow_slice);

        let uniq_deny = ManagedVec<[]u8>.init(alloc);
        defer freeStringArrayList(alloc, &uniq_deny);
        i = 0;
        while (i < internal.deny_perms.items.len) {
            * = appendUniqueStr(alloc, &uniq_deny, internal.deny_perms.items[i])?;
            i += 1;
        }
        const deny_slice = cloneOwnedStringSlice(alloc, uniq_deny.items)?;
        errdefer freeStringSlice(alloc, deny_slice);

        return EffectivePermissionSet {
            alloc: alloc,
            roles: roles,
            allow_permissions: allow_slice,
            deny_permissions: deny_slice,
            deinitialized: false,
        };
    }

    // ------------------------------------------------------------------------
    // 5.4 ABAC Rule Management
    // ------------------------------------------------------------------------

    pub fn addAbacRule(*_, input: AbacRuleInput): void! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        if (input.rule_id.len == 0) return error.EmptyRuleId;
        validatePermissionPattern(input.action_pattern)?;
        const res_pat = if (input.resource_pattern.len > 0) input.resource_pattern else "*";
        validatePermissionPattern(res_pat)?;

        let i: usize = 0;
        while (i < input.conditions.len) {
            const c = input.conditions[i];
            if (c.key.len == 0) return error.EmptyAttributeKey;
            if (c.op == .GreaterThan or c.op == .GreaterOrEqual or c.op == .LessThan or c.op == .LessOrEqual) {
                if (parseI64Strict(c.value) == null) return error.InvalidConditionValue;
            }
            i += 1;
        }

        _.ensureTenant(input.tenant_id)?;
        const tidx = _.findTenantIndex(input.tenant_id).?;
        let tenant = &_.tenants.items[tidx];

        if (tenant.findRuleIndex(input.rule_id) != null) {
            return error.RuleAlreadyExists;
        }
        if (tenant.rules.items.len >= _.config.max_rules_per_tenant) {
            return error.RuleCapacityExceeded;
        }

        const rid = dupStr(_.alloc, input.rule_id)?;
        errdefer { unsafe { _.alloc.free(rid); } }
        const desc = dupStr(_.alloc, input.description)?;
        errdefer { unsafe { _.alloc.free(desc); } }
        const act_pat = dupStr(_.alloc, input.action_pattern)?;
        errdefer { unsafe { _.alloc.free(act_pat); } }
        const res_pat_copy = dupStr(_.alloc, res_pat)?;
        errdefer { unsafe { _.alloc.free(res_pat_copy); } }
        const rfilter = dupStr(_.alloc, input.role_filter)?;
        errdefer { unsafe { _.alloc.free(rfilter); } }

        let conds = ManagedVec<PolicyConditionOwned>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < conds.items.len) {
                conds.items[k].deinit(_.alloc);
                k += 1;
            }
            conds.deinit();
        }

        i = 0;
        while (i < input.conditions.len) {
            const ck = dupStr(_.alloc, input.conditions[i].key)?;
            errdefer { unsafe { _.alloc.free(ck); } }
            const cv = dupStr(_.alloc, input.conditions[i].value)?;
            errdefer { unsafe { _.alloc.free(cv); } }
            conds.push(PolicyConditionOwned {
                scope: input.conditions[i].scope,
                key: ck,
                op: input.conditions[i].op,
                value: cv,
            }) catch return error.OutOfMemory;
            i += 1;
        }

        const entry = AbacRuleEntry {
            rule_id: rid,
            description: desc,
            effect: input.effect,
            priority: input.priority,
            enabled: input.enabled,
            action_pattern: act_pat,
            resource_pattern: res_pat_copy,
            role_filter: rfilter,
            conditions: conds,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
        };
        tenant.rules.push(entry) catch return error.OutOfMemory;
        conds = ManagedVec<PolicyConditionOwned>.init(_.alloc);
    }

    pub fn setAbacRuleEnabled(*_, tenant_id: []const u8, rule_id: []const u8, enabled: bool, now_ms: i64): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const ridx = tenant.findRuleIndex(rule_id) orelse return error.RuleNotFound;
        tenant.rules.items[ridx].enabled = enabled;
        tenant.rules.items[ridx].updated_at_ms = now_ms;
    }

    pub fn removeAbacRule(*_, tenant_id: []const u8, rule_id: []const u8): bool! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const ridx = tenant.findRuleIndex(rule_id) orelse return false;
        tenant.rules.items[ridx].deinit(_.alloc);
        * = tenant.rules.orderedRemove(ridx);
        return true;
    }

    pub fn hasAbacRule(tenant_id: []const u8, rule_id: []const u8): bool {
        const tidx = _.findTenantIndex(tenant_id) orelse return false;
        return _.tenants.items[tidx].findRuleIndex(rule_id) != null;
    }

    // ------------------------------------------------------------------------
    // 5.5 Core RBAC + ABAC Evaluation Engine with Explainable DecisionTrace
    // ------------------------------------------------------------------------

    static fn makeDecisionTrace(
        alloc: std.mem.Allocator,
        allowed: bool,
        effect: PolicyEffect,
        reason: DecisionReason,
        matched_rule_id: []const u8,
        matched_role_id: []const u8,
        matched_grant_id: []const u8,
        explanation: []const u8,
        evaluated_rules: usize,
        matched_rules: usize,
        effective_role_count: usize,
    ): DecisionTrace! {
        const rule_copy = dupStr(alloc, matched_rule_id)?;
        errdefer { unsafe { alloc.free(rule_copy); } }
        const role_copy = dupStr(alloc, matched_role_id)?;
        errdefer { unsafe { alloc.free(role_copy); } }
        const grant_copy = dupStr(alloc, matched_grant_id)?;
        errdefer { unsafe { alloc.free(grant_copy); } }
        const exp_copy = dupStr(alloc, explanation)?;
        errdefer { unsafe { alloc.free(exp_copy); } }

        return DecisionTrace {
            alloc: alloc,
            allowed: allowed,
            effect: effect,
            reason: reason,
            matched_rule_id: rule_copy,
            matched_role_id: role_copy,
            matched_grant_id: grant_copy,
            explanation: exp_copy,
            evaluated_rules: evaluated_rules,
            matched_rules: matched_rules,
            effective_role_count: effective_role_count,
            deinitialized: false,
        };
    }

    static fn lookupAttrValue(
        principal: (*const PrincipalEntry)?,
        subject_attrs: []const AttrKv,
        resource_attrs: []const AttrKv,
        env_attrs: []const AttrKv,
        scope: AttrScope,
        key: []const u8,
    ): ([]const u8)? {
        return switch (scope) {
            .Subject => {
                // Request-supplied subject_attrs override persistent principal attributes
                if (v := findAttrInSlice(subject_attrs, key)) return v;
                if (p := principal) return p.findAttr(key);
                return null;
            },
            .Resource => findAttrInSlice(resource_attrs, key),
            .Environment => findAttrInSlice(env_attrs, key),
        };
    }

    static fn ruleMatches(
        rule: *const AbacRuleEntry,
        action: []const u8,
        resource: []const u8,
        effective_roles: []const []u8,
        principal: (*const PrincipalEntry)?,
        subject_attrs: []const AttrKv,
        resource_attrs: []const AttrKv,
        env_attrs: []const AttrKv,
    ): bool {
        if (!rule.enabled) return false;
        if (!matchPermission(rule.action_pattern, action)) return false;
        if (!matchPermission(rule.resource_pattern, resource)) return false;
        if (rule.role_filter.len > 0 and !containsStr(effective_roles, rule.role_filter)) {
            return false;
        }
        let i: usize = 0;
        while (i < rule.conditions.items.len) {
            const c = rule.conditions.items[i].asRef();
            const actual = RbacPolicyEngine.lookupAttrValue(principal, subject_attrs, resource_attrs, env_attrs, c.scope, c.key);
            if (!evaluateCondition(c, actual)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Evaluates an access request across multi-tenant RBAC + ABAC layers.
    /// Strict Precedence:
    ///   CrossTenant -> Explicit ABAC Deny -> Explicit Role Deny -> ABAC Allow -> Role Allow -> Implicit Deny.
    pub fn evaluateAccess(*_, alloc: std.mem.Allocator, req: AccessRequest): DecisionTrace! {
        if (req.action.len == 0) return error.EmptyAction;
        _.global_evaluations += 1;

        const tidx_opt = _.findTenantIndex(req.tenant_id);
        if (tidx_opt == null) {
            _.global_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedTenantNotFound,
                "",
                "",
                "",
                "tenant not found in policy engine",
                0,
                0,
                0,
            );
        }
        let tenant = &_.tenants.items[tidx_opt.?];
        tenant.evaluations += 1;

        // Cross-tenant boundary enforcement
        if (req.resource_tenant_id.len > 0 and !std.mem.eql(u8, req.resource_tenant_id, req.tenant_id)) {
            tenant.denies += 1;
            tenant.cross_tenant_blocks += 1;
            _.global_denies += 1;
            _.global_cross_tenant_blocks += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedCrossTenant,
                "",
                "",
                "",
                "cross-tenant access denied: resource tenant differs from principal tenant",
                0,
                0,
                0,
            );
        }

        const pidx_opt = tenant.findPrincipalIndex(req.principal_id);
        if (pidx_opt == null) {
            tenant.denies += 1;
            _.global_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedPrincipalNotFound,
                "",
                "",
                "",
                "principal not registered in tenant",
                0,
                0,
                0,
            );
        }
        const principal = &tenant.principals.items[pidx_opt.?];
        if (!principal.enabled) {
            tenant.denies += 1;
            _.global_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedPrincipalDisabled,
                "",
                "",
                "",
                "principal is disabled",
                0,
                0,
                0,
            );
        }

        let eff = _.resolvePrincipalInternal(tenant, principal)?;
        defer eff.deinit(_.alloc);

        // Evaluate all ABAC rules
        let evaluated_rules: usize = 0;
        let matched_rules: usize = 0;
        let best_deny_rule_idx: usize? = null;
        let best_deny_priority: u32 = 0;
        let best_allow_rule_idx: usize? = null;
        let best_allow_priority: u32 = 0;

        let ri: usize = 0;
        while (ri < tenant.rules.items.len) {
            const rule = &tenant.rules.items[ri];
            if (rule.enabled) {
                evaluated_rules += 1;
                if (RbacPolicyEngine.ruleMatches(
                    rule,
                    req.action,
                    req.resource,
                    eff.roles.items,
                    principal,
                    req.subject_attrs,
                    req.resource_attrs,
                    req.env_attrs,
                )) {
                    matched_rules += 1;
                    if (rule.effect == .Deny) {
                        if (best_deny_rule_idx == null or rule.priority > best_deny_priority) {
                            best_deny_rule_idx = ri;
                            best_deny_priority = rule.priority;
                        }
                    } else {
                        if (best_allow_rule_idx == null or rule.priority > best_allow_priority) {
                            best_allow_rule_idx = ri;
                            best_allow_priority = rule.priority;
                        }
                    }
                }
            }
            ri += 1;
        }

        // Check RBAC role-level explicit deny and allow
        let matched_role_deny: ([]const u8)? = null;
        let di: usize = 0;
        while (di < eff.deny_perms.items.len) {
            if (matchPermission(eff.deny_perms.items[di], req.action)) {
                matched_role_deny = eff.deny_role_sources.items[di];
                break;
            }
            di += 1;
        }

        let matched_role_allow: ([]const u8)? = null;
        let ai: usize = 0;
        while (ai < eff.allow_perms.items.len) {
            if (matchPermission(eff.allow_perms.items[ai], req.action)) {
                matched_role_allow = eff.allow_role_sources.items[ai];
                break;
            }
            ai += 1;
        }

        const had_any_allow = (best_allow_rule_idx != null) or (matched_role_allow != null);

        // 1. Explicit ABAC Deny always wins
        if (deny_idx := best_deny_rule_idx) {
            const rule = &tenant.rules.items[deny_idx];
            tenant.denies += 1;
            _.global_denies += 1;
            if (had_any_allow) {
                tenant.explicit_deny_overrides += 1;
                _.global_explicit_deny_overrides += 1;
            }
            const msg = std.fmt.allocPrint(
                alloc,
                "explicit ABAC deny rule '{s}' (priority={d}) matched action '{s}' on '{s}'",
                .{ rule.rule_id, rule.priority, req.action, req.resource },
            ) catch return error.OutOfMemory;
            defer { unsafe { alloc.free(msg); } }
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedByExplicitAbacRule,
                rule.rule_id,
                "",
                "",
                msg,
                evaluated_rules,
                matched_rules,
                eff.roles.items.len,
            );
        }

        // 2. Explicit Role Deny overrides any Allow
        if (deny_role := matched_role_deny) {
            tenant.denies += 1;
            _.global_denies += 1;
            if (had_any_allow) {
                tenant.explicit_deny_overrides += 1;
                _.global_explicit_deny_overrides += 1;
            }
            const msg = std.fmt.allocPrint(
                alloc,
                "explicit role deny from '{s}' blocked action '{s}'",
                .{ deny_role, req.action },
            ) catch return error.OutOfMemory;
            defer { unsafe { alloc.free(msg); } }
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedByRoleExplicitDeny,
                "",
                deny_role,
                "",
                msg,
                evaluated_rules,
                matched_rules,
                eff.roles.items.len,
            );
        }

        // 3. ABAC Allow
        if (allow_idx := best_allow_rule_idx) {
            const rule = &tenant.rules.items[allow_idx];
            tenant.allows += 1;
            _.global_allows += 1;
            const msg = std.fmt.allocPrint(
                alloc,
                "allowed by ABAC rule '{s}' (priority={d}) on '{s}'",
                .{ rule.rule_id, rule.priority, req.resource },
            ) catch return error.OutOfMemory;
            defer { unsafe { alloc.free(msg); } }
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                true,
                .Allow,
                .AllowedByAbacRule,
                rule.rule_id,
                "",
                "",
                msg,
                evaluated_rules,
                matched_rules,
                eff.roles.items.len,
            );
        }

        // 4. Role Allow
        if (allow_role := matched_role_allow) {
            tenant.allows += 1;
            _.global_allows += 1;
            const msg = std.fmt.allocPrint(
                alloc,
                "allowed by inherited/assigned role '{s}' for action '{s}'",
                .{ allow_role, req.action },
            ) catch return error.OutOfMemory;
            defer { unsafe { alloc.free(msg); } }
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                true,
                .Allow,
                .AllowedByRolePermission,
                "",
                allow_role,
                "",
                msg,
                evaluated_rules,
                matched_rules,
                eff.roles.items.len,
            );
        }

        // 5. Default Implicit Deny
        tenant.denies += 1;
        _.global_denies += 1;
        return RbacPolicyEngine.makeDecisionTrace(
            alloc,
            false,
            .Deny,
            .DeniedByDefaultImplicit,
            "",
            "",
            "",
            "no matching allow rule or role permission (default deny)",
            evaluated_rules,
            matched_rules,
            eff.roles.items.len,
        );
    }

    // ------------------------------------------------------------------------
    // 5.6 Agent Least-Privilege Time-Bounded Delegation
    // ------------------------------------------------------------------------

    static fn permSubsumedByList(requested: []const u8, granted_list: []const []u8): bool {
        let i: usize = 0;
        while (i < granted_list.len) {
            if (isPermissionSubsetOf(requested, granted_list[i])) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    static fn permBlockedByDenyList(requested: []const u8, deny_list: []const []u8): bool {
        let i: usize = 0;
        while (i < deny_list.len) {
            // If deny pattern matches requested or overlaps via subsumption, reject
            if (matchPermission(deny_list[i], requested) or isPermissionSubsetOf(requested, deny_list[i])) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Issues a least-privilege time-bounded delegated grant from `delegator_id` to `agent_id`.
    /// Enforces:
    ///   - Strict subset validation (`PrivilegeEscalationDenied` if any requested permission or
    ///     resource scope exceeds the delegator's effective permissions or parent grant).
    ///   - Delegation chain depth limits (`DelegationDepthExceeded`).
    ///   - TTL bounds and parent expiration clamping (`expires_at_ms <= parent.expires_at_ms`).
    pub fn issueDelegatedGrant(*_, input: DelegatedGrantInput): void! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        if (input.grant_id.len == 0) return error.EmptyGrantId;
        if (input.delegator_id.len == 0 or input.agent_id.len == 0) return error.EmptyPrincipalId;
        if (input.permissions.len == 0) return error.EmptyPermission;
        if (input.ttl_ms <= 0 or input.ttl_ms > _.config.max_grant_ttl_ms) return error.InvalidTtl;

        const res_scope = if (input.resource_scope.len > 0) input.resource_scope else "*";
        validatePermissionPattern(res_scope)?;
        let pi: usize = 0;
        while (pi < input.permissions.len) {
            validatePermissionPattern(input.permissions[pi])?;
            pi += 1;
        }

        const tidx = _.findTenantIndex(input.tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];

        if (tenant.findGrantIndex(input.grant_id) != null) {
            return error.GrantAlreadyExists;
        }
        if (tenant.grants.items.len >= _.config.max_grants_per_tenant) {
            return error.GrantCapacityExceeded;
        }

        const delegator_idx = tenant.findPrincipalIndex(input.delegator_id) orelse return error.PrincipalNotFound;
        const agent_idx = tenant.findPrincipalIndex(input.agent_id) orelse return error.PrincipalNotFound;
        const delegator = &tenant.principals.items[delegator_idx];
        const agent = &tenant.principals.items[agent_idx];
        if (!delegator.enabled or !agent.enabled) {
            tenant.privilege_escalation_blocks += 1;
            _.global_privilege_escalation_blocks += 1;
            return error.PrivilegeEscalationDenied;
        }

        let depth: u8 = 1;
        let effective_expires_ms: i64 = input.now_ms + input.ttl_ms;
        let root_delegator_slice: []const u8 = input.delegator_id;

        if (input.parent_grant_id.len == 0) {
            // Root delegation from human/principal: must be strict subset of delegator's effective RBAC permissions
            if (depth > _.config.max_delegation_depth) {
                return error.DelegationDepthExceeded;
            }
            let eff = _.resolvePrincipalInternal(tenant, delegator)?;
            defer eff.deinit(_.alloc);

            pi = 0;
            while (pi < input.permissions.len) {
                const req_perm = input.permissions[pi];
                if (!RbacPolicyEngine.permSubsumedByList(req_perm, eff.allow_perms.items) or
                    RbacPolicyEngine.permBlockedByDenyList(req_perm, eff.deny_perms.items))
                {
                    tenant.privilege_escalation_blocks += 1;
                    _.global_privilege_escalation_blocks += 1;
                    return error.PrivilegeEscalationDenied;
                }
                pi += 1;
            }
        } else {
            // Chained sub-delegation from an existing grant
            const pg_idx = tenant.findGrantIndex(input.parent_grant_id) orelse return error.GrantNotFound;
            const parent = &tenant.grants.items[pg_idx];

            if (!std.mem.eql(u8, parent.agent_id, input.delegator_id)) {
                tenant.privilege_escalation_blocks += 1;
                _.global_privilege_escalation_blocks += 1;
                return error.PrivilegeEscalationDenied;
            }
            if (parent.status == .Revoked) return error.GrantRevoked;
            if (input.now_ms >= parent.expires_at_ms or parent.status == .Expired) return error.GrantExpired;

            if (parent.max_sub_delegation_depth == 0 or parent.depth >= _.config.max_delegation_depth) {
                return error.DelegationDepthExceeded;
            }
            depth = parent.depth + 1;
            if (depth > _.config.max_delegation_depth) {
                return error.DelegationDepthExceeded;
            }

            // Clamp sub-delegation capability & expiry to parent bounds
            if (input.max_sub_delegation_depth >= parent.max_sub_delegation_depth) {
                return error.DelegationDepthExceeded;
            }
            if (effective_expires_ms > parent.expires_at_ms) {
                effective_expires_ms = parent.expires_at_ms;
            }

            // Resource scope must be a subset of parent resource scope
            if (!isPermissionSubsetOf(res_scope, parent.resource_scope)) {
                tenant.privilege_escalation_blocks += 1;
                _.global_privilege_escalation_blocks += 1;
                return error.PrivilegeEscalationDenied;
            }

            // Every permission must be a strict subset of parent grant permissions
            pi = 0;
            while (pi < input.permissions.len) {
                if (!RbacPolicyEngine.permSubsumedByList(input.permissions[pi], parent.permissions.items)) {
                    tenant.privilege_escalation_blocks += 1;
                    _.global_privilege_escalation_blocks += 1;
                    return error.PrivilegeEscalationDenied;
                }
                pi += 1;
            }
            root_delegator_slice = parent.root_delegator_id;
        }

        // Allocate owned grant entry
        const gid = dupStr(_.alloc, input.grant_id)?;
        errdefer { unsafe { _.alloc.free(gid); } }
        const del_id = dupStr(_.alloc, input.delegator_id)?;
        errdefer { unsafe { _.alloc.free(del_id); } }
        const root_id = dupStr(_.alloc, root_delegator_slice)?;
        errdefer { unsafe { _.alloc.free(root_id); } }
        const ag_id = dupStr(_.alloc, input.agent_id)?;
        errdefer { unsafe { _.alloc.free(ag_id); } }
        const pg_id = dupStr(_.alloc, input.parent_grant_id)?;
        errdefer { unsafe { _.alloc.free(pg_id); } }
        const scope_copy = dupStr(_.alloc, res_scope)?;
        errdefer { unsafe { _.alloc.free(scope_copy); } }
        const rev_reason = dupStr(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(rev_reason); } }
        const just_copy = dupStr(_.alloc, input.justification)?;
        errdefer { unsafe { _.alloc.free(just_copy); } }

        let perms = ManagedVec<[]u8>.init(_.alloc);
        errdefer freeStringArrayList(_.alloc, &perms);
        pi = 0;
        while (pi < input.permissions.len) {
            * = appendUniqueStr(_.alloc, &perms, input.permissions[pi])?;
            pi += 1;
        }

        const entry = DelegatedGrantEntry {
            grant_id: gid,
            delegator_id: del_id,
            root_delegator_id: root_id,
            agent_id: ag_id,
            parent_grant_id: pg_id,
            permissions: perms,
            resource_scope: scope_copy,
            depth: depth,
            max_sub_delegation_depth: input.max_sub_delegation_depth,
            issued_at_ms: input.now_ms,
            expires_at_ms: effective_expires_ms,
            status: .Active,
            revoked_at_ms: 0,
            revoke_reason: rev_reason,
            justification: just_copy,
        };
        tenant.grants.push(entry) catch return error.OutOfMemory;
        perms = ManagedVec<[]u8>.init(_.alloc);
    }

    fn isGrantAncestorOf(tenant: *const TenantSpace, candidate_child_idx: usize, ancestor_grant_id: []const u8): bool {
        let cur_idx = candidate_child_idx;
        let hops: usize = 0;
        while (hops <= @as(usize, _.config.max_delegation_depth) + 2) {
            const p_id = tenant.grants.items[cur_idx].parent_grant_id;
            if (p_id.len == 0) return false;
            if (std.mem.eql(u8, p_id, ancestor_grant_id)) return true;
            cur_idx = tenant.findGrantIndex(p_id) orelse return false;
            hops += 1;
        }
        return false;
    }

    /// Instantly revokes a delegated grant and cascades revocation to all descendant sub-grants.
    pub fn revokeDelegatedGrant(*_, tenant_id: []const u8, grant_id: []const u8, now_ms: i64, reason: []const u8): RevocationReport! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const gidx = tenant.findGrantIndex(grant_id) orelse return error.GrantNotFound;

        let revoked_count: usize = 0;
        let cascaded_children: usize = 0;

        if (tenant.grants.items[gidx].status != .Revoked) {
            const reason_copy = dupStr(_.alloc, reason)?;
            unsafe { _.alloc.free(tenant.grants.items[gidx].revoke_reason); }
            tenant.grants.items[gidx].revoke_reason = reason_copy;
            tenant.grants.items[gidx].status = .Revoked;
            tenant.grants.items[gidx].revoked_at_ms = now_ms;
            revoked_count += 1;
        }

        // Cascade to all descendant grants
        let i: usize = 0;
        while (i < tenant.grants.items.len) {
            if (i != gidx and tenant.grants.items[i].status != .Revoked) {
                if (_.isGrantAncestorOf(tenant, i, grant_id)) {
                    const cascade_msg = dupStr(_.alloc, "parent grant revoked")?;
                    unsafe { _.alloc.free(tenant.grants.items[i].revoke_reason); }
                    tenant.grants.items[i].revoke_reason = cascade_msg;
                    tenant.grants.items[i].status = .Revoked;
                    tenant.grants.items[i].revoked_at_ms = now_ms;
                    revoked_count += 1;
                    cascaded_children += 1;
                }
            }
            i += 1;
        }

        return RevocationReport {
            revoked_count: revoked_count,
            cascaded_children: cascaded_children,
        };
    }

    /// Verifies whether an Agent is authorized to perform `req.action` on `req.resource`
    /// under delegated grant `req.grant_id` at `req.now_ms`.
    pub fn verifyDelegatedAction(*_, alloc: std.mem.Allocator, req: DelegatedActionRequest): DecisionTrace! {
        if (req.action.len == 0) return error.EmptyAction;
        _.global_evaluations += 1;

        const tidx_opt = _.findTenantIndex(req.tenant_id);
        if (tidx_opt == null) {
            _.global_denies += 1;
            _.global_delegated_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedTenantNotFound,
                "",
                "",
                req.grant_id,
                "tenant not found for delegated action",
                0,
                0,
                0,
            );
        }
        let tenant = &_.tenants.items[tidx_opt.?];
        tenant.evaluations += 1;

        if (req.resource_tenant_id.len > 0 and !std.mem.eql(u8, req.resource_tenant_id, req.tenant_id)) {
            tenant.denies += 1;
            tenant.delegated_denies += 1;
            tenant.cross_tenant_blocks += 1;
            _.global_denies += 1;
            _.global_delegated_denies += 1;
            _.global_cross_tenant_blocks += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedCrossTenant,
                "",
                "",
                req.grant_id,
                "cross-tenant delegated action denied",
                0,
                0,
                0,
            );
        }

        const gidx_opt = tenant.findGrantIndex(req.grant_id);
        if (gidx_opt == null) {
            tenant.denies += 1;
            tenant.delegated_denies += 1;
            _.global_denies += 1;
            _.global_delegated_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedGrantNotFound,
                "",
                "",
                req.grant_id,
                "delegated grant not found",
                0,
                0,
                0,
            );
        }

        const grant = &tenant.grants.items[gidx_opt.?];

        if (!std.mem.eql(u8, grant.agent_id, req.agent_id)) {
            tenant.denies += 1;
            tenant.delegated_denies += 1;
            _.global_denies += 1;
            _.global_delegated_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedGrantAgentMismatch,
                "",
                "",
                grant.grant_id,
                "grant is bound to a different agent principal",
                0,
                0,
                0,
            );
        }

        // Walk grant and ancestor chain for revocation / expiry
        let cur_idx = gidx_opt.?;
        let hops: usize = 0;
        while (hops <= @as(usize, _.config.max_delegation_depth) + 2) {
            const cur_g = &tenant.grants.items[cur_idx];
            if (cur_g.status == .Revoked) {
                tenant.denies += 1;
                tenant.delegated_denies += 1;
                _.global_denies += 1;
                _.global_delegated_denies += 1;
                return RbacPolicyEngine.makeDecisionTrace(
                    alloc,
                    false,
                    .Deny,
                    .DeniedGrantRevoked,
                    "",
                    "",
                    cur_g.grant_id,
                    "delegated grant or ancestor grant has been revoked",
                    0,
                    0,
                    0,
                );
            }
            if (req.now_ms >= cur_g.expires_at_ms or cur_g.status == .Expired) {
                tenant.denies += 1;
                tenant.delegated_denies += 1;
                _.global_denies += 1;
                _.global_delegated_denies += 1;
                return RbacPolicyEngine.makeDecisionTrace(
                    alloc,
                    false,
                    .Deny,
                    .DeniedGrantExpired,
                    "",
                    "",
                    cur_g.grant_id,
                    "delegated grant or ancestor grant has expired",
                    0,
                    0,
                    0,
                );
            }
            if (cur_g.parent_grant_id.len == 0) break;
            cur_idx = tenant.findGrantIndex(cur_g.parent_grant_id) orelse {
                tenant.denies += 1;
                tenant.delegated_denies += 1;
                _.global_denies += 1;
                _.global_delegated_denies += 1;
                return RbacPolicyEngine.makeDecisionTrace(
                    alloc,
                    false,
                    .Deny,
                    .DeniedGrantRevoked,
                    "",
                    "",
                    grant.grant_id,
                    "ancestor grant missing",
                    0,
                    0,
                    0,
                );
            };
            hops += 1;
        }

        // Verify resource scope
        if (!matchPermission(grant.resource_scope, req.resource)) {
            tenant.denies += 1;
            tenant.delegated_denies += 1;
            _.global_denies += 1;
            _.global_delegated_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedGrantResourceMismatch,
                "",
                "",
                grant.grant_id,
                "target resource is outside delegated resource_scope",
                0,
                0,
                0,
            );
        }

        // Verify action matches granted permissions
        let action_ok = false;
        let pi: usize = 0;
        while (pi < grant.permissions.items.len) {
            if (matchPermission(grant.permissions.items[pi], req.action)) {
                action_ok = true;
                break;
            }
            pi += 1;
        }
        if (!action_ok) {
            tenant.denies += 1;
            tenant.delegated_denies += 1;
            _.global_denies += 1;
            _.global_delegated_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedGrantScopeMismatch,
                "",
                "",
                grant.grant_id,
                "requested action is outside delegated grant permissions",
                0,
                0,
                0,
            );
        }

        // Verify root delegator still exists, is enabled, and still holds the privilege
        const root_idx_opt = tenant.findPrincipalIndex(grant.root_delegator_id);
        if (root_idx_opt == null or !tenant.principals.items[root_idx_opt.?].enabled) {
            tenant.denies += 1;
            tenant.delegated_denies += 1;
            _.global_denies += 1;
            _.global_delegated_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedDelegatorLostPrivilege,
                "",
                "",
                grant.grant_id,
                "root delegator no longer exists or is disabled",
                0,
                0,
                0,
            );
        }
        const root_delegator = &tenant.principals.items[root_idx_opt.?];
        let root_eff = _.resolvePrincipalInternal(tenant, root_delegator)?;
        defer root_eff.deinit(_.alloc);

        let root_still_allows = false;
        let ai: usize = 0;
        while (ai < root_eff.allow_perms.items.len) {
            if (matchPermission(root_eff.allow_perms.items[ai], req.action)) {
                root_still_allows = true;
                break;
            }
            ai += 1;
        }
        let root_now_denies = false;
        let di: usize = 0;
        while (di < root_eff.deny_perms.items.len) {
            if (matchPermission(root_eff.deny_perms.items[di], req.action)) {
                root_now_denies = true;
                break;
            }
            di += 1;
        }
        if (!root_still_allows or root_now_denies) {
            tenant.denies += 1;
            tenant.delegated_denies += 1;
            _.global_denies += 1;
            _.global_delegated_denies += 1;
            return RbacPolicyEngine.makeDecisionTrace(
                alloc,
                false,
                .Deny,
                .DeniedDelegatorLostPrivilege,
                "",
                "",
                grant.grant_id,
                "root delegator no longer possesses required permission",
                0,
                0,
                root_eff.roles.items.len,
            );
        }

        // Dynamic ABAC ExplicitDeny guard: delegated grants can NEVER bypass an ABAC Deny rule
        let evaluated_rules: usize = 0;
        let ri: usize = 0;
        while (ri < tenant.rules.items.len) {
            const rule = &tenant.rules.items[ri];
            if (rule.enabled and rule.effect == .Deny) {
                evaluated_rules += 1;
                if (RbacPolicyEngine.ruleMatches(
                    rule,
                    req.action,
                    req.resource,
                    root_eff.roles.items,
                    root_delegator,
                    req.subject_attrs,
                    req.resource_attrs,
                    req.env_attrs,
                )) {
                    tenant.denies += 1;
                    tenant.delegated_denies += 1;
                    tenant.explicit_deny_overrides += 1;
                    _.global_denies += 1;
                    _.global_delegated_denies += 1;
                    _.global_explicit_deny_overrides += 1;
                    const msg = std.fmt.allocPrint(
                        alloc,
                        "delegated grant '{s}' overridden by explicit ABAC deny rule '{s}'",
                        .{ grant.grant_id, rule.rule_id },
                    ) catch return error.OutOfMemory;
                    defer { unsafe { alloc.free(msg); } }
                    return RbacPolicyEngine.makeDecisionTrace(
                        alloc,
                        false,
                        .Deny,
                        .DeniedByExplicitAbacRule,
                        rule.rule_id,
                        "",
                        grant.grant_id,
                        msg,
                        evaluated_rules,
                        1,
                        root_eff.roles.items.len,
                    );
                }
            }
            ri += 1;
        }

        // All checks passed!
        tenant.allows += 1;
        tenant.delegated_allows += 1;
        _.global_allows += 1;
        _.global_delegated_allows += 1;
        const msg = std.fmt.allocPrint(
            alloc,
            "allowed via delegated grant '{s}' (depth={d}, root='{s}') for action '{s}' on '{s}'",
            .{ grant.grant_id, grant.depth, grant.root_delegator_id, req.action, req.resource },
        ) catch return error.OutOfMemory;
        defer { unsafe { alloc.free(msg); } }
        return RbacPolicyEngine.makeDecisionTrace(
            alloc,
            true,
            .Allow,
            .AllowedByDelegatedGrant,
            "",
            "",
            grant.grant_id,
            msg,
            evaluated_rules,
            0,
            root_eff.roles.items.len,
        );
    }

    static fn buildGrantView(alloc: std.mem.Allocator, tenant_id: []const u8, g: *const DelegatedGrantEntry, now_ms: i64): DelegatedGrantView! {
        const gid = dupStr(alloc, g.grant_id)?;
        errdefer { unsafe { alloc.free(gid); } }
        const tid = dupStr(alloc, tenant_id)?;
        errdefer { unsafe { alloc.free(tid); } }
        const del_id = dupStr(alloc, g.delegator_id)?;
        errdefer { unsafe { alloc.free(del_id); } }
        const root_id = dupStr(alloc, g.root_delegator_id)?;
        errdefer { unsafe { alloc.free(root_id); } }
        const ag_id = dupStr(alloc, g.agent_id)?;
        errdefer { unsafe { alloc.free(ag_id); } }
        const pg_id = dupStr(alloc, g.parent_grant_id)?;
        errdefer { unsafe { alloc.free(pg_id); } }
        const perms = cloneOwnedStringSlice(alloc, g.permissions.items)?;
        errdefer freeStringSlice(alloc, perms);
        const scope = dupStr(alloc, g.resource_scope)?;
        errdefer { unsafe { alloc.free(scope); } }
        const rev_reason = dupStr(alloc, g.revoke_reason)?;
        errdefer { unsafe { alloc.free(rev_reason); } }
        const just = dupStr(alloc, g.justification)?;
        errdefer { unsafe { alloc.free(just); } }

        const eff_status: GrantStatus = if (g.status == .Revoked) .Revoked else if (now_ms >= g.expires_at_ms) .Expired else .Active;

        return DelegatedGrantView {
            alloc: alloc,
            grant_id: gid,
            tenant_id: tid,
            delegator_id: del_id,
            root_delegator_id: root_id,
            agent_id: ag_id,
            parent_grant_id: pg_id,
            permissions: perms,
            resource_scope: scope,
            depth: g.depth,
            max_sub_delegation_depth: g.max_sub_delegation_depth,
            issued_at_ms: g.issued_at_ms,
            expires_at_ms: g.expires_at_ms,
            status: eff_status,
            revoked_at_ms: g.revoked_at_ms,
            revoke_reason: rev_reason,
            justification: just,
            deinitialized: false,
        };
    }

    pub fn getDelegatedGrant(alloc: std.mem.Allocator, tenant_id: []const u8, grant_id: []const u8, now_ms: i64): DelegatedGrantView! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const tenant = &_.tenants.items[tidx];
        const gidx = tenant.findGrantIndex(grant_id) orelse return error.GrantNotFound;
        return RbacPolicyEngine.buildGrantView(alloc, tenant.tenant_id, &tenant.grants.items[gidx], now_ms);
    }

    pub fn listDelegatedGrants(alloc: std.mem.Allocator, tenant_id: []const u8, now_ms: i64): DelegatedGrantList! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const tenant = &_.tenants.items[tidx];
        let items = unsafe { alloc.alloc(DelegatedGrantView, tenant.grants.items.len) } catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                items[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(items); }
        }
        while (built < tenant.grants.items.len) {
            items[built] = RbacPolicyEngine.buildGrantView(alloc, tenant.tenant_id, &tenant.grants.items[built], now_ms)?;
            built += 1;
        }
        return DelegatedGrantList {
            alloc: alloc,
            items: items,
            deinitialized: false,
        };
    }

    pub fn pruneExpiredGrants(*_, tenant_id: []const u8, now_ms: i64): usize! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        let removed: usize = 0;
        let i: usize = 0;
        while (i < tenant.grants.items.len) {
            if (tenant.grants.items[i].status != .Revoked and now_ms >= tenant.grants.items[i].expires_at_ms) {
                tenant.grants.items[i].deinit(_.alloc);
                * = tenant.grants.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    // ------------------------------------------------------------------------
    // 5.7 Governance Metrics & Markdown Operations Report
    // ------------------------------------------------------------------------

    pub fn getTenantStats(alloc: std.mem.Allocator, tenant_id: []const u8, now_ms: i64): TenantPolicyStatsView! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const t = &_.tenants.items[tidx];
        const tid = dupStr(alloc, t.tenant_id)?;

        let active_g: usize = 0;
        let revoked_g: usize = 0;
        let i: usize = 0;
        while (i < t.grants.items.len) {
            if (t.grants.items[i].status == .Revoked) {
                revoked_g += 1;
            } else if (now_ms < t.grants.items[i].expires_at_ms) {
                active_g += 1;
            }
            i += 1;
        }

        return TenantPolicyStatsView {
            alloc: alloc,
            tenant_id: tid,
            role_count: t.roles.items.len,
            principal_count: t.principals.items.len,
            abac_rule_count: t.rules.items.len,
            grant_count: t.grants.items.len,
            active_grant_count: active_g,
            revoked_grant_count: revoked_g,
            evaluations: t.evaluations,
            allows: t.allows,
            denies: t.denies,
            explicit_deny_overrides: t.explicit_deny_overrides,
            delegated_allows: t.delegated_allows,
            delegated_denies: t.delegated_denies,
            privilege_escalation_blocks: t.privilege_escalation_blocks,
            cyclic_inheritance_blocks: t.cyclic_inheritance_blocks,
            cross_tenant_blocks: t.cross_tenant_blocks,
            deinitialized: false,
        };
    }

    pub fn getMetrics(now_ms: i64): EngineMetrics {
        let total_roles: usize = 0;
        let total_principals: usize = 0;
        let total_rules: usize = 0;
        let total_grants: usize = 0;
        let active_grants: usize = 0;
        let revoked_grants: usize = 0;

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            const t = &_.tenants.items[i];
            total_roles += t.roles.items.len;
            total_principals += t.principals.items.len;
            total_rules += t.rules.items.len;
            total_grants += t.grants.items.len;
            let g: usize = 0;
            while (g < t.grants.items.len) {
                if (t.grants.items[g].status == .Revoked) {
                    revoked_grants += 1;
                } else if (now_ms < t.grants.items[g].expires_at_ms) {
                    active_grants += 1;
                }
                g += 1;
            }
            i += 1;
        }

        return EngineMetrics {
            tenant_count: _.tenants.items.len,
            total_roles: total_roles,
            total_principals: total_principals,
            total_abac_rules: total_rules,
            total_grants: total_grants,
            active_grants: active_grants,
            revoked_grants: revoked_grants,
            total_evaluations: _.global_evaluations,
            total_allows: _.global_allows,
            total_denies: _.global_denies,
            explicit_deny_overrides: _.global_explicit_deny_overrides,
            delegated_allows: _.global_delegated_allows,
            delegated_denies: _.global_delegated_denies,
            privilege_escalation_blocks: _.global_privilege_escalation_blocks,
            cyclic_inheritance_blocks: _.global_cyclic_inheritance_blocks,
            cross_tenant_blocks: _.global_cross_tenant_blocks,
        };
    }

    pub fn renderMarkdownReport(alloc: std.mem.Allocator, title: []const u8, now_ms: i64): []u8! {
        let out = OwnedBytes.init(alloc);

        const heading = if (title.len > 0) title else "Agent RBAC + ABAC Policy Governance Report";
        const m = _.getMetrics(now_ms);

        const hdr = std.fmt.allocPrint(alloc, "# {s}\n\n", .{ heading }) catch return error.OutOfMemory;
        defer { unsafe { alloc.free(hdr); } }
        out.appendSlice(hdr) catch return error.OutOfMemory;

        const summary = std.fmt.allocPrint(
            alloc,
            "## Global Summary\n\n" ++
            "- **Tenants**: {d}\n" ++
            "- **Policy Graph**: {d} roles, {d} principals, {d} ABAC rules\n" ++
            "- **Delegated Grants**: {d} total ({d} active, {d} revoked)\n" ++
            "- **Evaluations**: {d} total ({d} Allow, {d} Deny, {d} ExplicitDeny overrides)\n" ++
            "- **Delegated Actions**: {d} allowed, {d} denied\n" ++
            "- **Zero-Trust Security Blocks**: {d} privilege escalation blocks, {d} cyclic inheritance blocks, {d} cross-tenant blocks\n\n",
            .{
                m.tenant_count,
                m.total_roles,
                m.total_principals,
                m.total_abac_rules,
                m.total_grants,
                m.active_grants,
                m.revoked_grants,
                m.total_evaluations,
                m.total_allows,
                m.total_denies,
                m.explicit_deny_overrides,
                m.delegated_allows,
                m.delegated_denies,
                m.privilege_escalation_blocks,
                m.cyclic_inheritance_blocks,
                m.cross_tenant_blocks,
            },
        ) catch return error.OutOfMemory;
        defer { unsafe { alloc.free(summary); } }
        out.appendSlice(summary) catch return error.OutOfMemory;

        out.appendSlice(
            "## Tenant Breakdown\n\n" ++
            "| Tenant ID | Roles | Principals | ABAC Rules | Grants (Active/Revoked) | Evals (Allow/Deny) | Escalation / Cycle / CrossTenant Blocks |\n" ++
            "| --- | ---: | ---: | ---: | ---: | ---: | ---: |\n",
        ) catch return error.OutOfMemory;

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            const t = &_.tenants.items[i];
            let active_g: usize = 0;
            let revoked_g: usize = 0;
            let g: usize = 0;
            while (g < t.grants.items.len) {
                if (t.grants.items[g].status == .Revoked) {
                    revoked_g += 1;
                } else if (now_ms < t.grants.items[g].expires_at_ms) {
                    active_g += 1;
                }
                g += 1;
            }
            const row = std.fmt.allocPrint(
                alloc,
                "| `{s}` | {d} | {d} | {d} | {d}/{d} | {d}/{d} | {d}/{d}/{d} |\n",
                .{
                    t.tenant_id,
                    t.roles.items.len,
                    t.principals.items.len,
                    t.rules.items.len,
                    active_g,
                    revoked_g,
                    t.allows,
                    t.denies,
                    t.privilege_escalation_blocks,
                    t.cyclic_inheritance_blocks,
                    t.cross_tenant_blocks,
                },
            ) catch return error.OutOfMemory;
            defer { unsafe { alloc.free(row); } }
            out.appendSlice(row) catch return error.OutOfMemory;
            i += 1;
        }

        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 5.8 RFC 8878 Zstd ("RBP1") Archive Export & Atomic Staged Recovery
    // ------------------------------------------------------------------------

    static fn serializeTenant(w: *BinWriter, t: *const TenantSpace): void! {
        w.writeStr(t.tenant_id)?;
        w.writeU64Le(t.evaluations)?;
        w.writeU64Le(t.allows)?;
        w.writeU64Le(t.denies)?;
        w.writeU64Le(t.explicit_deny_overrides)?;
        w.writeU64Le(t.delegated_allows)?;
        w.writeU64Le(t.delegated_denies)?;
        w.writeU64Le(t.privilege_escalation_blocks)?;
        w.writeU64Le(t.cyclic_inheritance_blocks)?;
        w.writeU64Le(t.cross_tenant_blocks)?;

        // Roles
        w.writeU32Le(@as(u32, @intCast(t.roles.items.len)))?;
        let i: usize = 0;
        while (i < t.roles.items.len) {
            const r = &t.roles.items[i];
            w.writeStr(r.role_id)?;
            w.writeStr(r.description)?;
            w.writeStrList(r.allow_permissions.items)?;
            w.writeStrList(r.deny_permissions.items)?;
            w.writeStrList(r.parent_roles.items)?;
            w.writeI64Le(r.created_at_ms)?;
            w.writeI64Le(r.updated_at_ms)?;
            i += 1;
        }

        // Principals
        w.writeU32Le(@as(u32, @intCast(t.principals.items.len)))?;
        i = 0;
        while (i < t.principals.items.len) {
            const p = &t.principals.items[i];
            w.writeStr(p.principal_id)?;
            w.writeU8(@intFromEnum(p.kind))?;
            w.writeBool(p.enabled)?;
            w.writeStrList(p.roles.items)?;
            w.writeU32Le(@as(u32, @intCast(p.attributes.items.len)))?;
            let a: usize = 0;
            while (a < p.attributes.items.len) {
                w.writeStr(p.attributes.items[a].key)?;
                w.writeStr(p.attributes.items[a].value)?;
                a += 1;
            }
            w.writeI64Le(p.created_at_ms)?;
            w.writeI64Le(p.updated_at_ms)?;
            i += 1;
        }

        // ABAC Rules
        w.writeU32Le(@as(u32, @intCast(t.rules.items.len)))?;
        i = 0;
        while (i < t.rules.items.len) {
            const rule = &t.rules.items[i];
            w.writeStr(rule.rule_id)?;
            w.writeStr(rule.description)?;
            w.writeU8(@intFromEnum(rule.effect))?;
            w.writeU32Le(rule.priority)?;
            w.writeBool(rule.enabled)?;
            w.writeStr(rule.action_pattern)?;
            w.writeStr(rule.resource_pattern)?;
            w.writeStr(rule.role_filter)?;
            w.writeU32Le(@as(u32, @intCast(rule.conditions.items.len)))?;
            let c: usize = 0;
            while (c < rule.conditions.items.len) {
                w.writeU8(@intFromEnum(rule.conditions.items[c].scope))?;
                w.writeStr(rule.conditions.items[c].key)?;
                w.writeU8(@intFromEnum(rule.conditions.items[c].op))?;
                w.writeStr(rule.conditions.items[c].value)?;
                c += 1;
            }
            w.writeI64Le(rule.created_at_ms)?;
            w.writeI64Le(rule.updated_at_ms)?;
            i += 1;
        }

        // Delegated Grants
        w.writeU32Le(@as(u32, @intCast(t.grants.items.len)))?;
        i = 0;
        while (i < t.grants.items.len) {
            const g = &t.grants.items[i];
            w.writeStr(g.grant_id)?;
            w.writeStr(g.delegator_id)?;
            w.writeStr(g.root_delegator_id)?;
            w.writeStr(g.agent_id)?;
            w.writeStr(g.parent_grant_id)?;
            w.writeStrList(g.permissions.items)?;
            w.writeStr(g.resource_scope)?;
            w.writeU8(g.depth)?;
            w.writeU8(g.max_sub_delegation_depth)?;
            w.writeI64Le(g.issued_at_ms)?;
            w.writeI64Le(g.expires_at_ms)?;
            w.writeU8(@intFromEnum(g.status))?;
            w.writeI64Le(g.revoked_at_ms)?;
            w.writeStr(g.revoke_reason)?;
            w.writeStr(g.justification)?;
            i += 1;
        }
    }

    static fn buildArchiveFrame(
        alloc: std.mem.Allocator,
        raw: []const u8,
        tenant_count: u32,
        level: i32,
        max_archive_bytes: usize,
    ): []u8! {
        if (raw.len > max_archive_bytes) return error.ArchiveTooLarge;
        const compressed = zstdCompressWithLevel(alloc, raw, level, true) catch return error.ZstdError;
        defer { unsafe { alloc.free(compressed); } }

        const total_len = RBP_HEADER_SIZE + compressed.len;
        if (total_len > max_archive_bytes) return error.ArchiveTooLarge;

        let frame = unsafe { alloc.alloc(u8, total_len) } catch return error.OutOfMemory;
        @memcpy(frame[0..4], RBP_MAGIC);
        frame[4] = RBP_VERSION;
        frame[5] = RBP_FLAG_ZSTD;
        writeU16LeSlice(frame[6..8], 0);
        writeU32LeSlice(frame[8..12], tenant_count);
        writeU32LeSlice(frame[12..16], @as(u32, @intCast(raw.len)));
        writeU32LeSlice(frame[16..20], @as(u32, @intCast(compressed.len)));
        writeU64LeSlice(frame[20..28], computeFnv1a64(raw));
        writeU64LeSlice(frame[28..36], computeFnv1a64(compressed));
        @memcpy(frame[RBP_HEADER_SIZE..], compressed);
        return frame;
    }

    pub fn exportArchive(alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(alloc, _.config.default_zstd_level);
    }

    pub fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): []u8! {
        let w = BinWriter.init(alloc);
        defer w.deinit();

        w.writeU64Le(_.global_evaluations)?;
        w.writeU64Le(_.global_allows)?;
        w.writeU64Le(_.global_denies)?;
        w.writeU64Le(_.global_explicit_deny_overrides)?;
        w.writeU64Le(_.global_delegated_allows)?;
        w.writeU64Le(_.global_delegated_denies)?;
        w.writeU64Le(_.global_privilege_escalation_blocks)?;
        w.writeU64Le(_.global_cyclic_inheritance_blocks)?;
        w.writeU64Le(_.global_cross_tenant_blocks)?;

        w.writeU32Le(@as(u32, @intCast(_.tenants.items.len)))?;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            RbacPolicyEngine.serializeTenant(&w, &_.tenants.items[i])?;
            i += 1;
        }

        return RbacPolicyEngine.buildArchiveFrame(
            alloc,
            w.buf.items,
            @as(u32, @intCast(_.tenants.items.len)),
            level,
            _.config.max_archive_bytes,
        );
    }

    pub fn exportTenantArchive(alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(alloc, tenant_id, _.config.default_zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator, tenant_id: []const u8, level: i32): []u8! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const t = &_.tenants.items[tidx];

        let w = BinWriter.init(alloc);
        defer w.deinit();

        w.writeU64Le(t.evaluations)?;
        w.writeU64Le(t.allows)?;
        w.writeU64Le(t.denies)?;
        w.writeU64Le(t.explicit_deny_overrides)?;
        w.writeU64Le(t.delegated_allows)?;
        w.writeU64Le(t.delegated_denies)?;
        w.writeU64Le(t.privilege_escalation_blocks)?;
        w.writeU64Le(t.cyclic_inheritance_blocks)?;
        w.writeU64Le(t.cross_tenant_blocks)?;

        w.writeU32Le(1)?;
        RbacPolicyEngine.serializeTenant(&w, t)?;

        return RbacPolicyEngine.buildArchiveFrame(alloc, w.buf.items, 1, level, _.config.max_archive_bytes);
    }

    static fn deserializeTenant(alloc: std.mem.Allocator, config: PolicyEngineConfig, r: *BinReader): TenantSpace! {
        const tid = r.readStrAlloc(alloc)?;
        errdefer { unsafe { alloc.free(tid); } }
        if (tid.len == 0) return error.CorruptArchive;

        const evals = r.readU64Le()?;
        const allows = r.readU64Le()?;
        const denies = r.readU64Le()?;
        const exp_deny = r.readU64Le()?;
        const del_allow = r.readU64Le()?;
        const del_deny = r.readU64Le()?;
        const esc_blk = r.readU64Le()?;
        const cyc_blk = r.readU64Le()?;
        const xt_blk = r.readU64Le()?;

        // Roles
        const role_cnt = @as(usize, r.readU32Le()?);
        if (role_cnt > config.max_roles_per_tenant) return error.CorruptArchive;
        let roles = ManagedVec<RoleEntry>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < roles.items.len) {
                roles.items[k].deinit(alloc);
                k += 1;
            }
            roles.deinit();
        }
        let i: usize = 0;
        while (i < role_cnt) {
            const rid = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(rid); } }
            const desc = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(desc); } }
            let ap = r.readStrListAlloc(alloc, 4096)?;
            errdefer freeStringArrayList(alloc, &ap);
            let dp = r.readStrListAlloc(alloc, 4096)?;
            errdefer freeStringArrayList(alloc, &dp);
            let pr = r.readStrListAlloc(alloc, 512)?;
            errdefer freeStringArrayList(alloc, &pr);
            const c_ms = r.readI64Le()?;
            const u_ms = r.readI64Le()?;
            roles.push(RoleEntry {
                role_id: rid,
                description: desc,
                allow_permissions: ap,
                deny_permissions: dp,
                parent_roles: pr,
                created_at_ms: c_ms,
                updated_at_ms: u_ms,
            }) catch return error.OutOfMemory;
            ap = ManagedVec<[]u8>.init(alloc);
            dp = ManagedVec<[]u8>.init(alloc);
            pr = ManagedVec<[]u8>.init(alloc);
            i += 1;
        }

        // Principals
        const prin_cnt = @as(usize, r.readU32Le()?);
        if (prin_cnt > config.max_principals_per_tenant) return error.CorruptArchive;
        let principals = ManagedVec<PrincipalEntry>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < principals.items.len) {
                principals.items[k].deinit(alloc);
                k += 1;
            }
            principals.deinit();
        }
        i = 0;
        while (i < prin_cnt) {
            const pid = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(pid); } }
            const kind = PrincipalKind.fromU8(r.readU8()?)?;
            const enabled = r.readBool()?;
            let proles = r.readStrListAlloc(alloc, 512)?;
            errdefer freeStringArrayList(alloc, &proles);
            const attr_cnt = @as(usize, r.readU32Le()?);
            if (attr_cnt > 1024) return error.CorruptArchive;
            let attrs = ManagedVec<AttrKvOwned>.init(alloc);
            errdefer {
                let k: usize = 0;
                while (k < attrs.items.len) {
                    attrs.items[k].deinit(alloc);
                    k += 1;
                }
                attrs.deinit();
            }
            let a: usize = 0;
            while (a < attr_cnt) {
                const ak = r.readStrAlloc(alloc)?;
                errdefer { unsafe { alloc.free(ak); } }
                const av = r.readStrAlloc(alloc)?;
                errdefer { unsafe { alloc.free(av); } }
                attrs.push(AttrKvOwned { key: ak, value: av }) catch return error.OutOfMemory;
                a += 1;
            }
            const c_ms = r.readI64Le()?;
            const u_ms = r.readI64Le()?;
            principals.push(PrincipalEntry {
                principal_id: pid,
                kind: kind,
                enabled: enabled,
                roles: proles,
                attributes: attrs,
                created_at_ms: c_ms,
                updated_at_ms: u_ms,
            }) catch return error.OutOfMemory;
            proles = ManagedVec<[]u8>.init(alloc);
            attrs = ManagedVec<AttrKvOwned>.init(alloc);
            i += 1;
        }

        // ABAC Rules
        const rule_cnt = @as(usize, r.readU32Le()?);
        if (rule_cnt > config.max_rules_per_tenant) return error.CorruptArchive;
        let rules = ManagedVec<AbacRuleEntry>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < rules.items.len) {
                rules.items[k].deinit(alloc);
                k += 1;
            }
            rules.deinit();
        }
        i = 0;
        while (i < rule_cnt) {
            const rid = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(rid); } }
            const desc = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(desc); } }
            const effect = PolicyEffect.fromU8(r.readU8()?)?;
            const priority = r.readU32Le()?;
            const enabled = r.readBool()?;
            const act_pat = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(act_pat); } }
            const res_pat = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(res_pat); } }
            const rfilter = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(rfilter); } }
            const cond_cnt = @as(usize, r.readU32Le()?);
            if (cond_cnt > 256) return error.CorruptArchive;
            let conds = ManagedVec<PolicyConditionOwned>.init(alloc);
            errdefer {
                let k: usize = 0;
                while (k < conds.items.len) {
                    conds.items[k].deinit(alloc);
                    k += 1;
                }
                conds.deinit();
            }
            let c: usize = 0;
            while (c < cond_cnt) {
                const sc = AttrScope.fromU8(r.readU8()?)?;
                const ck = r.readStrAlloc(alloc)?;
                errdefer { unsafe { alloc.free(ck); } }
                const op = ConditionOp.fromU8(r.readU8()?)?;
                const cv = r.readStrAlloc(alloc)?;
                errdefer { unsafe { alloc.free(cv); } }
                conds.push(PolicyConditionOwned {
                    scope: sc,
                    key: ck,
                    op: op,
                    value: cv,
                }) catch return error.OutOfMemory;
                c += 1;
            }
            const c_ms = r.readI64Le()?;
            const u_ms = r.readI64Le()?;
            rules.push(AbacRuleEntry {
                rule_id: rid,
                description: desc,
                effect: effect,
                priority: priority,
                enabled: enabled,
                action_pattern: act_pat,
                resource_pattern: res_pat,
                role_filter: rfilter,
                conditions: conds,
                created_at_ms: c_ms,
                updated_at_ms: u_ms,
            }) catch return error.OutOfMemory;
            conds = ManagedVec<PolicyConditionOwned>.init(alloc);
            i += 1;
        }

        // Delegated Grants
        const grant_cnt = @as(usize, r.readU32Le()?);
        if (grant_cnt > config.max_grants_per_tenant) return error.CorruptArchive;
        let grants = ManagedVec<DelegatedGrantEntry>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < grants.items.len) {
                grants.items[k].deinit(alloc);
                k += 1;
            }
            grants.deinit();
        }
        i = 0;
        while (i < grant_cnt) {
            const gid = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(gid); } }
            const del_id = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(del_id); } }
            const root_id = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(root_id); } }
            const ag_id = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(ag_id); } }
            const pg_id = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(pg_id); } }
            let perms = r.readStrListAlloc(alloc, 4096)?;
            errdefer freeStringArrayList(alloc, &perms);
            const rscope = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(rscope); } }
            const depth = r.readU8()?;
            const max_sub = r.readU8()?;
            const issued = r.readI64Le()?;
            const expires = r.readI64Le()?;
            const status = GrantStatus.fromU8(r.readU8()?)?;
            const rev_ms = r.readI64Le()?;
            const rev_reason = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(rev_reason); } }
            const just = r.readStrAlloc(alloc)?;
            errdefer { unsafe { alloc.free(just); } }
            grants.push(DelegatedGrantEntry {
                grant_id: gid,
                delegator_id: del_id,
                root_delegator_id: root_id,
                agent_id: ag_id,
                parent_grant_id: pg_id,
                permissions: perms,
                resource_scope: rscope,
                depth: depth,
                max_sub_delegation_depth: max_sub,
                issued_at_ms: issued,
                expires_at_ms: expires,
                status: status,
                revoked_at_ms: rev_ms,
                revoke_reason: rev_reason,
                justification: just,
            }) catch return error.OutOfMemory;
            perms = ManagedVec<[]u8>.init(alloc);
            i += 1;
        }

        const space = TenantSpace {
            tenant_id: tid,
            roles: roles,
            principals: principals,
            rules: rules,
            grants: grants,
            evaluations: evals,
            allows: allows,
            denies: denies,
            explicit_deny_overrides: exp_deny,
            delegated_allows: del_allow,
            delegated_denies: del_deny,
            privilege_escalation_blocks: esc_blk,
            cyclic_inheritance_blocks: cyc_blk,
            cross_tenant_blocks: xt_blk,
        };
        roles = ManagedVec<RoleEntry>.init(alloc);
        principals = ManagedVec<PrincipalEntry>.init(alloc);
        rules = ManagedVec<AbacRuleEntry>.init(alloc);
        grants = ManagedVec<DelegatedGrantEntry>.init(alloc);
        return space;
    }

    pub fn importArchive(*_, archive: []const u8): ArchiveImportReport! {
        if (archive.len > _.config.max_archive_bytes) return error.ArchiveTooLarge;
        const hdr = inspectArchiveHeader(archive)?;
        if (@as(usize, hdr.raw_len) > _.config.max_archive_bytes) return error.ArchiveTooLarge;

        const comp_payload = archive[RBP_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch return error.ZstdError;
        defer { unsafe { _.alloc.free(raw); } }

        if (raw.len != @as(usize, hdr.raw_len)) return error.CorruptArchive;
        if (computeFnv1a64(raw) != hdr.raw_fnv64) return error.ChecksumMismatch;

        let r = BinReader.init(raw);
        const g_evals = r.readU64Le()?;
        const g_allows = r.readU64Le()?;
        const g_denies = r.readU64Le()?;
        const g_exp_deny = r.readU64Le()?;
        const g_del_allow = r.readU64Le()?;
        const g_del_deny = r.readU64Le()?;
        const g_esc_blk = r.readU64Le()?;
        const g_cyc_blk = r.readU64Le()?;
        const g_xt_blk = r.readU64Le()?;

        const t_cnt = @as(usize, r.readU32Le()?);
        if (t_cnt != @as(usize, hdr.tenant_count) or t_cnt > _.config.max_tenants) {
            return error.CorruptArchive;
        }

        let staged = ManagedVec<TenantSpace>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged.items.len) {
                staged.items[k].deinit(_.alloc);
                k += 1;
            }
            staged.deinit();
        }

        let roles_imported: usize = 0;
        let principals_imported: usize = 0;
        let rules_imported: usize = 0;
        let grants_imported: usize = 0;

        let ti: usize = 0;
        while (ti < t_cnt) {
            let space = RbacPolicyEngine.deserializeTenant(_.alloc, _.config, &r)?;
            errdefer space.deinit(_.alloc);
            roles_imported += space.roles.items.len;
            principals_imported += space.principals.items.len;
            rules_imported += space.rules.items.len;
            grants_imported += space.grants.items.len;
            staged.push(space) catch return error.OutOfMemory;
            ti += 1;
        }

        if (r.remaining() != 0) return error.CorruptArchive;

        // Verify tenant capacity before mutating live state
        let new_tenants: usize = 0;
        ti = 0;
        while (ti < staged.items.len) {
            if (_.findTenantIndex(staged.items[ti].tenant_id) == null) {
                new_tenants += 1;
            }
            ti += 1;
        }
        if (_.tenants.items.len + new_tenants > _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }
        _.tenants.ensureUnusedCapacity(new_tenants) catch return error.OutOfMemory;

        // Atomic infallible commit
        ti = 0;
        while (ti < staged.items.len) {
            const incoming = staged.items[ti];
            if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = incoming;
            } else {
                _.tenants.appendAssumeCapacity(incoming);
            }
            ti += 1;
        }
        staged.deinit();

        _.global_evaluations = @max(_.global_evaluations, g_evals);
        _.global_allows = @max(_.global_allows, g_allows);
        _.global_denies = @max(_.global_denies, g_denies);
        _.global_explicit_deny_overrides = @max(_.global_explicit_deny_overrides, g_exp_deny);
        _.global_delegated_allows = @max(_.global_delegated_allows, g_del_allow);
        _.global_delegated_denies = @max(_.global_delegated_denies, g_del_deny);
        _.global_privilege_escalation_blocks = @max(_.global_privilege_escalation_blocks, g_esc_blk);
        _.global_cyclic_inheritance_blocks = @max(_.global_cyclic_inheritance_blocks, g_cyc_blk);
        _.global_cross_tenant_blocks = @max(_.global_cross_tenant_blocks, g_xt_blk);

        return ArchiveImportReport {
            tenants_imported: t_cnt,
            roles_imported: roles_imported,
            principals_imported: principals_imported,
            rules_imported: rules_imported,
            grants_imported: grants_imported,
            raw_bytes: raw.len,
            compressed_bytes: comp_payload.len,
        };
    }
}
