// Origin: Promoted from /data/dev/capflow/src/reach/reachEngine.cp (MIT, Agent-Reach pure CP Strict-RAII)
// @agent/reach — SSRF-Safe Multi-Channel Public Web & API Intelligence Engine.
// Pure Safe CP (Strict-RAII compliant: zero raw alloc/dupe/free, zero var, zero zig{}, zero anyopaque).
// Supports 4 live public channels (github, v2ex, hackernews, web), 15-channel catalog telemetry,
// 24h bounded shared cache, per-domain polite pacing, CAP_REACH_PROXY_URL/CAPFLOW_PROXY_URL proxy support,
// and POSIX pipe+fork+execv(/usr/bin/curl)+waitpid zero-shell fetching.

const std = @import("std");
import { OwnedStr, OwnedBytes, ManagedVec } from "cap:col/raiiContainers";
import { sha256Raw } from "cap:crypto/hash";

pub const CACHE_TTL_SEC: i64 = 86400;
pub const MAX_CACHE_ENTRIES: usize = 64;
pub const MAX_FETCH_BYTES: usize = 262144;
const MAX_URL_LEN: usize = 1024;
const MAX_DOMAIN_SLOTS: usize = 16;

pub err ReachError {
    OutOfMemory,
    BlockedUrl,
    FetchFailed,
    SpawnFailed,
    InvalidTarget,
}

@c struct Timespec {
    tv_sec: i64,
    tv_nsec: i64,
}

@c extern fn pipe(fds: *[2]i32): i32;
@c extern fn fork(): i32;
@c extern fn dup2(oldfd: i32, newfd: i32): i32;
@c extern fn close(fd: i32): i32;
@c extern fn open(path: cstr, flags: i32, mode: u32): i32;
@c extern fn waitpid(pid: i32, status: *i32, options: i32): i32;
@c extern fn execv(path: cstr, argv: [*](cstr?)): i32;
@c extern fn _exit(status: i32): noreturn;
@c extern fn clock_gettime(clk_id: i32, tp: *Timespec): i32;
@c extern fn getenv(name: cstr): (cstr)?;

/// Computes lowercase hex SHA-256 digest of `data` using `cap:crypto/hash`.
pub fn sha256Hex(alloc: std.mem.Allocator, data: string): OwnedBytes! {
    let raw: [32]u8 = [0; 32];
    sha256Raw(*raw, data);
    const hex = "0123456789abcdef";
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.reserve(64) catch return ReachError.OutOfMemory;
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        const b = raw[i];
        out.appendByte(hex[(b >> 4) & 0x0F]) catch return ReachError.OutOfMemory;
        out.appendByte(hex[b & 0x0F]) catch return ReachError.OutOfMemory;
    }
    return out;
}

fn copyValidatedProxyUrl(s: string, buf: *[512]u8): usize {
    if (s.len == 0 || s.len >= 510) return 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] <= 0x20 || s[i] == 0x7F) return 0;
    }
    @memcpy(buf[0..s.len], s);
    buf[s.len] = 0;
    return s.len;
}

/// Reads an optional proxy URL from `CAP_REACH_PROXY_URL` (preferred) or `CAPFLOW_PROXY_URL`.
/// Rejects whitespace and control characters; writes a NUL-terminated string into `buf`.
pub fn readProxyEnv(buf: *[512]u8): usize {
    if (raw := unsafe { getenv("CAP_REACH_PROXY_URL") }) {
        const n = copyValidatedProxyUrl(std.mem.span(raw), buf);
        if (n > 0) return n;
    }
    if (raw2 := unsafe { getenv("CAPFLOW_PROXY_URL") }) {
        return copyValidatedProxyUrl(std.mem.span(raw2), buf);
    }
    return 0;
}

pub fn isProxyConfigured(): bool {
    let tmp: [512]u8 = [0; 512];
    return readProxyEnv(&tmp) > 0;
}

const O_WRONLY: i32 = 1;
const CLOCK_MONOTONIC: i32 = 1;

fn monotonicMs(): i64 {
    let ts = Timespec{ tv_sec: 0, tv_nsec: 0 };
    if (unsafe { clock_gettime(CLOCK_MONOTONIC, &ts) } == 0) {
        return ts.tv_sec * 1000 + @divTrunc(ts.tv_nsec, 1000000);
    }
    return 0;
}

// ============================================================================
// String & ASCII Utilities
// ============================================================================

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn trimSpaces(s: string): string {
    let start: usize = 0;
    while (start < s.len && isSpace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn startsWith(s: string, prefix: string): bool {
    if (s.len < prefix.len) return false;
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn startsWithIgnoreCase(s: string, prefix: string): bool {
    if (s.len < prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (toLowerAscii(s[i]) != toLowerAscii(prefix[i])) return false;
    }
    return true;
}

fn endsWith(s: string, suffix: string): bool {
    if (s.len < suffix.len) return false;
    return std.mem.eql(u8, s[s.len - suffix.len ..], suffix);
}

fn containsIgnoreCase(haystack: string, needle: string): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        let matched = true;
        let j: usize = 0;
        while (j < needle.len) : (j += 1) {
            if (toLowerAscii(haystack[i + j]) != toLowerAscii(needle[j])) {
                matched = false;
                break;
            }
        }
        if (matched) return true;
    }
    return false;
}

fn indexOfChar(s: string, ch: u8, start_idx: usize): usize? {
    let i = start_idx;
    while (i < s.len) : (i += 1) {
        if (s[i] == ch) return i;
    }
    return null;
}

fn isSafeSlugChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '.';
}

fn isAllDigits(s: string): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

fn parseUint(s: string): u64? {
    if (s.len == 0) return null;
    let v: u64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') return null;
        v = v * 10 + ((s[i] - '0') as u64);
    }
    return v;
}

// ============================================================================
// SSRF & URL Security Guardrails (MANDATORY)
// ============================================================================

/// Strictly validates that `url` is a safe public HTTPS URL.
/// Rejects http://, file://, localhost, private/loopback/link-local/unspecified IP ranges,
/// IPv6 literals, whitespace/control chars, and `@` userinfo.
pub fn isSafePublicHttpsUrl(url: string): bool {
    if (url.len <= 8 || url.len > MAX_URL_LEN) return false;
    if (!startsWith(url, "https://")) return false;

    // Reject any whitespace, control character, or backslash anywhere in the URL.
    let i: usize = 0;
    while (i < url.len) : (i += 1) {
        const c = url[i];
        if (c <= 0x20 || c == 0x7f || c == '\\') return false;
    }

    // Extract authority: everything after "https://" until '/', '?', or '#'.
    let auth_end: usize = 8;
    while (auth_end < url.len) : (auth_end += 1) {
        const c = url[auth_end];
        if (c == '/' || c == '?' || c == '#') break;
    }
    const authority = url[8..auth_end];
    if (authority.len == 0 || authority.len >= 256) return false;

    // Reject '@' userinfo (prevents user@host confusion / SSRF bypasses).
    if (indexOfChar(authority, '@', 0) != null) return false;

    // Reject bracketed IPv6 literals (including [::1], [fe80::1], etc.).
    if (authority[0] == '[' || indexOfChar(authority, '[', 0) != null || indexOfChar(authority, ']', 0) != null) {
        return false;
    }

    // Split optional :port and validate port digits if present.
    let host_slice = authority;
    if (colon_pos := indexOfChar(authority, ':', 0)) {
        host_slice = authority[0..colon_pos];
        const port_slice = authority[colon_pos + 1 ..];
        if (port_slice.len == 0 || port_slice.len > 5 || !isAllDigits(port_slice)) return false;
        const port_val = parseUint(port_slice) ?? 0;
        if (port_val == 0 || port_val > 65535) return false;
    }

    if (host_slice.len == 0 || host_slice.len >= 256) return false;

    // Normalize host to lowercase in a stack buffer.
    let host_buf: [256]u8 = [0; 256];
    let has_dot = false;
    let all_digits_or_dots = true;
    let hi: usize = 0;
    while (hi < host_slice.len) : (hi += 1) {
        const lc = toLowerAscii(host_slice[hi]);
        if (lc == '.') {
            has_dot = true;
        } else if (lc < '0' || lc > '9') {
            all_digits_or_dots = false;
        }
        const ok_host_ch = (lc >= 'a' && lc <= 'z') || (lc >= '0' && lc <= '9') || lc == '-' || lc == '.';
        if (!ok_host_ch) return false;
        host_buf[hi] = lc;
    }
    const host = host_buf[0..host_slice.len];

    // Reject leading/trailing dot, consecutive dots, or single-label hosts (e.g. localhost, metadata).
    if (!has_dot || host[0] == '.' || host[host.len - 1] == '.') return false;
    let di: usize = 0;
    while (di + 1 < host.len) : (di += 1) {
        if (host[di] == '.' && host[di + 1] == '.') return false;
    }

    // Reject localhost / local / internal domains.
    if (std.mem.eql(u8, host, "localhost")) return false;
    if (endsWith(host, ".localhost") || endsWith(host, ".local") || endsWith(host, ".internal")) return false;

    // Reject blocked IPv4 prefixes: 0.*, 10.*, 127.*, 169.254.*, 192.168.*, 172.16-31.*, 100.64-127.*
    if (startsWith(host, "127.") ||
        startsWith(host, "10.") ||
        startsWith(host, "192.168.") ||
        startsWith(host, "169.254.") ||
        startsWith(host, "0.") ||
        std.mem.eql(u8, host, "0.0.0.0")) {
        return false;
    }

    if (startsWith(host, "172.")) {
        const rest = host[4..];
        if (dot2 := indexOfChar(rest, '.', 0)) {
            if (oct2 := parseUint(rest[0..dot2])) {
                if (oct2 >= 16 && oct2 <= 31) return false;
            }
        }
    }

    if (startsWith(host, "100.")) {
        const rest = host[4..];
        if (dot2 := indexOfChar(rest, '.', 0)) {
            if (oct2 := parseUint(rest[0..dot2])) {
                if (oct2 >= 64 && oct2 <= 127) return false;
            }
        }
    }

    // Reject octal/zero-padded numeric IPv4 obfuscation (e.g., 0177.0.0.1).
    if (all_digits_or_dots && host[0] == '0') return false;

    return true;
}

fn extractHostSlice(url: string): string {
    if (!startsWith(url, "https://")) return "";
    let end: usize = 8;
    while (end < url.len) : (end += 1) {
        const c = url[end];
        if (c == '/' || c == '?' || c == '#' || c == ':') break;
    }
    return url[8..end];
}

// ============================================================================
// Zero-Shell POSIX pipe + fork + execv("/usr/bin/curl") + waitpid Fetcher
// ============================================================================

fn fetchHttpsGet(alloc: std.mem.Allocator, url: string): OwnedBytes! {
    if (!isSafePublicHttpsUrl(url)) {
        return ReachError.BlockedUrl;
    }

    let fds: [2]i32 = [0, 0];
    if (unsafe { pipe(&fds) } != 0) {
        return ReachError.SpawnFailed;
    }

    // Prepare null-terminated stack buffers before fork() (async-signal-safe).
    let bin_z: [32]u8 = [0; 32];
    const bin_s = "/usr/bin/curl";
    @memcpy(bin_z[0..bin_s.len], bin_s);

    let a_silent: [16]u8 = [0; 16];
    const s_silent = "--silent";
    @memcpy(a_silent[0..s_silent.len], s_silent);

    let a_loc: [16]u8 = [0; 16];
    const s_loc = "--location";
    @memcpy(a_loc[0..s_loc.len], s_loc);

    let a_maxr: [16]u8 = [0; 16];
    const s_maxr = "--max-redirs";
    @memcpy(a_maxr[0..s_maxr.len], s_maxr);

    let a_maxr_v: [8]u8 = [0; 8];
    a_maxr_v[0] = '3';

    let a_maxt: [16]u8 = [0; 16];
    const s_maxt = "--max-time";
    @memcpy(a_maxt[0..s_maxt.len], s_maxt);

    let a_maxt_v: [8]u8 = [0; 8];
    a_maxt_v[0] = '6';

    let a_maxfs: [24]u8 = [0; 24];
    const s_maxfs = "--max-filesize";
    @memcpy(a_maxfs[0..s_maxfs.len], s_maxfs);

    let a_maxfs_v: [16]u8 = [0; 16];
    const s_maxfs_v = "262144";
    @memcpy(a_maxfs_v[0..s_maxfs_v.len], s_maxfs_v);

    let a_ua_flag: [8]u8 = [0; 8];
    a_ua_flag[0] = '-';
    a_ua_flag[1] = 'A';

    let a_ua: [32]u8 = [0; 32];
    const s_ua = "Cap-Reach/0.1";
    @memcpy(a_ua[0..s_ua.len], s_ua);

    let a_dd: [8]u8 = [0; 8];
    a_dd[0] = '-';
    a_dd[1] = '-';

    let a_proxy_flag: [16]u8 = [0; 16];
    const s_proxy_flag = "--proxy";
    @memcpy(a_proxy_flag[0..s_proxy_flag.len], s_proxy_flag);

    let a_proxy_val: [512]u8 = [0; 512];
    const has_proxy = readProxyEnv(&a_proxy_val) > 0;

    let a_url: [1040]u8 = [0; 1040];
    @memcpy(a_url[0..url.len], url);
    a_url[url.len] = 0;

    let devnull_z: [16]u8 = [0; 16];
    const s_devnull = "/dev/null";
    @memcpy(devnull_z[0..s_devnull.len], s_devnull);

    const pid = unsafe { fork() };
    if (pid < 0) {
        unsafe {
            * = close(fds[0]);
            * = close(fds[1]);
        }
        return ReachError.SpawnFailed;
    }

    if (pid == 0) {
        unsafe {
            * = close(fds[0]);
            * = dup2(fds[1], 1);
            if (fds[1] > 2) {
                * = close(fds[1]);
            }
            const dn = open(@ptrCast(&devnull_z), O_WRONLY, 0);
            if (dn >= 0) {
                * = dup2(dn, 2);
                if (dn > 2) * = close(dn);
            }
            const p0: cstr = @ptrCast(&bin_z);
            const p1: cstr = @ptrCast(&a_silent);
            const p2: cstr = @ptrCast(&a_loc);
            const p3: cstr = @ptrCast(&a_maxr);
            const p4: cstr = @ptrCast(&a_maxr_v);
            const p5: cstr = @ptrCast(&a_maxt);
            const p6: cstr = @ptrCast(&a_maxt_v);
            const p7: cstr = @ptrCast(&a_maxfs);
            const p8: cstr = @ptrCast(&a_maxfs_v);
            const p9: cstr = @ptrCast(&a_ua_flag);
            const p10: cstr = @ptrCast(&a_ua);
            const p11: cstr = @ptrCast(&a_dd);
            const p12: cstr = @ptrCast(&a_url);
            if (has_proxy) {
                const pf: cstr = @ptrCast(&a_proxy_flag);
                const pv: cstr = @ptrCast(&a_proxy_val);
                let argv_p: [16](cstr?) = [p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, pf, pv, p11, p12, null];
                * = execv(p0, @ptrCast(&argv_p));
            } else {
                let argv: [14](cstr?) = [p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, null];
                * = execv(p0, @ptrCast(&argv));
            }
            _exit(127);
        }
    }

    // Parent: close write end, read up to MAX_FETCH_BYTES, close read end, reap child.
    unsafe {
        * = close(fds[1]);
    }

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let chunk: [4096]u8 = [0; 4096];
    let read_done = false;
    while (!read_done) {
        const n = unsafe { std.c.read(fds[0], &chunk, chunk.len) };
        if (n <= 0) {
            read_done = true;
        } else {
            const got = @as(usize, @intCast(n));
            if (out.length() < MAX_FETCH_BYTES) {
                const remain = MAX_FETCH_BYTES - out.length();
                const take = if (got < remain) got else remain;
                out.appendSlice(chunk[0..take]) catch {
                    unsafe { * = close(fds[0]); }
                    let st_oom: i32 = 0;
                    unsafe { * = waitpid(pid, &st_oom, 0); }
                    return ReachError.OutOfMemory;
                };
            } else {
                // Buffer capped at 256 KB: close pipe so child terminates cleanly.
                read_done = true;
            }
        }
    }

    unsafe {
        * = close(fds[0]);
    }
    let status: i32 = 0;
    unsafe {
        * = waitpid(pid, &status, 0);
    }

    const exited_ok = ((status & 0x7f) == 0) && (((status >> 8) & 0xff) == 0);
    if (!exited_ok && out.length() == 0) {
        return ReachError.FetchFailed;
    }
    if (out.length() == 0) {
        return ReachError.FetchFailed;
    }
    return out;
}

// ============================================================================
// Pure-CP JSON Escaping, Parsing & Unicode Escape Decoding
// ============================================================================

fn appendJsonEscaped(out: *OwnedStr, s: string): void! {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return ReachError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return ReachError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return ReachError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return ReachError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return ReachError.OutOfMemory;
        } else if (c < 0x20) {
            out.appendByte(' ') catch return ReachError.OutOfMemory;
        } else {
            out.appendByte(c) catch return ReachError.OutOfMemory;
        }
    }
}

fn appendJsonStrField(out: *OwnedStr, key: string, val: string, comma: bool): void! {
    if (comma) out.appendByte(',') catch return ReachError.OutOfMemory;
    out.appendByte('"') catch return ReachError.OutOfMemory;
    out.appendSlice(key) catch return ReachError.OutOfMemory;
    out.appendSlice("\":\"") catch return ReachError.OutOfMemory;
    appendJsonEscaped(out, val)?;
    out.appendByte('"') catch return ReachError.OutOfMemory;
}

fn appendU64(out: *OwnedStr, v: u64): void! {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return ReachError.OutOfMemory;
    out.appendSlice(s) catch return ReachError.OutOfMemory;
}

fn appendI64(out: *OwnedStr, v: i64): void! {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return ReachError.OutOfMemory;
    out.appendSlice(s) catch return ReachError.OutOfMemory;
}

fn hexVal(c: u8): u16? {
    if (c >= '0' && c <= '9') return (c - '0') as u16;
    if (c >= 'a' && c <= 'f') return ((c - 'a') + 10) as u16;
    if (c >= 'A' && c <= 'F') return ((c - 'A') + 10) as u16;
    return null;
}

fn appendUtf8Codepoint(out: *OwnedStr, cp: u32): void! {
    if (cp <= 0x7F) {
        out.appendByte(cp as u8) catch return ReachError.OutOfMemory;
    } else if (cp <= 0x7FF) {
        out.appendByte((0xC0 | ((cp >> 6) & 0x1F)) as u8) catch return ReachError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ReachError.OutOfMemory;
    } else if (cp <= 0xFFFF) {
        out.appendByte((0xE0 | ((cp >> 12) & 0x0F)) as u8) catch return ReachError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return ReachError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ReachError.OutOfMemory;
    } else if (cp <= 0x10FFFF) {
        out.appendByte((0xF0 | ((cp >> 18) & 0x07)) as u8) catch return ReachError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 12) & 0x3F)) as u8) catch return ReachError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return ReachError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ReachError.OutOfMemory;
    }
}

/// Decodes a JSON string literal starting right after the opening `"` at `start_idx`,
/// up to `max_out_bytes`, returning decoded UTF-8 in `OwnedStr`.
fn decodeJsonStringAt(alloc: std.mem.Allocator, json: string, start_idx: usize, max_out_bytes: usize): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i = start_idx;
    while (i < json.len && out.length() < max_out_bytes) {
        const c = json[i];
        if (c == '"') break;
        if (c == '\\' && i + 1 < json.len) {
            const nxt = json[i + 1];
            if (nxt == '"') {
                out.appendByte('"') catch return ReachError.OutOfMemory;
                i += 2;
            } else if (nxt == '\\') {
                out.appendByte('\\') catch return ReachError.OutOfMemory;
                i += 2;
            } else if (nxt == '/') {
                out.appendByte('/') catch return ReachError.OutOfMemory;
                i += 2;
            } else if (nxt == 'n') {
                out.appendByte('\n') catch return ReachError.OutOfMemory;
                i += 2;
            } else if (nxt == 'r') {
                out.appendByte('\r') catch return ReachError.OutOfMemory;
                i += 2;
            } else if (nxt == 't') {
                out.appendByte('\t') catch return ReachError.OutOfMemory;
                i += 2;
            } else if (nxt == 'u' && i + 5 < json.len) {
                const h0 = hexVal(json[i + 2]);
                const h1 = hexVal(json[i + 3]);
                const h2 = hexVal(json[i + 4]);
                const h3 = hexVal(json[i + 5]);
                if (h0 != null && h1 != null && h2 != null && h3 != null) {
                    const cp: u32 = ((h0.? as u32) << 12) | ((h1.? as u32) << 8) | ((h2.? as u32) << 4) | (h3.? as u32);
                    if (cp >= 0xD800 && cp <= 0xDFFF) {
                        // Skip lone/surrogate pairs safely without emitting invalid UTF-8.
                        out.appendByte(' ') catch return ReachError.OutOfMemory;
                    } else {
                        appendUtf8Codepoint(&out, cp)?;
                    }
                    i += 6;
                } else {
                    i += 2;
                }
            } else {
                out.appendByte(nxt) catch return ReachError.OutOfMemory;
                i += 2;
            }
        } else {
            out.appendByte(c) catch return ReachError.OutOfMemory;
            i += 1;
        }
    }
    return out;
}

/// Finds a top-level or nested `"key":` value start inside `json`, respecting string quoting
/// and optional target nesting depth (`target_depth == 0` matches any depth).
fn findJsonKeyValuePos(json: string, key: string, target_depth: usize): usize? {
    let i: usize = 0;
    let depth: usize = 0;
    while (i < json.len) {
        const c = json[i];
        if (c == '{' || c == '[') {
            depth += 1;
            i += 1;
            continue;
        }
        if (c == '}' || c == ']') {
            if (depth > 0) depth -= 1;
            i += 1;
            continue;
        }
        if (c == '"') {
            const key_start = i + 1;
            // Scan to closing quote of this string.
            let j = key_start;
            while (j < json.len) {
                if (json[j] == '\\' && j + 1 < json.len) {
                    j += 2;
                    continue;
                }
                if (json[j] == '"') break;
                j += 1;
            }
            if (j >= json.len) break;
            const matched_key = (j - key_start == key.len) && std.mem.eql(u8, json[key_start..j], key);
            let p = j + 1;
            while (p < json.len && isSpace(json[p])) : (p += 1) {}
            if (matched_key && p < json.len && json[p] == ':' && (target_depth == 0 || depth == target_depth)) {
                p += 1;
                while (p < json.len && isSpace(json[p])) : (p += 1) {}
                return p;
            }
            i = j + 1;
            continue;
        }
        i += 1;
    }
    return null;
}

fn extractJsonStrAtDepth(alloc: std.mem.Allocator, json: string, key: string, target_depth: usize, max_bytes: usize): OwnedStr! {
    if (pos := findJsonKeyValuePos(json, key, target_depth)) {
        if (pos < json.len && json[pos] == '"') {
            return decodeJsonStringAt(alloc, json, pos + 1, max_bytes);
        }
    }
    return OwnedStr.init(alloc);
}

fn extractJsonU64AtDepth(json: string, key: string, target_depth: usize): u64 {
    if (pos := findJsonKeyValuePos(json, key, target_depth)) {
        let p = pos;
        let val: u64 = 0;
        let has_digit = false;
        while (p < json.len && json[p] >= '0' && json[p] <= '9') : (p += 1) {
            val = val * 10 + ((json[p] - '0') as u64);
            has_digit = true;
        }
        if (has_digit) return val;
    }
    return 0;
}

/// Finds the slice of the next JSON object `{...}` inside a JSON array starting at `scan_pos`.
struct ObjSlice {
    start: usize,
    end: usize,
}

fn nextJsonObjectInArray(json: string, scan_pos: usize): ObjSlice? {
    let i = scan_pos;
    while (i < json.len && json[i] != '{') : (i += 1) {}
    if (i >= json.len) return null;
    const obj_start = i;
    let depth: usize = 0;
    let in_str = false;
    while (i < json.len) {
        const c = json[i];
        if (in_str) {
            if (c == '\\' && i + 1 < json.len) {
                i += 2;
                continue;
            }
            if (c == '"') in_str = false;
            i += 1;
            continue;
        }
        if (c == '"') {
            in_str = true;
        } else if (c == '{') {
            depth += 1;
        } else if (c == '}') {
            if (depth > 0) depth -= 1;
            if (depth == 0) {
                return ObjSlice{ start: obj_start, end: i + 1 };
            }
        }
        i += 1;
    }
    return null;
}

// ============================================================================
// Pure-CP HTML Title & Readable Text Extractor
// ============================================================================

fn extractHtmlTitle(alloc: std.mem.Allocator, html: string): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i + 7 < html.len) : (i += 1) {
        if (startsWithIgnoreCase(html[i..], "<title")) {
            let open_end = i + 6;
            while (open_end < html.len && html[open_end] != '>') : (open_end += 1) {}
            if (open_end >= html.len) break;
            const content_start = open_end + 1;
            let close_pos = content_start;
            while (close_pos + 8 <= html.len) : (close_pos += 1) {
                if (startsWithIgnoreCase(html[close_pos..], "</title>")) break;
            }
            const raw_title = trimSpaces(html[content_start..close_pos]);
            let j: usize = 0;
            let prev_space = false;
            while (j < raw_title.len && out.length() < 240) : (j += 1) {
                const c = raw_title[j];
                if (isSpace(c)) {
                    if (!prev_space) {
                        out.appendByte(' ') catch return ReachError.OutOfMemory;
                        prev_space = true;
                    }
                } else {
                    out.appendByte(c) catch return ReachError.OutOfMemory;
                    prev_space = false;
                }
            }
            break;
        }
    }
    return out;
}

fn stripHtmlToReadableText(alloc: std.mem.Allocator, html: string, max_chars: usize): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    let i: usize = 0;
    let prev_space = true;
    while (i < html.len && out.length() < max_chars) {
        if (html[i] == '<') {
            // Skip HTML comments <!-- ... -->
            if (startsWith(html[i..], "<!--")) {
                i += 4;
                while (i + 3 <= html.len && !startsWith(html[i..], "-->")) : (i += 1) {}
                if (i + 3 <= html.len) i += 3;
                continue;
            }
            // Skip <script>...</script>
            if (startsWithIgnoreCase(html[i..], "<script")) {
                i += 7;
                while (i + 9 <= html.len && !startsWithIgnoreCase(html[i..], "</script>")) : (i += 1) {}
                if (i + 9 <= html.len) i += 9;
                continue;
            }
            // Skip <style>...</style>
            if (startsWithIgnoreCase(html[i..], "<style")) {
                i += 6;
                while (i + 8 <= html.len && !startsWithIgnoreCase(html[i..], "</style>")) : (i += 1) {}
                if (i + 8 <= html.len) i += 8;
                continue;
            }
            // Skip <noscript>...</noscript>
            if (startsWithIgnoreCase(html[i..], "<noscript")) {
                i += 9;
                while (i + 11 <= html.len && !startsWithIgnoreCase(html[i..], "</noscript>")) : (i += 1) {}
                if (i + 11 <= html.len) i += 11;
                continue;
            }
            // Skip generic tag <...>
            while (i < html.len && html[i] != '>') : (i += 1) {}
            if (i < html.len) i += 1;
            if (!prev_space && out.length() > 0 && out.length() < max_chars) {
                out.appendByte(' ') catch return ReachError.OutOfMemory;
                prev_space = true;
            }
            continue;
        }

        // Decode common HTML entities
        if (html[i] == '&') {
            if (startsWith(html[i..], "&amp;")) {
                out.appendByte('&') catch return ReachError.OutOfMemory;
                prev_space = false;
                i += 5;
                continue;
            } else if (startsWith(html[i..], "&lt;")) {
                out.appendByte('<') catch return ReachError.OutOfMemory;
                prev_space = false;
                i += 4;
                continue;
            } else if (startsWith(html[i..], "&gt;")) {
                out.appendByte('>') catch return ReachError.OutOfMemory;
                prev_space = false;
                i += 4;
                continue;
            } else if (startsWith(html[i..], "&quot;")) {
                out.appendByte('"') catch return ReachError.OutOfMemory;
                prev_space = false;
                i += 6;
                continue;
            } else if (startsWith(html[i..], "&#39;") || startsWith(html[i..], "&apos;")) {
                out.appendByte('\'') catch return ReachError.OutOfMemory;
                prev_space = false;
                i += if (startsWith(html[i..], "&#39;")) 5 else 6;
                continue;
            } else if (startsWith(html[i..], "&nbsp;")) {
                if (!prev_space) {
                    out.appendByte(' ') catch return ReachError.OutOfMemory;
                    prev_space = true;
                }
                i += 6;
                continue;
            }
        }

        const c = html[i];
        if (isSpace(c) || c < 0x20) {
            if (!prev_space) {
                out.appendByte(' ') catch return ReachError.OutOfMemory;
                prev_space = true;
            }
        } else {
            out.appendByte(c) catch return ReachError.OutOfMemory;
            prev_space = false;
        }
        i += 1;
    }
    return out;
}

// ============================================================================
// Auto Channel Detection
// ============================================================================

/// Auto-detects the Reach channel from `(channel, target)`.
pub fn detectChannel(channel: string, target: string): string {
    const ch = trimSpaces(channel);
    if (ch.len > 0 && !std.mem.eql(u8, ch, "auto")) {
        if (std.mem.eql(u8, ch, "hn")) return "hackernews";
        if (std.mem.eql(u8, ch, "gh")) return "github";
        return ch;
    }

    const t = trimSpaces(target);
    if (t.len == 0) return "web";

    // v2ex / https://www.v2ex.com/... / v2ex hot
    if (std.mem.eql(u8, t, "v2ex") ||
        startsWithIgnoreCase(t, "v2ex ") ||
        containsIgnoreCase(t, "v2ex.com/")) {
        return "v2ex";
    }

    // hn / hackernews / https://news.ycombinator.com/...
    if (std.mem.eql(u8, t, "hn") ||
        startsWithIgnoreCase(t, "hn ") ||
        std.mem.eql(u8, t, "hackernews") ||
        startsWithIgnoreCase(t, "hackernews ") ||
        containsIgnoreCase(t, "news.ycombinator.com")) {
        return "hackernews";
    }

    // https://github.com/owner/repo
    if (containsIgnoreCase(t, "github.com/")) {
        return "github";
    }

    // Explicit URL -> web
    if (startsWithIgnoreCase(t, "https://") ||
        startsWithIgnoreCase(t, "http://") ||
        startsWithIgnoreCase(t, "file://")) {
        return "web";
    }

    // owner/repo shorthand (no spaces, single '/', not starting with http)
    if (indexOfChar(t, ' ', 0) == null) {
        if (slash1 := indexOfChar(t, '/', 0)) {
            if (slash1 > 0 && slash1 + 1 < t.len && indexOfChar(t, '/', slash1 + 1) == null) {
                return "github";
            }
        }
    }

    return "web";
}

// ============================================================================
// Structured Reach Item & Response Builder
// ============================================================================

struct ReachItem {
    title: OwnedStr,
    meta: OwnedStr,
    url: OwnedStr,
    excerpt: OwnedStr,

    pub fn deinit(*_) {
        _.title.deinit();
        _.meta.deinit();
        _.url.deinit();
        _.excerpt.deinit();
    }
}

fn freeItems(items: *ManagedVec<ReachItem>) {
    let slice = items.asMutSlice();
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        slice[i].deinit();
    }
    items.deinit();
}

fn buildErrorJson(alloc: std.mem.Allocator, err_msg: string, channel: string, target: string): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    out.appendSlice("{\"ok\":false") catch return ReachError.OutOfMemory;
    appendJsonStrField(&out, "error", err_msg, true)?;
    appendJsonStrField(&out, "channel", channel, true)?;
    appendJsonStrField(&out, "target", target, true)?;
    out.appendByte('}') catch return ReachError.OutOfMemory;
    return out;
}

fn buildSuccessJson(
    alloc: std.mem.Allocator,
    channel: string,
    target: string,
    url: string,
    cached: bool,
    elapsed_ms: i64,
    sha256_hex: string,
    title: string,
    summary: string,
    markdown: string,
    items: []const ReachItem,
): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    out.appendSlice("{\"ok\":true") catch return ReachError.OutOfMemory;
    appendJsonStrField(&out, "channel", channel, true)?;
    appendJsonStrField(&out, "target", target, true)?;
    appendJsonStrField(&out, "url", url, true)?;
    out.appendSlice(if (cached) ",\"cached\":true,\"elapsed_ms\":" else ",\"cached\":false,\"elapsed_ms\":") catch return ReachError.OutOfMemory;
    appendI64(&out, elapsed_ms)?;
    appendJsonStrField(&out, "sha256", sha256_hex, true)?;
    appendJsonStrField(&out, "title", title, true)?;
    appendJsonStrField(&out, "summary", summary, true)?;
    appendJsonStrField(&out, "markdown", markdown, true)?;
    out.appendSlice(",\"items\":[") catch return ReachError.OutOfMemory;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (i > 0) out.appendByte(',') catch return ReachError.OutOfMemory;
        out.appendByte('{') catch return ReachError.OutOfMemory;
        appendJsonStrField(&out, "title", items[i].title.asSlice(), false)?;
        appendJsonStrField(&out, "meta", items[i].meta.asSlice(), true)?;
        appendJsonStrField(&out, "url", items[i].url.asSlice(), true)?;
        appendJsonStrField(&out, "excerpt", items[i].excerpt.asSlice(), true)?;
        out.appendByte('}') catch return ReachError.OutOfMemory;
    }
    out.appendSlice("]}") catch return ReachError.OutOfMemory;
    return out;
}

// ============================================================================
// Cache & Polite Per-Domain Rate Limit State
// ============================================================================

struct CacheEntry {
    key: OwnedStr,
    cached_json: OwnedStr,
    stored_at_sec: i64,

    pub fn deinit(*_) {
        _.key.deinit();
        _.cached_json.deinit();
    }
}

struct DomainRateSlot {
    host_buf: [64]u8 = [0; 64],
    host_len: usize = 0,
    last_fetch_ms: i64 = 0,
    fetch_count: u64 = 0,
}

// ============================================================================
// ReachEngine — 24h Bounded Shared Cache + 4 Live Public Channels + 15-Channel Telemetry
// ============================================================================

pub struct ReachEngine {
    alloc: std.mem.Allocator,
    cache: ManagedVec<CacheEntry>,
    pub cache_hits: u64 = 0,
    pub live_fetches: u64 = 0,
    pub github_queries: u64 = 0,
    pub v2ex_queries: u64 = 0,
    pub hackernews_queries: u64 = 0,
    pub web_queries: u64 = 0,
    pub blocked_queries: u64 = 0,
    domain_slots: [16]DomainRateSlot,
    domain_slot_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): ReachEngine {
        return ReachEngine{
            alloc: alloc,
            cache: ManagedVec<CacheEntry>.init(alloc),
            domain_slots: [DomainRateSlot{}; 16],
        };
    }

    pub fn deinit(*_) {
        let entries = _.cache.asMutSlice();
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            entries[i].deinit();
        }
        _.cache.deinit();
    }

    ~init() {
        _.deinit();
    }

    /// Returns current number of entries held in the bounded 24h cache.
    pub fn cacheCount(): usize {
        return _.cache.length();
    }

    /// Inserts or updates a cached JSON payload under `key` at `now_sec`.
    pub fn putCache(*_, key: string, cached_json: string, now_sec: i64): void! {
        return _.storeCache(key, cached_json, now_sec);
    }

    /// Looks up a non-expired cached JSON payload under `key` at `now_sec`.
    pub fn getCachedJson(*_, alloc: std.mem.Allocator, key: string, now_sec: i64): OwnedStr?! {
        return _.lookupCache(alloc, key, now_sec);
    }

    fn recordDomainFetch(*_, url: string) {
        const host = extractHostSlice(url);
        if (host.len == 0) return;
        const copy_len = if (host.len < 64) host.len else 64;
        const now_ms = monotonicMs();

        let i: usize = 0;
        while (i < _.domain_slot_count) : (i += 1) {
            if (_.domain_slots[i].host_len == copy_len &&
                std.mem.eql(u8, _.domain_slots[i].host_buf[0..copy_len], host[0..copy_len])) {
                _.domain_slots[i].last_fetch_ms = now_ms;
                _.domain_slots[i].fetch_count += 1;
                return;
            }
        }
        if (_.domain_slot_count < MAX_DOMAIN_SLOTS) {
            const idx = _.domain_slot_count;
            @memcpy(_.domain_slots[idx].host_buf[0..copy_len], host[0..copy_len]);
            _.domain_slots[idx].host_len = copy_len;
            _.domain_slots[idx].last_fetch_ms = now_ms;
            _.domain_slots[idx].fetch_count = 1;
            _.domain_slot_count += 1;
        }
    }

    fn lookupCache(*_, alloc: std.mem.Allocator, key: string, now_sec: i64): OwnedStr?! {
        const entries = _.cache.asSlice();
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            if (std.mem.eql(u8, entries[i].key.asSlice(), key)) {
                const age = now_sec - entries[i].stored_at_sec;
                if (age >= 0 && age < CACHE_TTL_SEC) {
                    _.cache_hits += 1;
                    return OwnedStr.fromSlice(alloc, entries[i].cached_json.asSlice()) catch return ReachError.OutOfMemory;
                }
                return null;
            }
        }
        return null;
    }

    fn storeCache(*_, key: string, cached_json: string, now_sec: i64): void! {
        let entries = _.cache.asMutSlice();
        // Update existing key in place if present.
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            if (std.mem.eql(u8, entries[i].key.asSlice(), key)) {
                let new_json = OwnedStr.fromSlice(_.alloc, cached_json) catch return ReachError.OutOfMemory;
                entries[i].cached_json.deinit();
                entries[i].cached_json = new_json;
                entries[i].stored_at_sec = now_sec;
                return;
            }
        }

        // Evict oldest entry when cache reaches MAX_CACHE_ENTRIES.
        if (entries.len >= MAX_CACHE_ENTRIES) {
            let oldest_idx: usize = 0;
            let oldest_ts = entries[0].stored_at_sec;
            let k: usize = 1;
            while (k < entries.len) : (k += 1) {
                if (entries[k].stored_at_sec < oldest_ts) {
                    oldest_ts = entries[k].stored_at_sec;
                    oldest_idx = k;
                }
            }
            let new_key = OwnedStr.fromSlice(_.alloc, key) catch return ReachError.OutOfMemory;
            errdefer new_key.deinit();
            let new_json = OwnedStr.fromSlice(_.alloc, cached_json) catch return ReachError.OutOfMemory;
            entries[oldest_idx].deinit();
            entries[oldest_idx] = CacheEntry{
                key: new_key,
                cached_json: new_json,
                stored_at_sec: now_sec,
            };
            return;
        }

        let entry_key = OwnedStr.fromSlice(_.alloc, key) catch return ReachError.OutOfMemory;
        errdefer entry_key.deinit();
        let entry_json = OwnedStr.fromSlice(_.alloc, cached_json) catch return ReachError.OutOfMemory;
        errdefer entry_json.deinit();
        _.cache.push(CacheEntry{
            key: entry_key,
            cached_json: entry_json,
            stored_at_sec: now_sec,
        }) catch return ReachError.OutOfMemory;
    }

    /// Queries one of the 4 live public channels (or auto-detects) with 24h caching.
    pub fn queryJson(
        *_,
        alloc: std.mem.Allocator,
        channel: string,
        target: string,
        now_sec: i64,
    ): OwnedStr! {
        const resolved = detectChannel(channel, target);
        const trimmed_target = trimSpaces(target);

        let norm_target = OwnedStr.init(alloc);
        defer norm_target.deinit();

        if (std.mem.eql(u8, resolved, "github")) {
            _.github_queries += 1;
            normalizeGithubTarget(&norm_target, trimmed_target)?;
        } else if (std.mem.eql(u8, resolved, "v2ex")) {
            _.v2ex_queries += 1;
            normalizeV2exTarget(&norm_target, trimmed_target)?;
        } else if (std.mem.eql(u8, resolved, "hackernews")) {
            _.hackernews_queries += 1;
            norm_target.appendSlice(if (trimmed_target.len == 0) "top" else trimmed_target) catch return ReachError.OutOfMemory;
        } else if (std.mem.eql(u8, resolved, "web")) {
            _.web_queries += 1;
            norm_target.appendSlice(trimmed_target) catch return ReachError.OutOfMemory;
        } else {
            return buildErrorJson(alloc, "unsupported_channel", resolved, trimmed_target);
        }

        // Build cache key: "<channel>:<normalized_target>"
        let cache_key = OwnedStr.init(alloc);
        defer cache_key.deinit();
        cache_key.appendSlice(resolved) catch return ReachError.OutOfMemory;
        cache_key.appendByte(':') catch return ReachError.OutOfMemory;
        cache_key.appendSlice(norm_target.asSlice()) catch return ReachError.OutOfMemory;

        // 24-hour shared cache hit check (zero network I/O)
        if (hit := _.lookupCache(alloc, cache_key.asSlice(), now_sec)?) {
            return hit;
        }

        const t0 = monotonicMs();

        if (std.mem.eql(u8, resolved, "github")) {
            return _.queryGithub(alloc, norm_target.asSlice(), cache_key.asSlice(), now_sec, t0);
        } else if (std.mem.eql(u8, resolved, "v2ex")) {
            return _.queryV2ex(alloc, norm_target.asSlice(), cache_key.asSlice(), now_sec, t0);
        } else if (std.mem.eql(u8, resolved, "hackernews")) {
            return _.queryHackerNews(alloc, norm_target.asSlice(), cache_key.asSlice(), now_sec, t0);
        } else {
            return _.queryWeb(alloc, norm_target.asSlice(), cache_key.asSlice(), now_sec, t0);
        }
    }

    fn queryGithub(
        *_,
        alloc: std.mem.Allocator,
        repo_slug: string,
        cache_key: string,
        now_sec: i64,
        t0_ms: i64,
    ): OwnedStr! {
        if (!isValidGithubRepoSlug(repo_slug)) {
            return buildErrorJson(alloc, "invalid_github_repo_target", "github", repo_slug);
        }

        let api_url = OwnedStr.init(alloc);
        defer api_url.deinit();
        api_url.appendSlice("https://api.github.com/repos/") catch return ReachError.OutOfMemory;
        api_url.appendSlice(repo_slug) catch return ReachError.OutOfMemory;

        _.recordDomainFetch(api_url.asSlice());
        let repo_raw = fetchHttpsGet(alloc, api_url.asSlice()) catch {
            return buildErrorJson(alloc, "github_fetch_failed", "github", repo_slug);
        };
        defer repo_raw.deinit();
        _.live_fetches += 1;

        const body = repo_raw.asSlice();
        let full_name = extractJsonStrAtDepth(alloc, body, "full_name", 1, 200)?;
        defer full_name.deinit();
        if (full_name.length() == 0) {
            return buildErrorJson(alloc, "github_repo_not_found", "github", repo_slug);
        }

        let desc = extractJsonStrAtDepth(alloc, body, "description", 1, 600)?;
        defer desc.deinit();
        let lang = extractJsonStrAtDepth(alloc, body, "language", 1, 64)?;
        defer lang.deinit();
        let html_url = extractJsonStrAtDepth(alloc, body, "html_url", 1, 300)?;
        defer html_url.deinit();
        const stars = extractJsonU64AtDepth(body, "stargazers_count", 1);
        const forks = extractJsonU64AtDepth(body, "forks_count", 1);
        const open_issues = extractJsonU64AtDepth(body, "open_issues_count", 1);

        let summary = OwnedStr.init(alloc);
        defer summary.deinit();
        summary.appendSlice(full_name.asSlice()) catch return ReachError.OutOfMemory;
        summary.appendSlice(" | stars=") catch return ReachError.OutOfMemory;
        appendU64(&summary, stars)?;
        summary.appendSlice(" forks=") catch return ReachError.OutOfMemory;
        appendU64(&summary, forks)?;
        summary.appendSlice(" open_issues=") catch return ReachError.OutOfMemory;
        appendU64(&summary, open_issues)?;
        if (lang.length() > 0) {
            summary.appendSlice(" lang=") catch return ReachError.OutOfMemory;
            summary.appendSlice(lang.asSlice()) catch return ReachError.OutOfMemory;
        }
        if (desc.length() > 0) {
            summary.appendSlice(" — ") catch return ReachError.OutOfMemory;
            summary.appendSlice(desc.asSlice()) catch return ReachError.OutOfMemory;
        }

        let md = OwnedStr.init(alloc);
        defer md.deinit();
        md.appendSlice("# ") catch return ReachError.OutOfMemory;
        md.appendSlice(full_name.asSlice()) catch return ReachError.OutOfMemory;
        md.appendSlice("\n\n") catch return ReachError.OutOfMemory;
        md.appendSlice(summary.asSlice()) catch return ReachError.OutOfMemory;

        let items = ManagedVec<ReachItem>.init(alloc);
        defer freeItems(&items);

        // Optionally fetch top 5 open issues for richer repo intelligence.
        let issues_url = OwnedStr.init(alloc);
        defer issues_url.deinit();
        issues_url.appendSlice(api_url.asSlice()) catch return ReachError.OutOfMemory;
        issues_url.appendSlice("/issues?per_page=5&state=open") catch return ReachError.OutOfMemory;

        let maybe_issues = fetchHttpsGet(alloc, issues_url.asSlice()) catch null;
        if (maybe_issues != null) {
            let owned_issues = maybe_issues.?;
            defer owned_issues.deinit();
            const ibody = owned_issues.asSlice();
            let scan: usize = 0;
            let count: usize = 0;
            while (count < 5) {
                const maybe_obj = nextJsonObjectInArray(ibody, scan);
                if (maybe_obj == null) break;
                const obj = maybe_obj.?;
                scan = obj.end;
                const slice = ibody[obj.start..obj.end];

                let ititle = extractJsonStrAtDepth(alloc, slice, "title", 1, 240)?;
                errdefer ititle.deinit();
                if (ititle.length() == 0) {
                    ititle.deinit();
                    continue;
                }
                let iurl = extractJsonStrAtDepth(alloc, slice, "html_url", 1, 300)?;
                errdefer iurl.deinit();
                const inum = extractJsonU64AtDepth(slice, "number", 1);
                let imeta = OwnedStr.init(alloc);
                errdefer imeta.deinit();
                imeta.appendSlice("issue #") catch return ReachError.OutOfMemory;
                appendU64(&imeta, inum)?;
                let iexc = extractJsonStrAtDepth(alloc, slice, "body", 1, 200)?;
                errdefer iexc.deinit();

                md.appendSlice("\n- #") catch return ReachError.OutOfMemory;
                appendU64(&md, inum)?;
                md.appendSlice(" ") catch return ReachError.OutOfMemory;
                md.appendSlice(ititle.asSlice()) catch return ReachError.OutOfMemory;

                items.push(ReachItem{
                    title: ititle,
                    meta: imeta,
                    url: iurl,
                    excerpt: iexc,
                }) catch return ReachError.OutOfMemory;
                count += 1;
            }
        }

        // If no open issues were returned, include the repository itself as the primary item.
        if (items.length() == 0) {
            let r_title = OwnedStr.fromSlice(alloc, full_name.asSlice()) catch return ReachError.OutOfMemory;
            errdefer r_title.deinit();
            let r_meta = OwnedStr.init(alloc);
            errdefer r_meta.deinit();
            r_meta.appendSlice("stars=") catch return ReachError.OutOfMemory;
            appendU64(&r_meta, stars)?;
            r_meta.appendSlice(",forks=") catch return ReachError.OutOfMemory;
            appendU64(&r_meta, forks)?;
            let r_url = OwnedStr.fromSlice(alloc, html_url.asSlice()) catch return ReachError.OutOfMemory;
            errdefer r_url.deinit();
            let r_exc = OwnedStr.fromSlice(alloc, desc.asSlice()) catch return ReachError.OutOfMemory;
            errdefer r_exc.deinit();
            items.push(ReachItem{
                title: r_title,
                meta: r_meta,
                url: r_url,
                excerpt: r_exc,
            }) catch return ReachError.OutOfMemory;
        }

        let digest = sha256Hex(alloc, body) catch return ReachError.OutOfMemory;
        defer digest.deinit();

        const elapsed = monotonicMs() - t0_ms;
        const page_url = if (html_url.length() > 0) html_url.asSlice() else api_url.asSlice();

        let cached_copy = buildSuccessJson(
            alloc, "github", repo_slug, page_url, true, 0,
            digest.asSlice(), full_name.asSlice(), summary.asSlice(), md.asSlice(), items.asSlice(),
        )?;
        defer cached_copy.deinit();
        _.storeCache(cache_key, cached_copy.asSlice(), now_sec)?;

        return buildSuccessJson(
            alloc, "github", repo_slug, page_url, false, elapsed,
            digest.asSlice(), full_name.asSlice(), summary.asSlice(), md.asSlice(), items.asSlice(),
        );
    }

    fn queryV2ex(
        *_,
        alloc: std.mem.Allocator,
        norm_target: string,
        cache_key: string,
        now_sec: i64,
        t0_ms: i64,
    ): OwnedStr! {
        const is_hot = norm_target.len == 0 || std.mem.eql(u8, norm_target, "hot");
        let api_url = OwnedStr.init(alloc);
        defer api_url.deinit();

        if (is_hot) {
            api_url.appendSlice("https://www.v2ex.com/api/topics/hot.json") catch return ReachError.OutOfMemory;
        } else if (isAllDigits(norm_target)) {
            api_url.appendSlice("https://www.v2ex.com/api/topics/show.json?id=") catch return ReachError.OutOfMemory;
            api_url.appendSlice(norm_target) catch return ReachError.OutOfMemory;
        } else {
            return buildErrorJson(alloc, "invalid_v2ex_target", "v2ex", norm_target);
        }

        _.recordDomainFetch(api_url.asSlice());
        let raw = fetchHttpsGet(alloc, api_url.asSlice()) catch {
            return buildErrorJson(alloc, "v2ex_fetch_failed", "v2ex", norm_target);
        };
        defer raw.deinit();
        _.live_fetches += 1;

        const body = raw.asSlice();
        let items = ManagedVec<ReachItem>.init(alloc);
        defer freeItems(&items);

        let md = OwnedStr.init(alloc);
        defer md.deinit();
        let title_out = OwnedStr.init(alloc);
        defer title_out.deinit();
        let summary_out = OwnedStr.init(alloc);
        defer summary_out.deinit();

        if (is_hot) {
            title_out.appendSlice("V2EX Hot Topics") catch return ReachError.OutOfMemory;
            md.appendSlice("# V2EX Hot Topics\n") catch return ReachError.OutOfMemory;

            let scan: usize = 0;
            let count: usize = 0;
            while (count < 8) {
                const maybe_obj = nextJsonObjectInArray(body, scan);
                if (maybe_obj == null) break;
                const obj = maybe_obj.?;
                scan = obj.end;
                const slice = body[obj.start..obj.end];

                // Top-level depth=1 fields of each topic object; node.title is at depth=2 inside `"node": {...}`
                let t_title = extractJsonStrAtDepth(alloc, slice, "title", 1, 240)?;
                errdefer t_title.deinit();
                let t_url = extractJsonStrAtDepth(alloc, slice, "url", 1, 300)?;
                errdefer t_url.deinit();
                let node_title = extractJsonStrAtDepth(alloc, slice, "title", 2, 120)?;
                defer node_title.deinit();
                const replies = extractJsonU64AtDepth(slice, "replies", 1);

                let t_meta = OwnedStr.init(alloc);
                errdefer t_meta.deinit();
                if (node_title.length() > 0) {
                    t_meta.appendSlice(node_title.asSlice()) catch return ReachError.OutOfMemory;
                    t_meta.appendSlice(" | ") catch return ReachError.OutOfMemory;
                }
                t_meta.appendSlice("replies=") catch return ReachError.OutOfMemory;
                appendU64(&t_meta, replies)?;

                let t_exc = extractJsonStrAtDepth(alloc, slice, "content", 1, 200)?;
                errdefer t_exc.deinit();

                md.appendSlice("\n- ") catch return ReachError.OutOfMemory;
                md.appendSlice(t_title.asSlice()) catch return ReachError.OutOfMemory;
                md.appendSlice(" (") catch return ReachError.OutOfMemory;
                md.appendSlice(t_meta.asSlice()) catch return ReachError.OutOfMemory;
                md.appendByte(')') catch return ReachError.OutOfMemory;

                items.push(ReachItem{
                    title: t_title,
                    meta: t_meta,
                    url: t_url,
                    excerpt: t_exc,
                }) catch return ReachError.OutOfMemory;
                count += 1;
            }

            summary_out.appendSlice("Fetched ") catch return ReachError.OutOfMemory;
            appendU64(&summary_out, items.length() as u64)?;
            summary_out.appendSlice(" hot V2EX topics") catch return ReachError.OutOfMemory;
        } else {
            const maybe_obj = nextJsonObjectInArray(body, 0);
            if (maybe_obj == null) {
                return buildErrorJson(alloc, "v2ex_topic_not_found", "v2ex", norm_target);
            }
            const obj = maybe_obj.?;
            const slice = body[obj.start..obj.end];

            let t_title = extractJsonStrAtDepth(alloc, slice, "title", 1, 240)?;
            errdefer t_title.deinit();
            let t_url = extractJsonStrAtDepth(alloc, slice, "url", 1, 300)?;
            errdefer t_url.deinit();
            let t_content = extractJsonStrAtDepth(alloc, slice, "content", 1, 1200)?;
            errdefer t_content.deinit();
            const replies = extractJsonU64AtDepth(slice, "replies", 1);

            title_out.appendSlice(t_title.asSlice()) catch return ReachError.OutOfMemory;
            summary_out.appendSlice("V2EX topic #") catch return ReachError.OutOfMemory;
            summary_out.appendSlice(norm_target) catch return ReachError.OutOfMemory;
            summary_out.appendSlice(" | replies=") catch return ReachError.OutOfMemory;
            appendU64(&summary_out, replies)?;

            md.appendSlice("# ") catch return ReachError.OutOfMemory;
            md.appendSlice(t_title.asSlice()) catch return ReachError.OutOfMemory;
            md.appendSlice("\n\n") catch return ReachError.OutOfMemory;
            md.appendSlice(t_content.asSlice()) catch return ReachError.OutOfMemory;

            let t_meta = OwnedStr.init(alloc);
            errdefer t_meta.deinit();
            t_meta.appendSlice("replies=") catch return ReachError.OutOfMemory;
            appendU64(&t_meta, replies)?;

            items.push(ReachItem{
                title: t_title,
                meta: t_meta,
                url: t_url,
                excerpt: t_content,
            }) catch return ReachError.OutOfMemory;
        }

        let digest = sha256Hex(alloc, body) catch return ReachError.OutOfMemory;
        defer digest.deinit();

        const elapsed = monotonicMs() - t0_ms;

        let cached_copy = buildSuccessJson(
            alloc, "v2ex", norm_target, api_url.asSlice(), true, 0,
            digest.asSlice(), title_out.asSlice(), summary_out.asSlice(), md.asSlice(), items.asSlice(),
        )?;
        defer cached_copy.deinit();
        _.storeCache(cache_key, cached_copy.asSlice(), now_sec)?;

        return buildSuccessJson(
            alloc, "v2ex", norm_target, api_url.asSlice(), false, elapsed,
            digest.asSlice(), title_out.asSlice(), summary_out.asSlice(), md.asSlice(), items.asSlice(),
        );
    }

    fn queryHackerNews(
        *_,
        alloc: std.mem.Allocator,
        norm_target: string,
        cache_key: string,
        now_sec: i64,
        t0_ms: i64,
    ): OwnedStr! {
        const top_url = "https://hacker-news.firebaseio.com/v0/topstories.json";
        _.recordDomainFetch(top_url);
        let ids_raw = fetchHttpsGet(alloc, top_url) catch {
            return buildErrorJson(alloc, "hackernews_fetch_failed", "hackernews", norm_target);
        };
        defer ids_raw.deinit();
        _.live_fetches += 1;

        // Parse top 5 story IDs from JSON array `[id1, id2, ...]`
        let story_ids: [5]u64 = [0; 5];
        let id_count: usize = 0;
        const s = ids_raw.asSlice();
        let i: usize = 0;
        while (i < s.len && id_count < 5) {
            if (s[i] >= '0' && s[i] <= '9') {
                let id_val: u64 = 0;
                while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {
                    id_val = id_val * 10 + ((s[i] - '0') as u64);
                }
                if (id_val > 0) {
                    story_ids[id_count] = id_val;
                    id_count += 1;
                }
            } else {
                i += 1;
            }
        }

        let items = ManagedVec<ReachItem>.init(alloc);
        defer freeItems(&items);

        let md = OwnedStr.init(alloc);
        defer md.deinit();
        md.appendSlice("# Hacker News Top Stories\n") catch return ReachError.OutOfMemory;

        let k: usize = 0;
        while (k < id_count) : (k += 1) {
            let item_url = OwnedStr.init(alloc);
            defer item_url.deinit();
            item_url.appendSlice("https://hacker-news.firebaseio.com/v0/item/") catch return ReachError.OutOfMemory;
            appendU64(&item_url, story_ids[k])?;
            item_url.appendSlice(".json") catch return ReachError.OutOfMemory;

            let maybe_item = fetchHttpsGet(alloc, item_url.asSlice()) catch null;
            if (maybe_item != null) {
                let owned_item = maybe_item.?;
                defer owned_item.deinit();
                const ibody = owned_item.asSlice();

                let st_title = extractJsonStrAtDepth(alloc, ibody, "title", 1, 240)?;
                errdefer st_title.deinit();
                let st_url = extractJsonStrAtDepth(alloc, ibody, "url", 1, 300)?;
                errdefer st_url.deinit();
                let st_by = extractJsonStrAtDepth(alloc, ibody, "by", 1, 64)?;
                defer st_by.deinit();
                const score = extractJsonU64AtDepth(ibody, "score", 1);
                const descendants = extractJsonU64AtDepth(ibody, "descendants", 1);

                let st_meta = OwnedStr.init(alloc);
                errdefer st_meta.deinit();
                st_meta.appendSlice("score=") catch return ReachError.OutOfMemory;
                appendU64(&st_meta, score)?;
                st_meta.appendSlice(" comments=") catch return ReachError.OutOfMemory;
                appendU64(&st_meta, descendants)?;
                if (st_by.length() > 0) {
                    st_meta.appendSlice(" by=") catch return ReachError.OutOfMemory;
                    st_meta.appendSlice(st_by.asSlice()) catch return ReachError.OutOfMemory;
                }

                let st_exc = OwnedStr.init(alloc);
                errdefer st_exc.deinit();
                st_exc.appendSlice("https://news.ycombinator.com/item?id=") catch return ReachError.OutOfMemory;
                appendU64(&st_exc, story_ids[k])?;

                md.appendSlice("\n- ") catch return ReachError.OutOfMemory;
                md.appendSlice(st_title.asSlice()) catch return ReachError.OutOfMemory;
                md.appendSlice(" (") catch return ReachError.OutOfMemory;
                md.appendSlice(st_meta.asSlice()) catch return ReachError.OutOfMemory;
                md.appendByte(')') catch return ReachError.OutOfMemory;

                items.push(ReachItem{
                    title: st_title,
                    meta: st_meta,
                    url: st_url,
                    excerpt: st_exc,
                }) catch return ReachError.OutOfMemory;
            }
        }

        let summary = OwnedStr.init(alloc);
        defer summary.deinit();
        summary.appendSlice("Fetched ") catch return ReachError.OutOfMemory;
        appendU64(&summary, items.length() as u64)?;
        summary.appendSlice(" Hacker News top stories") catch return ReachError.OutOfMemory;

        let digest = sha256Hex(alloc, md.asSlice()) catch return ReachError.OutOfMemory;
        defer digest.deinit();

        const elapsed = monotonicMs() - t0_ms;

        let cached_copy = buildSuccessJson(
            alloc, "hackernews", norm_target, "https://news.ycombinator.com/", true, 0,
            digest.asSlice(), "Hacker News Top Stories", summary.asSlice(), md.asSlice(), items.asSlice(),
        )?;
        defer cached_copy.deinit();
        _.storeCache(cache_key, cached_copy.asSlice(), now_sec)?;

        return buildSuccessJson(
            alloc, "hackernews", norm_target, "https://news.ycombinator.com/", false, elapsed,
            digest.asSlice(), "Hacker News Top Stories", summary.asSlice(), md.asSlice(), items.asSlice(),
        );
    }

    fn queryWeb(
        *_,
        alloc: std.mem.Allocator,
        url: string,
        cache_key: string,
        now_sec: i64,
        t0_ms: i64,
    ): OwnedStr! {
        if (!isSafePublicHttpsUrl(url)) {
            _.blocked_queries += 1;
            return buildErrorJson(alloc, "blocked_unsafe_url", "web", url);
        }

        _.recordDomainFetch(url);
        let raw = fetchHttpsGet(alloc, url) catch {
            return buildErrorJson(alloc, "web_fetch_failed", "web", url);
        };
        defer raw.deinit();
        _.live_fetches += 1;

        const html = raw.asSlice();
        let title = extractHtmlTitle(alloc, html)?;
        defer title.deinit();
        let text = stripHtmlToReadableText(alloc, html, 1500)?;
        defer text.deinit();

        let digest = sha256Hex(alloc, html) catch return ReachError.OutOfMemory;
        defer digest.deinit();

        const display_title = if (title.length() > 0) title.asSlice() else url;

        let summary = OwnedStr.init(alloc);
        defer summary.deinit();
        const sum_len = if (text.length() < 240) text.length() else 240;
        summary.appendSlice(text.asSlice()[0..sum_len]) catch return ReachError.OutOfMemory;

        let md = OwnedStr.init(alloc);
        defer md.deinit();
        md.appendSlice("# ") catch return ReachError.OutOfMemory;
        md.appendSlice(display_title) catch return ReachError.OutOfMemory;
        md.appendSlice("\n\n") catch return ReachError.OutOfMemory;
        md.appendSlice(text.asSlice()) catch return ReachError.OutOfMemory;

        let items = ManagedVec<ReachItem>.init(alloc);
        defer freeItems(&items);

        let it_title = OwnedStr.fromSlice(alloc, display_title) catch return ReachError.OutOfMemory;
        errdefer it_title.deinit();
        let it_meta = OwnedStr.init(alloc);
        errdefer it_meta.deinit();
        it_meta.appendSlice("bytes=") catch return ReachError.OutOfMemory;
        appendU64(&it_meta, html.len as u64)?;
        let it_url = OwnedStr.fromSlice(alloc, url) catch return ReachError.OutOfMemory;
        errdefer it_url.deinit();
        let it_exc = OwnedStr.fromSlice(alloc, text.asSlice()) catch return ReachError.OutOfMemory;
        errdefer it_exc.deinit();

        items.push(ReachItem{
            title: it_title,
            meta: it_meta,
            url: it_url,
            excerpt: it_exc,
        }) catch return ReachError.OutOfMemory;

        const elapsed = monotonicMs() - t0_ms;

        let cached_copy = buildSuccessJson(
            alloc, "web", url, url, true, 0,
            digest.asSlice(), display_title, summary.asSlice(), md.asSlice(), items.asSlice(),
        )?;
        defer cached_copy.deinit();
        _.storeCache(cache_key, cached_copy.asSlice(), now_sec)?;

        return buildSuccessJson(
            alloc, "web", url, url, false, elapsed,
            digest.asSlice(), display_title, summary.asSlice(), md.asSlice(), items.asSlice(),
        );
    }

    /// Exports Reach 15-channel catalog & live 24h cache telemetry JSON.
    pub fn channelsJson(*_, alloc: std.mem.Allocator): OwnedStr! {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"cache_ttl_sec\":") catch return ReachError.OutOfMemory;
        appendI64(&out, CACHE_TTL_SEC)?;
        out.appendSlice(",\"cache_entries\":") catch return ReachError.OutOfMemory;
        appendU64(&out, _.cache.length() as u64)?;
        out.appendSlice(",\"cache_hits\":") catch return ReachError.OutOfMemory;
        appendU64(&out, _.cache_hits)?;
        out.appendSlice(",\"live_fetches\":") catch return ReachError.OutOfMemory;
        appendU64(&out, _.live_fetches)?;
        out.appendSlice(",\"proxy_configured\":") catch return ReachError.OutOfMemory;
        out.appendSlice(if (isProxyConfigured()) "true" else "false") catch return ReachError.OutOfMemory;
        out.appendSlice(",\"channels\":[") catch return ReachError.OutOfMemory;

        // 4 live cloud public channels
        out.appendSlice("{\"id\":\"github\",\"name\":\"GitHub Public API\",\"mode\":\"cloud_public\",\"status\":\"ready\",\"auth_required\":false,\"queries\":") catch return ReachError.OutOfMemory;
        appendU64(&out, _.github_queries)?;
        out.appendSlice("},") catch return ReachError.OutOfMemory;

        out.appendSlice("{\"id\":\"v2ex\",\"name\":\"V2EX Public API\",\"mode\":\"cloud_public\",\"status\":\"ready\",\"auth_required\":false,\"queries\":") catch return ReachError.OutOfMemory;
        appendU64(&out, _.v2ex_queries)?;
        out.appendSlice("},") catch return ReachError.OutOfMemory;

        out.appendSlice("{\"id\":\"hackernews\",\"name\":\"Hacker News Firebase API\",\"mode\":\"cloud_public\",\"status\":\"ready\",\"auth_required\":false,\"queries\":") catch return ReachError.OutOfMemory;
        appendU64(&out, _.hackernews_queries)?;
        out.appendSlice("},") catch return ReachError.OutOfMemory;

        out.appendSlice("{\"id\":\"web\",\"name\":\"Public HTTPS Web Reader\",\"mode\":\"cloud_public\",\"status\":\"ready\",\"auth_required\":false,\"queries\":") catch return ReachError.OutOfMemory;
        appendU64(&out, _.web_queries)?;
        out.appendSlice("},") catch return ReachError.OutOfMemory;

        // 4 media & finance channels (Bilibili, YouTube, Xiaoyuzhou, Xueqiu)
        out.appendSlice("{\"id\":\"bilibili\",\"name\":\"Bilibili Public API\",\"mode\":\"cloud_public\",\"status\":\"ready\",\"auth_required\":false,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"youtube\",\"name\":\"YouTube Official oEmbed\",\"mode\":\"cloud_public\",\"status\":\"ready\",\"auth_required\":false,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"xiaoyuzhou\",\"name\":\"Xiaoyuzhou Podcast\",\"mode\":\"cloud_public\",\"status\":\"ready\",\"auth_required\":false,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"xueqiu\",\"name\":\"Xueqiu Finance\",\"mode\":\"cloud_or_login\",\"status\":\"ready\",\"auth_required\":false,\"queries\":0},") catch return ReachError.OutOfMemory;

        // 7 social & job channels (Reddit public JSON + cookie/proxy/Live Takeover compliance-first)
        out.appendSlice("{\"id\":\"reddit\",\"name\":\"Reddit Public/Auth\",\"mode\":\"cloud_or_login\",\"status\":\"ready\",\"auth_required\":false,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"xiaohongshu\",\"name\":\"Xiaohongshu\",\"mode\":\"edge_live_takeover\",\"status\":\"requires_human_login\",\"auth_required\":true,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"boss\",\"name\":\"BOSS Zhipin\",\"mode\":\"edge_live_takeover\",\"status\":\"requires_human_login\",\"auth_required\":true,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"twitter\",\"name\":\"X / Twitter\",\"mode\":\"edge_live_takeover\",\"status\":\"requires_human_login\",\"auth_required\":true,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"linkedin\",\"name\":\"LinkedIn\",\"mode\":\"edge_live_takeover\",\"status\":\"requires_human_login\",\"auth_required\":true,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"instagram\",\"name\":\"Instagram\",\"mode\":\"edge_live_takeover\",\"status\":\"requires_human_login\",\"auth_required\":true,\"queries\":0},") catch return ReachError.OutOfMemory;
        out.appendSlice("{\"id\":\"facebook\",\"name\":\"Facebook\",\"mode\":\"edge_live_takeover\",\"status\":\"requires_human_login\",\"auth_required\":true,\"queries\":0}") catch return ReachError.OutOfMemory;

        out.appendSlice("]}") catch return ReachError.OutOfMemory;
        return out;
    }
}

// ============================================================================
// Target Normalizers
// ============================================================================

fn normalizeGithubTarget(out: *OwnedStr, target: string): void! {
    let s = trimSpaces(target);
    if (startsWithIgnoreCase(s, "https://github.com/")) {
        s = s[19..];
    } else if (startsWithIgnoreCase(s, "http://github.com/")) {
        s = s[18..];
    } else if (startsWithIgnoreCase(s, "github.com/")) {
        s = s[11..];
    }
    if (endsWith(s, ".git")) {
        s = s[0 .. s.len - 4];
    }
    while (s.len > 0 && s[s.len - 1] == '/') {
        s = s[0 .. s.len - 1];
    }
    // Keep only owner/repo segment if extra path segments exist (e.g. /tree/main).
    if (slash1 := indexOfChar(s, '/', 0)) {
        if (slash2 := indexOfChar(s, '/', slash1 + 1)) {
            s = s[0..slash2];
        }
    }
    out.appendSlice(s) catch return ReachError.OutOfMemory;
}

fn isValidGithubRepoSlug(slug: string): bool {
    if (slug.len < 3 || slug.len > 200) return false;
    const slash = indexOfChar(slug, '/', 0) ?? return false;
    if (slash == 0 || slash + 1 >= slug.len) return false;
    if (indexOfChar(slug, '/', slash + 1) != null) return false;
    const owner = slug[0..slash];
    const repo = slug[slash + 1 ..];
    if (std.mem.eql(u8, owner, ".") || std.mem.eql(u8, owner, "..")) return false;
    if (std.mem.eql(u8, repo, ".") || std.mem.eql(u8, repo, "..")) return false;
    let i: usize = 0;
    while (i < slug.len) : (i += 1) {
        if (i != slash && !isSafeSlugChar(slug[i])) return false;
    }
    return true;
}

fn normalizeV2exTarget(out: *OwnedStr, target: string): void! {
    let s = trimSpaces(target);
    if (s.len == 0 || std.mem.eql(u8, s, "v2ex") || std.mem.eql(u8, s, "hot")) {
        out.appendSlice("hot") catch return ReachError.OutOfMemory;
        return;
    }
    if (startsWithIgnoreCase(s, "v2ex ")) {
        s = trimSpaces(s[5..]);
    }
    // Extract numeric ID from v2ex.com/t/<id>
    let i: usize = 0;
    while (i + 3 < s.len) : (i += 1) {
        if (s[i] == '/' && s[i + 1] == 't' && s[i + 2] == '/') {
            let p = i + 3;
            const id_start = p;
            while (p < s.len && s[p] >= '0' && s[p] <= '9') : (p += 1) {}
            if (p > id_start) {
                out.appendSlice(s[id_start..p]) catch return ReachError.OutOfMemory;
                return;
            }
        }
    }
    if (s.len == 0) {
        out.appendSlice("hot") catch return ReachError.OutOfMemory;
        return;
    }
    out.appendSlice(s) catch return ReachError.OutOfMemory;
}
