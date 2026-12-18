// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error RbacPolicyError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyRoleId, EmptyPrincipalId, EmptyPermission, EmptyRuleId, EmptyGrantId, EmptyAttributeKey, EmptyAction, InvalidPermissionPattern, InvalidTtl, InvalidDelegationDepth, InvalidConditionValue, TenantNotFound, TenantAlreadyExists, TenantCapacityExceeded, RoleNotFound, RoleAlreadyExists, RoleCapacityExceeded, CyclicRoleInheritance, InheritanceDepthExceeded, PrincipalNotFound, PrincipalAlreadyExists, PrincipalCapacityExceeded, RuleNotFound, RuleAlreadyExists, RuleCapacityExceeded, GrantNotFound, GrantAlreadyExists, GrantCapacityExceeded, GrantExpired, GrantRevoked, DelegationDepthExceeded, PrivilegeEscalationDenied, CrossTenantAccessDenied, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, UnsupportedArchiveFlags, ChecksumMismatch, CorruptArchive, ZstdError }

export enum PolicyEffect {
    Allow = 0,
    Deny = 1
}

export enum DecisionReason {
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
    DeniedDelegatorLostPrivilege = 16
}

export enum AttrScope {
    Subject = 0,
    Resource = 1,
    Environment = 2
}

export enum ConditionOp {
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
    NotExists = 12
}

export enum PrincipalKind {
    Human = 0,
    Service = 1,
    Agent = 2
}

export enum GrantStatus {
    Active = 0,
    Revoked = 1,
    Expired = 2
}

export class PolicyEngineConfig {
    max_tenants: usize,
    max_roles_per_tenant: usize,
    max_principals_per_tenant: usize,
    max_rules_per_tenant: usize,
    max_grants_per_tenant: usize,
    max_inheritance_depth: usize,
    max_delegation_depth: u8,
    max_grant_ttl_ms: i64,
    default_zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class AttrKv {
    key: &[]u8,
    value: &[]u8,
}

export class PolicyCondition {
    scope: AttrScope,
    key: &[]u8,
    op: ConditionOp,
    value: &[]u8,
}

export class RoleInput {
    tenant_id: &[]u8,
    role_id: &[]u8,
    description: &[]u8,
    allow_permissions: &[]&[]u8,
    deny_permissions: &[]&[]u8,
    now_ms: i64,
}

export class PrincipalInput {
    tenant_id: &[]u8,
    principal_id: &[]u8,
    kind: PrincipalKind,
    enabled: bool,
    roles: &[]&[]u8,
    attributes: &[]AttrKv,
    now_ms: i64,
}

export class AbacRuleInput {
    tenant_id: &[]u8,
    rule_id: &[]u8,
    description: &[]u8,
    effect: PolicyEffect,
    priority: u32,
    enabled: bool,
    action_pattern: &[]u8,
    resource_pattern: &[]u8,
    role_filter: &[]u8,
    conditions: &[]PolicyCondition,
    now_ms: i64,
}

export class AccessRequest {
    tenant_id: &[]u8,
    principal_id: &[]u8,
    action: &[]u8,
    resource: &[]u8,
    resource_tenant_id: &[]u8,
    subject_attrs: &[]AttrKv,
    resource_attrs: &[]AttrKv,
    env_attrs: &[]AttrKv,
    now_ms: i64,
}

export class DelegatedGrantInput {
    grant_id: &[]u8,
    tenant_id: &[]u8,
    delegator_id: &[]u8,
    agent_id: &[]u8,
    parent_grant_id: &[]u8,
    permissions: &[]&[]u8,
    resource_scope: &[]u8,
    max_sub_delegation_depth: u8,
    ttl_ms: i64,
    now_ms: i64,
    justification: &[]u8,
}

export class DelegatedActionRequest {
    tenant_id: &[]u8,
    grant_id: &[]u8,
    agent_id: &[]u8,
    action: &[]u8,
    resource: &[]u8,
    resource_tenant_id: &[]u8,
    subject_attrs: &[]AttrKv,
    resource_attrs: &[]AttrKv,
    env_attrs: &[]AttrKv,
    now_ms: i64,
}

export class RevocationReport {
    revoked_count: usize,
    cascaded_children: usize,
}

export class DecisionTrace {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DecisionTrace);
}

export class RoleView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    role_id: []u8,
    description: []u8,
    allow_permissions: [][]u8,
    deny_permissions: [][]u8,
    parent_roles: [][]u8,
    created_at_ms: i64,
    updated_at_ms: i64,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut RoleView);
}

export class RoleList {
    alloc: std.mem.Allocator,
    items: []RoleView,
    deinitialized: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut RoleList);
}

export class EffectivePermissionSet {
    alloc: std.mem.Allocator,
    roles: [][]u8,
    allow_permissions: [][]u8,
    deny_permissions: [][]u8,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EffectivePermissionSet);
}

export class DelegatedGrantView {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DelegatedGrantView);
}

export class DelegatedGrantList {
    alloc: std.mem.Allocator,
    items: []DelegatedGrantView,
    deinitialized: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DelegatedGrantList);
}

export class TenantPolicyStatsView {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantPolicyStatsView);
}

export class EngineMetrics {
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

export class ArchiveHeader {
    version: u8,
    flags: u8,
    tenant_count: u32,
    raw_len: u32,
    compressed_len: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    tenants_imported: usize,
    roles_imported: usize,
    principals_imported: usize,
    rules_imported: usize,
    grants_imported: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn validatePermissionPattern(pattern: &[]u8): !void;
export fn matchPermission(pattern: &[]u8, candidate: &[]u8): bool;
export fn isPermissionSubsetOf(requested: &[]u8, granted: &[]u8): bool;
export fn containsInCommaList(csv_list: &[]u8, needle: &[]u8): bool;
export fn parseI64Strict(s: &[]u8): i64?;
export fn evaluateCondition(cond: PolicyCondition, actual_value: (&[]u8)?): bool;
export fn readU16LeSlice(buf: &[]u8): u16;
export fn readU32LeSlice(buf: &[]u8): u32;
export fn readU64LeSlice(buf: &[]u8): u64;
export fn writeU16LeSlice(buf: []u8, v: u16);
export fn writeU32LeSlice(buf: []u8, v: u32);
export fn writeU64LeSlice(buf: []u8, v: u64);
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export fn dupStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn freeStringSlice(alloc: std.mem.Allocator, list: [][]u8);
export fn freeStringArrayList(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged([]u8));
export fn cloneOwnedStringSlice(alloc: std.mem.Allocator, src: &[][]u8): ![][]u8;
export fn containsStr(list: &[][]u8, needle: &[]u8): bool;
export fn appendUniqueStr(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged([]u8), value: &[]u8): !bool;
export fn removeStrInPlace(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged([]u8), needle: &[]u8): bool;
export fn findAttrInSlice(attrs: &[]AttrKv, key: &[]u8): (&[]u8)?;
export class AttrKvOwned {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PolicyConditionOwned {
    scope: AttrScope,
    key: []u8,
    op: ConditionOp,
    value: []u8,
    fn asRef(): PolicyCondition;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RoleEntry {
    role_id: []u8,
    description: []u8,
    allow_permissions: std.ArrayListUnmanaged([]u8),
    deny_permissions: std.ArrayListUnmanaged([]u8),
    parent_roles: std.ArrayListUnmanaged([]u8),
    created_at_ms: i64,
    updated_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PrincipalEntry {
    principal_id: []u8,
    kind: PrincipalKind,
    enabled: bool,
    roles: std.ArrayListUnmanaged([]u8),
    attributes: std.ArrayListUnmanaged(AttrKvOwned),
    created_at_ms: i64,
    updated_at_ms: i64,
    fn findAttr(key: &[]u8): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AbacRuleEntry {
    rule_id: []u8,
    description: []u8,
    effect: PolicyEffect,
    priority: u32,
    enabled: bool,
    action_pattern: []u8,
    resource_pattern: []u8,
    role_filter: []u8,
    conditions: std.ArrayListUnmanaged(PolicyConditionOwned),
    created_at_ms: i64,
    updated_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DelegatedGrantEntry {
    grant_id: []u8,
    delegator_id: []u8,
    root_delegator_id: []u8,
    agent_id: []u8,
    parent_grant_id: []u8,
    permissions: std.ArrayListUnmanaged([]u8),
    resource_scope: []u8,
    depth: u8,
    max_sub_delegation_depth: u8,
    issued_at_ms: i64,
    expires_at_ms: i64,
    status: GrantStatus,
    revoked_at_ms: i64,
    revoke_reason: []u8,
    justification: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantSpace {
    tenant_id: []u8,
    roles: std.ArrayListUnmanaged(RoleEntry),
    principals: std.ArrayListUnmanaged(PrincipalEntry),
    rules: std.ArrayListUnmanaged(AbacRuleEntry),
    grants: std.ArrayListUnmanaged(DelegatedGrantEntry),
    evaluations: u64,
    allows: u64,
    denies: u64,
    explicit_deny_overrides: u64,
    delegated_allows: u64,
    delegated_denies: u64,
    privilege_escalation_blocks: u64,
    cyclic_inheritance_blocks: u64,
    cross_tenant_blocks: u64,
    fn findRoleIndex(role_id: &[]u8): usize?;
    fn findPrincipalIndex(principal_id: &[]u8): usize?;
    fn findRuleIndex(rule_id: &[]u8): usize?;
    fn findGrantIndex(grant_id: &[]u8): usize?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeBool(_: auto, v: bool): !void;
    fn writeU32Le(_: auto, v: u32): !void;
    fn writeU64Le(_: auto, v: u64): !void;
    fn writeI64Le(_: auto, v: i64): !void;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeStrList(_: auto, list: &[][]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn remaining(): usize;
    fn readU8(_: auto): !u8;
    fn readBool(_: auto): !bool;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readI64Le(_: auto): !i64;
    fn readStrAlloc(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn readStrListAlloc(_: auto, alloc: std.mem.Allocator, max_items: usize): !std.ArrayListUnmanaged([]u8);
}

export class EffectiveResolution {
    roles: std.ArrayListUnmanaged([]u8),
    allow_perms: std.ArrayListUnmanaged([]u8),
    allow_role_sources: std.ArrayListUnmanaged([]u8),
    deny_perms: std.ArrayListUnmanaged([]u8),
    deny_role_sources: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RbacPolicyEngine {
    alloc: std.mem.Allocator,
    config: PolicyEngineConfig,
    tenants: std.ArrayListUnmanaged(TenantSpace),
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
    fn init(alloc: std.mem.Allocator): !RbacPolicyEngine;
    fn initWithConfig(alloc: std.mem.Allocator, config: PolicyEngineConfig): !RbacPolicyEngine;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut RbacPolicyEngine);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn ensureTenant(_: auto, tenant_id: &[]u8): !void;
    fn removeTenant(_: auto, tenant_id: &[]u8): bool;
    fn defineRole(_: auto, input: RoleInput): !void;
    fn grantRolePermission(_: auto, tenant_id: &[]u8, role_id: &[]u8, permission: &[]u8, now_ms: i64): !void;
    fn denyRolePermission(_: auto, tenant_id: &[]u8, role_id: &[]u8, permission: &[]u8, now_ms: i64): !void;
    fn revokeRolePermission(_: auto, tenant_id: &[]u8, role_id: &[]u8, permission: &[]u8, now_ms: i64): !bool;
    fn checkInheritanceReachAndDepth(tenant: &TenantSpace, start_role_id: &[]u8, target_role_id: &[]u8): !struct { reaches_target: bool, max_depth: usize };
    fn inheritRole(_: auto, tenant_id: &[]u8, child_role_id: &[]u8, parent_role_id: &[]u8, now_ms: i64): !void;
    fn uninheritRole(_: auto, tenant_id: &[]u8, child_role_id: &[]u8, parent_role_id: &[]u8, now_ms: i64): !bool;
    fn deleteRole(_: auto, tenant_id: &[]u8, role_id: &[]u8): !bool;
    fn buildRoleView(alloc: std.mem.Allocator, tenant_id: &[]u8, role: &RoleEntry): !RoleView;
    fn getRole(alloc: std.mem.Allocator, tenant_id: &[]u8, role_id: &[]u8): !RoleView;
    fn listRoles(alloc: std.mem.Allocator, tenant_id: &[]u8): !RoleList;
    fn registerPrincipal(_: auto, input: PrincipalInput): !void;
    fn setPrincipalEnabled(_: auto, tenant_id: &[]u8, principal_id: &[]u8, enabled: bool, now_ms: i64): !void;
    fn assignRole(_: auto, tenant_id: &[]u8, principal_id: &[]u8, role_id: &[]u8, now_ms: i64): !void;
    fn unassignRole(_: auto, tenant_id: &[]u8, principal_id: &[]u8, role_id: &[]u8, now_ms: i64): !bool;
    fn setPrincipalAttribute(_: auto, tenant_id: &[]u8, principal_id: &[]u8, key: &[]u8, value: &[]u8, now_ms: i64): !void;
    fn resolvePrincipalInternal(tenant: &TenantSpace, principal: &PrincipalEntry): !EffectiveResolution;
    fn resolveEffectivePermissions(alloc: std.mem.Allocator, tenant_id: &[]u8, principal_id: &[]u8): !EffectivePermissionSet;
    fn addAbacRule(_: auto, input: AbacRuleInput): !void;
    fn setAbacRuleEnabled(_: auto, tenant_id: &[]u8, rule_id: &[]u8, enabled: bool, now_ms: i64): !void;
    fn removeAbacRule(_: auto, tenant_id: &[]u8, rule_id: &[]u8): !bool;
    fn hasAbacRule(tenant_id: &[]u8, rule_id: &[]u8): bool;
    fn makeDecisionTrace(alloc: std.mem.Allocator, allowed: bool, effect: PolicyEffect, reason: DecisionReason, matched_rule_id: &[]u8, matched_role_id: &[]u8, matched_grant_id: &[]u8, explanation: &[]u8, evaluated_rules: usize, matched_rules: usize, effective_role_count: usize): !DecisionTrace;
    fn lookupAttrValue(principal: (&PrincipalEntry)?, subject_attrs: &[]AttrKv, resource_attrs: &[]AttrKv, env_attrs: &[]AttrKv, scope: AttrScope, key: &[]u8): (&[]u8)?;
    fn ruleMatches(rule: &AbacRuleEntry, action: &[]u8, resource: &[]u8, effective_roles: &[][]u8, principal: (&PrincipalEntry)?, subject_attrs: &[]AttrKv, resource_attrs: &[]AttrKv, env_attrs: &[]AttrKv): bool;
    fn evaluateAccess(_: auto, alloc: std.mem.Allocator, req: AccessRequest): !DecisionTrace;
    fn permSubsumedByList(requested: &[]u8, granted_list: &[][]u8): bool;
    fn permBlockedByDenyList(requested: &[]u8, deny_list: &[][]u8): bool;
    fn issueDelegatedGrant(_: auto, input: DelegatedGrantInput): !void;
    fn isGrantAncestorOf(tenant: &TenantSpace, candidate_child_idx: usize, ancestor_grant_id: &[]u8): bool;
    fn revokeDelegatedGrant(_: auto, tenant_id: &[]u8, grant_id: &[]u8, now_ms: i64, reason: &[]u8): !RevocationReport;
    fn verifyDelegatedAction(_: auto, alloc: std.mem.Allocator, req: DelegatedActionRequest): !DecisionTrace;
    fn buildGrantView(alloc: std.mem.Allocator, tenant_id: &[]u8, g: &DelegatedGrantEntry, now_ms: i64): !DelegatedGrantView;
    fn getDelegatedGrant(alloc: std.mem.Allocator, tenant_id: &[]u8, grant_id: &[]u8, now_ms: i64): !DelegatedGrantView;
    fn listDelegatedGrants(alloc: std.mem.Allocator, tenant_id: &[]u8, now_ms: i64): !DelegatedGrantList;
    fn pruneExpiredGrants(_: auto, tenant_id: &[]u8, now_ms: i64): !usize;
    fn getTenantStats(alloc: std.mem.Allocator, tenant_id: &[]u8, now_ms: i64): !TenantPolicyStatsView;
    fn getMetrics(now_ms: i64): EngineMetrics;
    fn renderMarkdownReport(alloc: std.mem.Allocator, title: &[]u8, now_ms: i64): ![]u8;
    fn serializeTenant(w: &mut BinWriter, t: &TenantSpace): !void;
    fn buildArchiveFrame(alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u32, level: i32, max_archive_bytes: usize): ![]u8;
    fn exportArchive(alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): ![]u8;
    fn exportTenantArchive(alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator, tenant_id: &[]u8, level: i32): ![]u8;
    fn deserializeTenant(alloc: std.mem.Allocator, config: PolicyEngineConfig, r: &mut BinReader): !TenantSpace;
    fn importArchive(_: auto, archive: &[]u8): !ArchiveImportReport;
}

