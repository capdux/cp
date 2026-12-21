const std = @import("std");

pub err SrvxError {
    InvalidUrl,
    BodyTooLarge,
    InvalidRange,
    RangeNotSatisfiable,
    PathTraversal,
    UnauthorizedClientCert,
    ForbiddenClientCert,
    ServerClosed,
    ServerDraining,
    EntryNotFound,
    InvalidCliArgument,
    HandlerFailed,
    OutOfMemory,
}

pub enum RuntimeKind: u8 {
    Generic,
    Node,
    Bun,
    Deno,
    Cloudflare,
    Bunny,
    ServiceWorker,
    AwsLambda,
}

pub fn runtimeName(rt: RuntimeKind): []const u8 {
    return switch (rt) {
        RuntimeKind.Generic => "generic",
        RuntimeKind.Node => "node",
        RuntimeKind.Bun => "bun",
        RuntimeKind.Deno => "deno",
        RuntimeKind.Cloudflare => "cloudflare",
        RuntimeKind.Bunny => "bunny",
        RuntimeKind.ServiceWorker => "service-worker",
        RuntimeKind.AwsLambda => "aws-lambda",
    };
}

pub struct HeaderPair {
    pub name: []const u8 = "",
    pub value: []const u8 = "",
}

pub struct ServerHeaders {
    pub entries: std.ArrayList(HeaderPair) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            if (e.name.len > 0) unsafe { allocator.free(e.name); }
            if (e.value.len > 0) unsafe { allocator.free(e.value); }
        }
        _.entries.deinit(allocator);
    }

    pub fn set(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        let lower = try unsafe { allocator.alloc(u8, name.len) };
        errdefer { unsafe { allocator.free(lower); } }
        let i: usize = 0;
        while (i < name.len) : (i += 1) lower[i] = std.ascii.toLower(name[i]);
        const val_dup = try unsafe { allocator.dupe(u8, value) };
        errdefer { unsafe { allocator.free(val_dup); } }

        // Remove any existing entries with the same name, then append
        let idx: usize = 0;
        while (idx < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[idx].name, lower)) {
                unsafe { allocator.free(_.entries.items[idx].name); }
                unsafe { allocator.free(_.entries.items[idx].value); }
                * = _.entries.orderedRemove(idx);
            } else {
                idx += 1;
            }
        }
        try _.entries.append(allocator, HeaderPair{ name: lower, value: val_dup });
    }

    pub fn append(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        let lower = try unsafe { allocator.alloc(u8, name.len) };
        errdefer { unsafe { allocator.free(lower); } }
        let i: usize = 0;
        while (i < name.len) : (i += 1) lower[i] = std.ascii.toLower(name[i]);
        const val_dup = try unsafe { allocator.dupe(u8, value) };
        errdefer { unsafe { allocator.free(val_dup); } }
        try _.entries.append(allocator, HeaderPair{ name: lower, value: val_dup });
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(e.name, name)) return e.value;
        }
        return null;
    }

    pub fn getAll(allocator: std.mem.Allocator, name: []const u8): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        for (e of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(e.name, name)) {
                try out.append(allocator, e.value);
            }
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn delete(*_, allocator: std.mem.Allocator, name: []const u8): bool {
        let removed = false;
        let idx: usize = 0;
        while (idx < _.entries.items.len) {
            if (std.ascii.eqlIgnoreCase(_.entries.items[idx].name, name)) {
                unsafe { allocator.free(_.entries.items[idx].name); }
                unsafe { allocator.free(_.entries.items[idx].value); }
                * = _.entries.orderedRemove(idx);
                removed = true;
            } else {
                idx += 1;
            }
        }
        return removed;
    }

    pub fn clone(allocator: std.mem.Allocator): !ServerHeaders {
        let out = ServerHeaders{};
        errdefer out.deinit(allocator);
        for (e of _.entries.items) {
            try out.append(allocator, e.name, e.value);
        }
        return out;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

pub enum TrustProxyMode: u8 {
    Disabled,
    All,
    Loopback,
    AllowList,
}

pub struct TrustProxyConfig {
    pub mode: TrustProxyMode = TrustProxyMode.Disabled,
    pub allow_list: []const []const u8 = [],
}

pub struct TlsOptions {
    pub cert: []const u8 = "",
    pub key: []const u8 = "",
    pub ca: []const u8 = "",
    pub passphrase: []const u8 = "",
    pub request_cert: bool = false,
    pub reject_unauthorized: bool = true,
}

pub struct ServerRequestTLS {
    pub authorized: bool = false,
    pub authorization_error: ([]const u8)? = null,
    pub subject_cn: []const u8 = "",
    pub issuer_cn: []const u8 = "",
    pub fingerprint256: []const u8 = "",
    pub serial_number: []const u8 = "",
    pub cipher_name: []const u8 = "",
    pub protocol_version: []const u8 = "TLSv1.3",
}

pub struct ServerRequest {
    pub method: []const u8 = "GET",
    pub url: []const u8 = "http://localhost/",
    pub owns_url: bool = false,
    pub headers: ServerHeaders = ServerHeaders{},
    pub body: []const u8 = "",
    pub owns_body: bool = false,
    pub ip: ([]const u8)? = null,
    pub owns_ip: bool = false,
    pub protocol: []const u8 = "http",
    pub host: []const u8 = "localhost",
    pub runtime: RuntimeKind = RuntimeKind.Generic,
    pub tls: ServerRequestTLS? = null,
    pub wait_until_count: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, method: []const u8, url: []const u8): !ServerRequest {
        return ServerRequest{
            method: method,
            url: try unsafe { allocator.dupe(u8, url) },
            owns_url: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_url && _.url.len > 0) unsafe { allocator.free(_.url); }
        if (_.owns_body && _.body.len > 0) unsafe { allocator.free(_.body); }
        if (_.owns_ip) {
            if (ip_val := _.ip) unsafe { allocator.free(ip_val); }
        }
        _.headers.deinit(allocator);
    }

    pub fn setBody(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        if (_.owns_body && _.body.len > 0) unsafe { allocator.free(_.body); }
        _.body = try unsafe { allocator.dupe(u8, data) };
        _.owns_body = true;
    }

    pub fn setUrl(*_, allocator: std.mem.Allocator, new_url: []const u8): !void {
        if (_.owns_url && _.url.len > 0) unsafe { allocator.free(_.url); }
        _.url = try unsafe { allocator.dupe(u8, new_url) };
        _.owns_url = true;
    }

    pub fn setIp(*_, allocator: std.mem.Allocator, new_ip: []const u8): !void {
        if (_.owns_ip) {
            if (old := _.ip) unsafe { allocator.free(old); }
        }
        _.ip = try unsafe { allocator.dupe(u8, new_ip) };
        _.owns_ip = true;
    }

    pub fn waitUntil(*_) {
        _.wait_until_count += 1;
    }
}

pub struct ServerResponse {
    pub status: u16 = 200,
    pub status_text: []const u8 = "OK",
    pub headers: ServerHeaders = ServerHeaders{},
    pub body: []const u8 = "",
    pub owns_body: bool = false,
    pub is_streaming: bool = false,

    pub static fn text(allocator: std.mem.Allocator, status: u16, content: []const u8): !ServerResponse {
        let resp = ServerResponse{
            status: status,
            status_text: statusTextFor(status),
            body: try unsafe { allocator.dupe(u8, content) },
            owns_body: true,
        };
        errdefer resp.deinit(allocator);
        try resp.headers.set(allocator, "content-type", "text/plain; charset=utf-8");
        return resp;
    }

    pub static fn json(allocator: std.mem.Allocator, status: u16, json_body: []const u8): !ServerResponse {
        let resp = ServerResponse{
            status: status,
            status_text: statusTextFor(status),
            body: try unsafe { allocator.dupe(u8, json_body) },
            owns_body: true,
        };
        errdefer resp.deinit(allocator);
        try resp.headers.set(allocator, "content-type", "application/json; charset=utf-8");
        return resp;
    }

    pub static fn html(allocator: std.mem.Allocator, status: u16, html_body: []const u8): !ServerResponse {
        let resp = ServerResponse{
            status: status,
            status_text: statusTextFor(status),
            body: try unsafe { allocator.dupe(u8, html_body) },
            owns_body: true,
        };
        errdefer resp.deinit(allocator);
        try resp.headers.set(allocator, "content-type", "text/html; charset=utf-8");
        return resp;
    }

    pub static fn empty(status: u16): ServerResponse {
        return ServerResponse{
            status: status,
            status_text: statusTextFor(status),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.headers.deinit(allocator);
        if (_.owns_body && _.body.len > 0) unsafe { allocator.free(_.body); }
    }
}

pub fn statusTextFor(code: u16): []const u8 {
    return switch (code) {
        100 => "Continue",
        101 => "Switching Protocols",
        200 => "OK",
        201 => "Created",
        202 => "Accepted",
        204 => "No Content",
        206 => "Partial Content",
        301 => "Moved Permanently",
        302 => "Found",
        304 => "Not Modified",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        413 => "Payload Too Large",
        416 => "Range Not Satisfiable",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        else => "",
    };
}

pub type ServerHandlerFn = *const fn (allocator: std.mem.Allocator, req: *ServerRequest): anyerror!ServerResponse;
pub type ErrorHandlerFn = *const fn (allocator: std.mem.Allocator, err_name: []const u8, req: *const ServerRequest): anyerror!ServerResponse;

pub struct ServerOptions {
    pub port: u16 = 3000,
    pub hostname: []const u8 = "localhost",
    pub silent: bool = false,
    pub manual: bool = false,
    pub graceful_shutdown: bool = true,
    pub force_timeout_ms: u64 = 5000,
    pub max_request_body_size: usize = 0,
    pub trust_proxy: TrustProxyConfig = TrustProxyConfig{},
    pub tls: TlsOptions? = null,
    pub fetch: ServerHandlerFn? = null,
    pub on_error: ErrorHandlerFn? = null,
}
