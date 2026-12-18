// @agent/skillSandbox — Pure-CP, zero-FFI multi-tenant skill plugin manifest
// catalog, least-privilege capability sandbox, deterministic dependency DAG resolver
// with cycle detection, and RFC 8878 Zstd ("SKL1") tenant state archive/restore.
//
// Architecture:
//   1. Global Read-Only Skill Catalog + Multi-Tenant Install Isolation
//      (`SkillSandbox` / `SkillManifest`):
//      - Public read-only skill manifests (`skill_id`, `version`, `sha256_hex`,
//        `requested_perms: u32`, `allowed_domains`, `deps`) are stored once in a
//        shared immutable catalog and referenced zero-copy by tens of thousands of tenants.
//      - Each tenant independently installs, upgrades, enables/disables, or uninstalls
//        skills (`installForTenant` / `uninstallForTenant`) with tenant-scoped
//        `allowed_perms` masks and egress domain whitelists.
//   2. Least-Privilege Capability Sandbox (`SkillPerm` bitmask):
//      - Bitmask flags: `PERM_WORKSPACE_READ`, `PERM_WORKSPACE_WRITE`,
//        `PERM_NETWORK_EGRESS`, `PERM_VAULT_READ`, `PERM_MCP_INVOKE`, `PERM_SCHEDULER`.
//      - `checkCapability(tenant_id, skill_id, required_perm, target_domain)` enforces
//        `effective_perms = manifest.requested_perms & tenant.max_allowed_perms & install.allowed_perms`,
//        returning `CapabilityDenied` on unauthorized bits and `EgressDomainDenied`
//        when `target_domain` violates either manifest or tenant domain whitelists.
//   3. Deterministic Skill Dependency DAG Resolver & Cycle Detector (`resolveInstallOrder`):
//      - Performs deterministic Kahn topological sort over a tenant's installed skills
//        (lexicographical tie-breaking by `skill_id`), rejecting missing dependencies
//        (`MissingDependency`) and dependency cycles (`CycleDetected`).
//   4. RFC 8878 Zstd ("SKL1") Tenant State Archive & Cross-Instance Lossless Restore
//      (`exportTenantState` / `importTenantState` / `inspectStateHeader`):
//      - Serializes a tenant's global policy and all installed skill bindings into a
//        deterministic binary payload, compresses with `cap:pack` RFC 8878 Zstd into
//        a 36-byte `"SKL1"` self-verifying frame with dual FNV-1a 64-bit checksums,
//        and restores losslessly across instances.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const SKL_MAGIC: []const u8 = "SKL1";
pub const SKL_VERSION: u8 = 1;
pub const SKL_HEADER_SIZE: usize = 36;
pub const SKL_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;

// Least-privilege capability bitmask flags
pub const PERM_NONE: u32 = 0;
pub const PERM_WORKSPACE_READ: u32 = 1 << 0;
pub const PERM_WORKSPACE_WRITE: u32 = 1 << 1;
pub const PERM_NETWORK_EGRESS: u32 = 1 << 2;
pub const PERM_VAULT_READ: u32 = 1 << 3;
pub const PERM_MCP_INVOKE: u32 = 1 << 4;
pub const PERM_SCHEDULER: u32 = 1 << 5;
pub const PERM_ALL: u32 =
    PERM_WORKSPACE_READ |
    PERM_WORKSPACE_WRITE |
    PERM_NETWORK_EGRESS |
    PERM_VAULT_READ |
    PERM_MCP_INVOKE |
    PERM_SCHEDULER;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err SkillError {
    OutOfMemory,
    EmptySkillId,
    EmptyVersion,
    EmptyTenantId,
    InvalidSha256,
    InvalidPermissionMask,
    InvalidDomainPattern,
    DuplicateSkillVersion,
    DuplicateTenant,
    SkillNotFound,
    TenantNotFound,
    SkillNotInstalled,
    SkillDisabled,
    CapabilityDenied,
    EgressDomainDenied,
    MissingDependency,
    CycleDetected,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Capability Bitmask Helpers & Public Value Types
// ============================================================================

pub struct SkillPerm {
    pub mask: u32 = PERM_NONE,

    pub static fn fromMask(mask: u32): SkillPerm! {
        if ((mask & ~PERM_ALL) != 0) {
            return SkillError.InvalidPermissionMask;
        }
        return SkillPerm { mask: mask };
    }

    pub static fn isValidMask(mask: u32): bool {
        return (mask & ~PERM_ALL) == 0;
    }

    pub static fn computeEffective(requested_perms: u32, tenant_allowed_perms: u32): u32 {
        return (requested_perms & tenant_allowed_perms) & PERM_ALL;
    }

    pub fn hasAll(required: u32): bool {
        return required != 0 && (_.mask & required) == required;
    }

    pub fn intersect(other: SkillPerm): SkillPerm {
        return SkillPerm { mask: _.mask & other.mask };
    }

    pub fn format(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        if (_.mask == 0) {
            out.appendSlice(alloc, "NONE") catch return SkillError.OutOfMemory;
            return out.toOwnedSlice(alloc) catch return SkillError.OutOfMemory;
        }

        let first = true;
        if ((_.mask & PERM_WORKSPACE_READ) != 0) {
            if (!first) out.append(alloc, '|') catch return SkillError.OutOfMemory;
            out.appendSlice(alloc, "WORKSPACE_READ") catch return SkillError.OutOfMemory;
            first = false;
        }
        if ((_.mask & PERM_WORKSPACE_WRITE) != 0) {
            if (!first) out.append(alloc, '|') catch return SkillError.OutOfMemory;
            out.appendSlice(alloc, "WORKSPACE_WRITE") catch return SkillError.OutOfMemory;
            first = false;
        }
        if ((_.mask & PERM_NETWORK_EGRESS) != 0) {
            if (!first) out.append(alloc, '|') catch return SkillError.OutOfMemory;
            out.appendSlice(alloc, "NETWORK_EGRESS") catch return SkillError.OutOfMemory;
            first = false;
        }
        if ((_.mask & PERM_VAULT_READ) != 0) {
            if (!first) out.append(alloc, '|') catch return SkillError.OutOfMemory;
            out.appendSlice(alloc, "VAULT_READ") catch return SkillError.OutOfMemory;
            first = false;
        }
        if ((_.mask & PERM_MCP_INVOKE) != 0) {
            if (!first) out.append(alloc, '|') catch return SkillError.OutOfMemory;
            out.appendSlice(alloc, "MCP_INVOKE") catch return SkillError.OutOfMemory;
            first = false;
        }
        if ((_.mask & PERM_SCHEDULER) != 0) {
            if (!first) out.append(alloc, '|') catch return SkillError.OutOfMemory;
            out.appendSlice(alloc, "SCHEDULER") catch return SkillError.OutOfMemory;
            first = false;
        }

        return out.toOwnedSlice(alloc) catch return SkillError.OutOfMemory;
    }
}

pub enum InstallAction: u8 {
    Installed = 0,
    Upgraded = 1,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Installed => "installed",
            .Upgraded => "upgraded",
        };
    }
}

pub struct SkillManifestSpec {
    pub skill_id: []const u8,
    pub version: []const u8,
    pub sha256_hex: []const u8,
    pub requested_perms: u32 = PERM_NONE,
    pub allowed_domains: []const []const u8 = &.{},
    pub deps: []const []const u8 = &.{},
}

pub struct SkillManifest {
    pub skill_id: []const u8,
    pub version: []const u8,
    pub sha256_hex: [64]u8,
    pub requested_perms: u32,
    pub allowed_domains: []const []const u8,
    pub deps: []const []const u8,
}

pub struct TenantSkillPolicy {
    pub allowed_perms: u32 = PERM_NONE,
    pub allowed_domains: []const []const u8 = &.{},
    pub enabled: bool = true,
    pub installed_at_ms: i64 = 0,
}

pub struct InstallResult {
    pub action: InstallAction,
    pub skill_id: []const u8,
    pub version: []const u8,
    pub effective_perms: u32,
}

pub struct InstalledSkillView {
    pub skill_id: []const u8,
    pub version: []const u8,
    pub manifest: SkillManifest,
    pub allowed_perms: u32,
    pub effective_perms: u32,
    pub allowed_domains: []const []const u8,
    pub enabled: bool,
    pub installed_at_ms: i64,
}

pub struct CapabilityGrant {
    pub skill_id: []const u8,
    pub version: []const u8,
    pub requested_perms: u32,
    pub allowed_perms: u32,
    pub effective_perms: u32,
    pub granted_perm: u32,
    pub matched_domain: []const u8,
}

pub struct OrderedSkill {
    pub skill_id: []const u8,
    pub version: []const u8,
    pub manifest_index: usize,
}

pub struct InstallOrder {
    pub items: []const OrderedSkill,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.items.len > 0) {
            alloc.free(_.items);
            _.items = &.{};
        }
    }
}

pub struct StateHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub zstd_level: i32,
    pub compressed_payload: []const u8,
}

pub struct TenantStateArchive {
    pub bytes: []u8,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio: f64,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub installed_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            alloc.free(_.bytes);
            _.bytes = "";
        }
    }
}

pub struct RestoreReport {
    pub installed_count: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
}

pub struct SandboxStats {
    pub global_skill_version_count: usize,
    pub tenant_count: usize,
    pub total_installations: usize,
}

// ============================================================================
// 2. Internal Storage Structures
// ============================================================================

fn freeStringList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged([]const u8)) {
    let i: usize = 0;
    while (i < list.items.len) {
        if (list.items[i].len > 0) {
            alloc.free(list.items[i]);
        }
        i += 1;
    }
    list.deinit(alloc);
    list.* = .empty;
}

fn cloneStringList(alloc: std.mem.Allocator, items: []const []const u8): std.ArrayListUnmanaged([]const u8)! {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer freeStringList(alloc, &out);
    if (items.len == 0) {
        return out;
    }
    out.ensureTotalCapacity(alloc, items.len) catch return SkillError.OutOfMemory;
    let i: usize = 0;
    while (i < items.len) {
        if (items[i].len == 0) {
            out.appendAssumeCapacity("");
        } else {
            const dup = alloc.dupe(u8, items[i]) catch return SkillError.OutOfMemory;
            out.appendAssumeCapacity(dup);
        }
        i += 1;
    }
    return out;
}

fn cloneNormalizedDomainList(alloc: std.mem.Allocator, items: []const []const u8): std.ArrayListUnmanaged([]const u8)! {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer freeStringList(alloc, &out);
    if (items.len == 0) {
        return out;
    }
    out.ensureTotalCapacity(alloc, items.len) catch return SkillError.OutOfMemory;
    let i: usize = 0;
    while (i < items.len) {
        const trimmed = trimAscii(items[i]);
        if (!isValidDomainPattern(trimmed)) {
            return SkillError.InvalidDomainPattern;
        }
        let lower_buf = alloc.alloc(u8, trimmed.len) catch return SkillError.OutOfMemory;
        let k: usize = 0;
        while (k < trimmed.len) {
            lower_buf[k] = toLowerAscii(trimmed[k]);
            k += 1;
        }
        out.appendAssumeCapacity(lower_buf);
        i += 1;
    }
    return out;
}

struct StoredSkillManifest {
    skill_id: []u8,
    version: []u8,
    sha256_hex: [64]u8,
    requested_perms: u32,
    allowed_domains: std.ArrayListUnmanaged([]const u8),
    deps: std.ArrayListUnmanaged([]const u8),

    fn asView(): SkillManifest {
        return SkillManifest {
            skill_id: _.skill_id,
            version: _.version,
            sha256_hex: _.sha256_hex,
            requested_perms: _.requested_perms,
            allowed_domains: _.allowed_domains.items,
            deps: _.deps.items,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.skill_id.len > 0) alloc.free(_.skill_id);
        if (_.version.len > 0) alloc.free(_.version);
        _.skill_id = "";
        _.version = "";
        freeStringList(alloc, &_.allowed_domains);
        freeStringList(alloc, &_.deps);
    }
}

struct TenantSkillInstall {
    manifest_index: usize,
    allowed_perms: u32,
    allowed_domains: std.ArrayListUnmanaged([]const u8),
    enabled: bool,
    installed_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeStringList(alloc, &_.allowed_domains);
    }
}

struct TenantState {
    tenant_id: []u8,
    max_allowed_perms: u32,
    global_allowed_domains: std.ArrayListUnmanaged([]const u8),
    installs: std.ArrayListUnmanaged(TenantSkillInstall),
    install_index: std.StringHashMapUnmanaged(usize),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        _.tenant_id = "";
        freeStringList(alloc, &_.global_allowed_domains);

        let it = _.install_index.keyIterator();
        while (k_ptr := it.next()) {
            alloc.free(k_ptr.*);
        }
        _.install_index.deinit(alloc);
        _.install_index = .empty;

        let i: usize = 0;
        while (i < _.installs.items.len) {
            _.installs.items[i].deinit(alloc);
            i += 1;
        }
        _.installs.deinit(alloc);
        _.installs = .empty;
    }
}

// ============================================================================
// 3. Hashing, Domain Matching & Binary Helpers
// ============================================================================

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): []u8! {
    if (s.len == 0) {
        return "";
    }
    return alloc.dupe(u8, s) catch return SkillError.OutOfMemory;
}

fn validateZstdLevel(level: i32): void! {
    if (level < -7 || level > 22) {
        return SkillError.InvalidZstdLevel;
    }
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        start += 1;
    }
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        end -= 1;
    }
    return s[start..end];
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isHexChar(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn parseSha256Hex(hex: []const u8): [64]u8! {
    if (hex.len != 64) {
        return SkillError.InvalidSha256;
    }
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 64) {
        if (!isHexChar(hex[i])) {
            return SkillError.InvalidSha256;
        }
        out[i] = toLowerAscii(hex[i]);
        i += 1;
    }
    return out;
}

pub fn computePayloadSha256Hex(payload: []const u8): [64]u8 {
    let hasher = std.crypto.hash.sha2.Sha256.init(.{});
    hasher.update(payload);
    let digest: [32]u8 = undefined;
    hasher.final(&digest);

    const hex_chars = "0123456789abcdef";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const b = digest[i];
        out[i * 2] = hex_chars[(b >> 4) & 0x0f];
        out[i * 2 + 1] = hex_chars[b & 0x0f];
        i += 1;
    }
    return out;
}

fn isValidDomainPattern(p: []const u8): bool {
    if (p.len == 0) return false;
    let start: usize = 0;
    if (p.len >= 2 && p[0] == '*' && p[1] == '.') {
        if (p.len <= 2) return false;
        start = 2;
    }
    let i: usize = start;
    while (i < p.len) {
        const c = p[i];
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '.';
        if (!ok) return false;
        i += 1;
    }
    if (p[start] == '.' || p[p.len - 1] == '.') return false;
    return true;
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
        i += 1;
    }
    return true;
}

fn domainMatchesPattern(domain: []const u8, pattern: []const u8): bool {
    if (domain.len == 0 || pattern.len == 0) return false;
    if (pattern.len >= 2 && pattern[0] == '*' && pattern[1] == '.') {
        // Wildcard `*.example.com` matches `api.example.com`, `a.b.example.com`,
        // but NOT `example.com` and NOT `evilexample.com`.
        const suffix = pattern[1..pattern.len]; // ".example.com"
        if (domain.len <= suffix.len) return false;
        const tail = domain[(domain.len - suffix.len)..domain.len];
        return eqlIgnoreCase(tail, suffix);
    }
    return eqlIgnoreCase(domain, pattern);
}

pub fn isDomainAllowed(target_domain: []const u8, patterns: []const []const u8): bool {
    const trimmed = trimAscii(target_domain);
    if (trimmed.len == 0) return false;
    // Reject scheme/path/whitespace injection in target_domain
    let k: usize = 0;
    while (k < trimmed.len) {
        const c = trimmed[k];
        if (c == '/' || c == ':' || c == '?' || c == '#' || c == '@' || c == ' ' || c == '*') {
            return false;
        }
        k += 1;
    }
    let i: usize = 0;
    while (i < patterns.len) {
        if (domainMatchesPattern(trimmed, patterns[i])) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Update(FNV_OFFSET_BASIS, data);
}

fn writeU32LE(buf: []u8, offset: usize, v: u32) {
    buf[offset] = (v & 0xff) as u8;
    buf[offset + 1] = ((v >> 8) & 0xff) as u8;
    buf[offset + 2] = ((v >> 16) & 0xff) as u8;
    buf[offset + 3] = ((v >> 24) & 0xff) as u8;
}

fn writeI32LE(buf: []u8, offset: usize, v: i32) {
    writeU32LE(buf, offset, @bitCast(v));
}

fn writeU64LE(buf: []u8, offset: usize, v: u64) {
    buf[offset] = (v & 0xff) as u8;
    buf[offset + 1] = ((v >> 8) & 0xff) as u8;
    buf[offset + 2] = ((v >> 16) & 0xff) as u8;
    buf[offset + 3] = ((v >> 24) & 0xff) as u8;
    buf[offset + 4] = ((v >> 32) & 0xff) as u8;
    buf[offset + 5] = ((v >> 40) & 0xff) as u8;
    buf[offset + 6] = ((v >> 48) & 0xff) as u8;
    buf[offset + 7] = ((v >> 56) & 0xff) as u8;
}

fn readU32LE(buf: []const u8, offset: usize): u32 {
    return (buf[offset] as u32) |
        ((buf[offset + 1] as u32) << 8) |
        ((buf[offset + 2] as u32) << 16) |
        ((buf[offset + 3] as u32) << 24);
}

fn readI32LE(buf: []const u8, offset: usize): i32 {
    return @bitCast(readU32LE(buf, offset));
}

fn readU64LE(buf: []const u8, offset: usize): u64 {
    return (buf[offset] as u64) |
        ((buf[offset + 1] as u64) << 8) |
        ((buf[offset + 2] as u64) << 16) |
        ((buf[offset + 3] as u64) << 24) |
        ((buf[offset + 4] as u64) << 32) |
        ((buf[offset + 5] as u64) << 40) |
        ((buf[offset + 6] as u64) << 48) |
        ((buf[offset + 7] as u64) << 56);
}

fn appendU8(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): void! {
    out.append(alloc, v) catch return SkillError.OutOfMemory;
}

fn appendU32LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    writeU32LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return SkillError.OutOfMemory;
}

fn appendU64LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    writeU64LE(&tmp, 0, v);
    out.appendSlice(alloc, &tmp) catch return SkillError.OutOfMemory;
}

fn appendI64LE(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    appendU64LE(out, alloc, @bitCast(v))?;
}

fn appendStr(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    if (s.len > 0xFFFF_FFFF) {
        return SkillError.InvalidArchive;
    }
    appendU32LE(out, alloc, s.len as u32)?;
    if (s.len > 0) {
        out.appendSlice(alloc, s) catch return SkillError.OutOfMemory;
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return SkillError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return SkillError.InvalidArchive;
        const v = readU32LE(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return SkillError.InvalidArchive;
        const v = readU64LE(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readI64(*_): i64! {
        const u = _.readU64()?;
        return @bitCast(u);
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return SkillError.InvalidArchive;
        const s = _.data[_.pos..(_.pos + len)];
        _.pos += len;
        return s;
    }
}

fn makeSkillKey(alloc: std.mem.Allocator, skill_id: []const u8, version: []const u8): []u8! {
    const total = skill_id.len + 1 + version.len;
    let buf = alloc.alloc(u8, total) catch return SkillError.OutOfMemory;
    @memcpy(buf[0..skill_id.len], skill_id);
    buf[skill_id.len] = 0;
    @memcpy(buf[(skill_id.len + 1)..total], version);
    return buf;
}

fn lessThanAscii(a: []const u8, b: []const u8): bool {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] != b[i]) return a[i] < b[i];
        i += 1;
    }
    return a.len < b.len;
}

// ============================================================================
// 4. Archive Frame Header Verification ("SKL1")
// ============================================================================

pub fn inspectStateHeader(archive_bytes: []const u8): StateHeader! {
    if (archive_bytes.len < SKL_HEADER_SIZE) {
        return SkillError.InvalidArchive;
    }
    if (!std.mem.eql(u8, archive_bytes[0..4], SKL_MAGIC)) {
        return SkillError.InvalidArchive;
    }
    const version = archive_bytes[4];
    if (version != SKL_VERSION) {
        return SkillError.UnsupportedArchiveVersion;
    }
    const flags = archive_bytes[5];
    if ((flags & SKL_FLAG_ZSTD) == 0) {
        return SkillError.InvalidArchive;
    }

    const raw_size = readU32LE(archive_bytes, 8);
    const compressed_size = readU32LE(archive_bytes, 12);
    const raw_checksum = readU64LE(archive_bytes, 16);
    const frame_checksum = readU64LE(archive_bytes, 24);
    const zstd_level = readI32LE(archive_bytes, 32);

    if (SKL_HEADER_SIZE + (compressed_size as usize) != archive_bytes.len) {
        return SkillError.InvalidArchive;
    }

    const payload = archive_bytes[SKL_HEADER_SIZE..archive_bytes.len];
    let computed = fnv1a64Update(FNV_OFFSET_BASIS, archive_bytes[0..24]);
    computed = fnv1a64Update(computed, archive_bytes[32..SKL_HEADER_SIZE]);
    computed = fnv1a64Update(computed, payload);

    if (computed != frame_checksum) {
        return SkillError.ChecksumMismatch;
    }

    return StateHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        raw_checksum: raw_checksum,
        frame_checksum: frame_checksum,
        zstd_level: zstd_level,
        compressed_payload: payload,
    };
}

// ============================================================================
// 5. Multi-Tenant SkillSandbox (Deterministic ~init / deinit RAII)
// ============================================================================

pub struct SkillSandbox {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    global_skills: std.ArrayListUnmanaged(StoredSkillManifest),
    global_index: std.StringHashMapUnmanaged(usize),
    tenants: std.ArrayListUnmanaged(TenantState),
    tenant_index: std.StringHashMapUnmanaged(usize),

    pub static fn init(alloc: std.mem.Allocator): SkillSandbox {
        return SkillSandbox {
            alloc: alloc,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            global_skills: .empty,
            global_index: .empty,
            tenants: .empty,
            tenant_index: .empty,
        };
    }

    pub static fn initWithOptions(
        alloc: std.mem.Allocator,
        zstd_level: i32,
        max_archive_bytes: usize,
    ): SkillSandbox! {
        validateZstdLevel(zstd_level)?;
        let sb = SkillSandbox.init(alloc);
        sb.zstd_level = zstd_level;
        sb.max_archive_bytes = if (max_archive_bytes > 0) max_archive_bytes else DEFAULT_MAX_ARCHIVE_BYTES;
        return sb;
    }

    ~init() {
        _.releaseAll();
    }

    pub fn deinit(*_) {
        _.releaseAll();
    }

    fn releaseAll(*_) {
        let git = _.global_index.keyIterator();
        while (k_ptr := git.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.global_index.deinit(_.alloc);
        _.global_index = .empty;

        let i: usize = 0;
        while (i < _.global_skills.items.len) {
            _.global_skills.items[i].deinit(_.alloc);
            i += 1;
        }
        _.global_skills.deinit(_.alloc);
        _.global_skills = .empty;

        let tit = _.tenant_index.keyIterator();
        while (k_ptr := tit.next()) {
            _.alloc.free(k_ptr.*);
        }
        _.tenant_index.deinit(_.alloc);
        _.tenant_index = .empty;

        let j: usize = 0;
        while (j < _.tenants.items.len) {
            _.tenants.items[j].deinit(_.alloc);
            j += 1;
        }
        _.tenants.deinit(_.alloc);
        _.tenants = .empty;
    }

    // ------------------------------------------------------------------------
    // 5.1 Global Read-Only Skill Catalog
    // ------------------------------------------------------------------------

    fn lookupGlobalSkillIndex(skill_id: []const u8, version: []const u8): usize? {
        if (skill_id.len == 0 || version.len == 0) return null;
        let stack_buf: [256]u8 = undefined;
        const total = skill_id.len + 1 + version.len;
        if (total <= stack_buf.len) {
            @memcpy(stack_buf[0..skill_id.len], skill_id);
            stack_buf[skill_id.len] = 0;
            @memcpy(stack_buf[(skill_id.len + 1)..total], version);
            return _.global_index.get(stack_buf[0..total]);
        }
        const heap_key = makeSkillKey(_.alloc, skill_id, version) catch return null;
        defer _.alloc.free(heap_key);
        return _.global_index.get(heap_key);
    }

    pub fn registerSkill(*_, spec: SkillManifestSpec): usize! {
        if (spec.skill_id.len == 0) return SkillError.EmptySkillId;
        if (spec.version.len == 0) return SkillError.EmptyVersion;
        if (!SkillPerm.isValidMask(spec.requested_perms)) {
            return SkillError.InvalidPermissionMask;
        }
        const parsed_sha = parseSha256Hex(spec.sha256_hex)?;

        if (_.lookupGlobalSkillIndex(spec.skill_id, spec.version) != null) {
            return SkillError.DuplicateSkillVersion;
        }

        // Validate deps are non-empty
        let d_idx: usize = 0;
        while (d_idx < spec.deps.len) {
            if (spec.deps[d_idx].len == 0) return SkillError.EmptySkillId;
            d_idx += 1;
        }

        let skill_id_owned = dupSlice(_.alloc, spec.skill_id)?;
        errdefer _.alloc.free(skill_id_owned);

        let version_owned = dupSlice(_.alloc, spec.version)?;
        errdefer _.alloc.free(version_owned);

        let domains_owned = cloneNormalizedDomainList(_.alloc, spec.allowed_domains)?;
        errdefer freeStringList(_.alloc, &domains_owned);

        let deps_owned = cloneStringList(_.alloc, spec.deps)?;
        errdefer freeStringList(_.alloc, &deps_owned);

        const key_owned = makeSkillKey(_.alloc, spec.skill_id, spec.version)?;
        errdefer _.alloc.free(key_owned);

        const idx = _.global_skills.items.len;
        _.global_skills.append(_.alloc, StoredSkillManifest {
            skill_id: skill_id_owned,
            version: version_owned,
            sha256_hex: parsed_sha,
            requested_perms: spec.requested_perms,
            allowed_domains: domains_owned,
            deps: deps_owned,
        }) catch return SkillError.OutOfMemory;

        _.global_index.put(_.alloc, key_owned, idx) catch {
            let popped = _.global_skills.pop().?;
            popped.deinit(_.alloc);
            return SkillError.OutOfMemory;
        };

        return idx;
    }

    pub fn hasSkill(skill_id: []const u8, version: []const u8): bool {
        return _.lookupGlobalSkillIndex(skill_id, version) != null;
    }

    pub fn getSkillManifest(skill_id: []const u8, version: []const u8): SkillManifest! {
        const idx = _.lookupGlobalSkillIndex(skill_id, version) orelse return SkillError.SkillNotFound;
        return _.global_skills.items[idx].asView();
    }

    // ------------------------------------------------------------------------
    // 5.2 Multi-Tenant Management & Skill Install/Upgrade/Uninstall Isolation
    // ------------------------------------------------------------------------

    pub fn registerTenant(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return SkillError.EmptyTenantId;
        if (_.tenant_index.contains(tenant_id)) return SkillError.DuplicateTenant;

        const key_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(key_copy);

        const id_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(id_copy);

        const idx = _.tenants.items.len;
        _.tenants.append(_.alloc, TenantState {
            tenant_id: id_copy,
            max_allowed_perms: PERM_ALL,
            global_allowed_domains: .empty,
            installs: .empty,
            install_index: .empty,
        }) catch return SkillError.OutOfMemory;

        _.tenant_index.put(_.alloc, key_copy, idx) catch {
            let popped = _.tenants.pop().?;
            popped.deinit(_.alloc);
            return SkillError.OutOfMemory;
        };
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.tenant_index.contains(tenant_id);
    }

    pub fn deleteTenant(*_, tenant_id: []const u8): bool {
        const idx = _.tenant_index.get(tenant_id) orelse return false;
        if (kv := _.tenant_index.fetchRemove(tenant_id)) {
            _.alloc.free(kv.key);
        }
        _.tenants.items[idx].deinit(_.alloc);
        const last_idx = _.tenants.items.len - 1;
        if (idx != last_idx) {
            _.tenants.items[idx] = _.tenants.items[last_idx];
            const moved_id = _.tenants.items[idx].tenant_id;
            if (ptr := _.tenant_index.getPtr(moved_id)) {
                ptr.* = idx;
            }
        }
        * = _.tenants.pop();
        return true;
    }

    fn getTenantMut(*_, tenant_id: []const u8): (*TenantState)! {
        const idx = _.tenant_index.get(tenant_id) orelse return SkillError.TenantNotFound;
        return &_.tenants.items[idx];
    }

    fn findTenantIdx(tenant_id: []const u8): usize! {
        return _.tenant_index.get(tenant_id) orelse return SkillError.TenantNotFound;
    }

    pub fn setTenantGlobalPolicy(
        *_,
        tenant_id: []const u8,
        max_allowed_perms: u32,
        global_allowed_domains: []const []const u8,
    ): void! {
        if (!SkillPerm.isValidMask(max_allowed_perms)) {
            return SkillError.InvalidPermissionMask;
        }
        const tenant = _.getTenantMut(tenant_id)?;
        let new_domains = cloneNormalizedDomainList(_.alloc, global_allowed_domains)?;
        freeStringList(_.alloc, &tenant.global_allowed_domains);
        tenant.global_allowed_domains = new_domains;
        tenant.max_allowed_perms = max_allowed_perms;
    }

    pub fn installForTenant(
        *_,
        tenant_id: []const u8,
        skill_id: []const u8,
        version: []const u8,
        policy: TenantSkillPolicy,
    ): InstallResult! {
        if (skill_id.len == 0) return SkillError.EmptySkillId;
        if (version.len == 0) return SkillError.EmptyVersion;
        if (!SkillPerm.isValidMask(policy.allowed_perms)) {
            return SkillError.InvalidPermissionMask;
        }

        const manifest_idx = _.lookupGlobalSkillIndex(skill_id, version) orelse return SkillError.SkillNotFound;
        const tenant = _.getTenantMut(tenant_id)?;

        let domains_owned = cloneNormalizedDomainList(_.alloc, policy.allowed_domains)?;
        errdefer freeStringList(_.alloc, &domains_owned);

        const manifest = &_.global_skills.items[manifest_idx];
        const effective = (manifest.requested_perms & tenant.max_allowed_perms & policy.allowed_perms) & PERM_ALL;

        if (inst_idx := tenant.install_index.get(skill_id)) {
            // In-place upgrade / policy update
            let inst = &tenant.installs.items[inst_idx];
            freeStringList(_.alloc, &inst.allowed_domains);
            inst.manifest_index = manifest_idx;
            inst.allowed_perms = policy.allowed_perms;
            inst.allowed_domains = domains_owned;
            inst.enabled = policy.enabled;
            inst.installed_at_ms = policy.installed_at_ms;
            return InstallResult {
                action: .Upgraded,
                skill_id: manifest.skill_id,
                version: manifest.version,
                effective_perms: effective,
            };
        }

        const key_copy = dupSlice(_.alloc, skill_id)?;
        errdefer _.alloc.free(key_copy);

        const new_idx = tenant.installs.items.len;
        tenant.installs.append(_.alloc, TenantSkillInstall {
            manifest_index: manifest_idx,
            allowed_perms: policy.allowed_perms,
            allowed_domains: domains_owned,
            enabled: policy.enabled,
            installed_at_ms: policy.installed_at_ms,
        }) catch return SkillError.OutOfMemory;

        tenant.install_index.put(_.alloc, key_copy, new_idx) catch {
            let popped = tenant.installs.pop().?;
            popped.deinit(_.alloc);
            return SkillError.OutOfMemory;
        };

        return InstallResult {
            action: .Installed,
            skill_id: manifest.skill_id,
            version: manifest.version,
            effective_perms: effective,
        };
    }

    pub fn uninstallForTenant(*_, tenant_id: []const u8, skill_id: []const u8): bool! {
        const tenant = _.getTenantMut(tenant_id)?;
        const idx = tenant.install_index.get(skill_id) orelse return false;
        if (kv := tenant.install_index.fetchRemove(skill_id)) {
            _.alloc.free(kv.key);
        }
        tenant.installs.items[idx].deinit(_.alloc);
        const last_idx = tenant.installs.items.len - 1;
        if (idx != last_idx) {
            tenant.installs.items[idx] = tenant.installs.items[last_idx];
            const moved_manifest_idx = tenant.installs.items[idx].manifest_index;
            const moved_skill_id = _.global_skills.items[moved_manifest_idx].skill_id;
            if (ptr := tenant.install_index.getPtr(moved_skill_id)) {
                ptr.* = idx;
            }
        }
        * = tenant.installs.pop();
        return true;
    }

    pub fn setSkillEnabled(*_, tenant_id: []const u8, skill_id: []const u8, enabled: bool): void! {
        const tenant = _.getTenantMut(tenant_id)?;
        const idx = tenant.install_index.get(skill_id) orelse return SkillError.SkillNotInstalled;
        tenant.installs.items[idx].enabled = enabled;
    }

    pub fn getInstalledSkill(tenant_id: []const u8, skill_id: []const u8): InstalledSkillView! {
        const t_idx = _.findTenantIdx(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const idx = tenant.install_index.get(skill_id) orelse return SkillError.SkillNotInstalled;
        const inst = &tenant.installs.items[idx];
        const manifest = &_.global_skills.items[inst.manifest_index];
        const effective = (manifest.requested_perms & tenant.max_allowed_perms & inst.allowed_perms) & PERM_ALL;
        return InstalledSkillView {
            skill_id: manifest.skill_id,
            version: manifest.version,
            manifest: manifest.asView(),
            allowed_perms: inst.allowed_perms,
            effective_perms: effective,
            allowed_domains: inst.allowed_domains.items,
            enabled: inst.enabled,
            installed_at_ms: inst.installed_at_ms,
        };
    }

    pub fn tenantInstalledCount(tenant_id: []const u8): usize! {
        const t_idx = _.findTenantIdx(tenant_id)?;
        return _.tenants.items[t_idx].installs.items.len;
    }

    // ------------------------------------------------------------------------
    // 5.3 Least-Privilege Capability Sandbox Enforcement
    // ------------------------------------------------------------------------

    pub fn checkCapability(
        tenant_id: []const u8,
        skill_id: []const u8,
        required_perm: u32,
        target_domain: []const u8,
    ): CapabilityGrant! {
        if (!SkillPerm.isValidMask(required_perm)) {
            return SkillError.InvalidPermissionMask;
        }
        const t_idx = _.findTenantIdx(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const idx = tenant.install_index.get(skill_id) orelse return SkillError.SkillNotInstalled;
        const inst = &tenant.installs.items[idx];
        if (!inst.enabled) {
            return SkillError.SkillDisabled;
        }

        const manifest = &_.global_skills.items[inst.manifest_index];
        const tenant_allowed = tenant.max_allowed_perms & inst.allowed_perms;
        const effective_perms = (manifest.requested_perms & tenant_allowed) & PERM_ALL;

        if (required_perm == 0 || (effective_perms & required_perm) != required_perm) {
            return SkillError.CapabilityDenied;
        }

        let matched_domain: []const u8 = "";
        if ((required_perm & PERM_NETWORK_EGRESS) != 0 || target_domain.len > 0) {
            const trimmed_domain = trimAscii(target_domain);
            if (trimmed_domain.len == 0) {
                return SkillError.EgressDomainDenied;
            }
            // Least-privilege intersection: domain must be permitted by the skill manifest
            // AND by the tenant's per-skill whitelist (and tenant global whitelist if set).
            if (!isDomainAllowed(trimmed_domain, manifest.allowed_domains.items)) {
                return SkillError.EgressDomainDenied;
            }
            if (!isDomainAllowed(trimmed_domain, inst.allowed_domains.items)) {
                return SkillError.EgressDomainDenied;
            }
            if (tenant.global_allowed_domains.items.len > 0 && !isDomainAllowed(trimmed_domain, tenant.global_allowed_domains.items)) {
                return SkillError.EgressDomainDenied;
            }
            matched_domain = trimmed_domain;
        }

        return CapabilityGrant {
            skill_id: manifest.skill_id,
            version: manifest.version,
            requested_perms: manifest.requested_perms,
            allowed_perms: tenant_allowed,
            effective_perms: effective_perms,
            granted_perm: required_perm,
            matched_domain: matched_domain,
        };
    }

    // ------------------------------------------------------------------------
    // 5.4 Deterministic Dependency DAG Resolution & Cycle Detection
    // ------------------------------------------------------------------------

    pub fn resolveInstallOrder(tenant_id: []const u8, out_alloc: std.mem.Allocator): InstallOrder! {
        const t_idx = _.findTenantIdx(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const n = tenant.installs.items.len;
        if (n == 0) {
            return InstallOrder { items: &.{} };
        }

        // Build in-degree and reverse adjacency lists over [0..n).
        // Edge `dep -> node` means `dep` must be loaded before `node`.
        let in_degree = _.alloc.alloc(usize, n) catch return SkillError.OutOfMemory;
        defer _.alloc.free(in_degree);

        let visited = _.alloc.alloc(bool, n) catch return SkillError.OutOfMemory;
        defer _.alloc.free(visited);

        let dependents = _.alloc.alloc(std.ArrayListUnmanaged(usize), n) catch return SkillError.OutOfMemory;
        let dep_init_i: usize = 0;
        while (dep_init_i < n) {
            in_degree[dep_init_i] = 0;
            visited[dep_init_i] = false;
            dependents[dep_init_i] = .empty;
            dep_init_i += 1;
        }
        defer {
            let di: usize = 0;
            while (di < n) {
                dependents[di].deinit(_.alloc);
                di += 1;
            }
            _.alloc.free(dependents);
        }

        // Populate edges and detect missing dependencies
        let i: usize = 0;
        while (i < n) {
            const m_idx = tenant.installs.items[i].manifest_index;
            const manifest = &_.global_skills.items[m_idx];
            let d: usize = 0;
            while (d < manifest.deps.items.len) {
                const dep_skill_id = manifest.deps.items[d];
                const dep_node_idx = tenant.install_index.get(dep_skill_id) orelse return SkillError.MissingDependency;
                // Self-dependency is an immediate 1-node cycle
                if (dep_node_idx == i) {
                    return SkillError.CycleDetected;
                }
                // Deduplicate repeated dep declarations on the same skill
                let already_linked = false;
                let e: usize = 0;
                while (e < dependents[dep_node_idx].items.len) {
                    if (dependents[dep_node_idx].items[e] == i) {
                        already_linked = true;
                        break;
                    }
                    e += 1;
                }
                if (!already_linked) {
                    dependents[dep_node_idx].append(_.alloc, i) catch return SkillError.OutOfMemory;
                    in_degree[i] += 1;
                }
                d += 1;
            }
            i += 1;
        }

        // Deterministic Kahn algorithm: at each step pick the unvisited node with
        // in_degree == 0 and lexicographically smallest `skill_id`.
        let result = out_alloc.alloc(OrderedSkill, n) catch return SkillError.OutOfMemory;
        errdefer out_alloc.free(result);

        let emitted: usize = 0;
        while (emitted < n) {
            let best_idx: usize? = null;
            let best_id: []const u8 = "";

            let cand: usize = 0;
            while (cand < n) {
                if (!visited[cand] && in_degree[cand] == 0) {
                    const cand_id = _.global_skills.items[tenant.installs.items[cand].manifest_index].skill_id;
                    if (best_idx == null || lessThanAscii(cand_id, best_id)) {
                        best_idx = cand;
                        best_id = cand_id;
                    }
                }
                cand += 1;
            }

            if (best_idx == null) {
                return SkillError.CycleDetected;
            }

            const chosen = best_idx.?;
            visited[chosen] = true;
            const chosen_m_idx = tenant.installs.items[chosen].manifest_index;
            const chosen_manifest = &_.global_skills.items[chosen_m_idx];
            result[emitted] = OrderedSkill {
                skill_id: chosen_manifest.skill_id,
                version: chosen_manifest.version,
                manifest_index: chosen_m_idx,
            };
            emitted += 1;

            let k: usize = 0;
            while (k < dependents[chosen].items.len) {
                const next_node = dependents[chosen].items[k];
                in_degree[next_node] -= 1;
                k += 1;
            }
        }

        return InstallOrder { items: result };
    }

    // ------------------------------------------------------------------------
    // 5.5 RFC 8878 Zstd ("SKL1") Tenant State Archive & Cross-Instance Restore
    // ------------------------------------------------------------------------

    pub fn exportTenantState(
        tenant_id: []const u8,
        out_alloc: std.mem.Allocator,
    ): TenantStateArchive! {
        const t_idx = _.findTenantIdx(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];

        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(_.alloc);

        // 1. Tenant ID & global policy
        appendStr(&raw, _.alloc, tenant.tenant_id)?;
        appendU32LE(&raw, _.alloc, tenant.max_allowed_perms)?;
        appendU32LE(&raw, _.alloc, tenant.global_allowed_domains.items.len as u32)?;
        let gd: usize = 0;
        while (gd < tenant.global_allowed_domains.items.len) {
            appendStr(&raw, _.alloc, tenant.global_allowed_domains.items[gd])?;
            gd += 1;
        }

        // 2. Installed skills
        appendU32LE(&raw, _.alloc, tenant.installs.items.len as u32)?;
        let i: usize = 0;
        while (i < tenant.installs.items.len) {
            const inst = &tenant.installs.items[i];
            const manifest = &_.global_skills.items[inst.manifest_index];
            appendStr(&raw, _.alloc, manifest.skill_id)?;
            appendStr(&raw, _.alloc, manifest.version)?;
            appendU32LE(&raw, _.alloc, inst.allowed_perms)?;
            appendU8(&raw, _.alloc, if (inst.enabled) 1 else 0)?;
            appendI64LE(&raw, _.alloc, inst.installed_at_ms)?;
            appendU32LE(&raw, _.alloc, inst.allowed_domains.items.len as u32)?;
            let d: usize = 0;
            while (d < inst.allowed_domains.items.len) {
                appendStr(&raw, _.alloc, inst.allowed_domains.items[d])?;
                d += 1;
            }
            i += 1;
        }

        if (raw.items.len > _.max_archive_bytes || raw.items.len > 0xFFFF_FFFF) {
            return SkillError.InvalidArchive;
        }

        const raw_checksum = fnv1a64(raw.items);
        const compressed = zstdCompressWithLevel(_.alloc, raw.items, _.zstd_level, true) catch return SkillError.CompressionFailed;
        defer _.alloc.free(compressed);

        if (compressed.len > 0xFFFF_FFFF) {
            return SkillError.CompressionFailed;
        }

        const frame_len = SKL_HEADER_SIZE + compressed.len;
        let frame = out_alloc.alloc(u8, frame_len) catch return SkillError.OutOfMemory;
        errdefer out_alloc.free(frame);

        @memcpy(frame[0..4], SKL_MAGIC);
        frame[4] = SKL_VERSION;
        frame[5] = SKL_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        writeU32LE(frame, 8, raw.items.len as u32);
        writeU32LE(frame, 12, compressed.len as u32);
        writeU64LE(frame, 16, raw_checksum);
        writeU64LE(frame, 24, 0);
        writeI32LE(frame, 32, _.zstd_level);
        @memcpy(frame[SKL_HEADER_SIZE..frame_len], compressed);

        let frame_checksum = fnv1a64Update(FNV_OFFSET_BASIS, frame[0..24]);
        frame_checksum = fnv1a64Update(frame_checksum, frame[32..SKL_HEADER_SIZE]);
        frame_checksum = fnv1a64Update(frame_checksum, frame[SKL_HEADER_SIZE..frame_len]);
        writeU64LE(frame, 24, frame_checksum);

        const ratio = if (raw.items.len == 0) 1.0 else (compressed.len as f64) / (raw.items.len as f64);

        return TenantStateArchive {
            bytes: frame,
            raw_size: raw.items.len,
            compressed_size: compressed.len,
            compression_ratio: ratio,
            raw_checksum: raw_checksum,
            frame_checksum: frame_checksum,
            installed_count: tenant.installs.items.len,
        };
    }

    pub fn importTenantState(
        *_,
        expected_tenant_id: []const u8,
        archive_bytes: []const u8,
    ): RestoreReport! {
        if (expected_tenant_id.len == 0) return SkillError.EmptyTenantId;

        const hdr = inspectStateHeader(archive_bytes)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) {
            return SkillError.InvalidArchive;
        }

        const raw = zstdDecompress(_.alloc, hdr.compressed_payload, _.max_archive_bytes) catch return SkillError.DecompressionFailed;
        defer _.alloc.free(raw);

        if (raw.len != (hdr.raw_size as usize)) {
            return SkillError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_checksum) {
            return SkillError.ChecksumMismatch;
        }

        let reader = BinReader { data: raw, pos: 0 };
        const decoded_tenant_id = reader.readSlice()?;
        if (!std.mem.eql(u8, decoded_tenant_id, expected_tenant_id)) {
            return SkillError.TenantMismatch;
        }

        const max_allowed_perms = reader.readU32()?;
        if (!SkillPerm.isValidMask(max_allowed_perms)) {
            return SkillError.InvalidPermissionMask;
        }

        const gd_count = (reader.readU32()?) as usize;
        let global_domains_tmp: std.ArrayListUnmanaged([]const u8) = .empty;
        defer global_domains_tmp.deinit(_.alloc);
        let gd: usize = 0;
        while (gd < gd_count) {
            const dom = reader.readSlice()?;
            global_domains_tmp.append(_.alloc, dom) catch return SkillError.OutOfMemory;
            gd += 1;
        }

        const install_count = (reader.readU32()?) as usize;

        // First stage into a temporary TenantState so any validation error leaves
        // existing sandbox state completely untouched (atomic restore).
        const tenant_id_copy = dupSlice(_.alloc, decoded_tenant_id)?;
        let staged = TenantState {
            tenant_id: tenant_id_copy,
            max_allowed_perms: max_allowed_perms,
            global_allowed_domains: .empty,
            installs: .empty,
            install_index: .empty,
        };
        errdefer staged.deinit(_.alloc);

        staged.global_allowed_domains = cloneNormalizedDomainList(_.alloc, global_domains_tmp.items)?;

        let i: usize = 0;
        while (i < install_count) {
            const skill_id = reader.readSlice()?;
            const version = reader.readSlice()?;
            const allowed_perms = reader.readU32()?;
            const enabled_u8 = reader.readU8()?;
            const installed_at_ms = reader.readI64()?;
            const dom_count = (reader.readU32()?) as usize;

            if (!SkillPerm.isValidMask(allowed_perms)) {
                return SkillError.InvalidPermissionMask;
            }
            const manifest_idx = _.lookupGlobalSkillIndex(skill_id, version) orelse return SkillError.SkillNotFound;

            let dom_slice_tmp: std.ArrayListUnmanaged([]const u8) = .empty;
            defer dom_slice_tmp.deinit(_.alloc);
            let d: usize = 0;
            while (d < dom_count) {
                const dom = reader.readSlice()?;
                dom_slice_tmp.append(_.alloc, dom) catch return SkillError.OutOfMemory;
                d += 1;
            }

            if (staged.install_index.contains(skill_id)) {
                return SkillError.InvalidArchive;
            }

            let domains_owned = cloneNormalizedDomainList(_.alloc, dom_slice_tmp.items)?;
            errdefer freeStringList(_.alloc, &domains_owned);

            const key_copy = dupSlice(_.alloc, skill_id)?;
            errdefer _.alloc.free(key_copy);

            const new_idx = staged.installs.items.len;
            staged.installs.append(_.alloc, TenantSkillInstall {
                manifest_index: manifest_idx,
                allowed_perms: allowed_perms,
                allowed_domains: domains_owned,
                enabled: enabled_u8 != 0,
                installed_at_ms: installed_at_ms,
            }) catch return SkillError.OutOfMemory;

            staged.install_index.put(_.alloc, key_copy, new_idx) catch {
                let popped = staged.installs.pop().?;
                popped.deinit(_.alloc);
                return SkillError.OutOfMemory;
            };

            i += 1;
        }

        if (reader.pos != raw.len) {
            return SkillError.InvalidArchive;
        }

        // Commit atomically into sandbox
        if (existing_idx := _.tenant_index.get(expected_tenant_id)) {
            _.tenants.items[existing_idx].deinit(_.alloc);
            _.tenants.items[existing_idx] = staged;
        } else {
            const idx_key = dupSlice(_.alloc, expected_tenant_id)?;
            errdefer _.alloc.free(idx_key);
            const new_idx = _.tenants.items.len;
            _.tenants.append(_.alloc, staged) catch return SkillError.OutOfMemory;
            _.tenant_index.put(_.alloc, idx_key, new_idx) catch {
                let popped = _.tenants.pop().?;
                popped.deinit(_.alloc);
                return SkillError.OutOfMemory;
            };
        }

        return RestoreReport {
            installed_count: install_count,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
        };
    }

    // ------------------------------------------------------------------------
    // 5.6 Global Telemetry
    // ------------------------------------------------------------------------

    pub fn stats(): SandboxStats {
        let total_installs: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            total_installs += _.tenants.items[i].installs.items.len;
            i += 1;
        }
        return SandboxStats {
            global_skill_version_count: _.global_skills.items.len,
            tenant_count: _.tenants.items.len,
            total_installations: total_installs,
        };
    }
}

export {
    isSensitiveEnvKey,
    filterEnvIndices,
} from "./envFilter.cp";

export {
    MAX_SANDBOX_RULES,
    MAX_RULE_ID_LEN,
    MAX_SCOPE_PATTERN_LEN,
    MAX_NORMALIZED_PATH_LEN,
    CapabilityKind,
    RiskTier,
    PolicyAction,
    SandboxRule,
    SandboxRequest,
    SandboxPolicyDecision,
    SandboxAuditStats,
    matchScopePattern,
    ToolSandboxPolicy,
} from "./toolPolicy.cp";

export {
    SKILL_NO_DEP,
    SkillStatus,
    SkillDescriptor,
    SkillQuery,
    SkillMatch,
    SkillRegistryStats,
    skillTagHash,
    SkillRegistry,
} from "./skillMatcher.cp";

