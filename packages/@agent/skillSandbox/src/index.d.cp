// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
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

export fn freeStringList(alloc: std.mem.Allocator, list: &mut ManagedVec<[]const u8>);
export fn cloneStringList(alloc: std.mem.Allocator, items: &[]&[]u8): !ManagedVec<[]const u8>;
export fn cloneNormalizedDomainList(alloc: std.mem.Allocator, items: &[]&[]u8): !ManagedVec<[]const u8>;
export class StoredSkillManifest {
    skill_id: []u8,
    version: []u8,
    sha256_hex: [64]u8,
    requested_perms: u32,
    allowed_domains: ManagedVec<[]const u8>,
    deps: ManagedVec<[]const u8>,
    fn asView(): SkillManifest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantSkillInstall {
    manifest_index: usize,
    allowed_perms: u32,
    allowed_domains: ManagedVec<[]const u8>,
    enabled: bool,
    installed_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantState {
    tenant_id: []u8,
    max_allowed_perms: u32,
    global_allowed_domains: ManagedVec<[]const u8>,
    installs: ManagedVec<TenantSkillInstall>,
    install_index: ManagedStringMap<usize>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn freeSlice(alloc: std.mem.Allocator, s: []u8);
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
export fn appendU8(out: &mut OwnedBytes, v: u8): !void;
export fn appendU32LE(out: &mut OwnedBytes, v: u32): !void;
export fn appendU64LE(out: &mut OwnedBytes, v: u64): !void;
export fn appendI64LE(out: &mut OwnedBytes, v: i64): !void;
export fn appendStr(out: &mut OwnedBytes, s: &[]u8): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
}

export fn makeSkillKey(alloc: std.mem.Allocator, skill_id: &[]u8, version: &[]u8): !OwnedBytes;
export fn lessThanAscii(a: &[]u8, b: &[]u8): bool;
export fn inspectStateHeader(archive_bytes: &[]u8): !StateHeader;
export class SkillSandbox {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    global_skills: ManagedVec<StoredSkillManifest>,
    global_index: ManagedStringMap<usize>,
    tenants: ManagedVec<TenantState>,
    tenant_index: ManagedStringMap<usize>,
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

export { isSensitiveEnvKey, filterEnvIndices } from "./envFilter.cp";
export { MAX_SANDBOX_RULES, MAX_RULE_ID_LEN, MAX_SCOPE_PATTERN_LEN, MAX_NORMALIZED_PATH_LEN, CapabilityKind, RiskTier, PolicyAction, SandboxRule, SandboxRequest, SandboxPolicyDecision, SandboxAuditStats, matchScopePattern, ToolSandboxPolicy } from "./toolPolicy.cp";
export { SKILL_NO_DEP, SkillStatus, SkillDescriptor, SkillQuery, SkillMatch, SkillRegistryStats, skillTagHash, SkillRegistry } from "./skillMatcher.cp";
export { SKILLS_GUARD_VERSION, MAX_EXCERPT_BYTES, SkillsGuardError, SkillTrustLevel, FindingSeverity, FindingCategory, GuardVerdict, GuardPolicyAction, GuardPolicyDecision, resolveTrustLevel, evaluateInstallPolicy, GuardFinding, SkillScanReport, SkillsGuardScanner, scanSkillContent } from "./skillsGuard.cp";
