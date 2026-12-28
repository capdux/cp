// Origin: Promoted from /data/dev/capflow/src/reach/channelsSocial.cp (MIT, Agent-Reach pure CP Strict-RAII)
// @agent/reach — 7 Social & Job Platform Channels (Agent-Reach Parity).
// Pure Safe CP (Strict-RAII compliant: zero raw alloc/dupe/free, zero var, zero zig{}, zero anyopaque).
// Channels: xiaohongshu, boss, reddit, twitter, linkedin, instagram, facebook.
// Compliance-first: NEVER attempts anti-bot/auth bypass; emits structured `requires_human_login: true`
// when lawful user cookies are absent or when a login wall / 401 / 403 / 429 is encountered.

const std = @import("std");
import { OwnedStr, OwnedBytes, ManagedVec } from "cap:col/raiiContainers";
import { ReachError, isSafePublicHttpsUrl, MAX_FETCH_BYTES, sha256Hex, readProxyEnv } from "./reachEngine.cp";

const MAX_COOKIE_LEN: usize = 4096;
const MAX_URL_LEN: usize = 1024;
const O_WRONLY: i32 = 1;
const CLOCK_MONOTONIC: i32 = 1;

pub const HUMAN_LOGIN_HINT: string =
    "请通过实时画面流扫码接管（Live Takeover）、本机开源客户端、200元家庭路由器或付费住宅IP代理提供合法访问。";

@c struct SocialTimespec {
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
@c extern fn clock_gettime(clk_id: i32, tp: *SocialTimespec): i32;

fn monotonicMs(): i64 {
    let ts = SocialTimespec{ tv_sec: 0, tv_nsec: 0 };
    return if (unsafe { clock_gettime(CLOCK_MONOTONIC, &ts) } == 0) ts.tv_sec * 1000 + @divTrunc(ts.tv_nsec, 1000000) else 0;
}

fn copyZ(comptime N: usize, s: string): [N]u8 {
    let buf: [N]u8 = [0; N];
    const n = if (s.len < N - 1) s.len else N - 1;
    @memcpy(buf[0..n], s[0..n]);
    return buf;
}

// ============================================================================
// String & Encoding Helpers
// ============================================================================

fn toLowerAscii(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }
fn isSpace(c: u8): bool { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

fn trimSpaces(s: string): string {
    let start: usize = 0;
    while (start < s.len && isSpace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn eqlIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn startsWith(s: string, prefix: string): bool {
    return s.len >= prefix.len && std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn startsWithIgnoreCase(s: string, prefix: string): bool {
    return s.len >= prefix.len && eqlIgnoreCase(s[0..prefix.len], prefix);
}

fn containsIgnoreCase(haystack: string, needle: string): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

/// Checks whether `target` references `domain` on a clean host boundary
/// (prevents false positives such as matching `x.com` inside `v2ex.com`).
fn containsDomainHost(target: string, domain: string): bool {
    if (target.len < domain.len) return false;
    let i: usize = 0;
    while (i + domain.len <= target.len) : (i += 1) {
        if (eqlIgnoreCase(target[i .. i + domain.len], domain)) {
            const left_ok = (i == 0) || (target[i - 1] == '/') || (target[i - 1] == '.');
            const end = i + domain.len;
            const right_ok = (end == target.len) || (target[end] == '/') || (target[end] == '?') || (target[end] == '#') || (target[end] == ':');
            if (left_ok && right_ok) return true;
        }
    }
    return false;
}

fn isSafeHandleChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
}

fn isSingleAsciiSlug(s: string): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isSafeHandleChar(s[i])) return false;
    }
    return true;
}

fn hexDigitUpper(v: u8): u8 { return if (v < 10) ('0' + v) else ('A' + (v - 10)); }

fn appendPercentEncoded(out: *OwnedStr, s: string): void! {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isSafeHandleChar(c) || c == '~') {
            out.appendByte(c) catch return ReachError.OutOfMemory;
        } else {
            out.appendByte('%') catch return ReachError.OutOfMemory;
            out.appendByte(hexDigitUpper((c >> 4) & 0x0F)) catch return ReachError.OutOfMemory;
            out.appendByte(hexDigitUpper(c & 0x0F)) catch return ReachError.OutOfMemory;
        }
    }
}

fn appendSanitizedSlug(out: *OwnedStr, s: string): void! {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isSafeHandleChar(c)) {
            out.appendByte(c) catch return ReachError.OutOfMemory;
        } else if (c == '/' || c == '?' || c == '#' || isSpace(c)) {
            break;
        }
    }
}

fn isValidCookieHeader(cookie: string): bool {
    if (cookie.len == 0 || cookie.len > MAX_COOKIE_LEN) return false;
    let i: usize = 0;
    while (i < cookie.len) : (i += 1) {
        if (cookie[i] < 0x20 || cookie[i] == 0x7F) return false;
    }
    return true;
}

// ============================================================================
// Channel Classification & Canonical URL Builder
// ============================================================================

fn normalizeChannelName(ch: string): string {
    const t = trimSpaces(ch);
    if (eqlIgnoreCase(t, "xiaohongshu") || eqlIgnoreCase(t, "xhs")) return "xiaohongshu";
    if (eqlIgnoreCase(t, "boss") || eqlIgnoreCase(t, "zhipin")) return "boss";
    if (eqlIgnoreCase(t, "reddit")) return "reddit";
    if (eqlIgnoreCase(t, "twitter") || eqlIgnoreCase(t, "x")) return "twitter";
    if (eqlIgnoreCase(t, "linkedin")) return "linkedin";
    if (eqlIgnoreCase(t, "instagram") || eqlIgnoreCase(t, "ig")) return "instagram";
    if (eqlIgnoreCase(t, "facebook") || eqlIgnoreCase(t, "fb")) return "facebook";
    return "";
}

/// Returns true if `ch` is one of the 7 supported social & job channels.
pub fn isSocialChannel(ch: string): bool {
    const t = trimSpaces(ch);
    return eqlIgnoreCase(t, "xiaohongshu") || eqlIgnoreCase(t, "boss") ||
        eqlIgnoreCase(t, "reddit") || eqlIgnoreCase(t, "twitter") ||
        eqlIgnoreCase(t, "linkedin") || eqlIgnoreCase(t, "instagram") ||
        eqlIgnoreCase(t, "facebook");
}

/// Detects one of the 7 social/job channels from a URL, subreddit, or target string.
pub fn detectSocialChannelFromTarget(target: string): string {
    const t = trimSpaces(target);
    if (t.len == 0) return "";
    if (containsDomainHost(t, "xiaohongshu.com") || containsDomainHost(t, "xhslink.com")) return "xiaohongshu";
    if (containsDomainHost(t, "zhipin.com")) return "boss";
    if (containsDomainHost(t, "reddit.com") || startsWithIgnoreCase(t, "r/") || startsWithIgnoreCase(t, "/r/")) return "reddit";
    if (containsDomainHost(t, "twitter.com") || containsDomainHost(t, "x.com")) return "twitter";
    if (containsDomainHost(t, "linkedin.com")) return "linkedin";
    if (containsDomainHost(t, "instagram.com")) return "instagram";
    if (containsDomainHost(t, "facebook.com") || containsDomainHost(t, "fb.com")) return "facebook";
    return "";
}

fn buildPrefixedUrl(alloc: std.mem.Allocator, prefix: string, body: string, suffix: string, mode: u8): OwnedStr! {
    // mode: 0=raw, 1=slug, 2=percent-encoded
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    out.appendSlice(prefix) catch return ReachError.OutOfMemory;
    if (mode == 0) {
        out.appendSlice(body) catch return ReachError.OutOfMemory;
    } else if (mode == 1) {
        appendSanitizedSlug(&out, body)?;
    } else {
        appendPercentEncoded(&out, body)?;
    }
    if (suffix.len > 0) out.appendSlice(suffix) catch return ReachError.OutOfMemory;
    return out;
}

/// Normalizes URLs, `@handles`, `r/subreddits`, and search queries into clean canonical `https://...` URLs.
pub fn buildCanonicalSocialUrl(alloc: std.mem.Allocator, channel: string, target: string): OwnedStr! {
    const ch = normalizeChannelName(channel);
    const t = trimSpaces(target);

    if (startsWithIgnoreCase(t, "https://")) return buildPrefixedUrl(alloc, "https://", t[8..], "", 0);
    if (startsWithIgnoreCase(t, "http://")) return buildPrefixedUrl(alloc, "https://", t[7..], "", 0);

    if (std.mem.eql(u8, ch, "reddit")) {
        if (t.len == 0) return buildPrefixedUrl(alloc, "https://www.reddit.com/", "", "", 0);
        if (startsWithIgnoreCase(t, "/r/")) return buildPrefixedUrl(alloc, "https://www.reddit.com/r/", t[3..], "", 1);
        if (startsWithIgnoreCase(t, "r/")) return buildPrefixedUrl(alloc, "https://www.reddit.com/r/", t[2..], "", 1);
        if (startsWithIgnoreCase(t, "u/")) return buildPrefixedUrl(alloc, "https://www.reddit.com/user/", t[2..], "", 1);
        if (isSingleAsciiSlug(t)) return buildPrefixedUrl(alloc, "https://www.reddit.com/r/", t, "", 0);
        return buildPrefixedUrl(alloc, "https://www.reddit.com/search/?q=", t, "", 2);
    }
    if (std.mem.eql(u8, ch, "twitter")) {
        if (t.len == 0) return buildPrefixedUrl(alloc, "https://x.com/", "", "", 0);
        if (t[0] == '@' && t.len > 1) return buildPrefixedUrl(alloc, "https://x.com/", t[1..], "", 1);
        if (isSingleAsciiSlug(t)) return buildPrefixedUrl(alloc, "https://x.com/", t, "", 0);
        return buildPrefixedUrl(alloc, "https://x.com/search?q=", t, "", 2);
    }
    if (std.mem.eql(u8, ch, "xiaohongshu")) {
        if (t.len == 0) return buildPrefixedUrl(alloc, "https://www.xiaohongshu.com/", "", "", 0);
        if (t[0] == '@' && t.len > 1) return buildPrefixedUrl(alloc, "https://www.xiaohongshu.com/user/profile/", t[1..], "", 1);
        return buildPrefixedUrl(alloc, "https://www.xiaohongshu.com/search_result?keyword=", t, "", 2);
    }
    if (std.mem.eql(u8, ch, "boss")) {
        if (t.len == 0) return buildPrefixedUrl(alloc, "https://www.zhipin.com/", "", "", 0);
        return buildPrefixedUrl(alloc, "https://www.zhipin.com/web/geek/job?query=", t, "", 2);
    }
    if (std.mem.eql(u8, ch, "linkedin")) {
        if (t.len == 0) return buildPrefixedUrl(alloc, "https://www.linkedin.com/", "", "", 0);
        if (t[0] == '@' && t.len > 1) return buildPrefixedUrl(alloc, "https://www.linkedin.com/in/", t[1..], "", 1);
        if (startsWithIgnoreCase(t, "in/") && t.len > 3) return buildPrefixedUrl(alloc, "https://www.linkedin.com/in/", t[3..], "", 1);
        if (startsWithIgnoreCase(t, "company/") && t.len > 8) return buildPrefixedUrl(alloc, "https://www.linkedin.com/company/", t[8..], "", 1);
        return buildPrefixedUrl(alloc, "https://www.linkedin.com/search/results/all/?keywords=", t, "", 2);
    }
    if (std.mem.eql(u8, ch, "instagram")) {
        if (t.len == 0) return buildPrefixedUrl(alloc, "https://www.instagram.com/", "", "", 0);
        if (t[0] == '@' && t.len > 1) return buildPrefixedUrl(alloc, "https://www.instagram.com/", t[1..], "/", 1);
        if (isSingleAsciiSlug(t)) return buildPrefixedUrl(alloc, "https://www.instagram.com/", t, "/", 0);
        return buildPrefixedUrl(alloc, "https://www.instagram.com/explore/tags/", t, "/", 2);
    }
    if (std.mem.eql(u8, ch, "facebook")) {
        if (t.len == 0) return buildPrefixedUrl(alloc, "https://www.facebook.com/", "", "", 0);
        if (t[0] == '@' && t.len > 1) return buildPrefixedUrl(alloc, "https://www.facebook.com/", t[1..], "", 1);
        if (isSingleAsciiSlug(t)) return buildPrefixedUrl(alloc, "https://www.facebook.com/", t, "", 0);
        return buildPrefixedUrl(alloc, "https://www.facebook.com/search/top/?q=", t, "", 2);
    }
    return ReachError.InvalidTarget;
}

fn extractRedditSubreddit(canonical_url: string): string {
    let rest: string = "";
    if (startsWithIgnoreCase(canonical_url, "https://www.reddit.com/r/")) {
        rest = canonical_url[25..];
    } else if (startsWithIgnoreCase(canonical_url, "https://old.reddit.com/r/")) {
        rest = canonical_url[25..];
    } else if (startsWithIgnoreCase(canonical_url, "https://reddit.com/r/")) {
        rest = canonical_url[21..];
    } else {
        return "";
    }
    let end: usize = 0;
    while (end < rest.len && isSafeHandleChar(rest[end])) : (end += 1) {}
    if (end == 0) return "";
    if (rest.len > end + 1 && startsWithIgnoreCase(rest[end..], "/comments/")) return "";
    return rest[0..end];
}

// ============================================================================
// Zero-Shell POSIX pipe + fork + execv("/usr/bin/curl") Fetcher
// ============================================================================

struct HttpFetchResult {
    body: OwnedBytes,
    status_code: u16,
    pub fn deinit(*_) { _.body.deinit(); }
}

fn parseTrailingStatusCode(buf: []const u8): struct { body_len: usize, status_code: u16 } {
    if (buf.len >= 4) {
        const n = buf.len;
        const c0 = buf[n - 3];
        const c1 = buf[n - 2];
        const c2 = buf[n - 1];
        if (buf[n - 4] == '\n' && c0 >= '0' && c0 <= '9' && c1 >= '0' && c1 <= '9' && c2 >= '0' && c2 <= '9') {
            const code: u16 = ((c0 - '0') as u16) * 100 + ((c1 - '0') as u16) * 10 + ((c2 - '0') as u16);
            return .{ .body_len = n - 4, .status_code = code };
        }
    }
    return .{ .body_len = buf.len, .status_code = if (buf.len > 0) 200 else 0 };
}

fn fetchHttpsWithCookie(alloc: std.mem.Allocator, url: string, cookie_header: string): HttpFetchResult! {
    if (!isSafePublicHttpsUrl(url) || url.len > MAX_URL_LEN) return ReachError.BlockedUrl;
    const has_cookie = cookie_header.len > 0;
    if (has_cookie && !isValidCookieHeader(cookie_header)) return ReachError.InvalidTarget;

    let fds: [2]i32 = [0, 0];
    if (unsafe { pipe(&fds) } != 0) return ReachError.SpawnFailed;

    // Async-signal-safe null-terminated stack buffers before fork().
    let bin_z = copyZ(32, "/usr/bin/curl");
    let a_silent = copyZ(16, "--silent");
    let a_loc = copyZ(16, "--location");
    let a_maxr = copyZ(16, "--max-redirs");
    let a_maxr_v = copyZ(8, "3");
    let a_maxt = copyZ(16, "--max-time");
    let a_maxt_v = copyZ(8, "6");
    let a_maxfs = copyZ(24, "--max-filesize");
    let a_maxfs_v = copyZ(16, "262144");
    let a_ua_flag = copyZ(8, "-A");
    let a_ua = copyZ(48, "Cap-Reach/0.1 (https://capdux.dev)");
    let a_w_flag = copyZ(8, "-w");
    let a_w_fmt = copyZ(24, "\n%{http_code}");
    let a_h_flag = copyZ(8, "-H");
    let a_proxy_flag = copyZ(16, "--proxy");
    let a_dd = copyZ(8, "--");
    let devnull_z = copyZ(16, "/dev/null");

    let a_cookie_hdr: [4128]u8 = [0; 4128];
    if (has_cookie) {
        const pfx = "Cookie: ";
        @memcpy(a_cookie_hdr[0..pfx.len], pfx);
        @memcpy(a_cookie_hdr[pfx.len .. pfx.len + cookie_header.len], cookie_header);
    }

    let a_proxy_val: [512]u8 = [0; 512];
    const has_proxy = readProxyEnv(&a_proxy_val) > 0;

    let a_url: [1040]u8 = [0; 1040];
    @memcpy(a_url[0..url.len], url);

    const pid = unsafe { fork() };
    if (pid < 0) {
        unsafe { * = close(fds[0]); * = close(fds[1]); }
        return ReachError.SpawnFailed;
    }

    if (pid == 0) {
        unsafe {
            * = close(fds[0]);
            * = dup2(fds[1], 1);
            if (fds[1] > 2) * = close(fds[1]);
            const dn = open(@ptrCast(&devnull_z), O_WRONLY, 0);
            if (dn >= 0) {
                * = dup2(dn, 2);
                if (dn > 2) * = close(dn);
            }
            let argv: [22](cstr?) = [null; 22];
            let k: usize = 0;
            argv[k] = @ptrCast(&bin_z); k += 1;
            argv[k] = @ptrCast(&a_silent); k += 1;
            argv[k] = @ptrCast(&a_loc); k += 1;
            argv[k] = @ptrCast(&a_maxr); k += 1;
            argv[k] = @ptrCast(&a_maxr_v); k += 1;
            argv[k] = @ptrCast(&a_maxt); k += 1;
            argv[k] = @ptrCast(&a_maxt_v); k += 1;
            argv[k] = @ptrCast(&a_maxfs); k += 1;
            argv[k] = @ptrCast(&a_maxfs_v); k += 1;
            argv[k] = @ptrCast(&a_ua_flag); k += 1;
            argv[k] = @ptrCast(&a_ua); k += 1;
            argv[k] = @ptrCast(&a_w_flag); k += 1;
            argv[k] = @ptrCast(&a_w_fmt); k += 1;
            if (has_cookie) {
                argv[k] = @ptrCast(&a_h_flag); k += 1;
                argv[k] = @ptrCast(&a_cookie_hdr); k += 1;
            }
            if (has_proxy) {
                argv[k] = @ptrCast(&a_proxy_flag); k += 1;
                argv[k] = @ptrCast(&a_proxy_val); k += 1;
            }
            argv[k] = @ptrCast(&a_dd); k += 1;
            argv[k] = @ptrCast(&a_url); k += 1;
            * = execv(@ptrCast(&bin_z), @ptrCast(&argv));
            _exit(127);
        }
    }

    unsafe { * = close(fds[1]); }

    let raw = OwnedBytes.init(alloc);
    errdefer raw.deinit();
    let chunk: [4096]u8 = [0; 4096];
    let read_done = false;
    while (!read_done) {
        const n = unsafe { std.c.read(fds[0], &chunk, chunk.len) };
        if (n <= 0) {
            read_done = true;
        } else {
            const got = @as(usize, @intCast(n));
            if (raw.length() < MAX_FETCH_BYTES) {
                const remain = MAX_FETCH_BYTES - raw.length();
                const take = if (got < remain) got else remain;
                raw.appendSlice(chunk[0..take]) catch {
                    unsafe { * = close(fds[0]); }
                    let st_oom: i32 = 0;
                    unsafe { * = waitpid(pid, &st_oom, 0); }
                    return ReachError.OutOfMemory;
                };
            } else {
                read_done = true;
            }
        }
    }

    unsafe { * = close(fds[0]); }
    let status: i32 = 0;
    unsafe { * = waitpid(pid, &status, 0); }

    const parsed = parseTrailingStatusCode(raw.asSlice());
    if (parsed.status_code == 0 && parsed.body_len == 0) return ReachError.FetchFailed;

    let body = OwnedBytes.init(alloc);
    errdefer body.deinit();
    if (parsed.body_len > 0) body.appendSlice(raw.asSlice()[0..parsed.body_len]) catch return ReachError.OutOfMemory;
    raw.deinit();
    return HttpFetchResult{ body: body, status_code: parsed.status_code };
}

// ============================================================================
// Pure-CP JSON & HTML Helpers
// ============================================================================

fn appendJsonEscaped(out: *OwnedStr, s: string): void! {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') { out.appendSlice("\\\"") catch return ReachError.OutOfMemory; }
        else if (c == '\\') { out.appendSlice("\\\\") catch return ReachError.OutOfMemory; }
        else if (c == '\n') { out.appendSlice("\\n") catch return ReachError.OutOfMemory; }
        else if (c == '\r') { out.appendSlice("\\r") catch return ReachError.OutOfMemory; }
        else if (c == '\t') { out.appendSlice("\\t") catch return ReachError.OutOfMemory; }
        else if (c < 0x20) { out.appendByte(' ') catch return ReachError.OutOfMemory; }
        else { out.appendByte(c) catch return ReachError.OutOfMemory; }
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

fn appendInt(out: *OwnedStr, v: i64): void! {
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

fn decodeJsonStringAt(alloc: std.mem.Allocator, json: string, start_idx: usize, max_bytes: usize): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i = start_idx;
    while (i < json.len && out.length() < max_bytes) {
        const c = json[i];
        if (c == '"') break;
        if (c == '\\' && i + 1 < json.len) {
            const nxt = json[i + 1];
            if (nxt == 'n') { out.appendByte('\n') catch return ReachError.OutOfMemory; i += 2; }
            else if (nxt == 'r') { out.appendByte('\r') catch return ReachError.OutOfMemory; i += 2; }
            else if (nxt == 't') { out.appendByte('\t') catch return ReachError.OutOfMemory; i += 2; }
            else if (nxt == 'u' && i + 5 < json.len) {
                const h0 = hexVal(json[i + 2]);
                const h1 = hexVal(json[i + 3]);
                const h2 = hexVal(json[i + 4]);
                const h3 = hexVal(json[i + 5]);
                if (h0 != null && h1 != null && h2 != null && h3 != null) {
                    const cp: u32 = ((h0.? as u32) << 12) | ((h1.? as u32) << 8) | ((h2.? as u32) << 4) | (h3.? as u32);
                    if (cp >= 0xD800 && cp <= 0xDFFF) { out.appendByte(' ') catch return ReachError.OutOfMemory; }
                    else { appendUtf8Codepoint(&out, cp)?; }
                    i += 6;
                } else { i += 2; }
            } else { out.appendByte(nxt) catch return ReachError.OutOfMemory; i += 2; }
        } else {
            out.appendByte(c) catch return ReachError.OutOfMemory;
            i += 1;
        }
    }
    return out;
}

fn findJsonKeyValuePos(json: string, key: string, target_depth: usize): usize? {
    let i: usize = 0;
    let depth: usize = 0;
    while (i < json.len) {
        const c = json[i];
        if (c == '{' || c == '[') { depth += 1; i += 1; continue; }
        if (c == '}' || c == ']') { if (depth > 0) depth -= 1; i += 1; continue; }
        if (c == '"') {
            const ks = i + 1;
            let j = ks;
            while (j < json.len) {
                if (json[j] == '\\' && j + 1 < json.len) { j += 2; continue; }
                if (json[j] == '"') break;
                j += 1;
            }
            if (j >= json.len) break;
            let p = j + 1;
            while (p < json.len && isSpace(json[p])) : (p += 1) {}
            if (j - ks == key.len && std.mem.eql(u8, json[ks..j], key) && p < json.len && json[p] == ':' && (target_depth == 0 || depth == target_depth)) {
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

fn extractJsonStrAtDepth(alloc: std.mem.Allocator, json: string, key: string, depth: usize, max_bytes: usize): OwnedStr! {
    if (pos := findJsonKeyValuePos(json, key, depth)) {
        if (pos < json.len && json[pos] == '"') return decodeJsonStringAt(alloc, json, pos + 1, max_bytes);
    }
    return OwnedStr.init(alloc);
}

fn extractJsonU64AtDepth(json: string, key: string, depth: usize): u64 {
    if (pos := findJsonKeyValuePos(json, key, depth)) {
        let p = pos;
        let val: u64 = 0;
        while (p < json.len && json[p] >= '0' && json[p] <= '9') : (p += 1) {
            val = val * 10 + ((json[p] - '0') as u64);
        }
        return val;
    }
    return 0;
}

struct ObjSlice { start: usize, end: usize }

fn nextJsonObjectInArray(json: string, scan_pos: usize): ObjSlice? {
    let i = scan_pos;
    while (i < json.len && json[i] != '{' && json[i] != ']') : (i += 1) {}
    if (i >= json.len || json[i] == ']') return null;
    const obj_start = i;
    let depth: usize = 0;
    let in_str = false;
    while (i < json.len) {
        const c = json[i];
        if (in_str) {
            if (c == '\\' && i + 1 < json.len) { i += 2; continue; }
            if (c == '"') in_str = false;
            i += 1;
            continue;
        }
        if (c == '"') { in_str = true; }
        else if (c == '{') { depth += 1; }
        else if (c == '}') {
            if (depth > 0) depth -= 1;
            if (depth == 0) return ObjSlice{ start: obj_start, end: i + 1 };
        }
        i += 1;
    }
    return null;
}

fn extractHtmlTitle(alloc: std.mem.Allocator, html: string): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i + 7 < html.len) : (i += 1) {
        if (startsWithIgnoreCase(html[i..], "<title")) {
            let open_end = i + 6;
            while (open_end < html.len && html[open_end] != '>') : (open_end += 1) {}
            if (open_end >= html.len) break;
            let close_pos = open_end + 1;
            while (close_pos + 8 <= html.len && !startsWithIgnoreCase(html[close_pos..], "</title>")) : (close_pos += 1) {}
            const raw = trimSpaces(html[open_end + 1 .. close_pos]);
            let j: usize = 0;
            let prev_sp = false;
            while (j < raw.len && out.length() < 240) : (j += 1) {
                if (isSpace(raw[j])) {
                    if (!prev_sp) { out.appendByte(' ') catch return ReachError.OutOfMemory; prev_sp = true; }
                } else {
                    out.appendByte(raw[j]) catch return ReachError.OutOfMemory; prev_sp = false;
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
    let prev_sp = true;
    while (i < html.len && out.length() < max_chars) {
        if (html[i] == '<') {
            if (startsWith(html[i..], "<!--")) {
                i += 4;
                while (i + 3 <= html.len && !startsWith(html[i..], "-->")) : (i += 1) {}
                if (i + 3 <= html.len) i += 3;
                continue;
            }
            if (startsWithIgnoreCase(html[i..], "<script")) {
                i += 7;
                while (i + 9 <= html.len && !startsWithIgnoreCase(html[i..], "</script>")) : (i += 1) {}
                if (i + 9 <= html.len) i += 9;
                continue;
            }
            if (startsWithIgnoreCase(html[i..], "<style")) {
                i += 6;
                while (i + 8 <= html.len && !startsWithIgnoreCase(html[i..], "</style>")) : (i += 1) {}
                if (i + 8 <= html.len) i += 8;
                continue;
            }
            while (i < html.len && html[i] != '>') : (i += 1) {}
            if (i < html.len) i += 1;
            if (!prev_sp && out.length() > 0 && out.length() < max_chars) {
                out.appendByte(' ') catch return ReachError.OutOfMemory;
                prev_sp = true;
            }
            continue;
        }
        const c = html[i];
        if (isSpace(c) || c < 0x20) {
            if (!prev_sp) { out.appendByte(' ') catch return ReachError.OutOfMemory; prev_sp = true; }
        } else {
            out.appendByte(c) catch return ReachError.OutOfMemory; prev_sp = false;
        }
        i += 1;
    }
    return out;
}

fn hasLoginWallMarkers(title: string, text: string): bool {
    if (containsIgnoreCase(title, "log in") || containsIgnoreCase(title, "login") ||
        containsIgnoreCase(title, "sign in") || containsIgnoreCase(title, "登录") ||
        containsIgnoreCase(title, "安全验证") || containsIgnoreCase(title, "just a moment") ||
        containsIgnoreCase(title, "verify you are human")) {
        return true;
    }
    return text.len < 600 && (containsIgnoreCase(text, "扫码登录") ||
        containsIgnoreCase(text, "please log in") || containsIgnoreCase(text, "sign in to continue") ||
        containsIgnoreCase(text, "verify you are human") || containsIgnoreCase(text, "captcha"));
}

// ============================================================================
// Unified Reach JSON Response Builders
// ============================================================================

struct SocialItem {
    title: OwnedStr,
    meta: OwnedStr,
    url: OwnedStr,
    excerpt: OwnedStr,
    pub fn deinit(*_) { _.title.deinit(); _.meta.deinit(); _.url.deinit(); _.excerpt.deinit(); }
}

fn freeSocialItems(items: *ManagedVec<SocialItem>) {
    let slice = items.asMutSlice();
    let i: usize = 0;
    while (i < slice.len) : (i += 1) { slice[i].deinit(); }
    items.deinit();
}

fn buildHumanLoginJson(alloc: std.mem.Allocator, channel: string, target: string, url: string): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    out.appendSlice("{\"ok\":false,\"requires_human_login\":true") catch return ReachError.OutOfMemory;
    appendJsonStrField(&out, "channel", channel, true)?;
    appendJsonStrField(&out, "target", target, true)?;
    appendJsonStrField(&out, "url", url, true)?;
    appendJsonStrField(&out, "error", "requires_human_login", true)?;
    appendJsonStrField(&out, "hint", HUMAN_LOGIN_HINT, true)?;
    out.appendByte('}') catch return ReachError.OutOfMemory;
    return out;
}

fn buildSocialErrorJson(alloc: std.mem.Allocator, err_code: string, channel: string, target: string, url: string): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    out.appendSlice("{\"ok\":false") catch return ReachError.OutOfMemory;
    appendJsonStrField(&out, "error", err_code, true)?;
    appendJsonStrField(&out, "channel", channel, true)?;
    appendJsonStrField(&out, "target", target, true)?;
    if (url.len > 0) appendJsonStrField(&out, "url", url, true)?;
    out.appendByte('}') catch return ReachError.OutOfMemory;
    return out;
}

fn buildSocialSuccessJson(
    alloc: std.mem.Allocator,
    channel: string,
    target: string,
    url: string,
    elapsed_ms: i64,
    sha256_hex: string,
    title: string,
    summary: string,
    markdown: string,
    items: []const SocialItem,
): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    out.appendSlice("{\"ok\":true") catch return ReachError.OutOfMemory;
    appendJsonStrField(&out, "channel", channel, true)?;
    appendJsonStrField(&out, "target", target, true)?;
    appendJsonStrField(&out, "url", url, true)?;
    out.appendSlice(",\"cached\":false,\"elapsed_ms\":") catch return ReachError.OutOfMemory;
    appendInt(&out, elapsed_ms)?;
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
// Reddit Public JSON Listing Parser & Main 7-Channel Dispatcher
// ============================================================================

/// Parses a Reddit Listing JSON payload (`/r/<sub>/hot.json?limit=6`) into the unified Reach JSON contract.
pub fn parseRedditListingJson(
    alloc: std.mem.Allocator,
    target: string,
    url: string,
    raw_json: string,
    elapsed_ms: i64,
): OwnedStr! {
    let items = ManagedVec<SocialItem>.init(alloc);
    defer freeSocialItems(&items);

    let md = OwnedStr.init(alloc);
    defer md.deinit();
    md.appendSlice("# Reddit Listing\n\n") catch return ReachError.OutOfMemory;

    if (children_pos := findJsonKeyValuePos(raw_json, "children", 0)) {
        let scan = if (children_pos < raw_json.len && raw_json[children_pos] == '[') children_pos + 1 else children_pos;
        while (items.length() < 6) {
            const child_slice = nextJsonObjectInArray(raw_json, scan) ?? break;
            scan = child_slice.end;
            const child_obj = raw_json[child_slice.start..child_slice.end];
            let post_obj = child_obj;
            if (data_pos := findJsonKeyValuePos(child_obj, "data", 1)) {
                if (data_slice := nextJsonObjectInArray(child_obj, data_pos)) {
                    post_obj = child_obj[data_slice.start..data_slice.end];
                }
            }

            let title = extractJsonStrAtDepth(alloc, post_obj, "title", 1, 240)?;
            errdefer title.deinit();
            if (title.length() == 0) { title.deinit(); continue; }

            const score = extractJsonU64AtDepth(post_obj, "score", 1);
            const num_comments = extractJsonU64AtDepth(post_obj, "num_comments", 1);
            let permalink = extractJsonStrAtDepth(alloc, post_obj, "permalink", 1, 320)?;
            defer permalink.deinit();

            let full_url = OwnedStr.init(alloc);
            errdefer full_url.deinit();
            if (startsWith(permalink.asSlice(), "https://")) {
                full_url.appendSlice(permalink.asSlice()) catch return ReachError.OutOfMemory;
            } else if (permalink.length() > 0 && permalink.asSlice()[0] == '/') {
                full_url.appendSlice("https://www.reddit.com") catch return ReachError.OutOfMemory;
                full_url.appendSlice(permalink.asSlice()) catch return ReachError.OutOfMemory;
            } else {
                full_url.appendSlice(url) catch return ReachError.OutOfMemory;
            }

            let excerpt = extractJsonStrAtDepth(alloc, post_obj, "selftext", 1, 240)?;
            errdefer excerpt.deinit();
            let meta = OwnedStr.init(alloc);
            errdefer meta.deinit();
            meta.appendSlice("score=") catch return ReachError.OutOfMemory;
            appendInt(&meta, score as i64)?;
            meta.appendSlice(" comments=") catch return ReachError.OutOfMemory;
            appendInt(&meta, num_comments as i64)?;

            md.appendSlice("- [") catch return ReachError.OutOfMemory;
            md.appendSlice(title.asSlice()) catch return ReachError.OutOfMemory;
            md.appendSlice("](") catch return ReachError.OutOfMemory;
            md.appendSlice(full_url.asSlice()) catch return ReachError.OutOfMemory;
            md.appendSlice(") (") catch return ReachError.OutOfMemory;
            md.appendSlice(meta.asSlice()) catch return ReachError.OutOfMemory;
            md.appendSlice(")\n") catch return ReachError.OutOfMemory;

            items.push(SocialItem{ title: title, meta: meta, url: full_url, excerpt: excerpt }) catch {
                title.deinit(); meta.deinit(); full_url.deinit(); excerpt.deinit();
                return ReachError.OutOfMemory;
            };
        }
    }

    let summary = OwnedStr.init(alloc);
    defer summary.deinit();
    summary.appendSlice("Fetched ") catch return ReachError.OutOfMemory;
    appendInt(&summary, items.length() as i64)?;
    summary.appendSlice(" Reddit posts.") catch return ReachError.OutOfMemory;

    let digest = sha256Hex(alloc, raw_json) catch return ReachError.OutOfMemory;
    defer digest.deinit();

    return buildSocialSuccessJson(alloc, "reddit", target, url, elapsed_ms, digest.asSlice(), "Reddit Hot Listing", summary.asSlice(), md.asSlice(), items.asSlice());
}

/// Dispatches a query for any of the 7 social/job channels with compliance-first `requires_human_login`.
pub fn dispatchSocialChannelJson(
    alloc: std.mem.Allocator,
    channel: string,
    target: string,
    cookie_header: string,
): OwnedStr! {
    let ch = normalizeChannelName(channel);
    if (ch.len == 0) ch = detectSocialChannelFromTarget(target);
    if (ch.len == 0) return buildSocialErrorJson(alloc, "unsupported_social_channel", channel, target, "");

    let canonical_url = buildCanonicalSocialUrl(alloc, ch, target) catch {
        return buildSocialErrorJson(alloc, "invalid_social_target", ch, target, "");
    };
    defer canonical_url.deinit();

    if (!isSafePublicHttpsUrl(canonical_url.asSlice())) {
        return buildSocialErrorJson(alloc, "blocked_unsafe_url", ch, target, canonical_url.asSlice());
    }

    const t0 = monotonicMs();

    // Branch 1: Reddit public subreddit JSON (no cookie required unless 401/403/429).
    if (std.mem.eql(u8, ch, "reddit") && cookie_header.len == 0) {
        const sub = extractRedditSubreddit(canonical_url.asSlice());
        if (sub.len == 0) return buildHumanLoginJson(alloc, ch, target, canonical_url.asSlice());
        let api_url = buildPrefixedUrl(alloc, "https://www.reddit.com/r/", sub, "/hot.json?limit=6", 0)?;
        defer api_url.deinit();

        let res = fetchHttpsWithCookie(alloc, api_url.asSlice(), "") catch {
            return buildSocialErrorJson(alloc, "fetch_failed", ch, target, api_url.asSlice());
        };
        defer res.deinit();

        const elapsed = monotonicMs() - t0;
        if (res.status_code == 401 || res.status_code == 403 || res.status_code == 429) {
            return buildHumanLoginJson(alloc, ch, target, canonical_url.asSlice());
        }
        if (res.status_code != 200) return buildSocialErrorJson(alloc, "reddit_http_error", ch, target, api_url.asSlice());
        const body_s = res.body.asSlice();
        if (findJsonKeyValuePos(body_s, "children", 0) == null) return buildHumanLoginJson(alloc, ch, target, canonical_url.asSlice());
        return parseRedditListingJson(alloc, target, api_url.asSlice(), body_s, if (elapsed < 0) 0 else elapsed);
    }

    // Branch 2: Compliance-first `requires_human_login` when no user cookie is provided.
    if (cookie_header.len == 0) return buildHumanLoginJson(alloc, ch, target, canonical_url.asSlice());

    // Branch 3: Authenticated cookie-backed fetch (all 7 channels; cookie is NEVER echoed).
    if (!isValidCookieHeader(cookie_header)) return buildSocialErrorJson(alloc, "invalid_cookie_header", ch, target, canonical_url.asSlice());

    let res = fetchHttpsWithCookie(alloc, canonical_url.asSlice(), cookie_header) catch {
        return buildSocialErrorJson(alloc, "fetch_failed", ch, target, canonical_url.asSlice());
    };
    defer res.deinit();

    const elapsed_raw = monotonicMs() - t0;
    const elapsed_safe = if (elapsed_raw < 0) 0 else elapsed_raw;
    if (res.status_code == 401 || res.status_code == 403 || res.status_code == 429) {
        return buildHumanLoginJson(alloc, ch, target, canonical_url.asSlice());
    }

    const body_s = res.body.asSlice();
    if (std.mem.eql(u8, ch, "reddit") && findJsonKeyValuePos(body_s, "children", 0) != null) {
        return parseRedditListingJson(alloc, target, canonical_url.asSlice(), body_s, elapsed_safe);
    }

    let title = extractHtmlTitle(alloc, body_s)?;
    defer title.deinit();
    let text = stripHtmlToReadableText(alloc, body_s, 4000)?;
    defer text.deinit();

    if (hasLoginWallMarkers(title.asSlice(), text.asSlice())) {
        return buildHumanLoginJson(alloc, ch, target, canonical_url.asSlice());
    }

    let digest = sha256Hex(alloc, body_s) catch return ReachError.OutOfMemory;
    defer digest.deinit();

    const display_title = if (title.length() > 0) title.asSlice() else ch;
    const sum_len = if (text.length() > 280) 280 else text.length();
    const summary_slice = text.asSlice()[0..sum_len];

    let md = OwnedStr.init(alloc);
    defer md.deinit();
    md.appendSlice("# ") catch return ReachError.OutOfMemory;
    md.appendSlice(display_title) catch return ReachError.OutOfMemory;
    md.appendSlice("\n\n") catch return ReachError.OutOfMemory;
    md.appendSlice(text.asSlice()) catch return ReachError.OutOfMemory;

    let items = ManagedVec<SocialItem>.init(alloc);
    defer freeSocialItems(&items);

    let it_title = buildPrefixedUrl(alloc, "", display_title, "", 0)?;
    errdefer it_title.deinit();
    let it_meta = buildPrefixedUrl(alloc, "", "authenticated_cookie_fetch", "", 0)?;
    errdefer it_meta.deinit();
    let it_url = buildPrefixedUrl(alloc, "", canonical_url.asSlice(), "", 0)?;
    errdefer it_url.deinit();
    let it_excerpt = buildPrefixedUrl(alloc, "", summary_slice, "", 0)?;
    errdefer it_excerpt.deinit();

    items.push(SocialItem{ title: it_title, meta: it_meta, url: it_url, excerpt: it_excerpt }) catch {
        it_title.deinit(); it_meta.deinit(); it_url.deinit(); it_excerpt.deinit();
        return ReachError.OutOfMemory;
    };

    return buildSocialSuccessJson(alloc, ch, target, canonical_url.asSlice(), elapsed_safe, digest.asSlice(), display_title, summary_slice, md.asSlice(), items.asSlice());
}
