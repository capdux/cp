// URI path pattern matcher (`/users/:id/posts/*rest`), shortest relative URI diff,
// and CORS / origin allowlist matching.
const std = @import("std");
import { URI } from "./uri.cp";
import { Path } from "./path.cp";

/// A single extracted path parameter (`:name` or `*name`) from `matchPathPattern`.
pub struct RouteParam {
    pub name: []const u8,
    pub value: []const u8,
}

/// Result of matching a URI path against a route pattern.
pub struct RouteMatch {
    pub matched: bool,
    pub params: [16]RouteParam,
    pub param_count: usize,

    pub fn paramSlice(): []const RouteParam {
        return _.params[0.._.param_count];
    }

    pub fn getParam(name: []const u8): ([]const u8)? {
        for (i of 0.._.param_count) {
            if (std.mem.eql(u8, _.params[i].name, name)) {
                return _.params[i].value;
            }
        }
        return null;
    }
}

/// Matches `path_str` against a pattern such as `/api/v1/users/:user_id/files/*filepath`.
/// - Literal segments must match exactly
/// - `:name` matches any single non-empty segment
/// - `*name` matches all remaining path characters (including `/`)
pub fn matchPathPattern(pattern: []const u8, path_str: []const u8): RouteMatch {
    let res = RouteMatch {
        matched: false,
        params: undefined,
        param_count: 0,
    };

    const p_trimmed = if (pattern.len > 0 && pattern[0] == '/') pattern[1..] else pattern;
    const s_trimmed = if (path_str.len > 0 && path_str[0] == '/') path_str[1..] else path_str;
    if (pattern.len > 0 && path_str.len > 0 && (pattern[0] == '/') != (path_str[0] == '/')) {
        return res;
    }

    let pi: usize = 0;
    let si: usize = 0;
    while (pi < p_trimmed.len) {
        let p_end = pi;
        while (p_end < p_trimmed.len && p_trimmed[p_end] != '/') p_end += 1;
        const p_seg = p_trimmed[pi..p_end];

        if (p_seg.len > 0 && p_seg[0] == '*') {
            if (res.param_count < res.params.len) {
                res.params[res.param_count] = RouteParam {
                    name: p_seg[1..],
                    value: s_trimmed[si..],
                };
                res.param_count += 1;
            }
            res.matched = true;
            return res;
        }

        if (si > s_trimmed.len) return res;
        let s_end = si;
        while (s_end < s_trimmed.len && s_trimmed[s_end] != '/') s_end += 1;
        const s_seg = s_trimmed[si..s_end];

        if (p_seg.len > 0 && p_seg[0] == ':') {
            if (s_seg.len == 0) return res;
            if (res.param_count < res.params.len) {
                res.params[res.param_count] = RouteParam {
                    name: p_seg[1..],
                    value: s_seg,
                };
                res.param_count += 1;
            }
        } else {
            if (!std.mem.eql(u8, p_seg, s_seg)) return res;
        }

        pi = if (p_end < p_trimmed.len) p_end + 1 else p_trimmed.len;
        si = if (s_end < s_trimmed.len) s_end + 1 else s_trimmed.len;
        if (p_end < p_trimmed.len && s_end == s_trimmed.len) {
            // Pattern expects another slash/segment that path lacks (unless next is trailing empty)
            if (pi < p_trimmed.len) return res;
        }
    }

    if (si < s_trimmed.len) return res;
    res.matched = true;
    return res;
}

/// Computes the shortest relative URI reference that resolves from `base` to `target`
/// (the inverse of RFC 3986 Section 5.2 resolution).
pub fn diffRelativeUri(alloc: std.mem.Allocator, base: *const URI, target: *const URI): ![]u8 {
    // If scheme or authority differs, return full target URI
    if (!base.scheme().eql(target.scheme())) {
        return target.toString(alloc);
    }
    const b_has_auth = base.hasAuthority();
    const t_has_auth = target.hasAuthority();
    if (b_has_auth != t_has_auth) {
        return target.toString(alloc);
    }
    if (b_has_auth) {
        if (!base.authority().?.eql(target.authority().?)) {
            return target.toString(alloc);
        }
    }

    const b_segs = base.path().segments();
    const t_segs = target.path().segments();

    // Directory prefix of `base` excludes its last segment
    const b_dir_len: usize = if (b_segs.len > 0) b_segs.len - 1 else 0;
    const t_dir_len: usize = if (t_segs.len > 0) t_segs.len - 1 else 0;
    let common: usize = 0;
    while (common < b_dir_len && common < t_dir_len && b_segs[common].eql(t_segs[common])) {
        common += 1;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const up_count = b_dir_len - common;
    let wrote_any = false;
    for (u of 0..up_count) {
        * = u;
        if (wrote_any) try out.append(alloc, '/');
        try out.appendSlice(alloc, "..");
        wrote_any = true;
    }
    for (i of common..t_segs.len) {
        if (wrote_any) try out.append(alloc, '/');
        try out.appendSlice(alloc, t_segs[i].asStr());
        wrote_any = true;
    }
    if (!wrote_any) {
        try out.append(alloc, '.');
    }

    if (q := target.query()) {
        try out.append(alloc, '?');
        try out.appendSlice(alloc, q.asStr());
    }
    if (f := target.fragment()) {
        try out.append(alloc, '#');
        try out.appendSlice(alloc, f.asStr());
    }
    return try out.toOwnedSlice(alloc);
}

/// Checks whether `host` matches a wildcard hostname pattern (e.g. `*.example.com` or `example.com`).
pub fn matchHostPattern(pattern: []const u8, host: []const u8): bool {
    if (std.mem.eql(u8, pattern, "*")) return true;
    if (std.mem.startsWith(u8, pattern, "*.")) {
        const suffix = pattern[1..]; // `.example.com`
        if (host.len <= suffix.len) return false;
        return std.ascii.eqlIgnoreCase(host[host.len - suffix.len ..], suffix);
    }
    return std.ascii.eqlIgnoreCase(pattern, host);
}

/// Checks whether a candidate `URI` matches any origin pattern in `allowlist` (`*` or `scheme://host[:port]`).
pub fn isOriginAllowed(alloc: std.mem.Allocator, candidate: *const URI, allowlist: []const []const u8): !bool {
    const cand_origin = (try candidate.originString(alloc)) orelse return false;
    defer alloc.free(cand_origin);
    for (i of 0..allowlist.len) {
        const rule = allowlist[i];
        if (std.mem.eql(u8, rule, "*")) return true;
        if (std.ascii.eqlIgnoreCase(cand_origin, rule)) return true;
    }
    return false;
}
