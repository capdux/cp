// Origin: _ref/orca/src/main/{shell-environment,environment-doctor}/ (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/host-io/shellEnvDoctor — Pure Safe Strict-RAII CP Login-Shell Environment Resolver,
// Sensitive Key Redaction, Headless PATH Deduplicator, Executable Lookup, and Host Environment Doctor.
// 100% Pure Safe CP (0 FFI, 0 unsafe, 0 var, 0 zig{}, 0 raw allocs, 0 unmanaged containers).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// 1. Constants & Errors
// ============================================================================

pub const MAX_POSIX_PATH_BYTES: usize = 4096;
pub const MAX_ENV_KEY_BYTES: usize = 256;
pub const DEFAULT_SHELL_PROBE_START_MARKER: []const u8 = "__ORCA_LOGIN_SHELL_ENV_START__";
pub const DEFAULT_SHELL_PROBE_END_MARKER: []const u8 = "__ORCA_LOGIN_SHELL_ENV_END__";

pub err ShellEnvDoctorError {
    OutOfMemory,
    InvalidArgument,
    InvalidPath,
    NotFound,
}

// ============================================================================
// 2. Internal Zero-Alloc String, Path & JSON Helpers
// ============================================================================

fn toAsciiUpper(ch: u8): u8 {
    if (ch >= 'a' && ch <= 'z') return ch - 32;
    return ch;
}

fn containsAsciiIgnoreCase(haystack: []const u8, needle_upper: []const u8): bool {
    if (needle_upper.len == 0) return true;
    if (haystack.len < needle_upper.len) return false;
    const limit = haystack.len - needle_upper.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle_upper.len) : (j += 1) {
            if (toAsciiUpper(haystack[i + j]) != needle_upper[j]) {
                matched = false;
                break;
            }
        }
        if (matched) return true;
    }
    return false;
}

fn hasPrefixBytes(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn hasPrefixIgnoreCase(s: []const u8, prefix_lower: []const u8): bool {
    if (s.len < prefix_lower.len) return false;
    let i: usize = 0;
    while (i < prefix_lower.len) : (i += 1) {
        const c = s[i];
        const lower = if (c >= 'A' && c <= 'Z') c + 32 else c;
        if (lower != prefix_lower[i]) return false;
    }
    return true;
}

fn trimTrailingSlashes(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') {
        end -= 1;
    }
    return path[0..end];
}

fn hasNulByte(data: []const u8): bool {
    return std.mem.indexOfScalar(u8, data, 0) != null;
}

fn isAbsolutePosixSegment(seg: []const u8): bool {
    if (seg.len == 0) return false;
    if (seg[0] != '/') return false;
    if (hasNulByte(seg)) return false;
    return true;
}

fn pathSliceContainsSegment(colon_path: []const u8, target: []const u8): bool {
    if (colon_path.len == 0) return false;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= colon_path.len) : (i += 1) {
        if (i == colon_path.len || colon_path[i] == ':') {
            const seg = colon_path[start..i];
            if (std.mem.eql(u8, seg, target)) return true;
            start = i + 1;
        }
    }
    return false;
}

fn appendUniquePathSegment(out: *OwnedStr, raw_seg: []const u8): void ! ShellEnvDoctorError {
    const trimmed = std.mem.trim(u8, raw_seg, " \t\r\n");
    if (!isAbsolutePosixSegment(trimmed)) return;
    const norm = trimTrailingSlashes(trimmed);
    if (norm.len == 0) return;
    if (pathSliceContainsSegment(out.asSlice(), norm)) return;

    if (out.length() > 0) {
        out.appendByte(':') catch return ShellEnvDoctorError.OutOfMemory;
    }
    out.appendSlice(norm) catch return ShellEnvDoctorError.OutOfMemory;
}

fn appendHomeSubpathSegment(out: *OwnedStr, home_norm: []const u8, suffix: []const u8): void ! ShellEnvDoctorError {
    if (home_norm.len == 0) return;
    const sep_len: usize = if (std.mem.eql(u8, home_norm, "/")) 0 else 1;
    const total_len = home_norm.len + sep_len + suffix.len;
    if (total_len >= MAX_POSIX_PATH_BYTES) return;

    let buf: [MAX_POSIX_PATH_BYTES]u8 = undefined;
    @memcpy(buf[0..home_norm.len], home_norm);
    let pos = home_norm.len;
    if (sep_len == 1) {
        buf[pos] = '/';
        pos += 1;
    }
    @memcpy(buf[pos .. pos + suffix.len], suffix);
    pos += suffix.len;

    appendUniquePathSegment(out, buf[0..pos])?;
}

fn appendJsonEscaped(out: *OwnedBytes, text: []const u8): void ! ShellEnvDoctorError {
    const HEX_DIGITS: [16]u8 = [
        '0', '1', '2', '3', '4', '5', '6', '7',
        '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
    ];
    out.appendByte('"') catch return ShellEnvDoctorError.OutOfMemory;
    for (ch of text) {
        switch (ch) {
            '"' => out.appendSlice("\\\"") catch return ShellEnvDoctorError.OutOfMemory,
            '\\' => out.appendSlice("\\\\") catch return ShellEnvDoctorError.OutOfMemory,
            '\n' => out.appendSlice("\\n") catch return ShellEnvDoctorError.OutOfMemory,
            '\r' => out.appendSlice("\\r") catch return ShellEnvDoctorError.OutOfMemory,
            '\t' => out.appendSlice("\\t") catch return ShellEnvDoctorError.OutOfMemory,
            0x08 => out.appendSlice("\\b") catch return ShellEnvDoctorError.OutOfMemory,
            0x0c => out.appendSlice("\\f") catch return ShellEnvDoctorError.OutOfMemory,
            else => {
                if (ch < 0x20) {
                    const hi: usize = (ch >> 4) as usize;
                    const lo: usize = (ch & 0x0f) as usize;
                    let esc: [6]u8 = [ '\\', 'u', '0', '0', HEX_DIGITS[hi], HEX_DIGITS[lo] ];
                    out.appendSlice(esc[0..6]) catch return ShellEnvDoctorError.OutOfMemory;
                } else {
                    out.appendByte(ch) catch return ShellEnvDoctorError.OutOfMemory;
                }
            },
        }
    }
    out.appendByte('"') catch return ShellEnvDoctorError.OutOfMemory;
}

fn accessModeCheck(path: []const u8, mode_linux: u32, mode_c: c_uint): bool {
    if (path.len == 0 || path.len >= MAX_POSIX_PATH_BYTES) return false;
    if (hasNulByte(path)) return false;

    let zbuf: [MAX_POSIX_PATH_BYTES]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const zpath: [:0]const u8 = zbuf[0..path.len :0];

    if (@import("builtin").os.tag == .linux) {
        return std.os.linux.access(zpath.ptr, mode_linux) == 0;
    }
    return std.c.access(zpath.ptr, mode_c) == 0;
}

// ============================================================================
// 3. Login-Shell Environment & PATH Resolver
// ============================================================================

/// RAII environment variable entry holding owned key and value strings.
pub struct EnvEntry {
    pub key: OwnedStr,
    pub val: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator, key: []const u8, val: []const u8): EnvEntry ! ShellEnvDoctorError {
        let k = OwnedStr.fromSlice(alloc, key) catch return ShellEnvDoctorError.OutOfMemory;
        let v = OwnedStr.fromSlice(alloc, val) catch return ShellEnvDoctorError.OutOfMemory;
        return EnvEntry{
            key: move k,
            val: move v,
        };
    }

    pub fn keySlice(): []const u8 {
        return _.key.asSlice();
    }

    pub fn valSlice(): []const u8 {
        return _.val.asSlice();
    }

    pub fn isSensitive(): bool {
        return isSensitiveEnvKey(_.key.asSlice());
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.key.~init();
        _.val.~init();
    }
}

/// Deterministic RAII map of environment variables parsed from login-shell captures.
pub struct EnvMap {
    pub entries: ManagedVec<EnvEntry>,

    pub static fn init(alloc: std.mem.Allocator): EnvMap {
        return EnvMap{
            entries: ManagedVec<EnvEntry>.init(alloc),
        };
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (entry of _.entries.asSlice()) {
            if (std.mem.eql(u8, entry.key.asSlice(), key)) {
                return entry.val.asSlice();
            }
        }
        return null;
    }

    pub fn contains(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn set(*_, key: []const u8, val: []const u8): void ! ShellEnvDoctorError {
        if (key.len == 0 || hasNulByte(key) || std.mem.indexOfScalar(u8, key, '=') != null) {
            return ShellEnvDoctorError.InvalidArgument;
        }

        let items = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].key.asSlice(), key)) {
                items[i].val.clearRetainingCapacity();
                items[i].val.appendSlice(val) catch return ShellEnvDoctorError.OutOfMemory;
                return;
            }
        }

        _.entries.reserve(1) catch return ShellEnvDoctorError.OutOfMemory;
        let entry = EnvEntry.init(_.entries.alloc, key, val)?;
        _.entries.appendAssumeCapacity(move entry);
    }

    pub fn count(): usize {
        return _.entries.length();
    }

    pub fn keyAt(idx: usize): ([]const u8)? {
        const items = _.entries.asSlice();
        if (idx >= items.len) return null;
        return items[idx].key.asSlice();
    }

    pub fn valAt(idx: usize): ([]const u8)? {
        const items = _.entries.asSlice();
        if (idx >= items.len) return null;
        return items[idx].val.asSlice();
    }

    /// Formats the environment table for diagnostics, redacting all sensitive keys.
    pub fn formatRedacted(alloc: std.mem.Allocator): OwnedBytes ! ShellEnvDoctorError {
        let out = OwnedBytes.init(alloc);
        for (entry of _.entries.asSlice()) {
            const k = entry.key.asSlice();
            out.appendSlice(k) catch return ShellEnvDoctorError.OutOfMemory;
            out.appendByte('=') catch return ShellEnvDoctorError.OutOfMemory;
            if (isSensitiveEnvKey(k)) {
                out.appendSlice("<REDACTED>") catch return ShellEnvDoctorError.OutOfMemory;
            } else {
                out.appendSlice(entry.val.asSlice()) catch return ShellEnvDoctorError.OutOfMemory;
            }
            out.appendByte('\n') catch return ShellEnvDoctorError.OutOfMemory;
        }
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let items = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            items[i].~init();
        }
        _.entries.~init();
    }
}

/// Returns `true` when `key` looks like a secret-bearing environment variable so
/// logs and doctor diagnostics never print sensitive credentials.
pub fn isSensitiveEnvKey(key: []const u8): bool {
    if (key.len == 0) return false;
    return containsAsciiIgnoreCase(key, "TOKEN") ||
        containsAsciiIgnoreCase(key, "SECRET") ||
        containsAsciiIgnoreCase(key, "PASSWORD") ||
        containsAsciiIgnoreCase(key, "API_KEY") ||
        containsAsciiIgnoreCase(key, "PRIVATE_KEY") ||
        containsAsciiIgnoreCase(key, "CREDENTIAL") ||
        containsAsciiIgnoreCase(key, "AUTH");
}

/// Reads an environment variable from the current process via `std.c.getenv`.
pub fn getProcessEnv(key: []const u8): ([]const u8)? {
    if (key.len == 0 || key.len >= MAX_ENV_KEY_BYTES || hasNulByte(key)) return null;
    let zbuf: [MAX_ENV_KEY_BYTES]u8 = undefined;
    @memcpy(zbuf[0..key.len], key);
    zbuf[key.len] = 0;
    const zkey: [:0]const u8 = zbuf[0..key.len :0];
    if (raw := std.c.getenv(zkey.ptr)) {
        return std.mem.span(raw);
    }
    return null;
}

/// Parses NUL-delimited `env -0` output (`KEY=VALUE\0...`), automatically unwrapping
/// optional Orca login-shell start/end markers if present. Preserves multi-line values
/// and ignores empty or malformed entries without `=`.
pub fn parseNullDelimitedEnv(alloc: std.mem.Allocator, raw: []const u8): EnvMap ! ShellEnvDoctorError {
    let map = EnvMap.init(alloc);
    if (raw.len == 0) return map;

    let body = raw;
    const start_marker = "\x00__ORCA_LOGIN_SHELL_ENV_START__\x00";
    const end_marker = "\x00__ORCA_LOGIN_SHELL_ENV_END__\x00";
    if (start_pos := std.mem.indexOf(u8, raw, start_marker)) {
        const after_start = start_pos + start_marker.len;
        if (end_rel := std.mem.indexOf(u8, raw[after_start..], end_marker)) {
            body = raw[after_start .. after_start + end_rel];
        }
    }

    let pos: usize = 0;
    while (pos < body.len) {
        let end = pos;
        while (end < body.len && body[end] != 0) : (end += 1) {}
        const record = body[pos..end];
        if (record.len > 0) {
            if (eq_idx := std.mem.indexOfScalar(u8, record, '=')) {
                if (eq_idx > 0) {
                    const key = record[0..eq_idx];
                    const val = record[eq_idx + 1 ..];
                    map.set(key, val)?;
                }
            }
        }
        pos = end + 1;
    }
    return map;
}

/// Builds a clean, deduplicated POSIX `PATH` for headless daemon / GUI launches by
/// merging `base_path` with standard user toolchain and system binary directories in order.
/// Rejects empty and relative (`.`, `./...`) segments and deduplicates repeated entries.
pub fn buildAugmentedHeadlessPath(
    alloc: std.mem.Allocator,
    base_path: []const u8,
    home_dir: []const u8,
): OwnedStr ! ShellEnvDoctorError {
    let out = OwnedStr.init(alloc);

    if (base_path.len > 0) {
        let start: usize = 0;
        let i: usize = 0;
        while (i <= base_path.len) : (i += 1) {
            if (i == base_path.len || base_path[i] == ':') {
                appendUniquePathSegment(*out, base_path[start..i])?;
                start = i + 1;
            }
        }
    }

    const trimmed_home = std.mem.trim(u8, home_dir, " \t\r\n");
    if (isAbsolutePosixSegment(trimmed_home)) {
        const home_norm = trimTrailingSlashes(trimmed_home);
        const USER_SUBPATHS: [6][]const u8 = [
            ".cap/bin",
            ".local/bin",
            ".local/share/zvm/bin",
            ".cargo/bin",
            ".bun/bin",
            ".opencode/bin",
        ];
        for (sub of USER_SUBPATHS) {
            appendHomeSubpathSegment(*out, home_norm, sub)?;
        }
    }

    const SYSTEM_DIRS: [4][]const u8 = [
        "/opt/homebrew/bin",
        "/usr/local/bin",
        "/usr/bin",
        "/bin",
    ];
    for (dir of SYSTEM_DIRS) {
        appendUniquePathSegment(*out, dir)?;
    }

    return out;
}

/// Returns `true` if `path` exists according to POSIX `access(path, F_OK) == 0`.
pub fn pathExists(path: []const u8): bool {
    return accessModeCheck(path, std.os.linux.F_OK, std.c.F_OK);
}

/// Returns `true` if `path` is readable and writable (`access(path, R_OK | W_OK) == 0`).
pub fn isPathReadWritable(path: []const u8): bool {
    return accessModeCheck(
        path,
        std.os.linux.R_OK | std.os.linux.W_OK,
        std.c.R_OK | std.c.W_OK,
    );
}

/// Returns `true` if `path` is an executable non-directory file (`access(path, X_OK) == 0`).
pub fn isExecutableFile(path: []const u8): bool {
    if (path.len == 0 || path.len >= MAX_POSIX_PATH_BYTES) return false;
    if (hasNulByte(path)) return false;

    let zbuf: [MAX_POSIX_PATH_BYTES]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const zpath: [:0]const u8 = zbuf[0..path.len :0];

    if (@import("builtin").os.tag == .linux) {
        if (std.os.linux.access(zpath.ptr, std.os.linux.X_OK) != 0) return false;
        let stx: std.os.linux.Statx = std.mem.zeroes(std.os.linux.Statx);
        const rc = std.os.linux.statx(
            std.os.linux.AT.FDCWD,
            zpath.ptr,
            0,
            .{ .TYPE = true },
            *stx,
        );
        if (rc == 0) {
            const ftype = stx.mode & std.os.linux.S.IFMT;
            if (ftype == std.os.linux.S.IFDIR) return false;
        }
        return true;
    }
    return std.c.access(zpath.ptr, std.c.X_OK) == 0;
}

/// Searches colon-separated `path_env` for `bin_name` (or validates an explicit path
/// containing `/`), returning the first executable match as an owned RAII string.
pub fn resolveExecutableInPath(
    alloc: std.mem.Allocator,
    bin_name: []const u8,
    path_env: []const u8,
): OwnedStr? {
    if (bin_name.len == 0 || bin_name.len >= MAX_POSIX_PATH_BYTES || hasNulByte(bin_name)) {
        return null;
    }

    if (std.mem.indexOfScalar(u8, bin_name, '/') != null) {
        if (isExecutableFile(bin_name)) {
            return OwnedStr.fromSlice(alloc, bin_name) catch null;
        }
        return null;
    }

    if (path_env.len == 0) return null;

    let candidate_buf: [MAX_POSIX_PATH_BYTES]u8 = undefined;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path_env.len) : (i += 1) {
        if (i == path_env.len || path_env[i] == ':') {
            const raw_dir = std.mem.trim(u8, path_env[start..i], " \t\r\n");
            start = i + 1;
            if (!isAbsolutePosixSegment(raw_dir)) continue;

            const dir = trimTrailingSlashes(raw_dir);
            const sep_len: usize = if (std.mem.eql(u8, dir, "/")) 0 else 1;
            const total_len = dir.len + sep_len + bin_name.len;
            if (total_len >= MAX_POSIX_PATH_BYTES) continue;

            @memcpy(candidate_buf[0..dir.len], dir);
            let pos = dir.len;
            if (sep_len == 1) {
                candidate_buf[pos] = '/';
                pos += 1;
            }
            @memcpy(candidate_buf[pos .. pos + bin_name.len], bin_name);
            pos += bin_name.len;

            const candidate = candidate_buf[0..pos];
            if (isExecutableFile(candidate)) {
                return OwnedStr.fromSlice(alloc, candidate) catch null;
            }
        }
    }

    return null;
}

// ============================================================================
// 4. Environment Doctor (Status, CheckItem, Report, Runner)
// ============================================================================

pub enum DoctorCheckStatus: u8 {
    Pass = 0,
    Warn = 1,
    Fail = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            DoctorCheckStatus.Pass => "pass",
            DoctorCheckStatus.Warn => "warn",
            DoctorCheckStatus.Fail => "fail",
        };
    }

    pub fn asBadge(): []const u8 {
        return switch (_) {
            DoctorCheckStatus.Pass => "PASS",
            DoctorCheckStatus.Warn => "WARN",
            DoctorCheckStatus.Fail => "FAIL",
        };
    }
}

/// Single diagnostic check item emitted by `EnvironmentDoctor`.
pub struct DoctorCheckItem {
    pub name: OwnedStr,
    pub status: DoctorCheckStatus,
    pub detail: OwnedStr,
    pub hint: OwnedStr,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        status: DoctorCheckStatus,
        detail: []const u8,
        hint: []const u8,
    ): DoctorCheckItem ! ShellEnvDoctorError {
        let n = OwnedStr.fromSlice(alloc, name) catch return ShellEnvDoctorError.OutOfMemory;
        let d = OwnedStr.fromSlice(alloc, detail) catch return ShellEnvDoctorError.OutOfMemory;
        let h = OwnedStr.fromSlice(alloc, hint) catch return ShellEnvDoctorError.OutOfMemory;
        return DoctorCheckItem{
            name: move n,
            status: status,
            detail: move d,
            hint: move h,
        };
    }

    pub fn nameSlice(): []const u8 {
        return _.name.asSlice();
    }

    pub fn detailSlice(): []const u8 {
        return _.detail.asSlice();
    }

    pub fn hintSlice(): []const u8 {
        return _.hint.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.name.~init();
        _.detail.~init();
        _.hint.~init();
    }
}

/// Aggregated RAII doctor report with summary counts and JSON / human formatters.
pub struct DoctorReport {
    pub items: ManagedVec<DoctorCheckItem>,
    pub pass_count: usize = 0,
    pub warn_count: usize = 0,
    pub fail_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): DoctorReport {
        return DoctorReport{
            items: ManagedVec<DoctorCheckItem>.init(alloc),
            pass_count: 0,
            warn_count: 0,
            fail_count: 0,
        };
    }

    pub fn addCheck(
        *_,
        name: []const u8,
        status: DoctorCheckStatus,
        detail: []const u8,
        hint: []const u8,
    ): void ! ShellEnvDoctorError {
        _.items.reserve(1) catch return ShellEnvDoctorError.OutOfMemory;
        let item = DoctorCheckItem.init(_.items.alloc, name, status, detail, hint)?;
        _.items.appendAssumeCapacity(move item);
        switch (status) {
            DoctorCheckStatus.Pass => _.pass_count += 1,
            DoctorCheckStatus.Warn => _.warn_count += 1,
            DoctorCheckStatus.Fail => _.fail_count += 1,
        }
    }

    pub fn count(): usize {
        return _.items.length();
    }

    pub fn isHealthy(): bool {
        return _.fail_count == 0;
    }

    pub fn formatJson(alloc: std.mem.Allocator): OwnedBytes ! ShellEnvDoctorError {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("{\"healthy\":") catch return ShellEnvDoctorError.OutOfMemory;
        out.appendSlice(if (_.isHealthy()) "true" else "false") catch return ShellEnvDoctorError.OutOfMemory;
        out.appendFmt(
            ",\"summary\":{{\"pass\":{d},\"warn\":{d},\"fail\":{d},\"total\":{d}}},\"checks\":[",
            .{ _.pass_count, _.warn_count, _.fail_count, _.items.length() },
        ) catch return ShellEnvDoctorError.OutOfMemory;

        const slice = _.items.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (i > 0) {
                out.appendByte(',') catch return ShellEnvDoctorError.OutOfMemory;
            }
            out.appendSlice("{\"name\":") catch return ShellEnvDoctorError.OutOfMemory;
            appendJsonEscaped(*out, slice[i].name.asSlice())?;
            out.appendSlice(",\"status\":") catch return ShellEnvDoctorError.OutOfMemory;
            appendJsonEscaped(*out, slice[i].status.asStr())?;
            out.appendSlice(",\"detail\":") catch return ShellEnvDoctorError.OutOfMemory;
            appendJsonEscaped(*out, slice[i].detail.asSlice())?;
            out.appendSlice(",\"hint\":") catch return ShellEnvDoctorError.OutOfMemory;
            appendJsonEscaped(*out, slice[i].hint.asSlice())?;
            out.appendByte('}') catch return ShellEnvDoctorError.OutOfMemory;
        }

        out.appendSlice("]}") catch return ShellEnvDoctorError.OutOfMemory;
        return out;
    }

    pub fn formatHuman(alloc: std.mem.Allocator): OwnedBytes ! ShellEnvDoctorError {
        let out = OwnedBytes.init(alloc);
        const health_label = if (_.isHealthy()) "HEALTHY" else "UNHEALTHY";
        out.appendFmt(
            "Host Environment Doctor: {s} (pass={d}, warn={d}, fail={d})\n",
            .{ health_label, _.pass_count, _.warn_count, _.fail_count },
        ) catch return ShellEnvDoctorError.OutOfMemory;

        for (item of _.items.asSlice()) {
            out.appendFmt(
                "[{s}] {s}: {s}\n",
                .{ item.status.asBadge(), item.name.asSlice(), item.detail.asSlice() },
            ) catch return ShellEnvDoctorError.OutOfMemory;
            if (item.hint.length() > 0) {
                out.appendFmt("  hint: {s}\n", .{ item.hint.asSlice() }) catch return ShellEnvDoctorError.OutOfMemory;
            }
        }
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let slice = _.items.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            slice[i].~init();
        }
        _.items.~init();
        _.pass_count = 0;
        _.warn_count = 0;
        _.fail_count = 0;
    }
}

/// Validates that `relay_url` uses an explicit `http://` or `https://` scheme with a
/// non-empty authority host and contains no whitespace or control characters.
pub fn isValidRelayUrl(relay_url: []const u8): bool {
    if (relay_url.len == 0) return false;
    let rest: []const u8 = "";
    if (hasPrefixIgnoreCase(relay_url, "https://")) {
        rest = relay_url[8..];
    } else if (hasPrefixIgnoreCase(relay_url, "http://")) {
        rest = relay_url[7..];
    } else {
        return false;
    }

    if (rest.len == 0) return false;
    for (ch of relay_url) {
        if (ch <= 0x20 || ch == 0x7f) return false;
    }

    // Extract authority before path/query/fragment.
    let auth_end = rest.len;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        const c = rest[i];
        if (c == '/' || c == '?' || c == '#') {
            auth_end = i;
            break;
        }
    }
    const authority = rest[0..auth_end];
    if (authority.len == 0) return false;

    // Strip optional userinfo@ to inspect host portion.
    let host_port = authority;
    if (at_pos := std.mem.lastIndexOfScalar(u8, authority, '@')) {
        host_port = authority[at_pos + 1 ..];
    }
    if (host_port.len == 0) return false;
    if (host_port[0] == ':' || host_port[0] == '.') return false;
    return true;
}

fn isLoopbackRelayUrl(relay_url: []const u8): bool {
    let rest: []const u8 = "";
    if (hasPrefixIgnoreCase(relay_url, "https://")) {
        rest = relay_url[8..];
    } else if (hasPrefixIgnoreCase(relay_url, "http://")) {
        rest = relay_url[7..];
    } else {
        return false;
    }

    let auth_end = rest.len;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        if (rest[i] == '/' || rest[i] == '?' || rest[i] == '#') {
            auth_end = i;
            break;
        }
    }
    let host_port = rest[0..auth_end];
    if (at_pos := std.mem.lastIndexOfScalar(u8, host_port, '@')) {
        host_port = host_port[at_pos + 1 ..];
    }

    if (hasPrefixIgnoreCase(host_port, "localhost")) {
        return host_port.len == 9 || host_port[9] == ':';
    }
    if (hasPrefixBytes(host_port, "127.0.0.1")) {
        return host_port.len == 9 || host_port[9] == ':';
    }
    if (hasPrefixBytes(host_port, "[::1]")) {
        return host_port.len == 5 || host_port[5] == ':';
    }
    return false;
}

/// Extracts `scheme://host[:port]` while stripping credentials and query strings so
/// secrets in a relay URL are never echoed into doctor reports.
fn sanitizeRelayUrlForDisplay(alloc: std.mem.Allocator, relay_url: []const u8): OwnedStr ! ShellEnvDoctorError {
    let out = OwnedStr.init(alloc);
    const scheme_len: usize = if (hasPrefixIgnoreCase(relay_url, "https://")) 8 else if (hasPrefixIgnoreCase(relay_url, "http://")) 7 else 0;
    if (scheme_len == 0) return out;

    const rest = relay_url[scheme_len..];
    let auth_end = rest.len;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        if (rest[i] == '/' || rest[i] == '?' || rest[i] == '#') {
            auth_end = i;
            break;
        }
    }
    let host_port = rest[0..auth_end];
    if (at_pos := std.mem.lastIndexOfScalar(u8, host_port, '@')) {
        host_port = host_port[at_pos + 1 ..];
    }

    out.appendSlice(relay_url[0..scheme_len]) catch return ShellEnvDoctorError.OutOfMemory;
    out.appendSlice(host_port) catch return ShellEnvDoctorError.OutOfMemory;
    return out;
}

fn countPathSegments(colon_path: []const u8): usize {
    if (colon_path.len == 0) return 0;
    let total: usize = 1;
    for (ch of colon_path) {
        if (ch == ':') total += 1;
    }
    return total;
}

fn checkCliTool(
    alloc: std.mem.Allocator,
    report: *DoctorReport,
    check_name: []const u8,
    bin_name: []const u8,
    path_env: []const u8,
    missing_status: DoctorCheckStatus,
    missing_hint: []const u8,
): bool ! ShellEnvDoctorError {
    const resolved_opt: OwnedStr? = resolveExecutableInPath(alloc, bin_name, path_env);
    if (resolved := resolved_opt) {
        let detail = OwnedStr.init(alloc);
        detail.appendFmt("{s} found at {s}", .{ bin_name, resolved.asSlice() }) catch return ShellEnvDoctorError.OutOfMemory;
        report.addCheck(check_name, DoctorCheckStatus.Pass, detail.asSlice(), "")?;
        return true;
    }
    let detail = OwnedStr.init(alloc);
    detail.appendFmt("{s} not found on augmented PATH", .{ bin_name }) catch return ShellEnvDoctorError.OutOfMemory;
    report.addCheck(check_name, missing_status, detail.asSlice(), missing_hint)?;
    return false;
}

/// Configurable RAII Host Environment Doctor runner.
pub struct EnvironmentDoctor {
    pub relay_url: OwnedStr,
    pub home_dir: OwnedStr,
    pub base_path: OwnedStr,

    pub static fn init(
        alloc: std.mem.Allocator,
        relay_url: []const u8,
        home_dir: []const u8,
        base_path: []const u8,
    ): EnvironmentDoctor ! ShellEnvDoctorError {
        let r = OwnedStr.fromSlice(alloc, relay_url) catch return ShellEnvDoctorError.OutOfMemory;
        let h = OwnedStr.fromSlice(alloc, home_dir) catch return ShellEnvDoctorError.OutOfMemory;
        let p = OwnedStr.fromSlice(alloc, base_path) catch return ShellEnvDoctorError.OutOfMemory;
        return EnvironmentDoctor{
            relay_url: move r,
            home_dir: move h,
            base_path: move p,
        };
    }

    pub static fn fromProcessEnv(alloc: std.mem.Allocator, relay_url: []const u8): EnvironmentDoctor ! ShellEnvDoctorError {
        const home = getProcessEnv("HOME") ?? "";
        const path = getProcessEnv("PATH") ?? "";
        return EnvironmentDoctor.init(alloc, relay_url, home, path);
    }

    pub fn diagnose(alloc: std.mem.Allocator): DoctorReport ! ShellEnvDoctorError {
        return runHostdEnvironmentDoctor(
            alloc,
            _.relay_url.asSlice(),
            _.home_dir.asSlice(),
            _.base_path.asSlice(),
        );
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.relay_url.~init();
        _.home_dir.~init();
        _.base_path.~init();
    }
}

/// Runs the full hostd preflight environment doctor:
/// 1. Builds and validates the deduplicated augmented headless PATH.
/// 2. Detects core CLIs (`git`, `cap`) as required, compiler CLIs (`cpc`, `zig`) as toolchain,
///    and optional AI coding CLIs (`claude`, `agy`, `opencode`, `codex`).
/// 3. Checks `/dev/ptmx` availability for PTY session allocation.
/// 4. Validates `relay_url` scheme (`http://`/`https://`) and emits actionable remediation hints.
pub fn runHostdEnvironmentDoctor(
    alloc: std.mem.Allocator,
    relay_url: []const u8,
    home_dir: []const u8,
    base_path: []const u8,
): DoctorReport ! ShellEnvDoctorError {
    let report = DoctorReport.init(alloc);

    // 1. Augmented PATH check
    const aug_path = buildAugmentedHeadlessPath(alloc, base_path, home_dir)?;
    const seg_count = countPathSegments(aug_path.asSlice());
    if (seg_count > 0) {
        let detail = OwnedStr.init(alloc);
        detail.appendFmt(
            "Augmented headless PATH resolved with {d} unique absolute directories",
            .{ seg_count },
        ) catch return ShellEnvDoctorError.OutOfMemory;
        report.addCheck("env.path", DoctorCheckStatus.Pass, detail.asSlice(), "")?;
    } else {
        report.addCheck(
            "env.path",
            DoctorCheckStatus.Fail,
            "Augmented PATH is empty",
            "Ensure PATH or HOME is configured with standard binary directories (/usr/local/bin:/usr/bin:/bin).",
        )?;
    }

    // 2. Core required CLIs (`git`, `cap`)
    * = checkCliTool(
        alloc,
        *report,
        "tool.git",
        "git",
        aug_path.asSlice(),
        DoctorCheckStatus.Fail,
        "Install git (e.g. apt install git / brew install git) and ensure it is on PATH.",
    )?;
    * = checkCliTool(
        alloc,
        *report,
        "tool.cap",
        "cap",
        aug_path.asSlice(),
        DoctorCheckStatus.Fail,
        "Install the Cap toolchain and add ~/.cap/bin to PATH.",
    )?;

    // 3. Toolchain compiler CLIs (`cpc`, `zig`)
    * = checkCliTool(
        alloc,
        *report,
        "tool.cpc",
        "cpc",
        aug_path.asSlice(),
        DoctorCheckStatus.Warn,
        "Install cpc via sync_cpc.sh or add ~/.cap/bin to PATH if building CP sources on this host.",
    )?;
    * = checkCliTool(
        alloc,
        *report,
        "tool.zig",
        "zig",
        aug_path.asSlice(),
        DoctorCheckStatus.Warn,
        "Install Zig (e.g. via zvm in ~/.local/share/zvm/bin) if compiling CP targets on this host.",
    )?;

    // 4. Optional AI coding CLIs (`claude`, `agy`, `opencode`, `codex`)
    let ai_cli_found: usize = 0;
    if (checkCliTool(
        alloc,
        *report,
        "agent.claude",
        "claude",
        aug_path.asSlice(),
        DoctorCheckStatus.Warn,
        "Optional AI CLI: install Claude Code CLI if this host runs Claude sessions.",
    )?) {
        ai_cli_found += 1;
    }
    if (checkCliTool(
        alloc,
        *report,
        "agent.agy",
        "agy",
        aug_path.asSlice(),
        DoctorCheckStatus.Warn,
        "Optional AI CLI: install agy CLI if this host runs Antigravity sessions.",
    )?) {
        ai_cli_found += 1;
    }
    if (checkCliTool(
        alloc,
        *report,
        "agent.opencode",
        "opencode",
        aug_path.asSlice(),
        DoctorCheckStatus.Warn,
        "Optional AI CLI: install OpenCode (~/.opencode/bin) if this host runs OpenCode sessions.",
    )?) {
        ai_cli_found += 1;
    }
    if (checkCliTool(
        alloc,
        *report,
        "agent.codex",
        "codex",
        aug_path.asSlice(),
        DoctorCheckStatus.Warn,
        "Optional AI CLI: install Codex CLI if this host runs Codex sessions.",
    )?) {
        ai_cli_found += 1;
    }

    if (ai_cli_found > 0) {
        let detail = OwnedStr.init(alloc);
        detail.appendFmt("Detected {d} optional AI coding CLI(s) on PATH", .{ ai_cli_found }) catch return ShellEnvDoctorError.OutOfMemory;
        report.addCheck("agent.cli", DoctorCheckStatus.Pass, detail.asSlice(), "")?;
    } else {
        report.addCheck(
            "agent.cli",
            DoctorCheckStatus.Warn,
            "No optional AI coding CLI (claude/agy/opencode/codex) detected on PATH",
            "Install at least one coding-agent CLI (claude, agy, opencode, or codex) to run agent sessions.",
        )?;
    }

    // 5. POSIX PTY multiplexer check (`/dev/ptmx`)
    if (isPathReadWritable("/dev/ptmx")) {
        report.addCheck(
            "pty.ptmx",
            DoctorCheckStatus.Pass,
            "/dev/ptmx is present and read/write accessible",
            "",
        )?;
    } else if (pathExists("/dev/ptmx")) {
        report.addCheck(
            "pty.ptmx",
            DoctorCheckStatus.Warn,
            "/dev/ptmx exists but is not read/write accessible for current user",
            "Check /dev/ptmx permissions (expected 0666) or container devpts mount options.",
        )?;
    } else {
        report.addCheck(
            "pty.ptmx",
            DoctorCheckStatus.Fail,
            "/dev/ptmx is unavailable on this host",
            "Mount devpts and expose /dev/ptmx to enable interactive PTY terminal sessions.",
        )?;
    }

    // 6. Relay URL scheme validation
    if (relay_url.len == 0) {
        report.addCheck(
            "relay.url",
            DoctorCheckStatus.Warn,
            "No relay URL configured (local-only hostd mode)",
            "Provide an https:// relay URL to enable remote hostd sessions.",
        )?;
    } else if (!isValidRelayUrl(relay_url)) {
        report.addCheck(
            "relay.url",
            DoctorCheckStatus.Fail,
            "Relay URL is invalid (expected http:// or https:// with a valid host)",
            "Set relay_url to a valid https:// (or local http://) endpoint without whitespace.",
        )?;
    } else {
        const display_url = sanitizeRelayUrlForDisplay(alloc, relay_url)?;
        if (hasPrefixIgnoreCase(relay_url, "https://")) {
            let detail = OwnedStr.init(alloc);
            detail.appendFmt("Relay URL validated ({s})", .{ display_url.asSlice() }) catch return ShellEnvDoctorError.OutOfMemory;
            report.addCheck("relay.url", DoctorCheckStatus.Pass, detail.asSlice(), "")?;
        } else if (isLoopbackRelayUrl(relay_url)) {
            let detail = OwnedStr.init(alloc);
            detail.appendFmt("Loopback HTTP relay URL validated ({s})", .{ display_url.asSlice() }) catch return ShellEnvDoctorError.OutOfMemory;
            report.addCheck("relay.url", DoctorCheckStatus.Pass, detail.asSlice(), "")?;
        } else {
            let detail = OwnedStr.init(alloc);
            detail.appendFmt(
                "Relay URL uses unencrypted http:// on non-loopback host ({s})",
                .{ display_url.asSlice() },
            ) catch return ShellEnvDoctorError.OutOfMemory;
            report.addCheck(
                "relay.url",
                DoctorCheckStatus.Warn,
                detail.asSlice(),
                "Switch relay_url to https:// for encrypted production transport.",
            )?;
        }
    }

    return report;
}
