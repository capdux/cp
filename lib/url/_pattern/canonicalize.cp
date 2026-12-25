// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// lib/url/_pattern/canonicalize.cp — WHATWG URLPattern §2.3 component canonicalization, percent-encoding & dot-segment normalization.

const std = @import("std");
import { OwnedBytes } from "../../col/raiiContainers.cp";
import { toAscii as idnaToAscii } from "../../text/idna.cp";
import {
    upToLower,
    upEq,
    upEqCI,
    upIsAlpha,
    upIsDigit,
} from "./types.cp";

const HEX_UPPER: string = "0123456789ABCDEF";

pub fn defaultPortForProtocol(proto: string): string {
    if (upEqCI(proto, "http") || upEqCI(proto, "ws")) return "80";
    if (upEqCI(proto, "https") || upEqCI(proto, "wss")) return "443";
    if (upEqCI(proto, "ftp")) return "21";
    return "";
}

pub fn isSpecialProtocol(proto: string): bool {
    return upEqCI(proto, "http") ||
        upEqCI(proto, "https") ||
        upEqCI(proto, "ws") ||
        upEqCI(proto, "wss") ||
        upEqCI(proto, "ftp") ||
        upEqCI(proto, "file");
}

pub fn isSchemeChar(c: u8): bool {
    return upIsAlpha(c) || upIsDigit(c) || c == '+' || c == '-' || c == '.';
}

pub fn isHexDigit(c: u8): bool {
    return upIsDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/// Normalize protocol string by stripping optional trailing `:`.
pub fn stripTrailingColon(s: string): string {
    if (s.len > 0 && s[s.len - 1] == ':') {
        return s[0 .. s.len - 1];
    }
    return s;
}

/// Normalize search string by stripping optional leading `?`.
pub fn stripLeadingQuestion(s: string): string {
    if (s.len > 0 && s[0] == '?') {
        return s[1..];
    }
    return s;
}

/// Normalize hash string by stripping optional leading `#`.
pub fn stripLeadingHash(s: string): string {
    if (s.len > 0 && s[0] == '#') {
        return s[1..];
    }
    return s;
}

/// Returns true if `s` contains any URLPattern syntax metacharacter.
pub fn hasPatternMeta(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '+' || c == '*' || c == '?' || c == ':' || c == '{' || c == '}' || c == '(' || c == ')' || c == '\\') {
            return true;
        }
    }
    return false;
}

/// WHATWG URLPattern §3 "escape a pattern string":
/// Escapes `+`, `*`, `?`, `:`, `{`, `}`, `(`, `)`, `\` with a leading `\`.
/// Zero-allocation fast path when `s` contains no metacharacters.
pub fn escapePatternString(s: string): string {
    if (!hasPatternMeta(s)) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '+' || c == '*' || c == '?' || c == ':' || c == '{' || c == '}' || c == '(' || c == ')' || c == '\\') {
            out.appendByte('\\') catch return s;
        }
        out.appendByte(c) catch return s;
    }
    return out.toOwnedSlice() catch return s;
}

/// WHATWG URLPattern §2.3 "is an absolute pathname":
/// Returns true if `s` starts with `/`, `\/`, or `{/`.
pub fn isAbsolutePathname(s: string): bool {
    if (s.len == 0) return false;
    if (s[0] == '/') return true;
    if (s.len >= 2 && (s[0] == '\\' || s[0] == '{') && s[1] == '/') return true;
    return false;
}

/// Returns true if `s` starts with `[` or `{[` (IPv6 hostname pattern heuristic per WHATWG §2.3).
pub fn isIPv6HostnamePattern(s: string): bool {
    if (s.len == 0) return false;
    if (s[0] == '[') return true;
    if (s.len >= 2 && s[0] == '{' && s[1] == '[') return true;
    if (s.len >= 2 && s[0] == '\\' && s[1] == '[') return true;
    return false;
}

fn hasUppercaseAscii(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] >= 'A' && s[i] <= 'Z') return true;
    }
    return false;
}

pub fn toLowerAllocIfNeeded(s: string): string {
    if (!hasUppercaseAscii(s)) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out.appendByte(upToLower(s[i])) catch return s;
    }
    return out.toOwnedSlice() catch return s;
}

fn isWtf8LoneSurrogateAt(s: string, i: usize): bool {
    return i + 2 < s.len &&
        s[i] == 0xED &&
        s[i + 1] >= 0xA0 && s[i + 1] <= 0xBF &&
        (s[i + 2] & 0xC0) == 0x80;
}

fn needsSanitize(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\t' || c == '\n' || c == '\r') return true;
        if (c == 0xED && isWtf8LoneSurrogateAt(s, i)) return true;
    }
    return false;
}

/// Strip ASCII tab/newline (`\t`, `\n`, `\r`) and map WTF-8 lone UTF-16 surrogates
/// (`0xED 0xA0..0xBF 0x80..0xBF`) to UTF-8 U+FFFD (`0xEF 0xBF 0xBD`) per WebIDL USVString.
pub fn stripTabAndNewline(s: string): string {
    if (!needsSanitize(s)) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '\t' || c == '\n' || c == '\r') {
            i += 1;
            continue;
        }
        if (c == 0xED && isWtf8LoneSurrogateAt(s, i)) {
            out.appendByte(0xEF) catch return s;
            out.appendByte(0xBF) catch return s;
            out.appendByte(0xBD) catch return s;
            i += 3;
            continue;
        }
        out.appendByte(c) catch return s;
        i += 1;
    }
    return out.toOwnedSlice() catch return s;
}

fn hasNonAscii(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] >= 0x80) return true;
    }
    return false;
}

fn hasUtf8Replacement(s: string): bool {
    let i: usize = 0;
    while (i + 2 < s.len) : (i += 1) {
        if (s[i] == 0xEF && s[i + 1] == 0xBF && s[i + 2] == 0xBD) return true;
    }
    return false;
}

fn appendPercentEncoded(out: *OwnedBytes, c: u8): bool {
    out.appendByte('%') catch return false;
    out.appendByte(HEX_UPPER[@as(usize, c >> 4)]) catch return false;
    out.appendByte(HEX_UPPER[@as(usize, c & 0x0F)]) catch return false;
    return true;
}

fn isC0ControlOrNonAscii(c: u8): bool {
    return c <= 0x1F || c >= 0x7F;
}

fn isFragmentEncodeByte(c: u8): bool {
    return isC0ControlOrNonAscii(c) || c == ' ' || c == '"' || c == '<' || c == '>' || c == '`';
}

fn isQueryEncodeByte(c: u8): bool {
    return isC0ControlOrNonAscii(c) || c == ' ' || c == '"' || c == '#' || c == '<' || c == '>';
}

fn isPathEncodeByte(c: u8): bool {
    return isQueryEncodeByte(c) || c == '?' || c == '`' || c == '{' || c == '}';
}

fn isUserinfoEncodeByte(c: u8): bool {
    return isPathEncodeByte(c) || c == '/' || c == ':' || c == ';' || c == '=' ||
        c == '@' || (c >= '[' && c <= '^') || c == '|';
}

fn percentEncodeUserinfo(s: string): string {
    let needs = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (isUserinfoEncodeByte(s[i])) {
            needs = true;
            break;
        }
    }
    if (!needs) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    i = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isUserinfoEncodeByte(c)) {
            if (!appendPercentEncoded(&out, c)) return s;
        } else {
            out.appendByte(c) catch return s;
        }
    }
    return out.toOwnedSlice() catch return s;
}

fn percentEncodePath(s: string): string {
    let needs = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (isPathEncodeByte(s[i])) {
            needs = true;
            break;
        }
    }
    if (!needs) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    i = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isPathEncodeByte(c)) {
            if (!appendPercentEncoded(&out, c)) return s;
        } else {
            out.appendByte(c) catch return s;
        }
    }
    return out.toOwnedSlice() catch return s;
}

fn percentEncodeOpaquePath(s: string): string {
    let needs = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (isC0ControlOrNonAscii(s[i])) {
            needs = true;
            break;
        }
    }
    if (!needs) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    i = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isC0ControlOrNonAscii(c)) {
            if (!appendPercentEncoded(&out, c)) return s;
        } else {
            out.appendByte(c) catch return s;
        }
    }
    return out.toOwnedSlice() catch return s;
}

fn percentEncodeQuery(s: string): string {
    let needs = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (isQueryEncodeByte(s[i])) {
            needs = true;
            break;
        }
    }
    if (!needs) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    i = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isQueryEncodeByte(c)) {
            if (!appendPercentEncoded(&out, c)) return s;
        } else {
            out.appendByte(c) catch return s;
        }
    }
    return out.toOwnedSlice() catch return s;
}

fn percentEncodeFragment(s: string): string {
    let needs = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (isFragmentEncodeByte(s[i])) {
            needs = true;
            break;
        }
    }
    if (!needs) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    i = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isFragmentEncodeByte(c)) {
            if (!appendPercentEncoded(&out, c)) return s;
        } else {
            out.appendByte(c) catch return s;
        }
    }
    return out.toOwnedSlice() catch return s;
}

/// Validate & canonicalize a protocol fixed-text chunk or literal protocol.
pub fn canonicalizeProtocol(proto: string): string? {
    if (proto.len == 0) return "";
    const clean = stripTabAndNewline(proto);
    if (clean.len == 0) return "";
    if (!upIsAlpha(clean[0])) return null;
    let i: usize = 1;
    while (i < clean.len) : (i += 1) {
        if (!isSchemeChar(clean[i])) return null;
    }
    return toLowerAllocIfNeeded(clean);
}

/// Canonicalize a username fixed-text chunk or literal username (userinfo percent-encode).
pub fn canonicalizeUsername(user: string): string {
    if (user.len == 0) return "";
    return percentEncodeUserinfo(stripTabAndNewline(user));
}

/// Canonicalize a password fixed-text chunk or literal password (userinfo percent-encode).
pub fn canonicalizePassword(pass: string): string {
    if (pass.len == 0) return "";
    return percentEncodeUserinfo(stripTabAndNewline(pass));
}

fn isForbiddenDomainChar(c: u8): bool {
    return c <= 0x1F || c == ' ' || c == '#' || c == '%' || c == '/' ||
        c == ':' || c == '<' || c == '>' || c == '?' || c == '@' ||
        c == '[' || c == '\\' || c == ']' || c == '^' || c == '|' || c == 0x7F;
}

/// WHATWG URLPattern §2.3 "canonicalize an IPv6 hostname":
/// Allows only `[0-9a-fA-F:\[\]]`, lowercases hex digits.
pub fn canonicalizeIPv6Hostname(host: string): string? {
    if (host.len == 0) return "";
    let needs_lower = false;
    let i: usize = 0;
    while (i < host.len) : (i += 1) {
        const c = host[i];
        if (c >= 'A' && c <= 'F') {
            needs_lower = true;
            continue;
        }
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == ':' || c == '[' || c == ']') {
            continue;
        }
        return null;
    }
    if (!needs_lower) return host;
    return toLowerAllocIfNeeded(host);
}

/// WHATWG URLPattern §2.3 "canonicalize a hostname":
/// Strips tabs/newlines, stops at `/`, `\`, `?`, `#`, validates forbidden host code points,
/// applies IDNA `toAscii` for non-ASCII, and lowercases ASCII.
pub fn canonicalizeHostname(host: string): string? {
    if (host.len == 0) return "";
    const stripped = stripTabAndNewline(host);
    if (stripped.len == 0) return "";

    // Special URL host state terminates at `/`, `\`, `?`, `#`
    let end: usize = 0;
    while (end < stripped.len) : (end += 1) {
        const c = stripped[end];
        if (c == '/' || c == '\\' || c == '?' || c == '#') break;
    }
    const sub = stripped[0..end];
    if (sub.len == 0) return "";

    // Bracketed IPv6 literal `[...]`
    if (sub[0] == '[') {
        if (sub.len < 3 || sub[sub.len - 1] != ']') return null;
        return canonicalizeIPv6Hostname(sub);
    }

    // Reject UTF-8 replacement character (lone surrogates converted to U+FFFD)
    if (hasUtf8Replacement(sub)) return null;

    // Non-ASCII domain -> IDNA/punycode toAscii (after rejecting forbidden ASCII host chars)
    if (hasNonAscii(sub)) {
        let j: usize = 0;
        while (j < sub.len) : (j += 1) {
            if (sub[j] < 0x80 && isForbiddenDomainChar(sub[j])) return null;
        }
        const ascii = idnaToAscii(std.heap.page_allocator, sub) catch return null;
        if (ascii.len == 0) return null;
        return ascii;
    }

    let i: usize = 0;
    while (i < sub.len) : (i += 1) {
        if (isForbiddenDomainChar(sub[i])) return null;
    }
    return toLowerAllocIfNeeded(sub);
}

/// WHATWG URLPattern §2.3 "canonicalize a port":
/// Strips tabs/newlines, parses leading digits (<= 65535), strips leading zeros and default port.
pub fn canonicalizePort(port: string, proto: string): string? {
    if (port.len == 0) return "";
    const clean = stripTabAndNewline(port);
    if (clean.len == 0) return "";

    // URL port state with state override parses leading ASCII digits and stops at first non-digit
    let digit_end: usize = 0;
    let val: u32 = 0;
    while (digit_end < clean.len && upIsDigit(clean[digit_end])) : (digit_end += 1) {
        val = val * 10 + @as(u32, clean[digit_end] - '0');
        if (val > 65535) return null;
    }
    if (digit_end == 0) return null;

    // Strip leading zeros (keeping single "0" if val == 0)
    let start: usize = 0;
    while (start + 1 < digit_end && clean[start] == '0') : (start += 1) {}
    const norm = clean[start..digit_end];

    if (proto.len > 0) {
        const def_port = defaultPortForProtocol(proto);
        if (def_port.len > 0 && upEq(norm, def_port)) {
            return "";
        }
    }
    return norm;
}

fn isSingleDotSegment(seg: string): bool {
    return upEq(seg, ".") || upEqCI(seg, "%2e");
}

fn isDoubleDotSegment(seg: string): bool {
    return upEq(seg, "..") || upEqCI(seg, ".%2e") || upEqCI(seg, "%2e.") || upEqCI(seg, "%2e%2e");
}

/// Resolve `.` and `..` dot segments on an absolute path (starting with `/`) and percent-encode with path set.
pub fn normalizeStandardPath(path: string): string {
    if (path.len == 0) return "";
    // Collect segments in a fixed stack array (up to 128 segments)
    let segs: [128]string = [""; 128];
    let seg_count: usize = 0;

    let i: usize = if (path[0] == '/') 1 else 0;
    let trailing_slash = false;
    while (i <= path.len) {
        let seg_end = i;
        while (seg_end < path.len && path[seg_end] != '/' && path[seg_end] != '\\') : (seg_end += 1) {}
        const seg = path[i..seg_end];
        const at_end = (seg_end >= path.len);

        if (isDoubleDotSegment(seg)) {
            if (seg_count > 0) seg_count -= 1;
            if (at_end) trailing_slash = true;
        } else if (isSingleDotSegment(seg)) {
            if (at_end) trailing_slash = true;
        } else {
            if (seg.len > 0 || !at_end) {
                if (seg_count < segs.len) {
                    segs[seg_count] = seg;
                    seg_count += 1;
                }
                trailing_slash = false;
            } else {
                trailing_slash = true;
            }
        }
        if (at_end) break;
        i = seg_end + 1;
    }

    let out = OwnedBytes.init(std.heap.page_allocator);
    if (seg_count == 0) {
        out.appendByte('/') catch return path;
        return out.toOwnedSlice() catch return path;
    }
    let k: usize = 0;
    while (k < seg_count) : (k += 1) {
        out.appendByte('/') catch return path;
        const enc = percentEncodePath(segs[k]);
        out.appendSlice(enc) catch return path;
    }
    if (trailing_slash) {
        out.appendByte('/') catch return path;
    }
    return out.toOwnedSlice() catch return path;
}

/// WHATWG URLPattern §2.3 "canonicalize a pathname" (for standard / special-scheme URLs).
pub fn canonicalizePathname(val: string): string {
    if (val.len == 0) return "";
    const clean = stripTabAndNewline(val);
    if (clean.len == 0) return "";

    const leading_slash = clean[0] == '/' || clean[0] == '\\';
    if (leading_slash) {
        return normalizeStandardPath(clean);
    }

    // Prepend "/-" so leading relative segments like "./foo" or "../foo" are preserved as fixed text
    // while internal "/../" or "/./" are normalized per WHATWG URLPattern §2.3.
    let prefixed = OwnedBytes.init(std.heap.page_allocator);
    prefixed.appendSlice("/-") catch return percentEncodePath(clean);
    prefixed.appendSlice(clean) catch return percentEncodePath(clean);
    const pref_slice = prefixed.toOwnedSlice() catch return percentEncodePath(clean);
    const norm = normalizeStandardPath(pref_slice);
    if (norm.len >= 2 && norm[0] == '/' && norm[1] == '-') {
        return norm[2..];
    }
    return norm;
}

/// WHATWG URLPattern §2.3 "canonicalize an opaque pathname" (for non-special schemes like `data:`, `javascript:`).
pub fn canonicalizeOpaquePathname(val: string): string {
    if (val.len == 0) return "";
    return percentEncodeOpaquePath(stripTabAndNewline(val));
}

/// WHATWG URLPattern §2.3 "canonicalize a search".
pub fn canonicalizeSearch(val: string): string {
    if (val.len == 0) return "";
    return percentEncodeQuery(stripTabAndNewline(val));
}

/// WHATWG URLPattern §2.3 "canonicalize a hash".
pub fn canonicalizeHash(val: string): string {
    if (val.len == 0) return "";
    return percentEncodeFragment(stripTabAndNewline(val));
}

/// Resolve a relative URLPattern pathname (not starting with `/`, `\/`, or `{/`) against an escaped `base_path` directory.
pub fn resolveRelativePatternPath(base_path: string, rel_pat: string): string {
    let dir_end: usize = 0;
    let i: usize = 0;
    while (i < base_path.len) : (i += 1) {
        if (base_path[i] == '/') dir_end = i + 1;
    }
    const base_dir = if (dir_end > 0) base_path[0..dir_end] else "/";
    const esc_dir = escapePatternString(base_dir);

    let out = OwnedBytes.init(std.heap.page_allocator);
    out.appendSlice(esc_dir) catch return rel_pat;
    out.appendSlice(rel_pat) catch return rel_pat;
    return out.toOwnedSlice() catch return rel_pat;
}

/// Resolve a relative URL pathname (for matching input, no pattern escaping) against `base_path` directory.
pub fn resolveRelativeUrlPath(base_path: string, rel_path: string): string {
    let dir_end: usize = 0;
    let i: usize = 0;
    while (i < base_path.len) : (i += 1) {
        if (base_path[i] == '/') dir_end = i + 1;
    }
    const base_dir = if (dir_end > 0) base_path[0..dir_end] else "/";

    let out = OwnedBytes.init(std.heap.page_allocator);
    out.appendSlice(base_dir) catch return rel_path;
    out.appendSlice(rel_path) catch return rel_path;
    return out.toOwnedSlice() catch return rel_path;
}
