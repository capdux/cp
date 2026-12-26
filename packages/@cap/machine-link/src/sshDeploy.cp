// Origin: _ref/orca/src/main/{managed-server,ssh}/ (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/machine-link/sshDeploy — Pure-CP Strict-RAII Zero-Touch Remote `cap-hostd` SSH Deployment,
// SHA-256 Verification, Atomic Binary Swap & Live-Handover Rollback Planner.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero var, zero raw allocs).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// Constants & Error Set
// ============================================================================

pub const DEFAULT_SSH_PORT: u16 = 22;
pub const DEFAULT_SSH_CONNECT_TIMEOUT_SECS: u16 = 10;
pub const DEFAULT_HOOK_PORT: u16 = 9841;
pub const DEFAULT_INSTALL_DIR: []const u8 = "/usr/local/bin";
pub const HOST_DAEMON_BIN_NAME: []const u8 = "cap-hostd";
pub const SHA256_HEX_LEN: usize = 64;
pub const MAX_SSH_TOKEN_LEN: usize = 255;
pub const MAX_POSIX_PATH_LEN: usize = 4096;
pub const MAX_VERSION_LEN: usize = 64;
pub const MAX_RELAY_URL_LEN: usize = 512;

pub err SshDeployError {
    OutOfMemory,
    InvalidHost,
    InvalidUser,
    InvalidPath,
    InvalidSha256,
    InvalidVersion,
    UnsupportedArch,
    UnsafeShellChars,
}

// ============================================================================
// Core Enums & Structs
// ============================================================================

pub enum RemoteTargetArch: u8 {
    LinuxX86_64 = 0,
    LinuxAarch64 = 1,
    MacosArm64 = 2,
    MacosX64 = 3,

    /// Standard target triple for release artifact resolution.
    pub fn asTriple(): []const u8 {
        return switch (_) {
            .LinuxX86_64 => "x86_64-unknown-linux-gnu",
            .LinuxAarch64 => "aarch64-unknown-linux-gnu",
            .MacosArm64 => "aarch64-apple-darwin",
            .MacosX64 => "x86_64-apple-darwin",
        };
    }

    /// Canonical `cap-hostd` release binary artifact name for this architecture.
    pub fn binaryArtifactName(): []const u8 {
        return switch (_) {
            .LinuxX86_64 => "cap-hostd-linux-x86_64",
            .LinuxAarch64 => "cap-hostd-linux-aarch64",
            .MacosArm64 => "cap-hostd-macos-arm64",
            .MacosX64 => "cap-hostd-macos-x64",
        };
    }

    /// Platform service manager responsible for daemon supervision.
    pub fn serviceManagerName(): []const u8 {
        return switch (_) {
            .LinuxX86_64 => "systemd",
            .LinuxAarch64 => "systemd",
            .MacosArm64 => "launchd",
            .MacosX64 => "launchd",
        };
    }

    pub fn isMacos(): bool {
        return switch (_) {
            .MacosArm64 => true,
            .MacosX64 => true,
            .LinuxX86_64 => false,
            .LinuxAarch64 => false,
        };
    }

    pub fn isLinux(): bool {
        return !_.isMacos();
    }

    pub fn sha256ToolLabel(): []const u8 {
        return if (_.isMacos()) "shasum -a 256" else "sha256sum";
    }
}

pub struct SshHostTarget {
    pub user: []const u8,
    pub host: []const u8,
    pub port: u16 = 22,
    pub jump_host: []const u8 = "",
    pub install_dir: []const u8 = "/usr/local/bin",
    pub identity_file: []const u8 = "",
    pub compression: bool = true,
}

pub struct DeployReleaseSpec {
    pub version: []const u8,
    pub arch: RemoteTargetArch,
    pub sha256_hex: []const u8,
    pub local_bin_path: []const u8,
    pub relay_url: []const u8,
    pub hook_port: u16 = 9841,
}

pub struct PreflightProbeResult {
    pub arch: RemoteTargetArch,
    pub installed_version_buf: [64]u8 = [0; 64],
    pub installed_version_len: usize = 0,
    pub has_existing_install: bool = false,

    pub fn installedVersion(): []const u8 {
        return _.installed_version_buf[0.._.installed_version_len];
    }
}

// ============================================================================
// Pure Safe Byte & String Helpers (No FFI, No Unsafe)
// ============================================================================

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isAsciiHexDigit(c: u8): bool {
    return isAsciiDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn toAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isAsciiWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\x0b' || c == '\x0c';
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiWhitespace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isAsciiWhitespace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn eqlBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn eqlAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toAsciiLower(a[i]) != toAsciiLower(b[i])) return false;
    }
    return true;
}

fn hasPrefixBytes(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlBytes(haystack[0..prefix.len], prefix);
}

fn hasPrefixAsciiIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlAsciiIgnoreCase(haystack[0..prefix.len], prefix);
}

fn copyFixedBytes(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

/// Returns true if `s` contains any ASCII control byte or shell metacharacter
/// that could break out of quoting or inject subshells/pipelines.
pub fn hasUnsafeShellChars(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < 0x20 || c == 0x7f) return true;
        if (c == ';' || c == '|' || c == '&' || c == '$' || c == '`' ||
            c == '\'' || c == '"' || c == '\\' || c == '<' || c == '>' ||
            c == '(' || c == ')' || c == '{' || c == '}' || c == '*' ||
            c == '?' || c == '!' || c == '#')
        {
            return true;
        }
    }
    return false;
}

fn hasPathTraversalSegment(path: []const u8): bool {
    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == '/') : (i += 1) {}
        const seg_start = i;
        while (i < path.len && path[i] != '/') : (i += 1) {}
        const seg = path[seg_start..i];
        if (eqlBytes(seg, "..")) return true;
    }
    return false;
}

// ============================================================================
// Strict Input Validators & Parsers
// ============================================================================

/// Returns true iff `s` is an exact 64-character ASCII hexadecimal SHA-256 digest.
pub fn isValidSha256Hex(s: []const u8): bool {
    if (s.len != SHA256_HEX_LEN) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isAsciiHexDigit(s[i])) return false;
    }
    return true;
}

/// Returns true iff `s` is a safe SSH token (user, host, or single jump-host spec):
/// rejects empty strings, whitespace, control bytes, shell metacharacters, `=`,
/// and leading `-` (preventing OpenSSH `-oProxyCommand=...` option injection).
pub fn isSafeSshToken(s: []const u8): bool {
    if (s.len == 0 || s.len > MAX_SSH_TOKEN_LEN) return false;
    if (s[0] == '-') return false;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        const ok = isAsciiAlpha(c) || isAsciiDigit(c) ||
            c == '.' || c == '_' || c == '-' || c == ':' || c == '@' || c == '[' || c == ']';
        if (!ok) return false;
    }
    return true;
}

/// Validates a POSIX filesystem path for SSH/SCP commands (no empty, no leading `-`,
/// no shell metacharacters, no whitespace, no `..` traversal).
pub fn isSafePosixPath(s: []const u8, require_absolute: bool): bool {
    if (s.len == 0 || s.len > MAX_POSIX_PATH_LEN) return false;
    if (s[0] == '-') return false;
    if (require_absolute && s[0] != '/') return false;
    if (hasUnsafeShellChars(s)) return false;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isAsciiWhitespace(c)) return false;
        const ok = isAsciiAlpha(c) || isAsciiDigit(c) ||
            c == '/' || c == '.' || c == '_' || c == '-' || c == '~' || c == '+' || c == '@' || c == ':';
        if (!ok) return false;
    }
    if (hasPathTraversalSegment(s)) return false;
    return true;
}

/// Validates a clean release version identifier (e.g. `0.3.0`, `v1.2.4-rc.1+build7`).
pub fn isSafeVersionString(s: []const u8): bool {
    if (s.len == 0 || s.len > MAX_VERSION_LEN) return false;
    if (s[0] == '-') return false;
    if (hasUnsafeShellChars(s)) return false;

    let idx: usize = 0;
    if (s[0] == 'v' || s[0] == 'V') {
        idx = 1;
    }
    if (idx >= s.len || !isAsciiDigit(s[idx])) return false;

    let i: usize = idx;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        const ok = isAsciiAlpha(c) || isAsciiDigit(c) || c == '.' || c == '-' || c == '+' || c == '_';
        if (!ok) return false;
        if (c == '.' && i + 1 < s.len && s[i + 1] == '.') return false;
    }
    return true;
}

/// Validates a relay URL (`ws://`, `wss://`, `http://`, or `https://`) free of unsafe shell chars.
pub fn isSafeRelayUrl(s: []const u8): bool {
    if (s.len == 0 || s.len > MAX_RELAY_URL_LEN) return false;
    if (s[0] == '-') return false;
    if (hasUnsafeShellChars(s)) return false;

    let scheme_len: usize = 0;
    if (hasPrefixAsciiIgnoreCase(s, "wss://")) {
        scheme_len = 6;
    } else if (hasPrefixAsciiIgnoreCase(s, "ws://")) {
        scheme_len = 5;
    } else if (hasPrefixAsciiIgnoreCase(s, "https://")) {
        scheme_len = 8;
    } else if (hasPrefixAsciiIgnoreCase(s, "http://")) {
        scheme_len = 7;
    } else {
        return false;
    }
    if (s.len <= scheme_len) return false;

    let i: usize = scheme_len;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isAsciiWhitespace(c)) return false;
        const ok = isAsciiAlpha(c) || isAsciiDigit(c) ||
            c == '.' || c == '-' || c == '_' || c == ':' || c == '/' || c == '[' || c == ']' || c == '%';
        if (!ok) return false;
    }
    return true;
}

fn validateSshUserField(user: []const u8): void ! SshDeployError {
    if (user.len == 0 || user.len > MAX_SSH_TOKEN_LEN) return SshDeployError.InvalidUser;
    if (user[0] == '-') return SshDeployError.InvalidUser;
    if (hasUnsafeShellChars(user)) return SshDeployError.UnsafeShellChars;
    if (!isSafeSshToken(user)) return SshDeployError.InvalidUser;

    let i: usize = 0;
    while (i < user.len) : (i += 1) {
        const c = user[i];
        if (c == '@' || c == ':' || c == '[' || c == ']') return SshDeployError.InvalidUser;
    }
}

fn validateSshHostField(host: []const u8): void ! SshDeployError {
    if (host.len == 0 || host.len > MAX_SSH_TOKEN_LEN) return SshDeployError.InvalidHost;
    if (host[0] == '-') return SshDeployError.InvalidHost;
    if (hasUnsafeShellChars(host)) return SshDeployError.UnsafeShellChars;
    if (!isSafeSshToken(host)) return SshDeployError.InvalidHost;

    let i: usize = 0;
    while (i < host.len) : (i += 1) {
        if (host[i] == '@') return SshDeployError.InvalidHost;
    }
}

fn validateJumpHostChain(jump_host: []const u8): void ! SshDeployError {
    if (jump_host.len == 0) return;
    if (jump_host.len > MAX_SSH_TOKEN_LEN) return SshDeployError.InvalidHost;
    if (jump_host[0] == '-') return SshDeployError.InvalidHost;
    if (hasUnsafeShellChars(jump_host)) return SshDeployError.UnsafeShellChars;

    // OpenSSH `-J` supports comma-separated hop chains (`hop1,user@hop2:2222`).
    let start: usize = 0;
    while (start <= jump_host.len) {
        let end = start;
        while (end < jump_host.len && jump_host[end] != ',') : (end += 1) {}
        const hop = jump_host[start..end];
        if (hop.len == 0) return SshDeployError.InvalidHost;
        if (!isSafeSshToken(hop)) return SshDeployError.InvalidHost;
        if (end >= jump_host.len) break;
        start = end + 1;
    }
}

/// Splits a validated comma-separated OpenSSH `-J` jump-host chain into individual hop slices.
pub fn parseJumpHostChain(
    alloc: std.mem.Allocator,
    jump_host: []const u8,
): ManagedVec<[]const u8> ! SshDeployError {
    validateJumpHostChain(jump_host)?;

    let hops = ManagedVec<[]const u8>.init(alloc);
    errdefer hops.deinit();

    if (jump_host.len == 0) return hops;

    let start: usize = 0;
    while (start <= jump_host.len) {
        let end = start;
        while (end < jump_host.len && jump_host[end] != ',') : (end += 1) {}
        const hop = jump_host[start..end];
        hops.push(hop) catch return SshDeployError.OutOfMemory;
        if (end >= jump_host.len) break;
        start = end + 1;
    }
    return hops;
}

fn validatePathField(path: []const u8, require_absolute: bool): void ! SshDeployError {
    if (path.len == 0 || path.len > MAX_POSIX_PATH_LEN) return SshDeployError.InvalidPath;
    if (path[0] == '-') return SshDeployError.InvalidPath;
    if (hasUnsafeShellChars(path)) return SshDeployError.UnsafeShellChars;
    if (!isSafePosixPath(path, require_absolute)) return SshDeployError.InvalidPath;
}

/// Validates all fields of `SshHostTarget`, rejecting option injection, shell injection,
/// invalid ports, and path traversal before any SSH/SCP command is constructed.
pub fn validateSshHostTarget(target: SshHostTarget): void ! SshDeployError {
    validateSshUserField(target.user)?;
    validateSshHostField(target.host)?;
    if (target.port == 0) return SshDeployError.InvalidHost;
    validateJumpHostChain(target.jump_host)?;
    validatePathField(target.install_dir, true)?;
    if (target.identity_file.len > 0) {
        validatePathField(target.identity_file, false)?;
    }
}

/// Validates all fields of `DeployReleaseSpec`, enforcing exact 64-hex SHA-256,
/// safe version string, safe local binary path, safe relay URL, and non-zero hook port.
pub fn validateDeployReleaseSpec(spec: DeployReleaseSpec): void ! SshDeployError {
    if (spec.version.len == 0) return SshDeployError.InvalidVersion;
    if (spec.version[0] == '-') return SshDeployError.InvalidVersion;
    if (hasUnsafeShellChars(spec.version)) return SshDeployError.UnsafeShellChars;
    if (!isSafeVersionString(spec.version)) return SshDeployError.InvalidVersion;

    if (!isValidSha256Hex(spec.sha256_hex)) return SshDeployError.InvalidSha256;

    validatePathField(spec.local_bin_path, false)?;

    if (spec.relay_url.len == 0) return SshDeployError.InvalidHost;
    if (spec.relay_url[0] == '-') return SshDeployError.InvalidHost;
    if (hasUnsafeShellChars(spec.relay_url)) return SshDeployError.UnsafeShellChars;
    if (!isSafeRelayUrl(spec.relay_url)) return SshDeployError.InvalidHost;

    if (spec.hook_port == 0) return SshDeployError.InvalidHost;
}

/// Parses `uname -sm` output (e.g. `"Linux x86_64"`, `"Linux aarch64"`, `"Linux arm64"`,
/// `"Darwin arm64"`, `"Darwin x86_64"`) into a supported `RemoteTargetArch`.
pub fn parseRemoteArchFromUname(uname_sm: []const u8): RemoteTargetArch? {
    const trimmed = trimAscii(uname_sm);
    if (trimmed.len == 0) return null;

    let i: usize = 0;
    while (i < trimmed.len && !isAsciiWhitespace(trimmed[i])) : (i += 1) {}
    const os_tok = trimmed[0..i];

    while (i < trimmed.len && isAsciiWhitespace(trimmed[i])) : (i += 1) {}
    if (i >= trimmed.len) return null;

    const arch_start = i;
    while (i < trimmed.len && !isAsciiWhitespace(trimmed[i])) : (i += 1) {}
    const arch_tok = trimmed[arch_start..i];

    // Reject trailing unexpected tokens.
    if (i < trimmed.len) return null;

    if (eqlAsciiIgnoreCase(os_tok, "Linux")) {
        if (eqlAsciiIgnoreCase(arch_tok, "x86_64") || eqlAsciiIgnoreCase(arch_tok, "amd64")) {
            return RemoteTargetArch.LinuxX86_64;
        }
        if (eqlAsciiIgnoreCase(arch_tok, "aarch64") || eqlAsciiIgnoreCase(arch_tok, "arm64")) {
            return RemoteTargetArch.LinuxAarch64;
        }
        return null;
    }

    if (eqlAsciiIgnoreCase(os_tok, "Darwin")) {
        if (eqlAsciiIgnoreCase(arch_tok, "arm64") || eqlAsciiIgnoreCase(arch_tok, "aarch64")) {
            return RemoteTargetArch.MacosArm64;
        }
        if (eqlAsciiIgnoreCase(arch_tok, "x86_64") || eqlAsciiIgnoreCase(arch_tok, "amd64")) {
            return RemoteTargetArch.MacosX64;
        }
        return null;
    }

    return null;
}

/// Strict variant of `parseRemoteArchFromUname` returning `SshDeployError.UnsupportedArch`.
pub fn parseRemoteArchStrict(uname_sm: []const u8): RemoteTargetArch ! SshDeployError {
    if (arch := parseRemoteArchFromUname(uname_sm)) {
        return arch;
    }
    return SshDeployError.UnsupportedArch;
}

/// Parses two-line output from `buildPreflightSshCmd` (`<uname -sm>\n<version|UNINSTALLED>`).
pub fn parsePreflightOutput(output: []const u8): PreflightProbeResult ! SshDeployError {
    let line1_end: usize = 0;
    while (line1_end < output.len && output[line1_end] != '\n') : (line1_end += 1) {}
    const line1 = trimAscii(output[0..line1_end]);
    const arch = parseRemoteArchStrict(line1)?;

    let res = PreflightProbeResult {
        arch: arch,
        has_existing_install: false,
    };

    if (line1_end < output.len) {
        const rest = output[line1_end + 1 ..];
        let line2_end: usize = 0;
        while (line2_end < rest.len && rest[line2_end] != '\n') : (line2_end += 1) {}
        const line2 = trimAscii(rest[0..line2_end]);
        if (line2.len > 0 && !eqlBytes(line2, "UNINSTALLED")) {
            res.installed_version_len = copyFixedBytes(res.installed_version_buf[0..], line2);
            res.has_existing_install = true;
        }
    }
    return res;
}

// ============================================================================
// SemVer Comparison (`isUpgradeNeeded`)
// ============================================================================

struct ParsedSemver {
    major: u64 = 0,
    minor: u64 = 0,
    patch: u64 = 0,
    prerelease: []const u8 = "",
}

fn parseDecimalU64(s: []const u8): u64? {
    if (s.len == 0 || s.len > 20) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (!isAsciiDigit(c)) return null;
        const digit: u64 = (c - '0') as u64;
        const mul = std.math.mul(u64, acc, 10) catch return null;
        acc = std.math.add(u64, mul, digit) catch return null;
    }
    return acc;
}

fn stripLeadingVersionPrefix(s: []const u8): []const u8 {
    const trimmed = trimAscii(s);
    if (trimmed.len >= 2 && (trimmed[0] == 'v' || trimmed[0] == 'V') && isAsciiDigit(trimmed[1])) {
        return trimmed[1..];
    }
    return trimmed;
}

fn parseSemver(raw: []const u8): ParsedSemver? {
    const s = stripLeadingVersionPrefix(raw);
    if (s.len == 0) return null;

    // Strip optional `+build` metadata (ignored for precedence per SemVer 2.0.0).
    let plus_idx: usize = s.len;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '+') {
            plus_idx = i;
            break;
        }
    }
    const without_build = s[0..plus_idx];

    // Split optional `-prerelease`.
    let dash_idx: usize = without_build.len;
    i = 0;
    while (i < without_build.len) : (i += 1) {
        if (without_build[i] == '-') {
            dash_idx = i;
            break;
        }
    }
    const core = without_build[0..dash_idx];
    const prerelease = if (dash_idx < without_build.len) without_build[dash_idx + 1 ..] else "";

    // Split `major.minor[.patch]`.
    let dot1: usize? = null;
    let dot2: usize? = null;
    i = 0;
    while (i < core.len) : (i += 1) {
        if (core[i] == '.') {
            if (dot1 == null) {
                dot1 = i;
            } else if (dot2 == null) {
                dot2 = i;
            } else {
                return null;
            }
        }
    }

    const d1 = dot1 orelse return null;
    const major = parseDecimalU64(core[0..d1]) orelse return null;
    let minor: u64 = 0;
    let patch: u64 = 0;
    if (d2 := dot2) {
        minor = parseDecimalU64(core[d1 + 1 .. d2]) orelse return null;
        patch = parseDecimalU64(core[d2 + 1 ..]) orelse return null;
    } else {
        minor = parseDecimalU64(core[d1 + 1 ..]) orelse return null;
    }

    return ParsedSemver {
        major: major,
        minor: minor,
        patch: patch,
        prerelease: prerelease,
    };
}

fn comparePrerelease(a: []const u8, b: []const u8): i32 {
    if (a.len == 0 && b.len == 0) return 0;
    if (a.len == 0) return 1; // Stable release > prerelease.
    if (b.len == 0) return -1;

    let ia: usize = 0;
    let ib: usize = 0;
    while (ia < a.len && ib < b.len) {
        let ea = ia;
        while (ea < a.len && a[ea] != '.') : (ea += 1) {}
        let eb = ib;
        while (eb < b.len && b[eb] != '.') : (eb += 1) {}

        const seg_a = a[ia..ea];
        const seg_b = b[ib..eb];
        const num_a = parseDecimalU64(seg_a);
        const num_b = parseDecimalU64(seg_b);

        if (na := num_a) {
            if (nb := num_b) {
                if (na < nb) return -1;
                if (na > nb) return 1;
            } else {
                return -1; // Numeric identifiers always have lower precedence than non-numeric.
            }
        } else {
            if (num_b != null) return 1;
            const min_len = if (seg_a.len < seg_b.len) seg_a.len else seg_b.len;
            let k: usize = 0;
            while (k < min_len) : (k += 1) {
                if (seg_a[k] < seg_b[k]) return -1;
                if (seg_a[k] > seg_b[k]) return 1;
            }
            if (seg_a.len < seg_b.len) return -1;
            if (seg_a.len > seg_b.len) return 1;
        }

        ia = if (ea < a.len) ea + 1 else a.len;
        ib = if (eb < b.len) eb + 1 else b.len;
    }

    if (ia < a.len) return 1;
    if (ib < b.len) return -1;
    return 0;
}

/// Returns true iff the remote host needs an install or upgrade to reach `desired_version`.
/// - Empty `desired_version` -> false.
/// - Empty `remote_version` (not installed) -> true.
/// - Valid SemVer pair -> true iff `desired > remote` (including prerelease -> stable promotion).
/// - Non-SemVer tags -> true iff trimmed versions differ.
pub fn isUpgradeNeeded(remote_version: []const u8, desired_version: []const u8): bool {
    const desired_clean = stripLeadingVersionPrefix(desired_version);
    if (desired_clean.len == 0) return false;

    const remote_clean = stripLeadingVersionPrefix(remote_version);
    if (remote_clean.len == 0) return true;
    if (eqlBytes(remote_clean, desired_clean)) return false;

    if (rem := parseSemver(remote_clean)) {
        if (des := parseSemver(desired_clean)) {
            if (des.major != rem.major) return des.major > rem.major;
            if (des.minor != rem.minor) return des.minor > rem.minor;
            if (des.patch != rem.patch) return des.patch > rem.patch;
            return comparePrerelease(des.prerelease, rem.prerelease) > 0;
        }
    }

    return true;
}

// ============================================================================
// Pure Safe Formatting, POSIX Shell Escaping & JSON Escaping
// ============================================================================

fn appendU64Decimal(out: *OwnedBytes, num: u64): void ! SshDeployError {
    if (num == 0) {
        out.appendByte('0') catch return SshDeployError.OutOfMemory;
        return;
    }
    let tmp: [24]u8 = [0; 24];
    let n = num;
    let pos: usize = 0;
    while (n > 0 && pos < tmp.len) {
        tmp[pos] = ('0' + ((n % 10) as u8));
        n = n / 10;
        pos += 1;
    }
    while (pos > 0) {
        pos -= 1;
        out.appendByte(tmp[pos]) catch return SshDeployError.OutOfMemory;
    }
}

fn appendLowercaseAscii(out: *OwnedBytes, text: []const u8): void ! SshDeployError {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        out.appendByte(toAsciiLower(text[i])) catch return SshDeployError.OutOfMemory;
    }
}

/// Appends POSIX single-quoted representation of `text` (`'...'`, escaping embedded `'` as `'\''`).
pub fn appendPosixShellQuoted(out: *OwnedBytes, text: []const u8): void ! SshDeployError {
    out.appendByte('\'') catch return SshDeployError.OutOfMemory;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (c == '\'') {
            out.appendSlice("'\\''") catch return SshDeployError.OutOfMemory;
        } else {
            out.appendByte(c) catch return SshDeployError.OutOfMemory;
        }
    }
    out.appendByte('\'') catch return SshDeployError.OutOfMemory;
}

fn appendJsonEscapedString(out: *OwnedBytes, text: []const u8): void ! SshDeployError {
    const hex_chars = "0123456789abcdef";
    out.appendByte('"') catch return SshDeployError.OutOfMemory;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return SshDeployError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return SshDeployError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice("\\b") catch return SshDeployError.OutOfMemory;
        } else if (c == '\x0c') {
            out.appendSlice("\\f") catch return SshDeployError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return SshDeployError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return SshDeployError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return SshDeployError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = [
                '\\', 'u', '0', '0',
                hex_chars[((c >> 4) & 0x0f) as usize],
                hex_chars[(c & 0x0f) as usize],
            ];
            out.appendSlice(esc[0..]) catch return SshDeployError.OutOfMemory;
        } else {
            out.appendByte(c) catch return SshDeployError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return SshDeployError.OutOfMemory;
}

fn trimTrailingSlashes(dir: []const u8): []const u8 {
    let end = dir.len;
    while (end > 1 && dir[end - 1] == '/') : (end -= 1) {}
    return dir[0..end];
}

/// Builds the remote atomic staging path `<install_dir>/.cap-hostd.new.<version>`.
pub fn formatStagingPath(
    alloc: std.mem.Allocator,
    install_dir: []const u8,
    version: []const u8,
): OwnedBytes ! SshDeployError {
    validatePathField(install_dir, true)?;
    if (version.len == 0 || version[0] == '-') return SshDeployError.InvalidVersion;
    if (hasUnsafeShellChars(version)) return SshDeployError.UnsafeShellChars;
    if (!isSafeVersionString(version)) return SshDeployError.InvalidVersion;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    const clean_dir = trimTrailingSlashes(install_dir);
    out.appendSlice(clean_dir) catch return SshDeployError.OutOfMemory;
    if (!eqlBytes(clean_dir, "/")) {
        out.appendByte('/') catch return SshDeployError.OutOfMemory;
    }
    out.appendSlice(".cap-hostd.new.") catch return SshDeployError.OutOfMemory;
    out.appendSlice(version) catch return SshDeployError.OutOfMemory;
    return out;
}

/// Builds the final remote binary path `<install_dir>/cap-hostd`.
pub fn formatFinalBinaryPath(
    alloc: std.mem.Allocator,
    install_dir: []const u8,
): OwnedBytes ! SshDeployError {
    validatePathField(install_dir, true)?;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    const clean_dir = trimTrailingSlashes(install_dir);
    out.appendSlice(clean_dir) catch return SshDeployError.OutOfMemory;
    if (!eqlBytes(clean_dir, "/")) {
        out.appendByte('/') catch return SshDeployError.OutOfMemory;
    }
    out.appendSlice(HOST_DAEMON_BIN_NAME) catch return SshDeployError.OutOfMemory;
    return out;
}

fn appendUserAtHostQuoted(out: *OwnedBytes, target: SshHostTarget): void ! SshDeployError {
    out.appendByte('\'') catch return SshDeployError.OutOfMemory;
    out.appendSlice(target.user) catch return SshDeployError.OutOfMemory;
    out.appendByte('@') catch return SshDeployError.OutOfMemory;
    out.appendSlice(target.host) catch return SshDeployError.OutOfMemory;
    out.appendByte('\'') catch return SshDeployError.OutOfMemory;
}

fn appendUserAtHostRemotePathQuoted(
    out: *OwnedBytes,
    target: SshHostTarget,
    remote_path: []const u8,
): void ! SshDeployError {
    out.appendByte('\'') catch return SshDeployError.OutOfMemory;
    out.appendSlice(target.user) catch return SshDeployError.OutOfMemory;
    out.appendByte('@') catch return SshDeployError.OutOfMemory;
    out.appendSlice(target.host) catch return SshDeployError.OutOfMemory;
    out.appendByte(':') catch return SshDeployError.OutOfMemory;
    let i: usize = 0;
    while (i < remote_path.len) : (i += 1) {
        if (remote_path[i] == '\'') {
            out.appendSlice("'\\''") catch return SshDeployError.OutOfMemory;
        } else {
            out.appendByte(remote_path[i]) catch return SshDeployError.OutOfMemory;
        }
    }
    out.appendByte('\'') catch return SshDeployError.OutOfMemory;
}

// ============================================================================
// Safe Shell-Escaped SSH Command & Atomic Upgrade Plan Generators
// ============================================================================

/// Builds a non-interactive, option-injection-hardened `ssh` preflight command that probes
/// remote `uname -sm` and any currently installed `cap-hostd version`.
pub fn buildPreflightSshCmd(
    alloc: std.mem.Allocator,
    target: SshHostTarget,
): OwnedBytes ! SshDeployError {
    validateSshHostTarget(target)?;

    let final_path = formatFinalBinaryPath(alloc, target.install_dir)?;
    defer final_path.deinit();

    let remote_probe = OwnedBytes.init(alloc);
    defer remote_probe.deinit();

    remote_probe.appendSlice("uname -sm && (") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*remote_probe, final_path.asSlice())?;
    remote_probe.appendSlice(" version 2>/dev/null || echo UNINSTALLED)") catch return SshDeployError.OutOfMemory;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("ssh -o BatchMode=yes -o ConnectTimeout=") catch return SshDeployError.OutOfMemory;
    appendU64Decimal(*out, DEFAULT_SSH_CONNECT_TIMEOUT_SECS as u64)?;
    out.appendSlice(" -o ServerAliveInterval=15 -o ServerAliveCountMax=3 -T") catch return SshDeployError.OutOfMemory;

    if (target.compression) {
        out.appendSlice(" -C") catch return SshDeployError.OutOfMemory;
    }
    if (target.port != DEFAULT_SSH_PORT) {
        out.appendSlice(" -p ") catch return SshDeployError.OutOfMemory;
        appendU64Decimal(*out, target.port as u64)?;
    }
    if (target.identity_file.len > 0) {
        out.appendSlice(" -i ") catch return SshDeployError.OutOfMemory;
        appendPosixShellQuoted(*out, target.identity_file)?;
    }
    if (target.jump_host.len > 0) {
        out.appendSlice(" -J ") catch return SshDeployError.OutOfMemory;
        appendPosixShellQuoted(*out, target.jump_host)?;
    }

    out.appendSlice(" -- ") catch return SshDeployError.OutOfMemory;
    appendUserAtHostQuoted(*out, target)?;
    out.appendByte(' ') catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, remote_probe.asSlice())?;
    return out;
}

/// Builds a safe, option-injection-hardened `scp` command uploading `spec.local_bin_path`
/// to the remote atomic staging path (typically `<install_dir>/.cap-hostd.new.<version>`).
pub fn buildScpUploadCmd(
    alloc: std.mem.Allocator,
    target: SshHostTarget,
    spec: DeployReleaseSpec,
    staging_path: []const u8,
): OwnedBytes ! SshDeployError {
    validateSshHostTarget(target)?;
    validateDeployReleaseSpec(spec)?;
    validatePathField(staging_path, true)?;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("scp -o BatchMode=yes -o ConnectTimeout=") catch return SshDeployError.OutOfMemory;
    appendU64Decimal(*out, DEFAULT_SSH_CONNECT_TIMEOUT_SECS as u64)?;

    if (target.compression) {
        out.appendSlice(" -C") catch return SshDeployError.OutOfMemory;
    }
    if (target.port != DEFAULT_SSH_PORT) {
        out.appendSlice(" -P ") catch return SshDeployError.OutOfMemory;
        appendU64Decimal(*out, target.port as u64)?;
    }
    if (target.identity_file.len > 0) {
        out.appendSlice(" -i ") catch return SshDeployError.OutOfMemory;
        appendPosixShellQuoted(*out, target.identity_file)?;
    }
    if (target.jump_host.len > 0) {
        out.appendSlice(" -J ") catch return SshDeployError.OutOfMemory;
        appendPosixShellQuoted(*out, target.jump_host)?;
    }

    out.appendSlice(" -- ") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, spec.local_bin_path)?;
    out.appendByte(' ') catch return SshDeployError.OutOfMemory;
    appendUserAtHostRemotePathQuoted(*out, target, staging_path)?;
    return out;
}

/// Generates a POSIX remote verification and atomic binary swap script:
/// 1. Verifies exact SHA-256 (`sha256sum` on Linux, `shasum -a 256` on macOS).
/// 2. Backs up existing binary to `<final_path>.prev`.
/// 3. Sets `chmod 0755` on staging binary and atomically `mv -f <staging> <final>`.
/// 4. Runs `<final> version` and `<final> self-test` with automatic rollback
///    `mv -f <final>.prev <final>` if verification fails.
pub fn buildRemoteVerifyAndSwapScript(
    alloc: std.mem.Allocator,
    spec: DeployReleaseSpec,
    staging_path: []const u8,
    final_path: []const u8,
): OwnedBytes ! SshDeployError {
    validateDeployReleaseSpec(spec)?;
    validatePathField(staging_path, true)?;
    validatePathField(final_path, true)?;

    let prev_path = OwnedBytes.init(alloc);
    defer prev_path.deinit();
    prev_path.appendSlice(final_path) catch return SshDeployError.OutOfMemory;
    prev_path.appendSlice(".prev") catch return SshDeployError.OutOfMemory;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("set -eu\n") catch return SshDeployError.OutOfMemory;
    out.appendSlice("STAGE=") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, staging_path)?;
    out.appendSlice("\nFINAL=") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, final_path)?;
    out.appendSlice("\nPREV=") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, prev_path.asSlice())?;
    out.appendSlice("\nEXPECT_SHA='") catch return SshDeployError.OutOfMemory;
    appendLowercaseAscii(*out, spec.sha256_hex)?;
    out.appendSlice("'\nEXPECT_VER=") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, spec.version)?;
    out.appendSlice("\nRELAY_URL=") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, spec.relay_url)?;
    out.appendSlice("\nHOOK_PORT=") catch return SshDeployError.OutOfMemory;
    appendU64Decimal(*out, spec.hook_port as u64)?;
    out.appendSlice("\n[ -f \"$STAGE\" ] || { echo 'staging binary missing' >&2; exit 10; }\n") catch return SshDeployError.OutOfMemory;

    // Platform-accurate SHA-256 verification (Linux `sha256sum`, macOS `shasum -a 256`).
    if (spec.arch.isMacos()) {
        out.appendSlice("ACTUAL_SHA=$(shasum -a 256 \"$STAGE\" | cut -d' ' -f1 | tr 'A-Z' 'a-z')\n") catch return SshDeployError.OutOfMemory;
    } else {
        out.appendSlice("ACTUAL_SHA=$(sha256sum \"$STAGE\" | cut -d' ' -f1 | tr 'A-Z' 'a-z')\n") catch return SshDeployError.OutOfMemory;
    }

    out.appendSlice(
        "if [ \"$ACTUAL_SHA\" != \"$EXPECT_SHA\" ]; then\n" ++
        "  echo \"sha256 mismatch: expected=$EXPECT_SHA actual=$ACTUAL_SHA\" >&2\n" ++
        "  rm -f -- \"$STAGE\"\n" ++
        "  exit 11\n" ++
        "fi\n" ++
        "chmod 0755 -- \"$STAGE\"\n" ++
        "HAD_PREV=0\n" ++
        "if [ -f \"$FINAL\" ]; then\n" ++
        "  cp -p -- \"$FINAL\" \"$PREV\"\n" ++
        "  HAD_PREV=1\n" ++
        "fi\n" ++
        "mv -f -- \"$STAGE\" \"$FINAL\"\n" ++
        "if ! \"$FINAL\" version >/dev/null 2>&1 || ! \"$FINAL\" self-test --relay-url \"$RELAY_URL\" --hook-port \"$HOOK_PORT\" >/dev/null 2>&1; then\n" ++
        "  echo 'cap-hostd verification failed; rolling back' >&2\n" ++
        "  if [ \"$HAD_PREV\" = \"1\" ] && [ -f \"$PREV\" ]; then\n" ++
        "    mv -f -- \"$PREV\" \"$FINAL\"\n" ++
        "  else\n" ++
        "    rm -f -- \"$FINAL\"\n" ++
        "  fi\n" ++
        "  exit 12\n" ++
        "fi\n" ++
        "echo \"CAP_HOSTD_DEPLOY_OK:$EXPECT_VER\"\n"
    ) catch return SshDeployError.OutOfMemory;

    return out;
}

/// Generates a standalone POSIX rollback script restoring `<final_path>.prev` to `<final_path>`.
pub fn buildRemoteRollbackScript(
    alloc: std.mem.Allocator,
    final_path: []const u8,
): OwnedBytes ! SshDeployError {
    validatePathField(final_path, true)?;

    let prev_path = OwnedBytes.init(alloc);
    defer prev_path.deinit();
    prev_path.appendSlice(final_path) catch return SshDeployError.OutOfMemory;
    prev_path.appendSlice(".prev") catch return SshDeployError.OutOfMemory;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("set -eu\nFINAL=") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, final_path)?;
    out.appendSlice("\nPREV=") catch return SshDeployError.OutOfMemory;
    appendPosixShellQuoted(*out, prev_path.asSlice())?;
    out.appendSlice(
        "\n[ -f \"$PREV\" ] || { echo 'rollback backup missing' >&2; exit 13; }\n" ++
        "chmod 0755 -- \"$PREV\"\n" ++
        "mv -f -- \"$PREV\" \"$FINAL\"\n" ++
        "\"$FINAL\" version >/dev/null 2>&1\n" ++
        "\"$FINAL\" self-test >/dev/null 2>&1\n" ++
        "echo 'CAP_HOSTD_ROLLBACK_OK'\n"
    ) catch return SshDeployError.OutOfMemory;

    return out;
}

// ============================================================================
// RAII Deployment Plan (`SshDeployPlan`) & Plan Builder
// ============================================================================

pub struct SshDeployPlan {
    pub arch: RemoteTargetArch,
    pub hook_port: u16 = DEFAULT_HOOK_PORT,
    pub version: OwnedStr,
    pub sha256_hex: OwnedStr,
    pub staging_path: OwnedStr,
    pub final_path: OwnedStr,
    pub preflight_cmd: OwnedBytes,
    pub upload_cmd: OwnedBytes,
    pub verify_swap_script: OwnedBytes,
    pub rollback_script: OwnedBytes,
    initialized: bool = true,

    ~init() {
        if (_.initialized) {
            _.rollback_script.deinit();
            _.verify_swap_script.deinit();
            _.upload_cmd.deinit();
            _.preflight_cmd.deinit();
            _.final_path.deinit();
            _.staging_path.deinit();
            _.sha256_hex.deinit();
            _.version.deinit();
            _.initialized = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn versionSlice(): []const u8 {
        return _.version.asSlice();
    }

    pub fn sha256Slice(): []const u8 {
        return _.sha256_hex.asSlice();
    }

    pub fn stagingPath(): []const u8 {
        return _.staging_path.asSlice();
    }

    pub fn finalPath(): []const u8 {
        return _.final_path.asSlice();
    }

    pub fn preflightCmd(): []const u8 {
        return _.preflight_cmd.asSlice();
    }

    pub fn uploadCmd(): []const u8 {
        return _.upload_cmd.asSlice();
    }

    pub fn verifySwapScript(): []const u8 {
        return _.verify_swap_script.asSlice();
    }

    pub fn rollbackScript(): []const u8 {
        return _.rollback_script.asSlice();
    }

    /// Serializes the full deployment plan into a valid, escaped JSON document.
    pub fn serializePlanJson(alloc: std.mem.Allocator): OwnedBytes ! SshDeployError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"version\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.version.asSlice())?;
        out.appendSlice(",\"arch\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.arch.asTriple())?;
        out.appendSlice(",\"artifact\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.arch.binaryArtifactName())?;
        out.appendSlice(",\"service_manager\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.arch.serviceManagerName())?;
        out.appendSlice(",\"sha256\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.sha256_hex.asSlice())?;
        out.appendSlice(",\"hook_port\":") catch return SshDeployError.OutOfMemory;
        appendU64Decimal(*out, _.hook_port as u64)?;
        out.appendSlice(",\"staging_path\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.staging_path.asSlice())?;
        out.appendSlice(",\"final_path\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.final_path.asSlice())?;
        out.appendSlice(",\"preflight_cmd\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.preflight_cmd.asSlice())?;
        out.appendSlice(",\"upload_cmd\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.upload_cmd.asSlice())?;
        out.appendSlice(",\"verify_swap_script\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.verify_swap_script.asSlice())?;
        out.appendSlice(",\"rollback_script\":") catch return SshDeployError.OutOfMemory;
        appendJsonEscapedString(*out, _.rollback_script.asSlice())?;
        out.appendByte('}') catch return SshDeployError.OutOfMemory;

        return out;
    }
}

/// Validates target + release spec and builds a complete RAII `SshDeployPlan` bundling
/// `preflight_cmd`, `upload_cmd`, `verify_swap_script`, and `rollback_script`.
pub fn buildDeployPlan(
    alloc: std.mem.Allocator,
    target: SshHostTarget,
    spec: DeployReleaseSpec,
): SshDeployPlan ! SshDeployError {
    validateSshHostTarget(target)?;
    validateDeployReleaseSpec(spec)?;

    let version_owned = OwnedStr.fromSlice(alloc, spec.version) catch return SshDeployError.OutOfMemory;
    errdefer version_owned.deinit();

    let sha_owned = OwnedStr.init(alloc);
    errdefer sha_owned.deinit();
    appendLowercaseAscii(*sha_owned, spec.sha256_hex)?;

    let staging_path = formatStagingPath(alloc, target.install_dir, spec.version)?;
    errdefer staging_path.deinit();

    let final_path = formatFinalBinaryPath(alloc, target.install_dir)?;
    errdefer final_path.deinit();

    let preflight_cmd = buildPreflightSshCmd(alloc, target)?;
    errdefer preflight_cmd.deinit();

    let upload_cmd = buildScpUploadCmd(alloc, target, spec, staging_path.asSlice())?;
    errdefer upload_cmd.deinit();

    let verify_swap_script = buildRemoteVerifyAndSwapScript(
        alloc,
        spec,
        staging_path.asSlice(),
        final_path.asSlice(),
    )?;
    errdefer verify_swap_script.deinit();

    let rollback_script = buildRemoteRollbackScript(alloc, final_path.asSlice())?;
    errdefer rollback_script.deinit();

    return SshDeployPlan {
        arch: spec.arch,
        hook_port: spec.hook_port,
        version: move version_owned,
        sha256_hex: move sha_owned,
        staging_path: move staging_path,
        final_path: move final_path,
        preflight_cmd: move preflight_cmd,
        upload_cmd: move upload_cmd,
        verify_swap_script: move verify_swap_script,
        rollback_script: move rollback_script,
        initialized: true,
    };
}
