import { eqIgnoreCase } from "cap:ascii";
import { ServerResponse } from "../../srvx/src/index.cp";
import { H3Err, H3Error, createError, appendJsonQuoted } from "./error.cp";
import { H3Event, setResponseHeader, setResponseStatus } from "./event.cp";
import { sendError, sendRedirect, sendJson } from "./response.cp";
import { H3CorsOptions, handleCors } from "./cors.cp";
import { H3Router, RouteRule, RouteRuleMatcher } from "./router.cp";
const std = @import("std");

pub type H3HandlerFn = fn (event: *H3Event, allocator: std.mem.Allocator) !void;
pub type H3MiddlewareFn = fn (event: *H3Event, allocator: std.mem.Allocator) !bool;
pub type H3ErrorHookFn = fn (err: *const H3Error, event: *H3Event, allocator: std.mem.Allocator) !void;

pub struct H3Config {
    pub debug: bool = false,
}

pub struct MountedBase {
    pub base: []u8 = "",
    pub handler: H3HandlerFn,
}

pub struct TracingSpan {
    pub name: []u8 = "",
    pub start_ns: i128 = 0,
    pub end_ns: i128 = 0,
    pub status_code: u16 = 200,

    pub static fn start(allocator: std.mem.Allocator, name: []const u8): !TracingSpan {
        return TracingSpan{
            name: try allocator.dupe(u8, name),
            start_ns: std.time.nanoTimestamp(),
            end_ns: 0,
            status_code: 200,
        };
    }

    pub fn end(*_, status: u16) {
        _.end_ns = std.time.nanoTimestamp();
        _.status_code = status;
    }

    pub fn durationMs(): f64 {
        const diff = if (_.end_ns > _.start_ns) _.end_ns - _.start_ns else 0;
        return @as(f64, @floatFromInt(diff)) / 1000000.0;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) allocator.free(_.name);
        _.name = "";
    }
}

pub struct H3 {
    pub config: H3Config = H3Config{},
    pub router: H3Router = H3Router.init(),
    pub handlers: std.ArrayList(H3HandlerFn) = std.ArrayList(H3HandlerFn).empty,
    pub middlewares: std.ArrayList(H3MiddlewareFn) = std.ArrayList(H3MiddlewareFn).empty,
    pub mounted: std.ArrayList(MountedBase) = std.ArrayList(MountedBase).empty,
    pub rules: RouteRuleMatcher = RouteRuleMatcher.init(),
    pub on_error_hook: H3ErrorHookFn? = null,
    pub frozen: bool = false,

    pub static fn init(config: H3Config): H3 {
        return H3{
            config: config,
            router: H3Router.init(),
            handlers: std.ArrayList(H3HandlerFn).empty,
            middlewares: std.ArrayList(H3MiddlewareFn).empty,
            mounted: std.ArrayList(MountedBase).empty,
            rules: RouteRuleMatcher.init(),
            on_error_hook: null,
            frozen: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.router.deinit(allocator);
        _.handlers.deinit(allocator);
        _.middlewares.deinit(allocator);
        for (m of _.mounted.items) allocator.free(m.base);
        _.mounted.deinit(allocator);
        _.rules.deinit(allocator);
    }

    pub fn freeze(*_) {
        _.frozen = true;
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: H3MiddlewareFn): !void {
        if (_.frozen) return H3Err.AppFrozen;
        try _.middlewares.append(allocator, mw);
    }

    pub fn on(*_, allocator: std.mem.Allocator, method: []const u8, pattern: []const u8, handler: H3HandlerFn): !void {
        if (_.frozen) return H3Err.AppFrozen;
        const hid = _.handlers.items.len;
        try _.handlers.append(allocator, handler);
        * = try _.router.addRoute(allocator, method, pattern, hid);
    }

    pub fn get(*_, allocator: std.mem.Allocator, pattern: []const u8, handler: H3HandlerFn): !void {
        try _.on(allocator, "GET", pattern, handler);
    }

    pub fn post(*_, allocator: std.mem.Allocator, pattern: []const u8, handler: H3HandlerFn): !void {
        try _.on(allocator, "POST", pattern, handler);
    }

    pub fn put(*_, allocator: std.mem.Allocator, pattern: []const u8, handler: H3HandlerFn): !void {
        try _.on(allocator, "PUT", pattern, handler);
    }

    pub fn delete(*_, allocator: std.mem.Allocator, pattern: []const u8, handler: H3HandlerFn): !void {
        try _.on(allocator, "DELETE", pattern, handler);
    }

    pub fn patch(*_, allocator: std.mem.Allocator, pattern: []const u8, handler: H3HandlerFn): !void {
        try _.on(allocator, "PATCH", pattern, handler);
    }

    pub fn all(*_, allocator: std.mem.Allocator, pattern: []const u8, handler: H3HandlerFn): !void {
        try _.on(allocator, "", pattern, handler);
    }

    pub fn mount(*_, allocator: std.mem.Allocator, base: []const u8, handler: H3HandlerFn): !void {
        if (_.frozen) return H3Err.AppFrozen;
        try _.mounted.append(allocator, MountedBase{
            base: try allocator.dupe(u8, base),
            handler: handler,
        });
    }

    pub fn addRule(*_, allocator: std.mem.Allocator, rule: RouteRule): !void {
        if (_.frozen) return H3Err.AppFrozen;
        try _.rules.addRule(allocator, rule);
    }

    pub fn setOnError(*_, hook: H3ErrorHookFn) {
        _.on_error_hook = hook;
    }

    /// Execute an H3Event through route rules, middlewares, mounted bases, and the RadixRouter.
    pub fn handle(allocator: std.mem.Allocator, event: *H3Event): !void {
        // 1. Apply route rules
        const matched_rules = try _.rules.matchAll(allocator, event.path());
        defer allocator.free(matched_rules);
        for (rule of matched_rules) {
            for (h of rule.headers) {
                try setResponseHeader(event, allocator, h.name, h.value);
            }
            if (rule.cors) {
                if (try handleCors(event, allocator, H3CorsOptions{})) return;
            }
            if (rule.redirect_to.len > 0) {
                try sendRedirect(event, allocator, rule.redirect_to, rule.redirect_status);
                return;
            }
            if (ma := rule.cache_max_age) {
                const cc = try std.fmt.allocPrint(allocator, "public, max-age={d}", .{ma});
                defer allocator.free(cc);
                try setResponseHeader(event, allocator, "cache-control", cc);
            }
        }

        // 2. Run middlewares (return true to short-circuit)
        for (mw of _.middlewares.items) {
            const stop = try mw(event, allocator);
            if (stop || event.handled) return;
        }

        // 3. Check mounted base handlers
        for (m of _.mounted.items) {
            if (std.mem.startsWith(u8, event.path(), m.base)) {
                const sub_path = event.path()[m.base.len..];
                try event.setPathOverride(allocator, if (sub_path.len > 0) sub_path else "/");
                try m.handler(event, allocator);
                if (event.handled) return;
            }
        }

        // 4. Match route in router
        if (rm := try _.router.match(allocator, event.req.method, event.path())) {
            let tmp_rm = rm;
            defer tmp_rm.deinit(allocator);
            for (p of tmp_rm.params) {
                try event.setParam(allocator, p.key, p.value);
            }
            const hid = _.router.routes.items[tmp_rm.route_idx].handler_id;
            const handler = _.handlers.items[hid];
            handler(event, allocator) catch {
                let err_obj = try createError(allocator, 500, "Internal Server Error");
                defer err_obj.deinit(allocator);
                if (hook := _.on_error_hook) {
                    try hook(&err_obj, event, allocator);
                }
                if (!event.handled) {
                    try sendError(event, allocator, &err_obj);
                }
                return;
            };
            return;
        }

        // 5. 404 Not Found fallback
        let not_found = try createError(allocator, 404, "Not Found");
        defer not_found.deinit(allocator);
        if (hook := _.on_error_hook) {
            try hook(&not_found, event, allocator);
        }
        if (!event.handled) {
            try sendError(event, allocator, &not_found);
        }
    }

    /// Fetch-style convenience wrapper matching upstream `app.request(url, method, body)`.
    pub fn request(allocator: std.mem.Allocator, method: []const u8, url: []const u8, body: []const u8): !H3Event {
        let ev = try H3Event.init(allocator, method, url, body);
        errdefer ev.deinit(allocator);
        try _.handle(allocator, &ev);
        return ev;
    }
}

pub fn createApp(config: H3Config): H3 {
    return H3.init(config);
}

pub fn createRouter(config: H3Config): H3 {
    return H3.init(config);
}

pub fn freezeApp(app: *H3) {
    app.freeze();
}

// ============================================================================
// JSON-RPC 2.0 Helper (matching upstream defineJsonRpcHandler)
// ============================================================================

pub struct JsonRpcRequest {
    pub id: []u8 = "",
    pub method: []u8 = "",
    pub params_json: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) allocator.free(_.id);
        if (_.method.len > 0) allocator.free(_.method);
        if (_.params_json.len > 0) allocator.free(_.params_json);
    }
}

pub fn formatJsonRpcResult(allocator: std.mem.Allocator, id: []const u8, result_json: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{{\"jsonrpc\":\"2.0\",\"id\":{s},\"result\":{s}}}", .{ id, result_json });
}

pub fn formatJsonRpcError(allocator: std.mem.Allocator, id: []const u8, code: i32, message: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const head = try std.fmt.allocPrint(allocator, "{{\"jsonrpc\":\"2.0\",\"id\":{s},\"error\":{{\"code\":{d},\"message\":", .{ id, code });
    defer allocator.free(head);
    try out.appendSlice(allocator, head);
    try appendJsonQuoted(allocator, &out, message);
    try out.appendSlice(allocator, "}}");
    return try out.toOwnedSlice(allocator);
}
