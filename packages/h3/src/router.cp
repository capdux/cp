import { eqIgnoreCase } from "cap:ascii";
import { H3Event, KeyValuePair } from "./event.cp";
import { H3CorsOptions } from "./cors.cp";
const std = @import("std");

pub struct RouteParam {
    pub key: []u8 = "",
    pub value: []u8 = "",
}

pub struct RouteMatch {
    pub route_idx: usize = 0,
    pub params: []RouteParam = [],

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.params) {
            allocator.free(p.key);
            allocator.free(p.value);
        }
        if (_.params.len > 0) allocator.free(_.params);
        _.params = [];
    }

    pub fn getParam(key: []const u8): ([]const u8)? {
        for (p of _.params) {
            if (std.mem.eql(u8, p.key, key)) return p.value;
        }
        return null;
    }
}

pub struct RoutePattern {
    pub method: []u8 = "",
    pub pattern: []u8 = "",
    pub handler_id: usize = 0,
    pub active: bool = true,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.method.len > 0) allocator.free(_.method);
        if (_.pattern.len > 0) allocator.free(_.pattern);
    }
}

/// High-speed H3 route matcher supporting static paths, `:param` segments, `*` single-segment wildcards,
/// `**` catch-all wildcards, and HTTP method filtering (empty method = ALL).
pub struct H3Router {
    pub routes: std.ArrayList(RoutePattern) = std.ArrayList(RoutePattern).empty,

    pub static fn init(): H3Router {
        return H3Router{ routes: std.ArrayList(RoutePattern).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.routes.items.len) {
            _.routes.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.routes.deinit(allocator);
    }

    pub fn addRoute(*_, allocator: std.mem.Allocator, method: []const u8, pattern: []const u8, handler_id: usize): !usize {
        const idx = _.routes.items.len;
        const norm = try normalizeRoutePath(allocator, pattern);
        errdefer allocator.free(norm);
        const mdup: []u8 = if (method.len > 0) try allocator.dupe(u8, method) else try allocator.alloc(u8, 0);
        errdefer if (mdup.len > 0) allocator.free(mdup);
        try _.routes.append(allocator, RoutePattern{
            method: mdup,
            pattern: norm,
            handler_id: handler_id,
            active: true,
        });
        return idx;
    }

    pub fn removeRoute(*_, method: []const u8, pattern: []const u8): bool {
        let removed = false;
        for (i of 0.._.routes.items.len) {
            const idx = @as(usize, @intCast(i));
            const r = &_.routes.items[idx];
            if (!r.active) continue;
            const method_ok = method.len == 0 || eqIgnoreCase(r.method, method);
            if (method_ok && std.mem.eql(u8, r.pattern, pattern)) {
                _.routes.items[idx].active = false;
                removed = true;
            }
        }
        return removed;
    }

    pub fn match(allocator: std.mem.Allocator, method: []const u8, path: []const u8): !RouteMatch? {
        const norm_path = try normalizeRoutePath(allocator, path);
        defer allocator.free(norm_path);

        // Pass 1: exact static matches first (highest specificity)
        for (i of 0.._.routes.items.len) {
            const idx = @as(usize, @intCast(i));
            const r = _.routes.items[idx];
            if (!r.active) continue;
            if (r.method.len > 0 && !eqIgnoreCase(r.method, method)) continue;
            if (std.mem.eql(u8, r.pattern, norm_path) &&
                std.mem.indexOfScalar(u8, r.pattern, ':') == null &&
                std.mem.indexOfScalar(u8, r.pattern, '*') == null)
            {
                return RouteMatch{ route_idx: idx, params: [] };
            }
        }

        // Pass 2: parametric & wildcard routes
        for (i of 0.._.routes.items.len) {
            const idx = @as(usize, @intCast(i));
            const r = _.routes.items[idx];
            if (!r.active) continue;
            if (r.method.len > 0 && !eqIgnoreCase(r.method, method)) continue;
            if (params := try matchPattern(allocator, r.pattern, norm_path)) {
                return RouteMatch{ route_idx: idx, params: params };
            }
        }
        return null;
    }
}

pub fn normalizeRoutePath(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    if (raw.len == 0) return try allocator.dupe(u8, "/");
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (raw[0] != '/') try out.append(allocator, '/');
    let prev_slash = false;
    for (c of raw) {
        if (c == '/') {
            if (!prev_slash) try out.append(allocator, '/');
            prev_slash = true;
        } else {
            try out.append(allocator, c);
            prev_slash = false;
        }
    }
    if (out.items.len > 1 && out.items[out.items.len - 1] == '/') {
        out.items.len -= 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn matchPattern(allocator: std.mem.Allocator, pattern: []const u8, path: []const u8): !([]RouteParam)? {
    let pat_segs = std.ArrayList([]const u8).empty;
    defer pat_segs.deinit(allocator);
    let path_segs = std.ArrayList([]const u8).empty;
    defer path_segs.deinit(allocator);

    let pit = std.mem.splitScalar(u8, pattern, '/');
    while (seg := pit.next()) {
        if (seg.len > 0) try pat_segs.append(allocator, seg);
    }
    let sit = std.mem.splitScalar(u8, path, '/');
    while (seg := sit.next()) {
        if (seg.len > 0) try path_segs.append(allocator, seg);
    }

    let params = std.ArrayList(RouteParam).empty;
    errdefer {
        for (p of params.items) {
            allocator.free(p.key);
            allocator.free(p.value);
        }
        params.deinit(allocator);
    }

    let pi: usize = 0;
    let si: usize = 0;
    while (pi < pat_segs.items.len) {
        const pseg = pat_segs.items[pi];
        if (std.mem.startsWith(u8, pseg, "**")) {
            const pname = if (pseg.len > 2 && pseg[2] == ':') pseg[3..] else "_";
            let rest = std.ArrayList(u8).empty;
            defer rest.deinit(allocator);
            let k = si;
            while (k < path_segs.items.len) {
                if (k > si) try rest.append(allocator, '/');
                try rest.appendSlice(allocator, path_segs.items[k]);
                k += 1;
            }
            try params.append(allocator, RouteParam{
                key: try allocator.dupe(u8, pname),
                value: try allocator.dupe(u8, rest.items),
            });
            return try params.toOwnedSlice(allocator);
        }
        if (si >= path_segs.items.len) {
            for (p of params.items) { allocator.free(p.key); allocator.free(p.value); }
            params.deinit(allocator);
            return null;
        }
        const sseg = path_segs.items[si];
        if (pseg[0] == ':') {
            try params.append(allocator, RouteParam{
                key: try allocator.dupe(u8, pseg[1..]),
                value: try allocator.dupe(u8, sseg),
            });
        } else if (std.mem.eql(u8, pseg, "*")) {
            try params.append(allocator, RouteParam{
                key: try allocator.dupe(u8, "_"),
                value: try allocator.dupe(u8, sseg),
            });
        } else if (!std.mem.eql(u8, pseg, sseg)) {
            for (p of params.items) { allocator.free(p.key); allocator.free(p.value); }
            params.deinit(allocator);
            return null;
        }
        pi += 1;
        si += 1;
    }

    if (si != path_segs.items.len) {
        for (p of params.items) { allocator.free(p.key); allocator.free(p.value); }
        params.deinit(allocator);
        return null;
    }
    return try params.toOwnedSlice(allocator);
}

// ============================================================================
// Route Rules Compiler (h3/rules: redirect, headers, cors, cache, proxy)
// ============================================================================

pub struct RouteRuleHeader {
    pub name: []const u8 = "",
    pub value: []const u8 = "",
}

pub struct RouteRule {
    pub pattern: []const u8 = "",
    pub redirect_to: []const u8 = "",
    pub redirect_status: u16 = 307,
    pub headers: []const RouteRuleHeader = [],
    pub cors: bool = false,
    pub cache_max_age: i64? = null,
    pub proxy_to: []const u8 = "",
}

pub struct RouteRuleMatcher {
    pub rules: std.ArrayList(RouteRule) = std.ArrayList(RouteRule).empty,

    pub static fn init(): RouteRuleMatcher {
        return RouteRuleMatcher{ rules: std.ArrayList(RouteRule).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.rules.deinit(allocator);
    }

    pub fn addRule(*_, allocator: std.mem.Allocator, rule: RouteRule): !void {
        try _.rules.append(allocator, rule);
    }

    pub fn matchAll(allocator: std.mem.Allocator, path: []const u8): ![]RouteRule {
        let matched = std.ArrayList(RouteRule).empty;
        errdefer matched.deinit(allocator);
        for (r of _.rules.items) {
            if (params := try matchPattern(allocator, r.pattern, path)) {
                for (p of params) { allocator.free(p.key); allocator.free(p.value); }
                if (params.len > 0) allocator.free(params);
                try matched.append(allocator, r);
            }
        }
        return try matched.toOwnedSlice(allocator);
    }
}
