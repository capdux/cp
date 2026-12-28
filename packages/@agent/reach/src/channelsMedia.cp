// Origin: Promoted from /data/dev/capflow/src/reach/channelsMedia.cp (MIT, Agent-Reach pure CP Strict-RAII)
// @agent/reach — Media & Finance Public/Semi-Public Channels.
// Pure Safe CP (Strict-RAII compliant: zero raw alloc/dupe/free, zero var, zero zig{}, zero anyopaque).
// Implements 4 channels: bilibili, youtube, xiaoyuzhou, xueqiu with unified Reach JSON contract,
// zero-shell execv("/usr/bin/curl", ...) + CAP_REACH_PROXY_URL/CAPFLOW_PROXY_URL support, and zero-bypass login gating.

const std = @import("std");
import { OwnedStr, OwnedBytes } from "cap:col/raiiContainers";
import { isSafePublicHttpsUrl, sha256Hex, readProxyEnv } from "./reachEngine.cp";

pub const MEDIA_MAX_FETCH_BYTES: usize = 262144;
const O_WRONLY: i32 = 1;
const CLOCK_MONOTONIC: i32 = 1;

pub err MediaChannelError {
    OutOfMemory,
    BlockedUrl,
    FetchFailed,
    SpawnFailed,
    InvalidTarget,
}

@c struct MediaTimespec { tv_sec: i64, tv_nsec: i64 }

@c extern fn pipe(fds: *[2]i32): i32;
@c extern fn fork(): i32;
@c extern fn dup2(oldfd: i32, newfd: i32): i32;
@c extern fn close(fd: i32): i32;
@c extern fn open(path: cstr, flags: i32, mode: u32): i32;
@c extern fn waitpid(pid: i32, status: *i32, options: i32): i32;
@c extern fn execv(path: cstr, argv: [*](cstr?)): i32;
@c extern fn _exit(status: i32): noreturn;
@c extern fn clock_gettime(clk_id: i32, tp: *MediaTimespec): i32;

fn monotonicMs(): i64 {
    let ts = MediaTimespec { tv_sec: 0, tv_nsec: 0 };
    if (unsafe { clock_gettime(CLOCK_MONOTONIC, &ts) } != 0) return 0;
    return ts.tv_sec * 1000 + @divTrunc(ts.tv_nsec, 1000000);
}

// ============================================================================
// String, Buffer & ASCII Utilities
// ============================================================================

fn put(out: *OwnedStr, s: string): void! {
    out.appendSlice(s) catch return MediaChannelError.OutOfMemory;
}

fn putB(out: *OwnedStr, b: u8): void! {
    out.appendByte(b) catch return MediaChannelError.OutOfMemory;
}

fn isSpace(c: u8): bool { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
fn isAlphaNum(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
fn toLowerAscii(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }
fn toUpperAscii(c: u8): u8 { return if (c >= 'a' && c <= 'z') c - 32 else c; }

fn trimSlice(s: string): string {
    let start: usize = 0;
    while (start < s.len && isSpace(s[start])) : (start += 1) {}
    let end = s.len;
    while (end > start && isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn startsWith(s: string, prefix: string): bool {
    return s.len >= prefix.len && std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn indexOf(haystack: string, needle: string, start_pos: usize): usize? {
    if (needle.len == 0) return start_pos;
    if (start_pos >= haystack.len || haystack.len - start_pos < needle.len) return null;
    let i = start_pos;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

fn indexOfIgnoreCase(haystack: string, needle: string, start_pos: usize): usize? {
    if (needle.len == 0) return start_pos;
    if (start_pos >= haystack.len || haystack.len - start_pos < needle.len) return null;
    let i = start_pos;
    while (i + needle.len <= haystack.len) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (toLowerAscii(haystack[i + j]) != toLowerAscii(needle[j])) {
                matched = false;
                break;
            }
        }
        if (matched) return i;
    }
    return null;
}

fn containsIgnoreCase(haystack: string, needle: string): bool {
    return indexOfIgnoreCase(haystack, needle, 0) != null;
}

fn eqlIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn sliceUntilUrlDelim(s: string, start: usize): string {
    let end = start;
    while (end < s.len && s[end] != '&' && s[end] != '?' && s[end] != '#' && s[end] != '/') : (end += 1) {}
    return s[start..end];
}

// ============================================================================
// Channel Classification & Target Normalizers
// ============================================================================

/// Returns true if `ch` is one of the 4 supported media & finance channels.
pub fn isMediaChannel(ch: string): bool {
    const t = trimSlice(ch);
    return eqlIgnoreCase(t, "bilibili") || eqlIgnoreCase(t, "youtube") ||
        eqlIgnoreCase(t, "xiaoyuzhou") || eqlIgnoreCase(t, "xueqiu");
}

/// Detects one of the 4 media & finance channels from a target URL or identifier.
pub fn detectMediaChannelFromTarget(target: string): string {
    const t = trimSlice(target);
    if (t.len == 0) return "";
    if (containsIgnoreCase(t, "bilibili.com") || containsIgnoreCase(t, "b23.tv") || extractBvid(t).len > 0) return "bilibili";
    if (containsIgnoreCase(t, "youtube.com/") || containsIgnoreCase(t, "youtu.be/")) return "youtube";
    if (containsIgnoreCase(t, "xiaoyuzhoufm.com")) return "xiaoyuzhou";
    if (containsIgnoreCase(t, "xueqiu.com")) return "xueqiu";
    return "";
}

/// Extracts a Bilibili BV ID (e.g. `BV1xx411c7mD`) from a raw ID or URL.
pub fn extractBvid(target: string): string {
    const t = trimSlice(target);
    let i: usize = 0;
    while (i + 10 <= t.len) : (i += 1) {
        if (t[i] == 'B' && t[i + 1] == 'V') {
            if (i > 0 && isAlphaNum(t[i - 1])) continue;
            let end = i + 2;
            while (end < t.len && isAlphaNum(t[end])) : (end += 1) {}
            const bv_len = end - i;
            if (bv_len >= 10 && bv_len <= 16) return t[i..end];
        }
    }
    return "";
}

fn isValidYoutubeId(s: string): bool {
    if (s.len != 11) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (!(isAlphaNum(c) || c == '-' || c == '_')) return false;
    }
    return true;
}

/// Extracts and validates an 11-character YouTube video ID. Rejects unsafe characters.
pub fn extractYoutubeId(target: string): string {
    const t = trimSlice(target);
    if (t.len == 0) return "";
    if (isValidYoutubeId(t)) return t;

    if (containsIgnoreCase(t, "youtube.com/")) {
        if (p := indexOf(t, "v=", 0)) {
            const cand = sliceUntilUrlDelim(t, p + 2);
            return if (isValidYoutubeId(cand)) cand else "";
        }
        if (p := indexOfIgnoreCase(t, "/shorts/", 0)) {
            const cand = sliceUntilUrlDelim(t, p + 8);
            return if (isValidYoutubeId(cand)) cand else "";
        }
        if (p := indexOfIgnoreCase(t, "/embed/", 0)) {
            const cand = sliceUntilUrlDelim(t, p + 7);
            return if (isValidYoutubeId(cand)) cand else "";
        }
        return "";
    }
    if (p := indexOfIgnoreCase(t, "youtu.be/", 0)) {
        const cand = sliceUntilUrlDelim(t, p + 9);
        return if (isValidYoutubeId(cand)) cand else "";
    }
    return "";
}

fn isValidXiaoyuzhouId(s: string): bool {
    if (s.len < 8 || s.len > 64) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (!(isAlphaNum(c) || c == '-' || c == '_')) return false;
    }
    return true;
}

/// Extracts and validates a Xiaoyuzhou episode ID from URL or raw ID.
pub fn extractXiaoyuzhouId(target: string): string {
    const t = trimSlice(target);
    if (t.len == 0) return "";
    if (p := indexOfIgnoreCase(t, "/episode/", 0)) {
        const cand = sliceUntilUrlDelim(t, p + 9);
        return if (isValidXiaoyuzhouId(cand)) cand else "";
    }
    if (containsIgnoreCase(t, "://") || indexOf(t, "/", 0) != null) return "";
    return if (isValidXiaoyuzhouId(t)) t else "";
}

/// Normalizes a Xueqiu stock symbol (`NVDA`, `SH600519`, `00700`, or `https://xueqiu.com/S/<SYM>`).
pub fn normalizeXueqiuSymbol(alloc: std.mem.Allocator, target: string): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    const t = trimSlice(target);
    if (t.len == 0) return out;

    let raw = t;
    if (p := indexOfIgnoreCase(t, "xueqiu.com/s/", 0)) {
        raw = sliceUntilUrlDelim(t, p + 13);
    } else if (containsIgnoreCase(t, "://") || indexOf(t, "/", 0) != null) {
        return out;
    }

    if (raw.len == 0 || raw.len > 16 || raw[0] == '.' || raw[raw.len - 1] == '.') return out;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        if (isAlphaNum(c) || c == '.' || c == '-' || c == '_') {
            if (c == '.' && i + 1 < raw.len && raw[i + 1] == '.') {
                out.clear();
                return out;
            }
            putB(&out, toUpperAscii(c))?;
        } else {
            out.clear();
            return out;
        }
    }
    return out;
}

// ============================================================================
// Zero-Shell POSIX pipe + fork + execv("/usr/bin/curl") + waitpid Fetcher
// ============================================================================

fn copyZ(dst: []u8, src: string) {
    @memcpy(dst[0..src.len], src);
    dst[src.len] = 0;
}

fn fetchHttpsWithOpts(alloc: std.mem.Allocator, url: string, ua: string, extra_header: string): OwnedBytes! {
    if (!isSafePublicHttpsUrl(url)) return MediaChannelError.BlockedUrl;
    if (url.len >= 1024 || ua.len >= 190 || extra_header.len >= 190) return MediaChannelError.InvalidTarget;

    let fds: [2]i32 = [0, 0];
    if (unsafe { pipe(&fds) } != 0) return MediaChannelError.SpawnFailed;

    let bin_z: [32]u8 = [0; 32]; copyZ(&bin_z, "/usr/bin/curl");
    let a_silent: [16]u8 = [0; 16]; copyZ(&a_silent, "--silent");
    let a_loc: [16]u8 = [0; 16]; copyZ(&a_loc, "--location");
    let a_maxr: [16]u8 = [0; 16]; copyZ(&a_maxr, "--max-redirs");
    let a_maxr_v: [8]u8 = [0; 8]; copyZ(&a_maxr_v, "3");
    let a_maxt: [16]u8 = [0; 16]; copyZ(&a_maxt, "--max-time");
    let a_maxt_v: [8]u8 = [0; 8]; copyZ(&a_maxt_v, "6");
    let a_maxfs: [24]u8 = [0; 24]; copyZ(&a_maxfs, "--max-filesize");
    let a_maxfs_v: [16]u8 = [0; 16]; copyZ(&a_maxfs_v, "262144");
    let a_ua_flag: [8]u8 = [0; 8]; copyZ(&a_ua_flag, "-A");
    let a_ua: [200]u8 = [0; 200]; copyZ(&a_ua, if (ua.len > 0) ua else "Cap-Reach/0.1");
    let a_hdr_flag: [8]u8 = [0; 8]; copyZ(&a_hdr_flag, "-H");
    let a_hdr_val: [200]u8 = [0; 200];
    const has_hdr = extra_header.len > 0;
    if (has_hdr) copyZ(&a_hdr_val, extra_header);
    let a_proxy_flag: [16]u8 = [0; 16]; copyZ(&a_proxy_flag, "--proxy");
    let a_proxy_val: [512]u8 = [0; 512];
    const has_proxy = readProxyEnv(&a_proxy_val) > 0;
    let a_dd: [8]u8 = [0; 8]; copyZ(&a_dd, "--");
    let a_url: [1040]u8 = [0; 1040]; copyZ(&a_url, url);
    let devnull_z: [16]u8 = [0; 16]; copyZ(&devnull_z, "/dev/null");

    const pid = unsafe { fork() };
    if (pid < 0) {
        unsafe { * = close(fds[0]); * = close(fds[1]); }
        return MediaChannelError.SpawnFailed;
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
            let argv: [20](cstr?) = [null; 20];
            let idx: usize = 0;
            argv[idx] = @ptrCast(&bin_z); idx += 1;
            argv[idx] = @ptrCast(&a_silent); idx += 1;
            argv[idx] = @ptrCast(&a_loc); idx += 1;
            argv[idx] = @ptrCast(&a_maxr); idx += 1;
            argv[idx] = @ptrCast(&a_maxr_v); idx += 1;
            argv[idx] = @ptrCast(&a_maxt); idx += 1;
            argv[idx] = @ptrCast(&a_maxt_v); idx += 1;
            argv[idx] = @ptrCast(&a_maxfs); idx += 1;
            argv[idx] = @ptrCast(&a_maxfs_v); idx += 1;
            argv[idx] = @ptrCast(&a_ua_flag); idx += 1;
            argv[idx] = @ptrCast(&a_ua); idx += 1;
            if (has_hdr) {
                argv[idx] = @ptrCast(&a_hdr_flag); idx += 1;
                argv[idx] = @ptrCast(&a_hdr_val); idx += 1;
            }
            if (has_proxy) {
                argv[idx] = @ptrCast(&a_proxy_flag); idx += 1;
                argv[idx] = @ptrCast(&a_proxy_val); idx += 1;
            }
            argv[idx] = @ptrCast(&a_dd); idx += 1;
            argv[idx] = @ptrCast(&a_url); idx += 1;
            argv[idx] = null;
            const p0: cstr = @ptrCast(&bin_z);
            * = execv(p0, @ptrCast(&argv));
            _exit(127);
        }
    }

    unsafe { * = close(fds[1]); }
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
            if (out.length() < MEDIA_MAX_FETCH_BYTES) {
                const remain = MEDIA_MAX_FETCH_BYTES - out.length();
                const take = if (got < remain) got else remain;
                out.appendSlice(chunk[0..take]) catch {
                    unsafe { * = close(fds[0]); }
                    let st_oom: i32 = 0;
                    unsafe { * = waitpid(pid, &st_oom, 0); }
                    return MediaChannelError.OutOfMemory;
                };
            } else {
                read_done = true;
            }
        }
    }

    unsafe { * = close(fds[0]); }
    let status: i32 = 0;
    unsafe { * = waitpid(pid, &status, 0); }
    const exited_ok = ((status & 0x7f) == 0) && (((status >> 8) & 0xff) == 0);
    if ((!exited_ok && out.length() == 0) || out.length() == 0) return MediaChannelError.FetchFailed;
    return out;
}

// ============================================================================
// Pure-CP JSON Serialization & Parsing Helpers
// ============================================================================

fn appendJsonEscaped(out: *OwnedStr, s: string): void! {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') { put(out, "\\\"")?; }
        else if (c == '\\') { put(out, "\\\\")?; }
        else if (c == '\n') { put(out, "\\n")?; }
        else if (c == '\r') { put(out, "\\r")?; }
        else if (c == '\t') { put(out, "\\t")?; }
        else if (c < 0x20) { putB(out, ' ')?; }
        else { putB(out, c)?; }
    }
}

fn appendJsonStrField(out: *OwnedStr, key: string, val: string, comma: bool): void! {
    if (comma) putB(out, ',')?;
    putB(out, '"')?;
    put(out, key)?;
    put(out, "\":\"")?;
    appendJsonEscaped(out, val)?;
    putB(out, '"')?;
}

fn appendI64(out: *OwnedStr, v: i64): void! {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return MediaChannelError.OutOfMemory;
    put(out, s)?;
}

fn hexVal(c: u8): u16? {
    if (c >= '0' && c <= '9') return (c - '0') as u16;
    if (c >= 'a' && c <= 'f') return ((c - 'a') + 10) as u16;
    if (c >= 'A' && c <= 'F') return ((c - 'A') + 10) as u16;
    return null;
}

fn appendUtf8Codepoint(out: *OwnedStr, cp: u32): void! {
    if (cp <= 0x7F) {
        putB(out, cp as u8)?;
    } else if (cp <= 0x7FF) {
        putB(out, (0xC0 | ((cp >> 6) & 0x1F)) as u8)?;
        putB(out, (0x80 | (cp & 0x3F)) as u8)?;
    } else if (cp <= 0xFFFF) {
        putB(out, (0xE0 | ((cp >> 12) & 0x0F)) as u8)?;
        putB(out, (0x80 | ((cp >> 6) & 0x3F)) as u8)?;
        putB(out, (0x80 | (cp & 0x3F)) as u8)?;
    } else if (cp <= 0x10FFFF) {
        putB(out, (0xF0 | ((cp >> 18) & 0x07)) as u8)?;
        putB(out, (0x80 | ((cp >> 12) & 0x3F)) as u8)?;
        putB(out, (0x80 | ((cp >> 6) & 0x3F)) as u8)?;
        putB(out, (0x80 | (cp & 0x3F)) as u8)?;
    }
}

fn decodeJsonStringAt(alloc: std.mem.Allocator, json: string, start_idx: usize, max_out_bytes: usize): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i = start_idx;
    while (i < json.len && out.length() < max_out_bytes) {
        const c = json[i];
        if (c == '"') break;
        if (c == '\\' && i + 1 < json.len) {
            const nxt = json[i + 1];
            if (nxt == '"' || nxt == '\\' || nxt == '/') { putB(&out, nxt)?; i += 2; }
            else if (nxt == 'n') { putB(&out, '\n')?; i += 2; }
            else if (nxt == 'r') { putB(&out, '\r')?; i += 2; }
            else if (nxt == 't') { putB(&out, '\t')?; i += 2; }
            else if (nxt == 'u' && i + 5 < json.len) {
                const h0 = hexVal(json[i + 2]);
                const h1 = hexVal(json[i + 3]);
                const h2 = hexVal(json[i + 4]);
                const h3 = hexVal(json[i + 5]);
                if (h0 != null && h1 != null && h2 != null && h3 != null) {
                    const cp: u32 = ((h0.? as u32) << 12) | ((h1.? as u32) << 8) | ((h2.? as u32) << 4) | (h3.? as u32);
                    if (cp >= 0xD800 && cp <= 0xDFFF) { putB(&out, ' ')?; } else { appendUtf8Codepoint(&out, cp)?; }
                    i += 6;
                } else { i += 2; }
            } else { putB(&out, nxt)?; i += 2; }
        } else {
            putB(&out, c)?;
            i += 1;
        }
    }
    return out;
}

fn findMatchingContainerEnd(json: string, start: usize, open_ch: u8, close_ch: u8): usize? {
    if (start >= json.len || json[start] != open_ch) return null;
    let i = start;
    let depth: usize = 0;
    let in_str = false;
    while (i < json.len) : (i += 1) {
        const c = json[i];
        if (in_str) {
            if (c == '\\' && i + 1 < json.len) { i += 1; continue; }
            if (c == '"') in_str = false;
            continue;
        }
        if (c == '"') { in_str = true; continue; }
        if (c == open_ch) { depth += 1; }
        else if (c == close_ch) {
            if (depth > 0) depth -= 1;
            if (depth == 0) return i + 1;
        }
    }
    return null;
}

fn findJsonKeyValuePos(json: string, key: string, target_depth: usize): usize? {
    let i: usize = 0;
    let depth: usize = 0;
    while (i < json.len) {
        const c = json[i];
        if (c == '{' || c == '[') { depth += 1; i += 1; continue; }
        if (c == '}' || c == ']') { if (depth > 0) depth -= 1; i += 1; continue; }
        if (c == '"') {
            const key_start = i + 1;
            let j = key_start;
            while (j < json.len) {
                if (json[j] == '\\' && j + 1 < json.len) { j += 2; continue; }
                if (json[j] == '"') break;
                j += 1;
            }
            if (j >= json.len) break;
            const matched = (j - key_start == key.len) && std.mem.eql(u8, json[key_start..j], key);
            let p = j + 1;
            while (p < json.len && isSpace(json[p])) : (p += 1) {}
            if (matched && p < json.len && json[p] == ':' && (target_depth == 0 || depth == target_depth)) {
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

fn jsonGetString(alloc: std.mem.Allocator, json: string, key: string, depth: usize, max_bytes: usize): OwnedStr! {
    let empty = OwnedStr.init(alloc);
    errdefer empty.deinit();
    const pos = findJsonKeyValuePos(json, key, depth) ?? return empty;
    if (pos >= json.len || json[pos] != '"') return empty;
    empty.deinit();
    return decodeJsonStringAt(alloc, json, pos + 1, max_bytes);
}

fn jsonGetInt(json: string, key: string, depth: usize): i64 {
    const pos = findJsonKeyValuePos(json, key, depth) ?? return 0;
    if (pos >= json.len) return 0;
    let i = pos;
    let neg = false;
    if (json[i] == '-') { neg = true; i += 1; }
    let val: i64 = 0;
    let digits: usize = 0;
    while (i < json.len && json[i] >= '0' && json[i] <= '9') : (i += 1) {
        val = val * 10 + @as(i64, @intCast(json[i] - '0'));
        digits += 1;
        if (digits > 16) break;
    }
    return if (neg) -val else val;
}

fn jsonGetSubObject(json: string, key: string, depth: usize): string {
    const pos = findJsonKeyValuePos(json, key, depth) ?? return "";
    if (pos >= json.len || json[pos] != '{') return "";
    const end = findMatchingContainerEnd(json, pos, '{', '}') ?? return "";
    return json[pos..end];
}

fn jsonGetSubArray(json: string, key: string, depth: usize): string {
    const pos = findJsonKeyValuePos(json, key, depth) ?? return "";
    if (pos >= json.len || json[pos] != '[') return "";
    const end = findMatchingContainerEnd(json, pos, '[', ']') ?? return "";
    return json[pos..end];
}

// ============================================================================
// Unified Reach JSON Envelope Builders
// ============================================================================

fn buildErrorJson(alloc: std.mem.Allocator, channel: string, target: string, url: string, err_code: string): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    put(&out, "{\"ok\":false")?;
    appendJsonStrField(&out, "channel", channel, true)?;
    appendJsonStrField(&out, "target", target, true)?;
    if (url.len > 0) appendJsonStrField(&out, "url", url, true)?;
    appendJsonStrField(&out, "error", err_code, true)?;
    putB(&out, '}')?;
    return out;
}

fn buildHumanLoginGateJson(alloc: std.mem.Allocator, channel: string, target: string, url: string): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    put(&out, "{\"ok\":false,\"requires_human_login\":true")?;
    appendJsonStrField(&out, "channel", channel, true)?;
    appendJsonStrField(&out, "target", target, true)?;
    appendJsonStrField(&out, "url", url, true)?;
    appendJsonStrField(&out, "error", "requires_human_login", true)?;
    putB(&out, '}')?;
    return out;
}

fn appendItemJson(out: *OwnedStr, title: string, meta: string, url: string, excerpt: string, comma: bool): void! {
    if (comma) putB(out, ',')?;
    putB(out, '{')?;
    appendJsonStrField(out, "title", title, false)?;
    appendJsonStrField(out, "meta", meta, true)?;
    appendJsonStrField(out, "url", url, true)?;
    appendJsonStrField(out, "excerpt", excerpt, true)?;
    putB(out, '}')?;
}

fn buildUnifiedSuccessJson(
    alloc: std.mem.Allocator,
    channel: string,
    target: string,
    url: string,
    elapsed_ms: i64,
    raw_body: string,
    title: string,
    summary: string,
    markdown: string,
    items_json: string,
): OwnedStr! {
    let hash_hex = sha256Hex(alloc, raw_body) catch return MediaChannelError.OutOfMemory;
    defer hash_hex.deinit();

    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    put(&out, "{\"ok\":true")?;
    appendJsonStrField(&out, "channel", channel, true)?;
    appendJsonStrField(&out, "target", target, true)?;
    appendJsonStrField(&out, "url", url, true)?;
    put(&out, ",\"cached\":false,\"elapsed_ms\":")?;
    appendI64(&out, if (elapsed_ms < 0) 0 else elapsed_ms)?;
    appendJsonStrField(&out, "sha256", hash_hex.asSlice(), true)?;
    appendJsonStrField(&out, "title", title, true)?;
    appendJsonStrField(&out, "summary", summary, true)?;
    appendJsonStrField(&out, "markdown", markdown, true)?;
    put(&out, ",\"items\":[")?;
    put(&out, items_json)?;
    put(&out, "]}")?;
    return out;
}

// ============================================================================
// HTML Helpers (Entity Decoding, <title>, <meta>, Audio URL Extraction)
// ============================================================================

fn decodeHtmlEntities(alloc: std.mem.Allocator, s: string, max_bytes: usize): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < s.len && out.length() < max_bytes) {
        if (s[i] == '&') {
            if (startsWith(s[i..], "&amp;")) { putB(&out, '&')?; i += 5; continue; }
            if (startsWith(s[i..], "&lt;")) { putB(&out, '<')?; i += 4; continue; }
            if (startsWith(s[i..], "&gt;")) { putB(&out, '>')?; i += 4; continue; }
            if (startsWith(s[i..], "&quot;")) { putB(&out, '"')?; i += 6; continue; }
            if (startsWith(s[i..], "&#39;")) { putB(&out, '\'')?; i += 5; continue; }
            if (startsWith(s[i..], "&apos;")) { putB(&out, '\'')?; i += 6; continue; }
        }
        putB(&out, s[i])?;
        i += 1;
    }
    return out;
}

fn extractHtmlTitle(alloc: std.mem.Allocator, html: string): OwnedStr! {
    let empty = OwnedStr.init(alloc);
    errdefer empty.deinit();
    const open_pos = indexOfIgnoreCase(html, "<title", 0) ?? return empty;
    const gt = indexOf(html, ">", open_pos) ?? return empty;
    const close_pos = indexOfIgnoreCase(html, "</title>", gt + 1) ?? return empty;
    empty.deinit();
    return decodeHtmlEntities(alloc, trimSlice(html[gt + 1 .. close_pos]), 256);
}

fn extractAttrFromTag(tag: string, attr_name: string): string {
    let pos: usize = 0;
    while (pos < tag.len) {
        const hit = indexOfIgnoreCase(tag, attr_name, pos) ?? return "";
        if (hit > 0 && isAlphaNum(tag[hit - 1])) { pos = hit + 1; continue; }
        let p = hit + attr_name.len;
        while (p < tag.len && isSpace(tag[p])) : (p += 1) {}
        if (p >= tag.len || tag[p] != '=') { pos = hit + 1; continue; }
        p += 1;
        while (p < tag.len && isSpace(tag[p])) : (p += 1) {}
        if (p >= tag.len) return "";
        const q = tag[p];
        if (q == '"' || q == '\'') {
            const val_start = p + 1;
            let val_end = val_start;
            while (val_end < tag.len && tag[val_end] != q) : (val_end += 1) {}
            return tag[val_start..val_end];
        }
        pos = hit + 1;
    }
    return "";
}

fn extractMetaContent(alloc: std.mem.Allocator, html: string, key_name: string, max_bytes: usize): OwnedStr! {
    let empty = OwnedStr.init(alloc);
    errdefer empty.deinit();
    let pos: usize = 0;
    while (pos < html.len) {
        const m = indexOfIgnoreCase(html, "<meta", pos) ?? break;
        const gt = indexOf(html, ">", m) ?? break;
        const tag = html[m .. gt + 1];
        if (eqlIgnoreCase(extractAttrFromTag(tag, "property"), key_name) ||
            eqlIgnoreCase(extractAttrFromTag(tag, "name"), key_name))
        {
            const content = extractAttrFromTag(tag, "content");
            if (content.len > 0) {
                empty.deinit();
                return decodeHtmlEntities(alloc, trimSlice(content), max_bytes);
            }
        }
        pos = gt + 1;
    }
    return empty;
}

fn extractFirstAudioUrl(html: string): string {
    let pos: usize = 0;
    while (pos < html.len) {
        const hit = indexOfIgnoreCase(html, "https://", pos) ?? return "";
        let end = hit + 8;
        while (end < html.len) : (end += 1) {
            const c = html[end];
            if (c == '"' || c == '\'' || c == '<' || c == '>' || isSpace(c) || c == '\\') break;
        }
        const cand = html[hit..end];
        if (containsIgnoreCase(cand, ".m4a") || containsIgnoreCase(cand, ".mp3")) return cand;
        pos = end;
    }
    return "";
}

// ============================================================================
// Channel 1: Bilibili (Popular Top-8 & Video View by BV)
// ============================================================================

pub fn parseBilibiliPopularJson(
    alloc: std.mem.Allocator,
    target: string,
    url: string,
    raw_json: string,
    elapsed_ms: i64,
): OwnedStr! {
    const data_obj = jsonGetSubObject(raw_json, "data", 1);
    const list_arr = if (data_obj.len > 0) jsonGetSubArray(data_obj, "list", 1) else "";
    if (list_arr.len < 2) return buildErrorJson(alloc, "bilibili", target, url, "bilibili_parse_failed");

    let items = OwnedStr.init(alloc);
    defer items.deinit();
    let md = OwnedStr.init(alloc);
    defer md.deinit();
    put(&md, "# Bilibili Popular Videos\n\n")?;

    let count: usize = 0;
    let pos: usize = 1;
    while (pos < list_arr.len && count < 8) {
        while (pos < list_arr.len && list_arr[pos] != '{') : (pos += 1) {}
        if (pos >= list_arr.len) break;
        const obj_end = findMatchingContainerEnd(list_arr, pos, '{', '}') ?? break;
        const item_obj = list_arr[pos..obj_end];
        pos = obj_end;

        let title = jsonGetString(alloc, item_obj, "title", 1, 180)?; defer title.deinit();
        let bvid = jsonGetString(alloc, item_obj, "bvid", 1, 32)?; defer bvid.deinit();
        let desc = jsonGetString(alloc, item_obj, "desc", 1, 220)?; defer desc.deinit();
        let author = jsonGetString(alloc, jsonGetSubObject(item_obj, "owner", 1), "name", 1, 80)?; defer author.deinit();
        const views = jsonGetInt(jsonGetSubObject(item_obj, "stat", 1), "view", 1);
        if (title.length() == 0 && bvid.length() == 0) continue;

        let vurl = OwnedStr.init(alloc); defer vurl.deinit();
        put(&vurl, "https://www.bilibili.com/video/")?;
        put(&vurl, bvid.asSlice())?;

        let meta = OwnedStr.init(alloc); defer meta.deinit();
        put(&meta, "UP: ")?;
        put(&meta, if (author.length() > 0) author.asSlice() else "unknown")?;
        put(&meta, " | Views: ")?;
        appendI64(&meta, views)?;
        if (bvid.length() > 0) { put(&meta, " | ")?; put(&meta, bvid.asSlice())?; }

        appendItemJson(&items, title.asSlice(), meta.asSlice(), vurl.asSlice(), desc.asSlice(), count > 0)?;
        put(&md, "- [")?; put(&md, title.asSlice())?; put(&md, "](")?;
        put(&md, vurl.asSlice())?; put(&md, ") — ")?; put(&md, meta.asSlice())?; putB(&md, '\n')?;
        count += 1;
    }

    if (count == 0) return buildErrorJson(alloc, "bilibili", target, url, "bilibili_empty_list");
    let summary = OwnedStr.init(alloc); defer summary.deinit();
    put(&summary, "Top ")?; appendI64(&summary, count as i64)?; put(&summary, " popular Bilibili videos fetched.")?;
    return buildUnifiedSuccessJson(alloc, "bilibili", target, url, elapsed_ms, raw_json, "Bilibili Popular Videos", summary.asSlice(), md.asSlice(), items.asSlice());
}

pub fn parseBilibiliViewJson(
    alloc: std.mem.Allocator,
    target: string,
    url: string,
    raw_json: string,
    elapsed_ms: i64,
): OwnedStr! {
    const data_obj = jsonGetSubObject(raw_json, "data", 1);
    if (data_obj.len < 2) return buildErrorJson(alloc, "bilibili", target, url, "bilibili_video_not_found");

    let title = jsonGetString(alloc, data_obj, "title", 1, 200)?; defer title.deinit();
    let bvid = jsonGetString(alloc, data_obj, "bvid", 1, 32)?; defer bvid.deinit();
    let desc = jsonGetString(alloc, data_obj, "desc", 1, 400)?; defer desc.deinit();
    let author = jsonGetString(alloc, jsonGetSubObject(data_obj, "owner", 1), "name", 1, 80)?; defer author.deinit();
    const stat_obj = jsonGetSubObject(data_obj, "stat", 1);
    const views = jsonGetInt(stat_obj, "view", 1);
    const likes = jsonGetInt(stat_obj, "like", 1);

    let vurl = OwnedStr.init(alloc); defer vurl.deinit();
    put(&vurl, "https://www.bilibili.com/video/")?; put(&vurl, bvid.asSlice())?;

    let meta = OwnedStr.init(alloc); defer meta.deinit();
    put(&meta, "UP: ")?; put(&meta, if (author.length() > 0) author.asSlice() else "unknown")?;
    put(&meta, " | Views: ")?; appendI64(&meta, views)?;
    put(&meta, " | Likes: ")?; appendI64(&meta, likes)?;

    let md = OwnedStr.init(alloc); defer md.deinit();
    put(&md, "# ")?; put(&md, title.asSlice())?; put(&md, "\n\n")?; put(&md, meta.asSlice())?;
    put(&md, "\n\nURL: ")?; put(&md, vurl.asSlice())?;
    if (desc.length() > 0) { put(&md, "\n\n")?; put(&md, desc.asSlice())?; }

    let items = OwnedStr.init(alloc); defer items.deinit();
    appendItemJson(&items, title.asSlice(), meta.asSlice(), vurl.asSlice(), desc.asSlice(), false)?;
    return buildUnifiedSuccessJson(alloc, "bilibili", target, url, elapsed_ms, raw_json, title.asSlice(), meta.asSlice(), md.asSlice(), items.asSlice());
}

pub fn queryBilibiliJson(alloc: std.mem.Allocator, target: string): OwnedStr! {
    const t = trimSlice(target);
    const t0 = monotonicMs();

    if (t.len == 0 || eqlIgnoreCase(t, "hot") || eqlIgnoreCase(t, "popular") || eqlIgnoreCase(t, "bilibili hot")) {
        const url = "https://api.bilibili.com/x/web-interface/popular?ps=8&pn=1";
        let body = fetchHttpsWithOpts(alloc, url, "Cap-Reach/0.1", "Referer: https://www.bilibili.com") catch {
            return buildErrorJson(alloc, "bilibili", if (t.len == 0) "hot" else t, url, "fetch_failed");
        };
        defer body.deinit();
        return parseBilibiliPopularJson(alloc, if (t.len == 0) "hot" else t, url, body.asSlice(), monotonicMs() - t0);
    }

    const bv = extractBvid(t);
    if (bv.len == 0) return buildErrorJson(alloc, "bilibili", t, "", "invalid_bilibili_target");

    let url = OwnedStr.init(alloc); defer url.deinit();
    put(&url, "https://api.bilibili.com/x/web-interface/view?bvid=")?; put(&url, bv)?;

    let body = fetchHttpsWithOpts(alloc, url.asSlice(), "Cap-Reach/0.1", "Referer: https://www.bilibili.com") catch {
        return buildErrorJson(alloc, "bilibili", bv, url.asSlice(), "fetch_failed");
    };
    defer body.deinit();
    return parseBilibiliViewJson(alloc, bv, url.asSlice(), body.asSlice(), monotonicMs() - t0);
}

// ============================================================================
// Channel 2: YouTube (Official Public oEmbed)
// ============================================================================

pub fn parseYoutubeOembedJson(
    alloc: std.mem.Allocator,
    target: string,
    video_id: string,
    url: string,
    raw_json: string,
    elapsed_ms: i64,
): OwnedStr! {
    let title = jsonGetString(alloc, raw_json, "title", 1, 240)?; defer title.deinit();
    let author = jsonGetString(alloc, raw_json, "author_name", 1, 120)?; defer author.deinit();
    let author_url = jsonGetString(alloc, raw_json, "author_url", 1, 240)?; defer author_url.deinit();
    let thumb_url = jsonGetString(alloc, raw_json, "thumbnail_url", 1, 240)?; defer thumb_url.deinit();
    if (title.length() == 0) return buildErrorJson(alloc, "youtube", target, url, "youtube_oembed_parse_failed");

    let watch_url = OwnedStr.init(alloc); defer watch_url.deinit();
    put(&watch_url, "https://www.youtube.com/watch?v=")?; put(&watch_url, video_id)?;

    let meta = OwnedStr.init(alloc); defer meta.deinit();
    put(&meta, "Author: ")?; put(&meta, if (author.length() > 0) author.asSlice() else "unknown")?;
    if (author_url.length() > 0) { put(&meta, " | Channel: ")?; put(&meta, author_url.asSlice())?; }

    let excerpt = OwnedStr.init(alloc); defer excerpt.deinit();
    if (thumb_url.length() > 0) { put(&excerpt, "Thumbnail: ")?; put(&excerpt, thumb_url.asSlice())?; }

    let md = OwnedStr.init(alloc); defer md.deinit();
    put(&md, "# ")?; put(&md, title.asSlice())?;
    put(&md, "\n\n- Author: ")?; put(&md, if (author.length() > 0) author.asSlice() else "unknown")?;
    if (author_url.length() > 0) { put(&md, " (")?; put(&md, author_url.asSlice())?; putB(&md, ')')?; }
    put(&md, "\n- Watch: ")?; put(&md, watch_url.asSlice())?;
    if (thumb_url.length() > 0) { put(&md, "\n- Thumbnail: ")?; put(&md, thumb_url.asSlice())?; }

    let items = OwnedStr.init(alloc); defer items.deinit();
    appendItemJson(&items, title.asSlice(), meta.asSlice(), watch_url.asSlice(), excerpt.asSlice(), false)?;
    return buildUnifiedSuccessJson(alloc, "youtube", target, url, elapsed_ms, raw_json, title.asSlice(), meta.asSlice(), md.asSlice(), items.asSlice());
}

pub fn queryYoutubeJson(alloc: std.mem.Allocator, target: string): OwnedStr! {
    const t = trimSlice(target);
    const vid = extractYoutubeId(t);
    if (vid.len == 0) return buildErrorJson(alloc, "youtube", t, "", "invalid_youtube_target");

    let url = OwnedStr.init(alloc); defer url.deinit();
    put(&url, "https://www.youtube.com/oembed?url=https://www.youtube.com/watch?v=")?;
    put(&url, vid)?;
    put(&url, "&format=json")?;

    const t0 = monotonicMs();
    let body = fetchHttpsWithOpts(alloc, url.asSlice(), "Cap-Reach/0.1", "") catch {
        return buildErrorJson(alloc, "youtube", vid, url.asSlice(), "fetch_failed");
    };
    defer body.deinit();
    return parseYoutubeOembedJson(alloc, vid, vid, url.asSlice(), body.asSlice(), monotonicMs() - t0);
}

// ============================================================================
// Channel 3: Xiaoyuzhou Podcast Episode Metadata & Audio URL Extractor
// ============================================================================

pub fn parseXiaoyuzhouHtml(
    alloc: std.mem.Allocator,
    target: string,
    ep_id: string,
    url: string,
    raw_html: string,
    elapsed_ms: i64,
): OwnedStr! {
    let title = extractHtmlTitle(alloc, raw_html)?; defer title.deinit();
    if (title.length() == 0) {
        let og_title = extractMetaContent(alloc, raw_html, "og:title", 240)?; defer og_title.deinit();
        if (og_title.length() > 0) put(&title, og_title.asSlice())?;
    }

    let desc = extractMetaContent(alloc, raw_html, "og:description", 512)?; defer desc.deinit();
    if (desc.length() == 0) {
        let fb = extractMetaContent(alloc, raw_html, "description", 512)?; defer fb.deinit();
        if (fb.length() > 0) put(&desc, fb.asSlice())?;
    }

    let audio = extractMetaContent(alloc, raw_html, "og:audio", 512)?; defer audio.deinit();
    if (audio.length() == 0) {
        const direct_audio = extractFirstAudioUrl(raw_html);
        if (direct_audio.len > 0) put(&audio, direct_audio)?;
    }

    if (title.length() == 0 && audio.length() == 0) {
        return buildErrorJson(alloc, "xiaoyuzhou", target, url, "xiaoyuzhou_parse_failed");
    }

    const display_title = if (title.length() > 0) title.asSlice() else ep_id;
    let meta = OwnedStr.init(alloc); defer meta.deinit();
    put(&meta, "Episode: ")?; put(&meta, ep_id)?;
    if (audio.length() > 0) { put(&meta, " | Audio: ")?; put(&meta, audio.asSlice())?; }

    let md = OwnedStr.init(alloc); defer md.deinit();
    put(&md, "# ")?; put(&md, display_title)?;
    put(&md, "\n\n- Episode URL: ")?; put(&md, url)?;
    if (audio.length() > 0) { put(&md, "\n- Audio URL (Whisper/Groq ready): ")?; put(&md, audio.asSlice())?; }
    if (desc.length() > 0) { put(&md, "\n\n")?; put(&md, desc.asSlice())?; }

    let items = OwnedStr.init(alloc); defer items.deinit();
    appendItemJson(&items, display_title, meta.asSlice(), if (audio.length() > 0) audio.asSlice() else url, desc.asSlice(), false)?;
    return buildUnifiedSuccessJson(alloc, "xiaoyuzhou", target, url, elapsed_ms, raw_html, display_title, meta.asSlice(), md.asSlice(), items.asSlice());
}

pub fn queryXiaoyuzhouJson(alloc: std.mem.Allocator, target: string): OwnedStr! {
    const t = trimSlice(target);
    const ep_id = extractXiaoyuzhouId(t);
    if (ep_id.len == 0) return buildErrorJson(alloc, "xiaoyuzhou", t, "", "invalid_xiaoyuzhou_target");

    let url = OwnedStr.init(alloc); defer url.deinit();
    put(&url, "https://www.xiaoyuzhoufm.com/episode/")?; put(&url, ep_id)?;

    const t0 = monotonicMs();
    let body = fetchHttpsWithOpts(alloc, url.asSlice(), "Cap-Reach/0.1", "") catch {
        return buildErrorJson(alloc, "xiaoyuzhou", ep_id, url.asSlice(), "fetch_failed");
    };
    defer body.deinit();
    return parseXiaoyuzhouHtml(alloc, ep_id, ep_id, url.asSlice(), body.asSlice(), monotonicMs() - t0);
}

// ============================================================================
// Channel 4: Xueqiu Stock Quote (Polite Public Fetch + Zero-Bypass Login Gate)
// ============================================================================

fn isXueqiuGateDetected(html: string, title: string): bool {
    if (html.len == 0 || title.len == 0) return true;
    if (containsIgnoreCase(html, "acw_sc__v2") ||
        containsIgnoreCase(html, "aliyun_waf") ||
        containsIgnoreCase(html, "waf-challenge") ||
        containsIgnoreCase(html, "captcha") ||
        containsIgnoreCase(html, "403 forbidden") ||
        containsIgnoreCase(html, "安全验证") ||
        containsIgnoreCase(html, "请登录") ||
        containsIgnoreCase(html, "访问受限") ||
        containsIgnoreCase(html, "请完成验证"))
    {
        return true;
    }
    return containsIgnoreCase(title, "登录") ||
        containsIgnoreCase(title, "验证") ||
        containsIgnoreCase(title, "403") ||
        containsIgnoreCase(title, "forbidden") ||
        containsIgnoreCase(title, "access denied");
}

pub fn parseXueqiuHtml(
    alloc: std.mem.Allocator,
    target: string,
    sym: string,
    url: string,
    raw_html: string,
    elapsed_ms: i64,
): OwnedStr! {
    let title = extractHtmlTitle(alloc, raw_html)?; defer title.deinit();
    if (isXueqiuGateDetected(raw_html, title.asSlice())) {
        return buildHumanLoginGateJson(alloc, "xueqiu", target, url);
    }

    let desc = extractMetaContent(alloc, raw_html, "og:description", 400)?; defer desc.deinit();
    if (desc.length() == 0) {
        let fb = extractMetaContent(alloc, raw_html, "description", 400)?; defer fb.deinit();
        if (fb.length() > 0) put(&desc, fb.asSlice())?;
    }

    let meta = OwnedStr.init(alloc); defer meta.deinit();
    put(&meta, "Symbol: ")?; put(&meta, sym)?;

    let md = OwnedStr.init(alloc); defer md.deinit();
    put(&md, "# ")?; put(&md, title.asSlice())?;
    put(&md, "\n\n- Symbol: ")?; put(&md, sym)?;
    put(&md, "\n- Quote URL: ")?; put(&md, url)?;
    if (desc.length() > 0) { put(&md, "\n\n")?; put(&md, desc.asSlice())?; }

    let items = OwnedStr.init(alloc); defer items.deinit();
    appendItemJson(&items, title.asSlice(), meta.asSlice(), url, desc.asSlice(), false)?;
    return buildUnifiedSuccessJson(alloc, "xueqiu", target, url, elapsed_ms, raw_html, title.asSlice(), meta.asSlice(), md.asSlice(), items.asSlice());
}

pub fn queryXueqiuJson(alloc: std.mem.Allocator, target: string): OwnedStr! {
    const t = trimSlice(target);
    let sym = normalizeXueqiuSymbol(alloc, t)?; defer sym.deinit();
    if (sym.length() == 0) return buildErrorJson(alloc, "xueqiu", t, "", "invalid_xueqiu_symbol");

    let url = OwnedStr.init(alloc); defer url.deinit();
    put(&url, "https://xueqiu.com/S/")?; put(&url, sym.asSlice())?;

    const polite_ua = "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Cap-Reach/0.1";
    const t0 = monotonicMs();
    let body = fetchHttpsWithOpts(alloc, url.asSlice(), polite_ua, "") catch {
        return buildHumanLoginGateJson(alloc, "xueqiu", sym.asSlice(), url.asSlice());
    };
    defer body.deinit();
    return parseXueqiuHtml(alloc, sym.asSlice(), sym.asSlice(), url.asSlice(), body.asSlice(), monotonicMs() - t0);
}

// ============================================================================
// Unified Media Channel Dispatcher
// ============================================================================

pub fn dispatchMediaChannelJson(alloc: std.mem.Allocator, channel: string, target: string): OwnedStr! {
    const ch = trimSlice(channel);
    if (eqlIgnoreCase(ch, "bilibili")) return queryBilibiliJson(alloc, target);
    if (eqlIgnoreCase(ch, "youtube")) return queryYoutubeJson(alloc, target);
    if (eqlIgnoreCase(ch, "xiaoyuzhou")) return queryXiaoyuzhouJson(alloc, target);
    if (eqlIgnoreCase(ch, "xueqiu")) return queryXueqiuJson(alloc, target);
    return buildErrorJson(alloc, ch, target, "", "unsupported_media_channel");
}
