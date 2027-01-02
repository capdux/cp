import { eqIgnoreCase } from "cap:ascii";
import { H3Event, setResponseHeader, appendResponseHeader } from "./event.cp";
import { sendRedirect } from "./response.cp";
import { H3CorsOptions, handleCors } from "./cors.cp";
import { RouteRule, RouteRuleHeader, matchPattern, normalizeRoutePath } from "./router.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

pub struct CacheRuleConfig {
    pub enabled: bool = false,
    pub max_age: i64 = 0,
    pub stale_max_age: i64 = 0,
    pub swr: bool = false,
    pub vary: []const []const u8 = [],
}

pub struct ProxyRuleConfig {
    pub to: []const u8 = "",
    pub strip_prefix: []const u8 = "",
    pub change_origin: bool = true,
}

pub struct RedirectRuleConfig {
    pub to: []const u8 = "",
    pub status: u16 = 307,
    pub preserve_query: bool = true,
}

pub struct CompiledRouteRule {
    pub pattern: []u8 = "",
    pub specificity: usize = 0,
    pub redirect: RedirectRuleConfig? = null,
    pub proxy: ProxyRuleConfig? = null,
    pub cache: CacheRuleConfig? = null,
    pub cors: H3CorsOptions? = null,
    pub headers: ManagedVec<RouteRuleHeader>? = null,
    pub index_robots: bool? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.pattern.len > 0) unsafe { allocator.free(_.pattern); }
        if (_.headers != null) {
            const hdrs = &_.headers.?;
            hdrs.deinit();
            _.headers = null;
        }
        _.pattern = "";
    }
}

/// Compute specificity score for a route rule pattern (static > param > wildcard > catch-all).
pub fn ruleSpecificityScore(pattern: []const u8): usize {
    let score: usize = 0;
    let it = std.mem.splitScalar(u8, pattern, '/');
    while (seg := it.next()) {
        if (seg.len == 0) continue;
        if (std.mem.startsWith(u8, seg, "**")) {
            score += 1;
        } else if (std.mem.eql(u8, seg, "*")) {
            score += 10;
        } else if (seg[0] == ':') {
            score += 50;
        } else {
            score += 100;
        }
    }
    return score;
}

pub struct RouteRuleEngine {
    pub compiled: ManagedVec<CompiledRouteRule>? = null,

    pub static fn init(): RouteRuleEngine {
        return RouteRuleEngine{ compiled: null };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.compiled != null) {
            const compiled = &_.compiled.?;
            for (i of 0..compiled.items.len) {
                compiled.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            compiled.deinit();
            _.compiled = null;
        }
    }

    pub fn compileAndAdd(*_, allocator: std.mem.Allocator, rule: RouteRule): !void {
        const norm = try normalizeRoutePath(allocator, rule.pattern);
        errdefer { unsafe { allocator.free(norm); } }
        let cr = CompiledRouteRule{
            pattern: norm,
            specificity: ruleSpecificityScore(norm),
            redirect: if (rule.redirect_to.len > 0) RedirectRuleConfig{ to: rule.redirect_to, status: rule.redirect_status } else null,
            proxy: if (rule.proxy_to.len > 0) ProxyRuleConfig{ to: rule.proxy_to } else null,
            cache: if (ma := rule.cache_max_age) CacheRuleConfig{ enabled: true, max_age: ma } else null,
            cors: if (rule.cors) H3CorsOptions{} else null,
            headers: null,
            index_robots: null,
        };
        errdefer cr.deinit(allocator);
        if (rule.headers.len > 0) {
            cr.headers = ManagedVec<RouteRuleHeader>.init(allocator);
            const hdrs = &cr.headers.?;
            for (h of rule.headers) {
                try hdrs.push(h);
            }
        }
        if (_.compiled == null) _.compiled = ManagedVec<CompiledRouteRule>.init(allocator);
        const compiled = &_.compiled.?;
        try compiled.push(cr);
        _.sortBySpecificity();
    }

    pub fn addCompiled(*_, allocator: std.mem.Allocator, rule: CompiledRouteRule): !void {
        if (_.compiled == null) _.compiled = ManagedVec<CompiledRouteRule>.init(allocator);
        const compiled = &_.compiled.?;
        try compiled.push(rule);
        _.sortBySpecificity();
    }

    fn sortBySpecificity(*_) {
        if (_.compiled == null) return;
        const compiled = &_.compiled.?;
        // Ascending specificity so more specific rules override less specific ones when applied in order
        let i: usize = 1;
        while (i < compiled.items.len) {
            const key = compiled.items[i];
            let j = i;
            while (j > 0 && compiled.items[j - 1].specificity > key.specificity) {
                compiled.items[j] = compiled.items[j - 1];
                j -= 1;
            }
            compiled.items[j] = key;
            i += 1;
        }
    }

    /// Apply all matching compiled rules to an H3Event. Returns `true` if a redirect or CORS preflight
    /// short-circuited the response.
    pub fn apply(allocator: std.mem.Allocator, event: *H3Event): !bool {
        if (_.compiled == null) return false;
        const compiled = &_.compiled.?;
        const path = event.path();
        for (cr of compiled.items) {
            if (params := try matchPattern(allocator, cr.pattern, path)) {
                for (p of params) {
                    unsafe { allocator.free(p.key); }
                    unsafe { allocator.free(p.value); }
                }
                if (params.len > 0) unsafe { allocator.free(params); }

                if (cr.headers != null) {
                    const hdrs = &cr.headers.?;
                    for (h of hdrs.items) {
                        try setResponseHeader(event, allocator, h.name, h.value);
                    }
                }
                if (idx_rob := cr.index_robots) {
                    if (!idx_rob) {
                        try setResponseHeader(event, allocator, "x-robots-tag", "noindex");
                    }
                }
                if (cors_opts := cr.cors) {
                    if (try handleCors(event, allocator, cors_opts)) return true;
                }
                if (cache_cfg := cr.cache) {
                    if (cache_cfg.enabled) {
                        const cc = try formatCacheRuleHeader(allocator, cache_cfg);
                        defer { unsafe { allocator.free(cc); } }
                        try setResponseHeader(event, allocator, "cache-control", cc);
                        for (v of cache_cfg.vary) {
                            try appendResponseHeader(event, allocator, "vary", v);
                        }
                    }
                }
                if (redir := cr.redirect) {
                    const target = try resolveRedirectLocation(allocator, redir, event.url.search);
                    defer { unsafe { allocator.free(target); } }
                    try sendRedirect(event, allocator, target, redir.status);
                    return true;
                }
            }
        }
        return false;
    }
}

pub fn formatCacheRuleHeader(allocator: std.mem.Allocator, cfg: CacheRuleConfig): ![]u8 {
    if (cfg.swr && cfg.stale_max_age > 0) {
        return try std.fmt.allocPrint(
            allocator,
            "public, max-age={d}, s-maxage={d}, stale-while-revalidate={d}",
            .{ cfg.max_age, cfg.max_age, cfg.stale_max_age },
        );
    }
    if (cfg.swr) {
        return try std.fmt.allocPrint(allocator, "public, s-maxage={d}, stale-while-revalidate", .{cfg.max_age});
    }
    return try std.fmt.allocPrint(allocator, "public, max-age={d}, s-maxage={d}", .{ cfg.max_age, cfg.max_age });
}

pub fn resolveRedirectLocation(allocator: std.mem.Allocator, redir: RedirectRuleConfig, search: []const u8): ![]u8 {
    if (!redir.preserve_query || search.len == 0) {
        return try unsafe { allocator.dupe(u8, redir.to) };
    }
    if (std.mem.indexOfScalar(u8, redir.to, '?') != null) {
        const q = if (search[0] == '?') search[1..] else search;
        return try std.fmt.allocPrint(allocator, "{s}&{s}", .{ redir.to, q });
    }
    if (search[0] == '?') {
        return try std.fmt.allocPrint(allocator, "{s}{s}", .{ redir.to, search });
    }
    return try std.fmt.allocPrint(allocator, "{s}?{s}", .{ redir.to, search });
}
