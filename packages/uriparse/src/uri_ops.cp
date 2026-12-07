// High-level RFC 3986 URI manipulation, canonicalization, security redaction, and domain utilities.
const std = @import("std");
import { URI } from "./uri.cp";
import { URIReference } from "./uri_reference.cp";
import { Path } from "./path.cp";
import { Query } from "./query.cp";
import { FormQuery } from "./form_query.cp";

/// Canonicalizes a URI string in one call:
/// parses strictly, normalizes scheme/authority/path/query/fragment, removes dot segments,
/// and strips default port for known schemes (e.g. `:80` for `http`, `:443` for `https`).
pub fn canonicalizeUriString(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let u = try URI.parse(alloc, input);
    defer u.deinit();
    try u.normalize();
    u.removeDefaultPort();
    return u.toString(alloc);
}

/// Returns true if two URI strings are RFC 3986 equivalent after full normalization & default-port removal.
pub fn urisEquivalent(alloc: std.mem.Allocator, left: []const u8, right: []const u8): !bool {
    let uri_a = try URI.parse(alloc, left);
    defer uri_a.deinit();
    let uri_b = try URI.parse(alloc, right);
    defer uri_b.deinit();
    try uri_a.normalize();
    try uri_b.normalize();
    uri_a.removeDefaultPort();
    uri_b.removeDefaultPort();
    return uri_a.eql(&uri_b);
}

/// Returns true if `a` and `b` refer to the same document (identical when fragments are ignored).
pub fn isSameDocument(alloc: std.mem.Allocator, a: *const URI, b: *const URI): !bool {
    let wa = try a.withoutFragment(alloc);
    defer wa.deinit();
    let wb = try b.withoutFragment(alloc);
    defer wb.deinit();
    return wa.eql(&wb);
}

/// Returns a new URI string with any `username:password@` credentials redacted to `***@` (for safe logging).
pub fn redactCredentials(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let u = try URI.parse(alloc, input);
    defer u.deinit();
    if (u.inner.authority != null) {
        if (u.inner.authority.?.username != null || u.inner.authority.?.password != null) {
            if (u.inner.authority.?.username != null) {
                u.inner.authority.?.username.?.deinit();
                u.inner.authority.?.username = null;
            }
            if (u.inner.authority.?.password != null) {
                u.inner.authority.?.password.?.deinit();
                u.inner.authority.?.password = null;
            }
        }
    }
    return u.toString(alloc);
}

/// Joins an extra path segment onto `uri` and returns a new owned `URI`.
pub fn joinPathSegment(alloc: std.mem.Allocator, base: *const URI, segment: []const u8): !URI {
    let copy = try base.clone(alloc);
    errdefer copy.deinit();
    try copy.inner.path.push(segment);
    return copy;
}

/// Replaces or inserts query parameter `key=value` on `base`, returning a new owned `URI`.
pub fn withQueryParam(alloc: std.mem.Allocator, base: *const URI, key: []const u8, value: []const u8): !URI {
    let copy = try base.clone(alloc);
    errdefer copy.deinit();

    let fq = if (q := copy.inner.query)
        try FormQuery.fromQuery(alloc, q)
    else
        FormQuery.init(alloc);
    defer fq.deinit();

    try fq.set(key, value);
    const new_q = try fq.toQuery(alloc);
    if (copy.inner.query != null) copy.inner.query.?.deinit();
    copy.inner.query = new_q;
    return copy;
}

/// Removes all occurrences of query parameter `key` from `base`, returning a new owned `URI`.
pub fn withoutQueryParam(alloc: std.mem.Allocator, base: *const URI, key: []const u8): !URI {
    let copy = try base.clone(alloc);
    errdefer copy.deinit();
    if (copy.inner.query == null) return copy;

    let fq = try FormQuery.fromQuery(alloc, copy.inner.query.?);
    defer fq.deinit();
    * = fq.remove(key);

    copy.inner.query.?.deinit();
    if (fq.isEmpty()) {
        copy.inner.query = null;
    } else {
        copy.inner.query = try fq.toQuery(alloc);
    }
    return copy;
}

/// Returns true if `uri` points to a loopback/localhost host (`localhost`, `127.x.x.x`, or `::1`).
pub fn isLocalhostUri(uri: *const URI): bool {
    const auth = uri.authority() orelse return false;
    return switch (auth.host.kind) {
        .IPv4 => auth.host.ipv4.isLoopback(),
        .IPv6 => auth.host.ipv6.isLoopback(),
        .RegisteredName => blk: {
            const rn = auth.host.reg_name.asStr();
            break :blk std.ascii.eqlIgnoreCase(rn, "localhost") ||
                std.ascii.endsWithIgnoreCase(rn, ".localhost");
        },
    };
}

/// Returns true if `child` is located at or under `parent` (same origin and path prefix match).
pub fn isSubpathOf(parent: *const URI, child: *const URI): bool {
    if (!parent.sameOrigin(child)) return false;
    const p_segs = parent.path().segments();
    const c_segs = child.path().segments();
    // Ignore trailing empty segment on parent (e.g. `/api/` is parent of `/api/v1`)
    let p_len = p_segs.len;
    if (p_len > 0 && p_segs[p_len - 1].isEmpty()) p_len -= 1;
    if (c_segs.len < p_len) return false;
    for (i of 0..p_len) {
        if (!p_segs[i].eql(c_segs[i])) return false;
    }
    return true;
}

/// Split representation of a DNS registered name (top-level domain, registrable label, subdomain).
pub struct DomainParts {
    pub full: []const u8,
    pub tld: ([]const u8)?,
    pub sld: ([]const u8)?,
    pub subdomain: ([]const u8)?,
    pub label_count: usize,
}

/// Splits a DNS hostname into TLD, second-level domain, and optional subdomain prefix.
pub fn splitDomainParts(host: []const u8): DomainParts {
    const trimmed = if (host.len > 0 && host[host.len - 1] == '.') host[0 .. host.len - 1] else host;
    if (trimmed.len == 0) {
        return DomainParts { full: trimmed, tld: null, sld: null, subdomain: null, label_count: 0 };
    }
    let last_dot: usize? = null;
    let prev_dot: usize? = null;
    let count: usize = 1;
    for (i of 0..trimmed.len) {
        if (trimmed[i] == '.') {
            prev_dot = last_dot;
            last_dot = i;
            count += 1;
        }
    }
    if (ld := last_dot) {
        const tld = trimmed[ld + 1 ..];
        if (pd := prev_dot) {
            return DomainParts {
                full: trimmed,
                tld: tld,
                sld: trimmed[pd + 1 .. ld],
                subdomain: trimmed[0..pd],
                label_count: count,
            };
        }
        return DomainParts {
            full: trimmed,
            tld: tld,
            sld: trimmed[0..ld],
            subdomain: null,
            label_count: count,
        };
    }
    return DomainParts {
        full: trimmed,
        tld: null,
        sld: trimmed,
        subdomain: null,
        label_count: 1,
    };
}

/// Extracts the file extension (without `.`) from the final path segment of `uri`, or `null`.
pub fn pathExtension(uri: *const URI): ([]const u8)? {
    const segs = uri.path().segments();
    if (segs.len == 0) return null;
    const last = segs[segs.len - 1].asStr();
    if (last.len < 2) return null;
    let i = last.len - 1;
    while (i > 0) {
        if (last[i] == '.') {
            if (i + 1 < last.len) return last[i + 1 ..];
            return null;
        }
        i -= 1;
    }
    return null;
}
