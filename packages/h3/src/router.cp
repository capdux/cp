import { eqIgnoreCase } from "cap:ascii";
import { H3Event, KeyValuePair } from "./event.cp";
import { H3CorsOptions } from "./cors.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub struct RouteParam {
    pub key: []u8 = "",
    pub value: []u8 = "",
}

pub struct RouteMatch {
    pub route_idx: usize = 0,
    pub params: []RouteParam = [],

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.params) {
            unsafe { allocator.free(p.key); }
            unsafe { allocator.free(p.value); }
        }
        if (_.params.len > 0) unsafe { allocator.free(_.params); }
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
        if (_.method.len > 0) unsafe { allocator.free(_.method); }
        if (_.pattern.len > 0) unsafe { allocator.free(_.pattern); }
    }
}

/// High-speed H3 route matcher supporting static paths, `:param` segments, `*` single-segment wildcards,
/// `**` catch-all wildcards, and HTTP method filtering (empty method = ALL).
pub struct H3Router {
    pub routes: ManagedVec<RoutePattern>? = null,

    pub static fn init(): H3Router {
        return H3Router{ routes: null };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.routes != null) {
            const routes = &_.routes.?;
            for (i of 0..routes.items.len) {
                routes.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            routes.deinit();
            _.routes = null;
        }
    }

    pub fn addRoute(*_, allocator: std.mem.Allocator, method: []const u8, pattern: []const u8, handler_id: usize): !usize {
        if (_.routes == null) _.routes = ManagedVec<RoutePattern>.init(allocator);
        const routes = &_.routes.?;
        const idx = routes.items.len;
        const norm = try normalizeRoutePath(allocator, pattern);
        errdefer { unsafe { allocator.free(norm); } }
        const mdup: []u8 = if (method.len > 0) try unsafe { allocator.dupe(u8, method) } else try unsafe { allocator.alloc(u8, 0) };
        errdefer if (mdup.len > 0) unsafe { allocator.free(mdup); }
        try routes.push(RoutePattern{
            method: mdup,
            pattern: norm,
            handler_id: handler_id,
            active: true,
        });
        return idx;
    }

    pub fn removeRoute(*_, method: []const u8, pattern: []const u8): bool {
        let removed = false;
        if (_.routes != null) {
            const routes = &_.routes.?;
            for (i of 0..routes.items.len) {
                const idx = @as(usize, @intCast(i));
                const r = &routes.items[idx];
                if (!r.active) continue;
                const method_ok = method.len == 0 || eqIgnoreCase(r.method, method);
                if (method_ok && std.mem.eql(u8, r.pattern, pattern)) {
                    routes.items[idx].active = false;
                    removed = true;
                }
            }
        }
        return removed;
    }

    pub fn match(allocator: std.mem.Allocator, method: []const u8, path: []const u8): !RouteMatch? {
        if (_.routes == null) return null;
        const routes = &_.routes.?;
        const norm_path = try normalizeRoutePath(allocator, path);
        defer { unsafe { allocator.free(norm_path); } }

        // Pass 1: exact static matches first (highest specificity)
        for (i of 0..routes.items.len) {
            const idx = @as(usize, @intCast(i));
            const r = routes.items[idx];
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
        for (i of 0..routes.items.len) {
            const idx = @as(usize, @intCast(i));
            const r = routes.items[idx];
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
    if (raw.len == 0) return try unsafe { allocator.dupe(u8, "/") };
    let out = OwnedBytes.init(allocator);
    if (raw[0] != '/') try out.appendByte('/');
    let prev_slash = false;
    for (c of raw) {
        if (c == '/') {
            if (!prev_slash) try out.appendByte('/');
            prev_slash = true;
        } else {
            try out.appendByte(c);
            prev_slash = false;
        }
    }
    if (out.items.len > 1 && out.items[out.items.len - 1] == '/') {
        out.truncate(out.items.len - 1);
    }
    return try out.toOwnedSlice();
}

pub fn matchPattern(allocator: std.mem.Allocator, pattern: []const u8, path: []const u8): !([]RouteParam)? {
    let pat_segs = ManagedVec<[]const u8>.init(allocator);
    let path_segs = ManagedVec<[]const u8>.init(allocator);

    let pit = std.mem.splitScalar(u8, pattern, '/');
    while (seg := pit.next()) {
        if (seg.len > 0) try pat_segs.push(seg);
    }
    let sit = std.mem.splitScalar(u8, path, '/');
    while (seg := sit.next()) {
        if (seg.len > 0) try path_segs.push(seg);
    }

    let params = ManagedVec<RouteParam>.init(allocator);
    errdefer {
        for (p of params.items) {
            unsafe { allocator.free(p.key); }
            unsafe { allocator.free(p.value); }
        }
    }

    let pi: usize = 0;
    let si: usize = 0;
    while (pi < pat_segs.items.len) {
        const pseg = pat_segs.items[pi];
        if (std.mem.startsWith(u8, pseg, "**")) {
            const pname = if (pseg.len > 2 && pseg[2] == ':') pseg[3..] else "_";
            let rest = OwnedBytes.init(allocator);
            let k = si;
            while (k < path_segs.items.len) {
                if (k > si) try rest.appendByte('/');
                try rest.appendSlice(path_segs.items[k]);
                k += 1;
            }
            try params.push(RouteParam{
                key: try unsafe { allocator.dupe(u8, pname) },
                value: try unsafe { allocator.dupe(u8, rest.items) },
            });
            return try params.toOwnedSlice();
        }
        if (si >= path_segs.items.len) {
            for (p of params.items) { unsafe { allocator.free(p.key); } unsafe { allocator.free(p.value); } }
            return null;
        }
        const sseg = path_segs.items[si];
        if (pseg[0] == ':') {
            try params.push(RouteParam{
                key: try unsafe { allocator.dupe(u8, pseg[1..]) },
                value: try unsafe { allocator.dupe(u8, sseg) },
            });
        } else if (std.mem.eql(u8, pseg, "*")) {
            try params.push(RouteParam{
                key: try unsafe { allocator.dupe(u8, "_") },
                value: try unsafe { allocator.dupe(u8, sseg) },
            });
        } else if (!std.mem.eql(u8, pseg, sseg)) {
            for (p of params.items) { unsafe { allocator.free(p.key); } unsafe { allocator.free(p.value); } }
            return null;
        }
        pi += 1;
        si += 1;
    }

    if (si != path_segs.items.len) {
        for (p of params.items) { unsafe { allocator.free(p.key); } unsafe { allocator.free(p.value); } }
        return null;
    }
    return try params.toOwnedSlice();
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
    pub rules: ManagedVec<RouteRule>? = null,

    pub static fn init(): RouteRuleMatcher {
        return RouteRuleMatcher{ rules: null };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        if (_.rules != null) {
            const rules = &_.rules.?;
            rules.deinit();
            _.rules = null;
        }
    }

    pub fn addRule(*_, allocator: std.mem.Allocator, rule: RouteRule): !void {
        if (_.rules == null) _.rules = ManagedVec<RouteRule>.init(allocator);
        const rules = &_.rules.?;
        try rules.push(rule);
    }

    pub fn matchAll(allocator: std.mem.Allocator, path: []const u8): ![]RouteRule {
        let matched = ManagedVec<RouteRule>.init(allocator);
        if (_.rules != null) {
            const rules = &_.rules.?;
            for (r of rules.items) {
                if (params := try matchPattern(allocator, r.pattern, path)) {
                    for (p of params) { unsafe { allocator.free(p.key); } unsafe { allocator.free(p.value); } }
                    if (params.len > 0) unsafe { allocator.free(params); }
                    try matched.push(r);
                }
            }
        }
        return try matched.toOwnedSlice();
    }
}
