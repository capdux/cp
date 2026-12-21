import { eqIgnoreCase, trim } from "cap:ascii";
import {
    ServerRequest,
    ServerResponse,
    ServerHeaders,
    FastURL,
    statusTextFor,
} from "../../srvx/src/index.cp";
import { H3Err, sanitizeStatusCode } from "./error.cp";
const std = @import("std");

pub struct KeyValuePair {
    pub key: []u8 = "",
    pub value: []u8 = "",
}

pub struct H3Event {
    pub req: ServerRequest,
    pub res: ServerResponse,
    pub url: FastURL,
    pub params: std.ArrayList(KeyValuePair) = std.ArrayList(KeyValuePair).empty,
    pub context: std.ArrayList(KeyValuePair) = std.ArrayList(KeyValuePair).empty,
    pub handled: bool = false,
    pub path_override: []u8 = "",

    pub static fn init(allocator: std.mem.Allocator, method: []const u8, raw_url: []const u8, body: []const u8): !H3Event {
        let req = try ServerRequest.init(allocator, method, raw_url);
        errdefer req.deinit(allocator);
        if (body.len > 0) try req.setBody(allocator, body);
        let res = ServerResponse{ status: 200, status_text: "OK" };
        let parsed = try FastURL.parse(allocator, raw_url);
        errdefer parsed.deinit(allocator);
        return H3Event{
            req: req,
            res: res,
            url: parsed,
            params: std.ArrayList(KeyValuePair).empty,
            context: std.ArrayList(KeyValuePair).empty,
            handled: false,
            path_override: "",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.req.deinit(allocator);
        _.res.deinit(allocator);
        _.url.deinit(allocator);
        for (p of _.params.items) {
            unsafe { allocator.free(p.key); }
            unsafe { allocator.free(p.value); }
        }
        _.params.deinit(allocator);
        for (c of _.context.items) {
            unsafe { allocator.free(c.key); }
            unsafe { allocator.free(c.value); }
        }
        _.context.deinit(allocator);
        if (_.path_override.len > 0) unsafe { allocator.free(_.path_override); }
        _.path_override = "";
    }

    pub fn setParam(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        for (i of 0.._.params.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.params.items[idx].key, key)) {
                unsafe { allocator.free(_.params.items[idx].value); }
                _.params.items[idx].value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
        }
        const k = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(k); } }
        const v = try unsafe { allocator.dupe(u8, value) };
        try _.params.append(allocator, KeyValuePair{ key: k, value: v });
    }

    pub fn getParam(key: []const u8): ([]const u8)? {
        for (p of _.params.items) {
            if (std.mem.eql(u8, p.key, key)) return p.value;
        }
        return null;
    }

    pub fn setContext(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        for (i of 0.._.context.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.context.items[idx].key, key)) {
                unsafe { allocator.free(_.context.items[idx].value); }
                _.context.items[idx].value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
        }
        const k = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(k); } }
        const v = try unsafe { allocator.dupe(u8, value) };
        try _.context.append(allocator, KeyValuePair{ key: k, value: v });
    }

    pub fn getContext(key: []const u8): ([]const u8)? {
        for (c of _.context.items) {
            if (std.mem.eql(u8, c.key, key)) return c.value;
        }
        return null;
    }

    pub fn setPathOverride(*_, allocator: std.mem.Allocator, new_path: []const u8): !void {
        if (_.path_override.len > 0) unsafe { allocator.free(_.path_override); }
        _.path_override = try unsafe { allocator.dupe(u8, new_path) };
    }

    pub fn clearPathOverride(*_, allocator: std.mem.Allocator) {
        if (_.path_override.len > 0) unsafe { allocator.free(_.path_override); }
        _.path_override = "";
    }

    pub fn path(): []const u8 {
        if (_.path_override.len > 0) return _.path_override;
        return _.url.pathname;
    }

    pub fn setBody(*_, allocator: std.mem.Allocator, body: []const u8): !void {
        if (_.res.owns_body && _.res.body.len > 0) unsafe { allocator.free(_.res.body); }
        _.res.body = try unsafe { allocator.dupe(u8, body) };
        _.res.owns_body = true;
        _.handled = true;
    }
}

// ============================================================================
// H3 Event Request / Response Helper Functions (1:1 with upstream h3)
// ============================================================================

pub fn getMethod(event: *const H3Event): []const u8 {
    return event.req.method;
}

pub fn isMethod(event: *const H3Event, expected: []const u8, allow_head: bool): bool {
    if (eqIgnoreCase(event.req.method, expected)) return true;
    if (allow_head && eqIgnoreCase(event.req.method, "HEAD") && eqIgnoreCase(expected, "GET")) return true;
    return false;
}

pub fn assertMethod(event: *const H3Event, expected: []const u8, allow_head: bool): !void {
    if (!isMethod(event, expected, allow_head)) {
        return H3Err.MethodNotAllowed;
    }
}

pub fn getRequestPath(event: *const H3Event): []const u8 {
    return event.path();
}

pub fn getRequestHeader(event: *const H3Event, name: []const u8): ([]const u8)? {
    return event.req.headers.get(name);
}

pub fn getHeader(event: *const H3Event, name: []const u8): ([]const u8)? {
    return getRequestHeader(event, name);
}

pub fn getRequestHost(event: *const H3Event, x_forwarded_host: bool): []const u8 {
    if (x_forwarded_host) {
        if (xfh := event.req.headers.get("x-forwarded-host")) {
            let it = std.mem.splitScalar(u8, xfh, ',');
            if (first := it.next()) {
                const t = trim(first);
                if (t.len > 0) return t;
            }
        }
    }
    if (h := event.req.headers.get("host")) return h;
    return event.url.host;
}

pub fn getRequestProtocol(event: *const H3Event, x_forwarded_proto: bool): []const u8 {
    if (x_forwarded_proto) {
        if (xfp := event.req.headers.get("x-forwarded-proto")) {
            let it = std.mem.splitScalar(u8, xfp, ',');
            if (first := it.next()) {
                const t = trim(first);
                if (eqIgnoreCase(t, "https")) return "https";
                if (eqIgnoreCase(t, "http")) return "http";
            }
        }
    }
    if (event.url.protocol.len > 0 && std.mem.startsWith(u8, event.url.protocol, "https")) {
        return "https";
    }
    return "http";
}

pub fn getRequestIP(event: *const H3Event, x_forwarded_for: bool): ([]const u8)? {
    if (x_forwarded_for) {
        if (xff := event.req.headers.get("x-forwarded-for")) {
            let it = std.mem.splitScalar(u8, xff, ',');
            if (first := it.next()) {
                const t = trim(first);
                if (t.len > 0) return t;
            }
        }
    }
    if (ip := event.req.ip) {
        if (ip.len > 0) return ip;
    }
    return null;
}

pub fn getRouterParam(event: *const H3Event, name: []const u8): ([]const u8)? {
    return event.getParam(name);
}

pub fn getQueryParam(event: *const H3Event, name: []const u8): ([]const u8)? {
    const q = event.url.search;
    if (q.len == 0) return null;
    const raw = if (q[0] == '?') q[1..] else q;
    let it = std.mem.splitScalar(u8, raw, '&');
    while (pair := it.next()) {
        if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
            if (std.mem.eql(u8, pair[0..eq], name)) return pair[eq + 1 ..];
        } else if (std.mem.eql(u8, pair, name)) {
            return "";
        }
    }
    return null;
}

pub fn getResponseStatus(event: *const H3Event): u16 {
    return event.res.status;
}

pub fn getResponseStatusText(event: *const H3Event): []const u8 {
    if (event.res.status_text.len > 0) return event.res.status_text;
    return statusTextFor(event.res.status);
}

pub fn setResponseStatus(event: *H3Event, allocator: std.mem.Allocator, code: u16, text_opt: ([]const u8)?): !void {
    * = allocator;
    event.res.status = sanitizeStatusCode(code, 200);
    event.res.status_text = text_opt orelse statusTextFor(event.res.status);
}

pub fn getResponseHeader(event: *const H3Event, name: []const u8): ([]const u8)? {
    return event.res.headers.get(name);
}

pub fn setResponseHeader(event: *H3Event, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
    try event.res.headers.set(allocator, name, value);
}

pub fn setHeader(event: *H3Event, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
    try setResponseHeader(event, allocator, name, value);
}

pub fn appendResponseHeader(event: *H3Event, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
    try event.res.headers.append(allocator, name, value);
}

pub fn appendHeader(event: *H3Event, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
    try appendResponseHeader(event, allocator, name, value);
}

pub fn removeResponseHeader(event: *H3Event, allocator: std.mem.Allocator, name: []const u8) {
    event.res.headers.delete(allocator, name);
}

pub fn clearResponseHeaders(event: *H3Event, allocator: std.mem.Allocator, names_opt: ([]const []const u8)?) {
    if (names := names_opt) {
        for (n of names) {
            event.res.headers.delete(allocator, n);
        }
    } else {
        event.res.headers.deinit(allocator);
        event.res.headers = ServerHeaders{};
    }
}

pub fn defaultContentType(event: *H3Event, allocator: std.mem.Allocator, content_type: []const u8): !void {
    if (event.res.headers.get("content-type") == null) {
        try event.res.headers.set(allocator, "content-type", content_type);
    }
}

pub fn setServerTiming(
    event: *H3Event,
    allocator: std.mem.Allocator,
    name: []const u8,
    dur_ms: f64?,
    desc: ([]const u8)?,
): !void {
    let out = std.ArrayList(u8).empty;
    defer out.deinit(allocator);
    try out.appendSlice(allocator, name);
    if (d := dur_ms) {
        const ds = try std.fmt.allocPrint(allocator, ";dur={d:.2}", .{d});
        defer { unsafe { allocator.free(ds); } }
        try out.appendSlice(allocator, ds);
    }
    if (ds := desc) {
        try out.appendSlice(allocator, ";desc=\"");
        try out.appendSlice(allocator, ds);
        try out.append(allocator, '"');
    }
    try event.res.headers.append(allocator, "server-timing", out.items);
}
