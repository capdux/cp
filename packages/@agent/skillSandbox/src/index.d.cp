// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error SkillError { OutOfMemory, EmptySkillId, EmptyVersion, EmptyTenantId, InvalidSha256, InvalidPermissionMask, InvalidDomainPattern, DuplicateSkillVersion, DuplicateTenant, SkillNotFound, TenantNotFound, SkillNotInstalled, SkillDisabled, CapabilityDenied, EgressDomainDenied, MissingDependency, CycleDetected, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, TenantMismatch }

export class SkillPerm {
    mask: u32,
    fn fromMask(mask: u32): !SkillPerm;
    fn isValidMask(mask: u32): bool;
    fn computeEffective(requested_perms: u32, tenant_allowed_perms: u32): u32;
    fn hasAll(required: u32): bool;
    fn intersect(other: SkillPerm): SkillPerm;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export enum InstallAction {
    Installed = 0,
    Upgraded = 1
}

export class SkillManifestSpec {
    skill_id: &[]u8,
    version: &[]u8,
    sha256_hex: &[]u8,
    requested_perms: u32,
    allowed_domains: &[]&[]u8,
    deps: &[]&[]u8,
}

export class SkillManifest {
    skill_id: &[]u8,
    version: &[]u8,
    sha256_hex: [64]u8,
    requested_perms: u32,
    allowed_domains: &[]&[]u8,
    deps: &[]&[]u8,
}

export class TenantSkillPolicy {
    allowed_perms: u32,
    allowed_domains: &[]&[]u8,
    enabled: bool,
    installed_at_ms: i64,
}

export class InstallResult {
    action: InstallAction,
    skill_id: &[]u8,
    version: &[]u8,
    effective_perms: u32,
}

export class InstalledSkillView {
    skill_id: &[]u8,
    version: &[]u8,
    manifest: SkillManifest,
    allowed_perms: u32,
    effective_perms: u32,
    allowed_domains: &[]&[]u8,
    enabled: bool,
    installed_at_ms: i64,
}

export class CapabilityGrant {
    skill_id: &[]u8,
    version: &[]u8,
    requested_perms: u32,
    allowed_perms: u32,
    effective_perms: u32,
    granted_perm: u32,
    matched_domain: &[]u8,
}

export class OrderedSkill {
    skill_id: &[]u8,
    version: &[]u8,
    manifest_index: usize,
}

export class InstallOrder {
    items: &[]OrderedSkill,
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StateHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    raw_checksum: u64,
    frame_checksum: u64,
    zstd_level: i32,
    compressed_payload: &[]u8,
}

export class TenantStateArchive {
    bytes: []u8,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio: f64,
    raw_checksum: u64,
    frame_checksum: u64,
    installed_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RestoreReport {
    installed_count: usize,
    raw_size: usize,
    compressed_size: usize,
}

export class SandboxStats {
    global_skill_version_count: usize,
    tenant_count: usize,
    total_installations: usize,
}

export fn freeStringList(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged([]const u8));
export fn cloneStringList(alloc: std.mem.Allocator, items: &[]&[]u8): !std.ArrayListUnmanaged([]const u8);
export fn cloneNormalizedDomainList(alloc: std.mem.Allocator, items: &[]&[]u8): !std.ArrayListUnmanaged([]const u8);
export class StoredSkillManifest {
    skill_id: []u8,
    version: []u8,
    sha256_hex: [64]u8,
    requested_perms: u32,
    allowed_domains: std.ArrayListUnmanaged([]const u8),
    deps: std.ArrayListUnmanaged([]const u8),
    fn asView(): SkillManifest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantSkillInstall {
    manifest_index: usize,
    allowed_perms: u32,
    allowed_domains: std.ArrayListUnmanaged([]const u8),
    enabled: bool,
    installed_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantState {
    tenant_id: []u8,
    max_allowed_perms: u32,
    global_allowed_domains: std.ArrayListUnmanaged([]const u8),
    installs: std.ArrayListUnmanaged(TenantSkillInstall),
    install_index: std.StringHashMapUnmanaged(usize),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn validateZstdLevel(level: i32): !void;
export fn trimAscii(s: &[]u8): &[]u8;
export fn toLowerAscii(c: u8): u8;
export fn isHexChar(c: u8): bool;
export fn parseSha256Hex(hex: &[]u8): ![64]u8;
export fn computePayloadSha256Hex(payload: &[]u8): [64]u8;
export fn isValidDomainPattern(p: &[]u8): bool;
export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn domainMatchesPattern(domain: &[]u8, pattern: &[]u8): bool;
export fn isDomainAllowed(target_domain: &[]u8, patterns: &[]&[]u8): bool;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64(data: &[]u8): u64;
export fn writeU32LE(buf: []u8, offset: usize, v: u32);
export fn writeI32LE(buf: []u8, offset: usize, v: i32);
export fn writeU64LE(buf: []u8, offset: usize, v: u64);
export fn readU32LE(buf: &[]u8, offset: usize): u32;
export fn readI32LE(buf: &[]u8, offset: usize): i32;
export fn readU64LE(buf: &[]u8, offset: usize): u64;
export fn appendU8(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): !void;
export fn appendU32LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn appendU64LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn appendI64LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn appendStr(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
}

export fn makeSkillKey(alloc: std.mem.Allocator, skill_id: &[]u8, version: &[]u8): ![]u8;
export fn lessThanAscii(a: &[]u8, b: &[]u8): bool;
export fn inspectStateHeader(archive_bytes: &[]u8): !StateHeader;
export class SkillSandbox {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    global_skills: std.ArrayListUnmanaged(StoredSkillManifest),
    global_index: std.StringHashMapUnmanaged(usize),
    tenants: std.ArrayListUnmanaged(TenantState),
    tenant_index: std.StringHashMapUnmanaged(usize),
    fn init(alloc: std.mem.Allocator): SkillSandbox;
    fn initWithOptions(alloc: std.mem.Allocator, zstd_level: i32, max_archive_bytes: usize): !SkillSandbox;
    fn __cp_deinit(_: &mut SkillSandbox);
    fn deinit(_: auto);
    fn releaseAll(_: auto);
    fn lookupGlobalSkillIndex(skill_id: &[]u8, version: &[]u8): usize?;
    fn registerSkill(_: auto, spec: SkillManifestSpec): !usize;
    fn hasSkill(skill_id: &[]u8, version: &[]u8): bool;
    fn getSkillManifest(skill_id: &[]u8, version: &[]u8): !SkillManifest;
    fn registerTenant(_: auto, tenant_id: &[]u8): !void;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn deleteTenant(_: auto, tenant_id: &[]u8): bool;
    fn getTenantMut(_: auto, tenant_id: &[]u8): !&mut TenantState;
    fn findTenantIdx(tenant_id: &[]u8): !usize;
    fn setTenantGlobalPolicy(_: auto, tenant_id: &[]u8, max_allowed_perms: u32, global_allowed_domains: &[]&[]u8): !void;
    fn installForTenant(_: auto, tenant_id: &[]u8, skill_id: &[]u8, version: &[]u8, policy: TenantSkillPolicy): !InstallResult;
    fn uninstallForTenant(_: auto, tenant_id: &[]u8, skill_id: &[]u8): !bool;
    fn setSkillEnabled(_: auto, tenant_id: &[]u8, skill_id: &[]u8, enabled: bool): !void;
    fn getInstalledSkill(tenant_id: &[]u8, skill_id: &[]u8): !InstalledSkillView;
    fn tenantInstalledCount(tenant_id: &[]u8): !usize;
    fn checkCapability(tenant_id: &[]u8, skill_id: &[]u8, required_perm: u32, target_domain: &[]u8): !CapabilityGrant;
    fn resolveInstallOrder(tenant_id: &[]u8, out_alloc: std.mem.Allocator): !InstallOrder;
    fn exportTenantState(tenant_id: &[]u8, out_alloc: std.mem.Allocator): !TenantStateArchive;
    fn importTenantState(_: auto, expected_tenant_id: &[]u8, archive_bytes: &[]u8): !RestoreReport;
    fn stats(): SandboxStats;
}

export fn isSensitiveEnvKey(key: string): bool;
export fn filterEnvIndices(keys: &[]string, allow_list: &[]string, strip_sensitive: bool, out_indices: &mut []usize): usize;
export fn matchScopePattern(pattern: &[]u8, target: &[]u8, cap: CapabilityKind): bool;
export enum CapabilityKind {
    fs_read,
    fs_write,
    net_egress,
    exec_cmd,
    env_read,
    secret_access,
    mcp_tool
}

export enum RiskTier {
    low,
    medium,
    high,
    critical
}

export enum PolicyAction {
    allow,
    deny,
    require_approval,
    audit_only
}

export class SandboxRule {
    rule_id_buf: [48]u8,
    rule_id_len: usize,
    capability: CapabilityKind,
    scope_buf: [128]u8,
    scope_len: usize,
    risk_tier: RiskTier,
    action: PolicyAction,
    max_calls: u32,
    used_calls: u32,
    priority: u16,
    occupied: bool,
    fn ruleIdSlice(): &[]u8;
    fn scopePatternSlice(): &[]u8;
    fn remainingQuota(): u32;
}

export class SandboxRequest {
    tool_name: &[]u8,
    capability: CapabilityKind,
    target: &[]u8,
    cost_units: u32,
    human_approved: bool,
}

export class SandboxPolicyDecision {
    action: PolicyAction,
    matched: bool,
    rule_id_buf: [48]u8,
    rule_id_len: usize,
    risk_tier: RiskTier,
    path_violation: bool,
    quota_exceeded: bool,
    has_quota: bool,
    remaining_quota: u32,
    fn ruleIdSlice(): &[]u8;
}

export class SandboxAuditStats {
    total_checks: u64,
    allowed: u64,
    denied: u64,
    approval_required: u64,
    audit_only_allowed: u64,
    path_violations: u64,
    quota_exceeded: u64,
}

export class ToolSandboxPolicy {
    rules: [32]SandboxRule,
    rule_count: usize,
    allowed_root_buf: [128]u8,
    allowed_root_len: usize,
    audit: SandboxAuditStats,
    fn init(): ToolSandboxPolicy;
    fn set_allowed_root(_: auto, root_path: &[]u8): bool;
    fn normalize_path_raw(path: &[]u8, out_norm: &mut []u8): usize?;
    fn normalize_and_check_path(path: &[]u8, out_norm: &mut []u8): usize?;
    fn find_rule(rule_id: &[]u8): usize?;
    fn add_rule(_: auto, rule_id: &[]u8, capability: CapabilityKind, scope_pattern: &[]u8, risk_tier: RiskTier, action: PolicyAction, max_calls: u32, priority: u16): usize?;
    fn evaluate(_: auto, req: SandboxRequest): SandboxPolicyDecision;
    fn reset_session_quotas(_: auto);
    fn stats(): SandboxAuditStats;
}

export enum SkillStatus {
    Active,
    Disabled,
    Deprecated
}

export class SkillDescriptor {
    id: u32,
    name: string,
    version: u32,
    capability_mask: u64,
    priority: i32,
    cost_units: u32,
    max_concurrency: u32,
    in_flight: u32,
    tag_hash_0: u64,
    tag_hash_1: u64,
    tag_hash_2: u64,
    dep_0: u32,
    dep_1: u32,
    dep_2: u32,
    dep_3: u32,
    status: SkillStatus,
    occupied: bool,
}

export class SkillQuery {
    required_caps: u64,
    preferred_caps: u64,
    required_tag_hash: u64,
    max_cost_units: u32,
    require_available_slot: bool,
    include_deprecated: bool,
}

export class SkillMatch {
    skill_id: u32,
    slot_index: usize,
    score: i64,
}

export class SkillRegistryStats {
    total_registered: usize,
    active_count: usize,
    disabled_count: usize,
    deprecated_count: usize,
    total_in_flight: u64,
}

export fn skillTagHash(tag: string): u64;
export class SkillRegistry {
    slots: &mut []SkillDescriptor,
    fn init(slots: &mut []SkillDescriptor): SkillRegistry;
    fn findSlotById(skill_id: u32): usize?;
    fn findSlotByName(name: string): usize?;
    fn register(_: auto, desc: SkillDescriptor): usize?;
    fn unregister(_: auto, skill_id: u32): bool;
    fn setStatus(_: auto, skill_id: u32, status: SkillStatus): bool;
    fn enable(_: auto, skill_id: u32): bool;
    fn disable(_: auto, skill_id: u32): bool;
    fn findById(skill_id: u32): SkillDescriptor?;
    fn findByName(name: string): SkillDescriptor?;
    fn tryAcquire(_: auto, skill_id: u32): bool;
    fn release(_: auto, skill_id: u32): bool;
    fn matchTopK(query: SkillQuery, out_matches: &mut []SkillMatch, top_k: usize): usize;
    fn resolveActivationOrder(include_disabled: bool, out_order: &mut []u32, indeg_s: &mut []u32, done_flags_s: &mut []usize): usize?;
    fn stats(): SkillRegistryStats;
}


// Re-exported constants from ./toolPolicy.cp and ./skillMatcher.cp
export const MAX_SANDBOX_RULES: usize = 32;
export const MAX_RULE_ID_LEN: usize = 48;
export const MAX_SCOPE_PATTERN_LEN: usize = 128;
export const MAX_NORMALIZED_PATH_LEN: usize = 256;
export const SKILL_NO_DEP: u32 = 0xFFFFFFFF;
