// Legacy URL string parser + scheme validator (1:1 port of lib/parse/urlstring.js)
const std = @import("std");
import { PercentEncoding } from "cap:url";
import { Options } from "./options.cp";
import { UrlObj, QueryEntry } from "./types.cp";

fn isSchemeStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isSchemeCont(c: u8): bool {
    return isSchemeStart(c) || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
}

fn toLowerAlloc(alloc: std.mem.Allocator, s: []const u8): ![]const u8 {
    let buf = try unsafe { alloc.alloc(u8, s.len) };
    for (i of 0..s.len) {
        buf[i] = std.ascii.toLower(s[i]);
    }
    return buf;
}

fn decodeQueryComponent(alloc: std.mem.Allocator, raw: []const u8): ![]const u8 {
    if (raw.len == 0) return "";
    let buf = try unsafe { alloc.alloc(u8, raw.len) };
    const n = PercentEncoding.decodeToBuf(raw, true, buf);
    return buf[0..n];
}

fn parseQueryString(alloc: std.mem.Allocator, raw_query: []const u8): ![]const QueryEntry {
    if (raw_query.len == 0) return &.{};
    let entries: std.ArrayList(QueryEntry) = .empty;
    let it = std.mem.splitScalar(u8, raw_query, '&');
    while (part := it.next()) {
        if (part.len == 0) continue;
        if (eq := std.mem.indexOfScalar(u8, part, '=')) {
            const k = try decodeQueryComponent(alloc, part[0..eq]);
            const v = try decodeQueryComponent(alloc, part[eq + 1 ..]);
            try entries.append(alloc, QueryEntry { key: k, value: v });
        } else {
            const k = try decodeQueryComponent(alloc, part);
            try entries.append(alloc, QueryEntry { key: k, value: "" });
        }
    }
    return entries.toOwnedSlice(alloc);
}

fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    for (i of 0..s.len) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

pub fn validScheme(url: []const u8, options: Options): bool {
    for (i of 0..options.rejected_schemes.len) {
        const rs = options.rejected_schemes[i];
        if (url.len > rs.len && std.mem.startsWith(u8, url, rs) && url[rs.len] == ':') {
            return false;
        }
    }
    return true;
}

pub fn parseUrlString(alloc: std.mem.Allocator, url: []const u8, options: Options): !UrlObj {
    if (!validScheme(url, options)) {
        return UrlObj { href: url, valid: false };
    }

    let obj = UrlObj { href: url, valid: true };
    let rest = std.mem.trim(u8, url, " \t\r\n");

    // 1. Parse optional scheme ("proto:")
    if (rest.len > 0 && isSchemeStart(rest[0])) {
        let i: usize = 1;
        while (i < rest.len && isSchemeCont(rest[i])) {
            i += 1;
        }
        if (i < rest.len && rest[i] == ':') {
            obj.scheme = try toLowerAlloc(alloc, rest[0..i]);
            rest = rest[i + 1 ..];
        }
    }

    // 2. Check for leading "//"
    let slashes = false;
    if (rest.len >= 2 && rest[0] == '/' && rest[1] == '/') {
        slashes = true;
        rest = rest[2..];
    }
    obj.extra.slashes = slashes;

    // 3. Parse authority (auth@host:port) when slashes present and (scheme or slashes_denote_host)
    if (slashes && (obj.scheme != null || options.slashes_denote_host)) {
        let auth_end: usize = rest.len;
        for (i of 0..rest.len) {
            if (rest[i] == '/' || rest[i] == '?' || rest[i] == '#') {
                auth_end = i;
                break;
            }
        }
        let authority = rest[0..auth_end];
        rest = rest[auth_end..];

        // Extract optional userinfo@
        if (at := std.mem.lastIndexOfScalar(u8, authority, '@')) {
            obj.auth = authority[0..at];
            authority = authority[at + 1 ..];
        }

        // Extract hostname and optional :port
        if (authority.len > 0) {
            if (authority[0] == '[') {
                if (close := std.mem.indexOfScalar(u8, authority, ']')) {
                    obj.host.full = try toLowerAlloc(alloc, authority[1..close]);
                    if (close + 1 < authority.len && authority[close + 1] == ':') {
                        const p = authority[close + 2 ..];
                        if (isAllDigits(p)) {
                            obj.port = p;
                        }
                    }
                } else {
                    obj.host.full = try toLowerAlloc(alloc, authority);
                }
            } else if (colon := std.mem.indexOfScalar(u8, authority, ':')) {
                obj.host.full = try toLowerAlloc(alloc, authority[0..colon]);
                const p = authority[colon + 1 ..];
                if (isAllDigits(p)) {
                    obj.port = p;
                }
            } else {
                obj.host.full = try toLowerAlloc(alloc, authority);
            }
        }
    }

    // 4. Extract #hash
    if (h_idx := std.mem.indexOfScalar(u8, rest, '#')) {
        obj.hash = rest[h_idx..];
        rest = rest[0..h_idx];
    }

    // 5. Extract ?query
    if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) {
        const search = rest[q_idx..];
        obj.extra.href_info.separator_only_query = std.mem.eql(u8, search, "?");
        obj.query.entries = try parseQueryString(alloc, search[1..]);
        rest = rest[0..q_idx];
    }

    // 6. Remaining is pathname
    if (rest.len > 0) {
        obj.path.absolute.string = rest;
    } else if (slashes && obj.scheme != null) {
        obj.path.absolute.string = "/";
    }

    return obj;
}
