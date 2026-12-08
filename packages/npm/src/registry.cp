// Registry URL resolution, packument/manifest models, auth headers, SRI integrity, and cache keys.
// Ported from npm@12.2.3 (npm-registry-fetch, pacote, cacache, ssri, lib/utils/auth.js, lib/utils/oidc.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    DEFAULT_REGISTRY,
    DEFAULT_TAG,
    AccessLevel,
    DistInfo,
    trimAscii,
    eqlIgnoreCase,
} from "./types.cp";
import { compareSemVer, parseSemVer, satisfies } from "./semver_util.cp";
import { parsePackageSpec, parseScopedName } from "./spec.cp";
import { NpmConfig } from "./config.cp";

pub const MAX_PACKUMENT_VERSIONS: usize = 32;
pub const MAX_DIST_TAGS: usize = 16;
pub const MAX_MAINTAINERS: usize = 16;

// ============================================================================
// SRI Integrity (Subresource Integrity: sha512-..., sha256-..., sha1-...)
// ============================================================================

pub enum HashAlgo {
    sha1,
    sha256,
    sha384,
    sha512,
    unknown,
}

pub fn hashAlgoName(algo: HashAlgo): []const u8 {
    return switch (algo) {
        .sha1 => "sha1",
        .sha256 => "sha256",
        .sha384 => "sha384",
        .sha512 => "sha512",
        .unknown => "unknown",
    };
}

pub fn parseHashAlgo(s: []const u8): HashAlgo {
    if (eqlIgnoreCase(s, "sha512")) return .sha512;
    if (eqlIgnoreCase(s, "sha384")) return .sha384;
    if (eqlIgnoreCase(s, "sha256")) return .sha256;
    if (eqlIgnoreCase(s, "sha1")) return .sha1;
    return .unknown;
}

pub struct SriHash {
    pub algo: HashAlgo = .unknown,
    pub digest: MedStr = MedStr{},
    pub valid: bool = false,

    pub fn format(out: *MedStr) {
        out.clear();
        if (!_.valid) return;
        out.append(hashAlgoName(_.algo));
        out.appendByte('-');
        out.append(_.digest.slice());
    }
}

pub fn parseSri(raw: []const u8): SriHash {
    const s = trimAscii(raw);
    let out = SriHash{};
    const dash = std.mem.indexOfScalar(u8, s, '-') orelse return out;
    const algo = parseHashAlgo(s[0..dash]);
    if (algo == .unknown) return out;
    const digest = s[dash + 1 ..];
    if (digest.len < 16) return out;
    // Validate base64 characters
    let i: usize = 0;
    while (i < digest.len) {
        const c = digest[i];
        const ok = (c >= 'A' and c <= 'Z') or (c >= 'a' and c <= 'z') or
            (c >= '0' and c <= '9') or c == '+' or c == '/' or c == '=';
        if (!ok) return out;
        i += 1;
    }
    out.algo = algo;
    out.digest.set(digest);
    out.valid = true;
    return out;
}

pub fn isValidSri(raw: []const u8): bool {
    return parseSri(raw).valid;
}

/// Computes a deterministic SHA-512 SRI string for arbitrary payload bytes.
pub fn computeSha512Sri(data: []const u8, out: *MedStr) {
    out.clear();
    let digest: [64]u8 = undefined;
    std.crypto.hash.sha2.Sha512.hash(data, &digest, .{});
    let b64_buf: [96]u8 = undefined;
    const encoded = std.base64.standard.Encoder.encode(&b64_buf, &digest);
    out.append("sha512-");
    out.append(encoded);
}

/// Computes a deterministic SHA-1 hex shasum (40 hex chars) for payload bytes.
pub fn computeSha1Hex(data: []const u8, out: *SmallStr) {
    out.clear();
    let digest: [20]u8 = undefined;
    std.crypto.hash.Sha1.hash(data, &digest, .{});
    const hex_chars = "0123456789abcdef";
    let i: usize = 0;
    while (i < 20) {
        out.appendByte(hex_chars[digest[i] >> 4]);
        out.appendByte(hex_chars[digest[i] & 0x0f]);
        i += 1;
    }
}

// ============================================================================
// Registry URL Construction
// ============================================================================

pub fn normalizeRegistryUrl(raw: []const u8, out: *LongStr) {
    out.clear();
    const s = trimAscii(raw);
    if (s.len == 0) {
        out.set(DEFAULT_REGISTRY);
        return;
    }
    out.set(s);
    if (!std.mem.endsWith(u8, out.slice(), "/")) out.appendByte('/');
}

pub fn buildPackageUrl(registry: []const u8, pkg_name: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    const spec = parsePackageSpec(pkg_name);
    if (!spec.escaped_name.isEmpty()) {
        out.append(spec.escaped_name.slice());
    } else {
        out.append(pkg_name);
    }
}

pub fn buildTarballUrl(registry: []const u8, pkg_name: []const u8, version: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append(pkg_name);
    out.append("/-/");
    const scoped = parseScopedName(pkg_name);
    out.append(scoped.pkg.slice());
    out.appendByte('-');
    out.append(version);
    out.append(".tgz");
}

pub fn buildDistTagUrl(registry: []const u8, pkg_name: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append("-/package/");
    const spec = parsePackageSpec(pkg_name);
    out.append(spec.escaped_name.slice());
    out.append("/dist-tags");
}

pub fn buildSearchUrl(registry: []const u8, query_text: []const u8, size: u32, offset: u32, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append("-/v1/search?text=");
    appendUrlEncoded(query_text, out);
    out.append("&size=");
    out.appendU64(size);
    out.append("&from=");
    out.appendU64(offset);
}

pub fn buildAuditBulkUrl(registry: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append("-/npm/v1/security/advisories/bulk");
}

pub fn buildAuditQuickUrl(registry: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append("-/npm/v1/security/audits/quick");
}

pub fn buildPingUrl(registry: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append("-/ping");
}

pub fn buildWhoamiUrl(registry: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append("-/whoami");
}

pub fn buildTokensUrl(registry: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append("-/npm/v1/tokens");
}

pub fn buildOrgUsersUrl(registry: []const u8, org: []const u8, out: *LongStr) {
    normalizeRegistryUrl(registry, out);
    out.append("-/org/");
    out.append(org);
    out.append("/user");
}

fn appendUrlEncoded(s: []const u8, out: *LongStr) {
    const hex = "0123456789ABCDEF";
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        const safe = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or
            (c >= '0' and c <= '9') or c == '-' or c == '_' or c == '.' or c == '~';
        if (safe) {
            out.appendByte(c);
        } else if (c == ' ') {
            out.append("%20");
        } else {
            out.appendByte('%');
            out.appendByte(hex[c >> 4]);
            out.appendByte(hex[c & 0x0f]);
        }
        i += 1;
    }
}

// ============================================================================
// Auth Header Builder & Cache Keys
// ============================================================================

pub enum AuthMethod {
    none,
    bearer_token,
    basic_auth,
    legacy_auth,
}

pub struct RegistryAuth {
    pub method: AuthMethod = .none,
    pub token: MedStr = MedStr{},
    pub username: SmallStr = SmallStr{},
    pub otp: TinyStr = TinyStr{},
    pub always_auth: bool = false,
}

pub fn resolveRegistryAuth(cfg: NpmConfig, registry: []const u8): RegistryAuth {
    let auth = RegistryAuth{};
    if (tok := cfg.getAuthTokenForRegistry(registry)) {
        auth.method = .bearer_token;
        auth.token.set(tok);
    }
    if (otp := cfg.get("otp")) {
        auth.otp.set(otp);
    }
    auth.always_auth = cfg.getBool("always-auth");
    return auth;
}

pub fn buildAuthHeader(auth: RegistryAuth, out: *LongStr): bool {
    out.clear();
    switch (auth.method) {
        .bearer_token => {
            if (auth.token.isEmpty()) return false;
            out.append("Bearer ");
            out.append(auth.token.slice());
            return true;
        },
        .basic_auth, .legacy_auth => {
            if (auth.token.isEmpty()) return false;
            out.append("Basic ");
            out.append(auth.token.slice());
            return true;
        },
        .none => return false,
    }
}

/// Computes a deterministic cacache key for a registry request (mirrors `make-fetch-happen`).
pub fn computeCacheKey(method: []const u8, url: []const u8, out: *LongStr) {
    out.clear();
    out.append("make-fetch-happen:request-cache:");
    out.append(method);
    out.appendByte(':');
    out.append(url);
}

// ============================================================================
// Packument, Dist-Tags, Search & Registry Models
// ============================================================================

pub struct DistTagEntry {
    pub tag: SmallStr = SmallStr{},
    pub version: SmallStr = SmallStr{},
}

pub struct PackumentVersion {
    pub version: SmallStr = SmallStr{},
    pub dist: DistInfo = DistInfo{},
    pub deprecated: LongStr = LongStr{},
    pub published_at: SmallStr = SmallStr{},
    pub has_install_script: bool = false,
}

pub struct Packument {
    pub name: MedStr = MedStr{},
    pub description: LongStr = LongStr{},
    pub license: SmallStr = SmallStr{},
    pub homepage: LongStr = LongStr{},
    pub versions: [MAX_PACKUMENT_VERSIONS]PackumentVersion = std.mem.zeroes([MAX_PACKUMENT_VERSIONS]PackumentVersion),
    pub version_count: usize = 0,
    pub dist_tags: [MAX_DIST_TAGS]DistTagEntry = std.mem.zeroes([MAX_DIST_TAGS]DistTagEntry),
    pub dist_tag_count: usize = 0,
    pub maintainers: [MAX_MAINTAINERS]SmallStr = std.mem.zeroes([MAX_MAINTAINERS]SmallStr),
    pub maintainer_count: usize = 0,

    pub static fn init(name: []const u8): Packument {
        let p = Packument{};
        p.name.set(name);
        return p;
    }

    pub fn addVersion(*_, ver: []const u8, tarball: []const u8, integrity: []const u8): bool {
        if (_.version_count >= MAX_PACKUMENT_VERSIONS) return false;
        let pv = PackumentVersion{};
        pv.version.set(ver);
        pv.dist.tarball.set(tarball);
        pv.dist.integrity.set(integrity);
        _.versions[_.version_count] = pv;
        _.version_count += 1;
        return true;
    }

    pub fn setDistTag(*_, tag: []const u8, ver: []const u8): bool {
        let i: usize = 0;
        while (i < _.dist_tag_count) {
            if (_.dist_tags[i].tag.eql(tag)) {
                _.dist_tags[i].version.set(ver);
                return true;
            }
            i += 1;
        }
        if (_.dist_tag_count >= MAX_DIST_TAGS) return false;
        let dt = DistTagEntry{};
        dt.tag.set(tag);
        dt.version.set(ver);
        _.dist_tags[_.dist_tag_count] = dt;
        _.dist_tag_count += 1;
        return true;
    }

    pub fn getDistTag(tag: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.dist_tag_count) {
            if (_.dist_tags[i].tag.eql(tag)) return _.dist_tags[i].version.slice();
            i += 1;
        }
        return null;
    }

    pub fn removeDistTag(*_, tag: []const u8): bool {
        let i: usize = 0;
        while (i < _.dist_tag_count) {
            if (_.dist_tags[i].tag.eql(tag)) {
                let j = i;
                while (j + 1 < _.dist_tag_count) {
                    _.dist_tags[j] = _.dist_tags[j + 1];
                    j += 1;
                }
                _.dist_tag_count -= 1;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn addMaintainer(*_, user: []const u8): bool {
        if (_.maintainer_count >= MAX_MAINTAINERS) return false;
        _.maintainers[_.maintainer_count] = SmallStr.from(user);
        _.maintainer_count += 1;
        return true;
    }

    /// Resolves a version from a packument given a tag, exact version, or semver range.
    pub fn selectVersion(spec: []const u8): PackumentVersion? {
        // 1. Check dist-tags first
        if (tagged := _.getDistTag(spec)) {
            let i: usize = 0;
            while (i < _.version_count) {
                if (_.versions[i].version.eql(tagged)) return _.versions[i];
                i += 1;
            }
        }
        // 2. Check exact version match
        let i: usize = 0;
        while (i < _.version_count) {
            if (_.versions[i].version.eql(spec)) return _.versions[i];
            i += 1;
        }
        // 3. Find max satisfying version for semver range
        let best_idx: usize? = null;
        let j: usize = 0;
        while (j < _.version_count) {
            if (satisfies(_.versions[j].version.slice(), spec)) {
                if (b := best_idx) {
                    const va = parseSemVer(_.versions[j].version.slice());
                    const vb = parseSemVer(_.versions[b].version.slice());
                    if (va != null and vb != null) {
                        if (compareSemVer(va.?, vb.?) > 0) best_idx = j;
                    }
                } else {
                    best_idx = j;
                }
            }
            j += 1;
        }
        if (idx := best_idx) return _.versions[idx];
        return null;
    }
}

pub struct SearchResultObject {
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub description: LongStr = LongStr{},
    pub author: SmallStr = SmallStr{},
    pub date: SmallStr = SmallStr{},
    pub score_final: f64 = 0.0,
    pub score_quality: f64 = 0.0,
    pub score_popularity: f64 = 0.0,
    pub score_maintenance: f64 = 0.0,
}

pub struct TokenInfo {
    pub key: SmallStr = SmallStr{},
    pub token_prefix: TinyStr = TinyStr{},
    pub readonly: bool = false,
    pub automation: bool = false,
    pub cidr_whitelist: MedStr = MedStr{},
    pub created: SmallStr = SmallStr{},
}

pub struct ProfileInfo {
    pub name: SmallStr = SmallStr{},
    pub email: MedStr = MedStr{},
    pub fullname: SmallStr = SmallStr{},
    pub homepage: LongStr = LongStr{},
    pub github: SmallStr = SmallStr{},
    pub tfa_mode: TinyStr = TinyStr.from("auth-and-writes"),
    pub email_verified: bool = true,
}

pub struct OidcProvenance {
    pub issuer: LongStr = LongStr{},
    pub subject: LongStr = LongStr{},
    pub repository: MedStr = MedStr{},
    pub workflow: MedStr = MedStr{},
    pub verified: bool = false,
}

/// Validates whether an OIDC issuer is a trusted npm provenance provider (GitHub Actions / GitLab CI).
pub fn isTrustedOidcIssuer(issuer: []const u8): bool {
    return std.mem.eql(u8, issuer, "https://token.actions.githubusercontent.com") or
        std.mem.eql(u8, issuer, "https://gitlab.com");
}
