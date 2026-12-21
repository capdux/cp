// Source: npm/connect@3.7.0 (https://github.com/senchalabs/connect, MIT) | Upstream LOC: 279 -> CP LOC: 225 (80.6%)
// Extensible HTTP middleware dispatcher with route mounting, URL prefix stripping, and error middleware.

const std = @import("std");
import { toLowerByte, eqIgnoreCase } from "cap:ascii";

pub struct Request {
    pub url: []const u8;
    pub original_url: []const u8;
    pub method: []const u8 = "GET";
}

pub struct Response {
    pub status_code: u16 = 200;
    pub ended: bool = false;
    pub body: std.ArrayList(u8);

    pub static fn init(): Response {
        return Response{ body: std.ArrayList(u8).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.body.deinit(allocator);
    }

    pub fn write(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        try _.body.appendSlice(allocator, chunk);
    }

    pub fn end(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (chunk.len > 0) try _.body.appendSlice(allocator, chunk);
        _.ended = true;
    }
}

/// Flow control signal returned by a middleware handler.
pub enum NextAction {
    Continue,
    Done,
    Error,
}

pub struct NextResult {
    pub action: NextAction;
    pub err_msg: ([]const u8)? = null;

    pub static fn next(): NextResult {
        return NextResult{ action: NextAction.Continue };
    }

    pub static fn done(): NextResult {
        return NextResult{ action: NextAction.Done };
    }

    pub static fn fail(msg: []const u8): NextResult {
        return NextResult{ action: NextAction.Error, err_msg: msg };
    }
}

pub const MiddlewareFn = *const fn (std.mem.Allocator, *Request, *Response) anyerror!NextResult;
pub const ErrorMiddlewareFn = *const fn (std.mem.Allocator, []const u8, *Request, *Response) anyerror!NextResult;

pub enum LayerKind {
    Normal,
    ErrorHandler,
}

pub struct Layer {
    pub route: []u8;
    pub kind: LayerKind;
    pub normal_fn: MiddlewareFn? = null;
    pub error_fn: ErrorMiddlewareFn? = null;
}

/// Extract `protocol://host` prefix from an absolute URL, or `null` for relative URLs.
pub fn getProtohost(url: []const u8): ([]const u8)? {
    if (url.len == 0 || url[0] == '/') return null;
    const fqdn_idx = std.mem.indexOf(u8, url, "://") orelse return null;
    if (q := std.mem.indexOfScalar(u8, url[0..fqdn_idx], '?')) {
        * = q;
        return null;
    }
    const slash = std.mem.indexOfScalarPos(u8, url, fqdn_idx + 3, '/') orelse url.len;
    return url[0..slash];
}

/// Extract pathname portion (excluding query string and protohost) from a request URL.
pub fn extractPathname(url: []const u8): []const u8 {
    let start: usize = 0;
    if (ph := getProtohost(url)) start = ph.len;
    const rest = url[start..];
    const q = std.mem.indexOfScalar(u8, rest, '?') orelse rest.len;
    const p = rest[0..q];
    return if (p.len == 0) "/" else p;
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqIgnoreCase(haystack[0..prefix.len], prefix);
}

/// Connect middleware application server.
pub struct ConnectApp {
    pub route: []const u8;
    pub stack: std.ArrayList(Layer);
    pub env: []const u8;

    pub static fn init(): ConnectApp {
        return ConnectApp{
            route: "/",
            stack: std.ArrayList(Layer).empty,
            env: "development",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (layer of _.stack.items) unsafe { allocator.free(layer.route); }
        _.stack.deinit(allocator);
    }

    /// Mount a standard 3-arg middleware on a route prefix (defaults to "/").
    pub fn use(*_, allocator: std.mem.Allocator, route: []const u8, handler: MiddlewareFn): !void {
        let path = if (route.len == 0) "/" else route;
        if (path.len > 0 && path[path.len - 1] == '/') {
            path = path[0 .. path.len - 1];
        }
        try _.stack.append(allocator, Layer{
            route: try unsafe { allocator.dupe(u8, path) },
            kind: LayerKind.Normal,
            normal_fn: handler,
        });
    }

    /// Mount a 4-arg error-handling middleware on a route prefix.
    pub fn useError(*_, allocator: std.mem.Allocator, route: []const u8, handler: ErrorMiddlewareFn): !void {
        let path = if (route.len == 0) "/" else route;
        if (path.len > 0 && path[path.len - 1] == '/') {
            path = path[0 .. path.len - 1];
        }
        try _.stack.append(allocator, Layer{
            route: try unsafe { allocator.dupe(u8, path) },
            kind: LayerKind.ErrorHandler,
            error_fn: handler,
        });
    }

    /// Dispatch a request through the mounted middleware stack with Connect route-border matching.
    pub fn handle(*_, allocator: std.mem.Allocator, req: *Request, res: *Response): !([]const u8)? {
        if (req.original_url.len == 0) req.original_url = req.url;
        const protohost = getProtohost(req.url) orelse "";
        let cur_err: ([]const u8)? = null;

        for (layer of _.stack.items) {
            const path = extractPathname(req.url);
            const route = layer.route;

            // Case-insensitive route prefix match
            if (!startsWithIgnoreCase(path, route)) continue;

            // Skip if route match does not border "/", ".", or end of pathname
            if (route.len > 0 && path.len > route.len) {
                const border = path[route.len];
                if (border != '/' && border != '.') continue;
            }

            // Trim matched route prefix from req.url and ensure leading slash
            const saved_url = req.url;
            let trimmed_buf: ([]u8)? = null;
            defer {
                req.url = saved_url;
                if (tb := trimmed_buf) unsafe { allocator.free(tb); }
            }
            if (route.len > 0 && !std.mem.eql(u8, route, "/")) {
                const suffix = req.url[protohost.len + route.len ..];
                const need_slash = protohost.len == 0 && (suffix.len == 0 || suffix[0] != '/');
                const total_len = protohost.len + (if (need_slash) @as(usize, 1) else 0) + suffix.len;
                let buf = try unsafe { allocator.alloc(u8, total_len) };
                let pos: usize = 0;
                for (i of 0..protohost.len) { buf[pos] = protohost[i]; pos += 1; }
                if (need_slash) { buf[pos] = '/'; pos += 1; }
                for (i of 0..suffix.len) { buf[pos] = suffix[i]; pos += 1; }
                trimmed_buf = buf;
                req.url = buf;
            }

            // Dispatch error middleware if cur_err != null, otherwise normal middleware
            if (err_msg := cur_err) {
                if (layer.kind != LayerKind.ErrorHandler) continue;
                const ef = layer.error_fn orelse continue;
                const nr = try ef(allocator, err_msg, req, res);
                switch (nr.action) {
                    .Continue => { cur_err = null; },
                    .Done => return null,
                    .Error => { cur_err = nr.err_msg orelse err_msg; },
                }
            } else {
                if (layer.kind != LayerKind.Normal) continue;
                const nf = layer.normal_fn orelse continue;
                const nr = try nf(allocator, req, res);
                switch (nr.action) {
                    .Continue => {},
                    .Done => return null,
                    .Error => { cur_err = nr.err_msg orelse "Internal Server Error"; },
                }
            }
        }

        // Default finalhandler behavior if unhandled
        if (!res.ended) {
            if (err_msg := cur_err) {
                res.status_code = 500;
                try res.end(allocator, err_msg);
            } else {
                res.status_code = 404;
                try res.end(allocator, "Cannot GET");
            }
        }
        return cur_err;
    }
}

/// Create a new Connect middleware server instance.
pub fn createServer(): ConnectApp {
    return ConnectApp.init();
}
