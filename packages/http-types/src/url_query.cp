// HTTP URL parser, percent-encoding/decoding, and application/x-www-form-urlencoded QueryParams.
// Provides RFC 3986 URL decomposition and `Request::query` / form-body manipulation.

import { eqIgnoreCase, isAlnum, isHexDigit, toLowerByte } from "cap:ascii";
import { parseU64, appendU64 } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Percent-Encoding & Decoding (RFC 3986 / application/x-www-form-urlencoded)
// ============================================================================

const HEX_UPPER: []const u8 = "0123456789ABCDEF";

fn isUnreserved(b: u8): bool {
    return isAlnum(b) || b == '-' || b == '.' || b == '_' || b == '~';
}

fn hexValByte(b: u8): u8 {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    return b - 'A' + 10;
}

/// Percent-encode `input` per RFC 3986 (leaving unreserved chars unescaped).
/// If `form_space` is `true`, encodes `' '` as `'+'` (for `application/x-www-form-urlencoded`).
pub fn percentEncode(allocator: std.mem.Allocator, input: []const u8, form_space: bool): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (isUnreserved(b)) {
            try out.appendByte(b);
        } else if (form_space && b == ' ') {
            try out.appendByte('+');
        } else {
            try out.appendByte('%');
            try out.appendByte(HEX_UPPER[@as(usize, b >> 4)]);
            try out.appendByte(HEX_UPPER[@as(usize, b & 0xF)]);
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Percent-decode `input` into a newly allocated buffer.
/// If `form_plus` is `true`, decodes `'+'` as `' '` (for `application/x-www-form-urlencoded`).
pub fn percentDecode(allocator: std.mem.Allocator, input: []const u8, form_plus: bool): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b == '%' && i + 2 < input.len && isHexDigit(input[i + 1]) && isHexDigit(input[i + 2])) {
            const decoded: u8 = (hexValByte(input[i + 1]) << 4) | hexValByte(input[i + 2]);
            try out.appendByte(decoded);
            i += 3;
        } else if (form_plus && b == '+') {
            try out.appendByte(' ');
            i += 1;
        } else {
            try out.appendByte(b);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

// ============================================================================
// QueryParam & QueryParams
// ============================================================================

/// A single decoded `(key, value)` query parameter.
pub struct QueryParam {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

/// Ordered multi-map of URL query parameters (`?a=1&b=2&a=3`) and
/// `application/x-www-form-urlencoded` form fields.
pub struct QueryParams {
    pub pairs: std.ArrayList(QueryParam),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): QueryParams {
        return QueryParams {
            pairs: std.ArrayList(QueryParam).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.pairs.items.len) {
            _.pairs.items[i].deinit(_.allocator);
            i += 1;
        }
        _.pairs.deinit(_.allocator);
    }

    /// Parse a raw query string (with or without leading `?`).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): !QueryParams {
        let qp = QueryParams.init(allocator);
        errdefer qp.deinit();
        const s = if (raw.len > 0 && raw[0] == '?') raw[1..raw.len] else raw;
        if (s.len == 0) return qp;

        let start: usize = 0;
        while (start <= s.len) {
            let end = start;
            while (end < s.len && s[end] != '&') end += 1;
            const seg = s[start..end];
            if (seg.len > 0) {
                let eq: usize? = null;
                let k: usize = 0;
                while (k < seg.len) {
                    if (seg[k] == '=') {
                        eq = k;
                        break;
                    }
                    k += 1;
                }
                if (eq != null) {
                    const dk = try percentDecode(allocator, seg[0..eq.?], true);
                    errdefer { unsafe { allocator.free(dk); } }
                    const dv = try percentDecode(allocator, seg[eq.? + 1 .. seg.len], true);
                    try qp.pairs.append(allocator, QueryParam { key: dk, value: dv });
                } else {
                    const dk = try percentDecode(allocator, seg, true);
                    errdefer { unsafe { allocator.free(dk); } }
                    const dv = try unsafe { allocator.dupe(u8, "") };
                    try qp.pairs.append(allocator, QueryParam { key: dk, value: dv });
                }
            }
            if (end >= s.len) break;
            start = end + 1;
        }
        return qp;
    }

    /// Append a `(key, value)` pair.
    pub fn append(*_, key: []const u8, val: []const u8): !void {
        const k = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(k); } }
        const v = try unsafe { _.allocator.dupe(u8, val) };
        try _.pairs.append(_.allocator, QueryParam { key: k, value: v });
    }

    /// Set (replace all existing occurrences of `key` with a single value).
    pub fn set(*_, key: []const u8, val: []const u8): !void {
        * = _.remove(key);
        try _.append(key, val);
    }

    /// Return the first value for `key`, or `null`.
    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.pairs.items.len) {
            if (std.mem.eql(u8, _.pairs.items[i].key, key)) {
                return _.pairs.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Remove all occurrences of `key`. Returns the number of removed entries.
    pub fn remove(*_, key: []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.pairs.items.len) {
            if (std.mem.eql(u8, _.pairs.items[i].key, key)) {
                let p = _.pairs.orderedRemove(i);
                p.deinit(_.allocator);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn len(): usize {
        return _.pairs.items.len;
    }

    pub fn isEmpty(): bool {
        return _.pairs.items.len == 0;
    }

    /// Encode all parameters as `"k1=v1&k2=v2"` (`application/x-www-form-urlencoded`).
    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.pairs.items.len) {
            if (i > 0) try out.appendByte('&');
            const ek = try percentEncode(allocator, _.pairs.items[i].key, true);
            defer { unsafe { allocator.free(ek); } }
            const ev = try percentEncode(allocator, _.pairs.items[i].value, true);
            defer { unsafe { allocator.free(ev); } }
            try out.appendSlice(ek);
            try out.appendByte('=');
            try out.appendSlice(ev);
            i += 1;
        }
        return out.toOwnedSlice();
    }
}

// ============================================================================
// HttpUrl (RFC 3986 HTTP/HTTPS/WS/WSS URL Decomposition & Serialization)
// ============================================================================

/// Structured HTTP URL representation mirroring `http_types::Url`.
pub struct HttpUrl {
    pub scheme_str: []u8,
    pub host_str: []u8,
    pub port_val: u16?,
    pub path_str: []u8,
    pub query_str: ([]u8)?,
    pub fragment_str: ([]u8)?,
    pub allocator: std.mem.Allocator,

    /// Parse an absolute HTTP/HTTPS/WS/WSS URL (e.g. `"https://example.com:8443/api/v1?x=1#top"`).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): HttpUrl? {
        // Find "://"
        let sep: usize? = null;
        let i: usize = 0;
        while (i + 2 < raw.len) {
            if (raw[i] == ':' && raw[i + 1] == '/' && raw[i + 2] == '/') {
                sep = i;
                break;
            }
            i += 1;
        }
        if (sep == null || sep.? == 0) return null;

        let sch_buf = unsafe { allocator.alloc(u8, sep.?) } catch return null;
        for (k of 0..sep.?) sch_buf[k] = toLowerByte(raw[k]);

        const after_scheme = raw[sep.? + 3 .. raw.len];
        // Split fragment '#'
        let frag_pos: usize = after_scheme.len;
        let f: usize = 0;
        while (f < after_scheme.len) {
            if (after_scheme[f] == '#') {
                frag_pos = f;
                break;
            }
            f += 1;
        }
        const before_frag = after_scheme[0..frag_pos];
        const frag_slice: ([]const u8)? = if (frag_pos < after_scheme.len) after_scheme[frag_pos + 1 .. after_scheme.len] else null;

        // Split query '?'
        let q_pos: usize = before_frag.len;
        let q: usize = 0;
        while (q < before_frag.len) {
            if (before_frag[q] == '?') {
                q_pos = q;
                break;
            }
            q += 1;
        }
        const before_q = before_frag[0..q_pos];
        const q_slice: ([]const u8)? = if (q_pos < before_frag.len) before_frag[q_pos + 1 .. before_frag.len] else null;

        // Split authority and path at first '/'
        let slash_pos: usize = before_q.len;
        let s: usize = 0;
        while (s < before_q.len) {
            if (before_q[s] == '/') {
                slash_pos = s;
                break;
            }
            s += 1;
        }
        const authority = before_q[0..slash_pos];
        if (authority.len == 0) {
            unsafe { allocator.free(sch_buf); }
            return null;
        }
        const path_slice = if (slash_pos < before_q.len) before_q[slash_pos..before_q.len] else "/";

        // Parse host[:port] (supporting IPv6 bracketed hosts `[::1]:8080`)
        let host_slice = authority;
        let port_opt: u16? = null;
        if (authority[0] == '[') {
            let rb: usize? = null;
            let k: usize = 1;
            while (k < authority.len) {
                if (authority[k] == ']') {
                    rb = k;
                    break;
                }
                k += 1;
            }
            if (rb == null) {
                unsafe { allocator.free(sch_buf); }
                return null;
            }
            host_slice = authority[0 .. rb.? + 1];
            if (rb.? + 1 < authority.len) {
                if (authority[rb.? + 1] != ':') {
                    unsafe { allocator.free(sch_buf); }
                    return null;
                }
                const pv = parseU64(authority[rb.? + 2 .. authority.len]) orelse {
                    unsafe { allocator.free(sch_buf); }
                    return null;
                };
                if (pv > 65535) {
                    unsafe { allocator.free(sch_buf); }
                    return null;
                }
                port_opt = @intCast(pv);
            }
        } else {
            let colon: usize? = null;
            let k: usize = 0;
            while (k < authority.len) {
                if (authority[k] == ':') {
                    colon = k;
                    break;
                }
                k += 1;
            }
            if (colon != null) {
                host_slice = authority[0..colon.?];
                const pv = parseU64(authority[colon.? + 1 .. authority.len]) orelse {
                    unsafe { allocator.free(sch_buf); }
                    return null;
                };
                if (pv > 65535) {
                    unsafe { allocator.free(sch_buf); }
                    return null;
                }
                port_opt = @intCast(pv);
            }
        }

        let host_buf = unsafe { allocator.alloc(u8, host_slice.len) } catch {
            unsafe { allocator.free(sch_buf); }
            return null;
        };
        for (k of 0..host_slice.len) host_buf[k] = toLowerByte(host_slice[k]);

        const path_buf = unsafe { allocator.dupe(u8, path_slice) } catch {
            unsafe { allocator.free(sch_buf); }
            unsafe { allocator.free(host_buf); }
            return null;
        };

        let q_buf: ([]u8)? = null;
        if (q_slice != null) {
            q_buf = unsafe { allocator.dupe(u8, q_slice.?) } catch {
                unsafe { allocator.free(sch_buf); }
                unsafe { allocator.free(host_buf); }
                unsafe { allocator.free(path_buf); }
                return null;
            };
        }

        let f_buf: ([]u8)? = null;
        if (frag_slice != null) {
            f_buf = unsafe { allocator.dupe(u8, frag_slice.?) } catch {
                unsafe { allocator.free(sch_buf); }
                unsafe { allocator.free(host_buf); }
                unsafe { allocator.free(path_buf); }
                if (q_buf != null) unsafe { allocator.free(q_buf.?); }
                return null;
            };
        }

        return HttpUrl {
            scheme_str: sch_buf,
            host_str: host_buf,
            port_val: port_opt,
            path_str: path_buf,
            query_str: q_buf,
            fragment_str: f_buf,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.scheme_str); }
        unsafe { _.allocator.free(_.host_str); }
        unsafe { _.allocator.free(_.path_str); }
        if (_.query_str != null) unsafe { _.allocator.free(_.query_str.?); }
        if (_.fragment_str != null) unsafe { _.allocator.free(_.fragment_str.?); }
    }

    pub fn scheme(): []const u8 {
        return _.scheme_str;
    }

    pub fn host(): []const u8 {
        return _.host_str;
    }

    pub fn port(): u16? {
        return _.port_val;
    }

    /// Return the explicit port or the default port for `http`/`ws` (80) or `https`/`wss` (443).
    pub fn portOrKnownDefault(): u16? {
        if (_.port_val != null) return _.port_val;
        if (eqIgnoreCase(_.scheme_str, "http") || eqIgnoreCase(_.scheme_str, "ws")) return 80;
        if (eqIgnoreCase(_.scheme_str, "https") || eqIgnoreCase(_.scheme_str, "wss")) return 443;
        return null;
    }

    pub fn path(): []const u8 {
        return _.path_str;
    }

    pub fn query(): ([]const u8)? {
        if (_.query_str != null) return _.query_str.?;
        return null;
    }

    pub fn fragment(): ([]const u8)? {
        if (_.fragment_str != null) return _.fragment_str.?;
        return null;
    }

    /// Serialize this `HttpUrl` back to a full URL string.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, _.scheme_str);
        try out.appendSlice(allocator, "://");
        try out.appendSlice(allocator, _.host_str);
        if (_.port_val != null) {
            try out.append(allocator, ':');
            try appendU64(allocator, &out, @as(u64, _.port_val.?));
        }
        try out.appendSlice(allocator, _.path_str);
        if (_.query_str != null) {
            try out.append(allocator, '?');
            try out.appendSlice(allocator, _.query_str.?);
        }
        if (_.fragment_str != null) {
            try out.append(allocator, '#');
            try out.appendSlice(allocator, _.fragment_str.?);
        }
        return out.toOwnedSlice(allocator);
    }
}
