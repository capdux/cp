const std = @import("std");
import {
    SrvxError,
    RuntimeKind,
    HeaderPair,
    ServerHeaders,
    ServerRequest,
    ServerResponse,
    ServerOptions,
    ServerHandlerFn,
    ErrorHandlerFn,
    TrustProxyConfig,
    statusTextFor,
} from "./types.cp";
import { FastURL, buildServerUrl } from "./url.cp";
import { applyTrustedProxy, isValidHostHeader } from "./trust_proxy.cp";
import { limitRequestBody } from "./body_limit.cp";
import { MiddlewareFn, MiddlewarePipeline, GracefulShutdownController, GracefulShutdownConfig } from "./plugins.cp";
import { fmtURL, resolvePortAndHost, WaitUntilTracker, createWaitUntil } from "./utils.cp";

pub fn safeStatusText(allocator: std.mem.Allocator, status_text: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of status_text) {
        const ok = c == '\t' || (c >= 0x20 && c <= 0x7E) || c >= 0x80;
        if (ok) try out.append(allocator, c);
    }
    return out.toOwnedSlice(allocator);
}

pub fn isBodylessStatus(status: u16): bool {
    return status < 200 || status == 204 || status == 205 || status == 304;
}

pub fn isNullBodyStatus(status: u16): bool {
    return status == 101 || status == 204 || status == 205 || status == 304;
}

pub fn isHopByHopHeader(name: []const u8): bool {
    return std.ascii.eqlIgnoreCase(name, "connection") ||
        std.ascii.eqlIgnoreCase(name, "keep-alive") ||
        std.ascii.eqlIgnoreCase(name, "proxy-authenticate") ||
        std.ascii.eqlIgnoreCase(name, "proxy-authorization") ||
        std.ascii.eqlIgnoreCase(name, "te") ||
        std.ascii.eqlIgnoreCase(name, "trailer") ||
        std.ascii.eqlIgnoreCase(name, "transfer-encoding") ||
        std.ascii.eqlIgnoreCase(name, "upgrade");
}

pub fn isNonJoinedHeader(name: []const u8): bool {
    return std.ascii.eqlIgnoreCase(name, "age") ||
        std.ascii.eqlIgnoreCase(name, "authorization") ||
        std.ascii.eqlIgnoreCase(name, "content-length") ||
        std.ascii.eqlIgnoreCase(name, "content-type") ||
        std.ascii.eqlIgnoreCase(name, "etag") ||
        std.ascii.eqlIgnoreCase(name, "expires") ||
        std.ascii.eqlIgnoreCase(name, "from") ||
        std.ascii.eqlIgnoreCase(name, "host") ||
        std.ascii.eqlIgnoreCase(name, "if-modified-since") ||
        std.ascii.eqlIgnoreCase(name, "if-unmodified-since") ||
        std.ascii.eqlIgnoreCase(name, "last-modified") ||
        std.ascii.eqlIgnoreCase(name, "location") ||
        std.ascii.eqlIgnoreCase(name, "max-forwards") ||
        std.ascii.eqlIgnoreCase(name, "proxy-authorization") ||
        std.ascii.eqlIgnoreCase(name, "referer") ||
        std.ascii.eqlIgnoreCase(name, "retry-after") ||
        std.ascii.eqlIgnoreCase(name, "server") ||
        std.ascii.eqlIgnoreCase(name, "user-agent");
}

pub fn isValidHeaderName(name: []const u8): bool {
    if (name.len == 0) return false;
    for (c of name) {
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '!' || c == '#' || c == '$' || c == '%' || c == '&' ||
            c == '\'' || c == '*' || c == '+' || c == '-' || c == '.' ||
            c == '^' || c == '_' || c == '`' || c == '|' || c == '~';
        if (!ok) return false;
    }
    return true;
}

pub fn isValidAbsoluteForm(target: []const u8): bool {
    const idx = std.mem.indexOf(u8, target, "://") ?? return false;
    if (idx == 0) return false;
    const scheme = target[0..idx];
    return std.ascii.eqlIgnoreCase(scheme, "http") || std.ascii.eqlIgnoreCase(scheme, "https");
}

pub fn stripTransferEncoding(allocator: std.mem.Allocator, headers: *ServerHeaders) {
    * = headers.delete(allocator, "transfer-encoding");
}

pub struct NodeRawRequest {
    pub method: []const u8 = "GET",
    pub url: []const u8 = "/",
    pub http_version: []const u8 = "1.1",
    pub raw_headers: std.ArrayList(HeaderPair) = .empty,
    pub body: []const u8 = "",
    pub owns_body: bool = false,
    pub remote_address: ([]const u8)? = null,
    pub is_encrypted: bool = false,
    pub destroyed: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (h of _.raw_headers.items) {
            if (h.name.len > 0) allocator.free(h.name);
            if (h.value.len > 0) allocator.free(h.value);
        }
        _.raw_headers.deinit(allocator);
        if (_.owns_body && _.body.len > 0) allocator.free(_.body);
    }

    pub fn addRawHeader(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        const n = try allocator.dupe(u8, name);
        errdefer allocator.free(n);
        const v = try allocator.dupe(u8, value);
        errdefer allocator.free(v);
        try _.raw_headers.append(allocator, HeaderPair{ name: n, value: v });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.raw_headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }
}

pub struct NodeRawResponse {
    pub status_code: u16 = 200,
    pub status_message: []const u8 = "OK",
    pub owns_status_message: bool = false,
    pub headers_sent: bool = false,
    pub writable_ended: bool = false,
    pub destroyed: bool = false,
    pub headers: ServerHeaders = ServerHeaders{},
    pub body_chunks: std.ArrayList(u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_status_message && _.status_message.len > 0) allocator.free(_.status_message);
        _.headers.deinit(allocator);
        _.body_chunks.deinit(allocator);
    }

    pub fn writeHead(
        *_,
        allocator: std.mem.Allocator,
        status: u16,
        status_text: []const u8,
        hdrs: *const ServerHeaders,
    ): !void {
        if (_.headers_sent || _.destroyed) return;
        _.status_code = status;
        if (_.owns_status_message && _.status_message.len > 0) allocator.free(_.status_message);
        const safe = try safeStatusText(allocator, if (status_text.len > 0) status_text else statusTextFor(status));
        _.status_message = safe;
        _.owns_status_message = true;
        for (e of hdrs.entries.items) {
            if (std.ascii.eqlIgnoreCase(e.name, "set-cookie")) {
                try _.headers.append(allocator, e.name, e.value);
            } else {
                try _.headers.set(allocator, e.name, e.value);
            }
        }
        _.headers_sent = true;
    }

    pub fn write(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (_.writable_ended || _.destroyed) return;
        if (!_.headers_sent) _.headers_sent = true;
        try _.body_chunks.appendSlice(allocator, chunk);
    }

    pub fn end(*_) {
        if (!_.headers_sent) _.headers_sent = true;
        _.writable_ended = true;
    }

    pub fn failResponse(*_, allocator: std.mem.Allocator): !void {
        if (_.destroyed || _.writable_ended) return;
        if (!_.headers_sent) {
            _.status_code = 500;
            if (_.owns_status_message && _.status_message.len > 0) allocator.free(_.status_message);
            _.status_message = "Internal Server Error";
            _.owns_status_message = false;
            try _.headers.set(allocator, "content-type", "text/plain; charset=utf-8");
            _.headers_sent = true;
            try _.body_chunks.appendSlice(allocator, "Internal Server Error");
        }
        _.writable_ended = true;
    }

    pub fn body(): []const u8 {
        return _.body_chunks.items;
    }
}

pub fn buildNodeRequestHeaders(allocator: std.mem.Allocator, raw: *const NodeRawRequest): !ServerHeaders {
    let out = ServerHeaders{};
    errdefer out.deinit(allocator);

    for (h of raw.raw_headers.items) {
        if (!isValidHeaderName(h.name)) continue;
        if (std.ascii.eqlIgnoreCase(h.name, "set-cookie")) {
            try out.append(allocator, h.name, h.value);
            continue;
        }
        if (existing := out.get(h.name)) {
            if (isNonJoinedHeader(h.name)) {
                continue;
            }
            const sep = if (std.ascii.eqlIgnoreCase(h.name, "cookie")) "; " else ", ";
            const joined = try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ existing, sep, h.value });
            defer allocator.free(joined);
            try out.set(allocator, h.name, joined);
        } else {
            try out.set(allocator, h.name, h.value);
        }
    }
    return out;
}

pub fn buildNodeRequestUrl(allocator: std.mem.Allocator, raw: *const NodeRawRequest): ![]u8 {
    if (isValidAbsoluteForm(raw.url)) {
        return allocator.dupe(u8, raw.url);
    }
    const proto = if (raw.is_encrypted) "https" else "http";
    const host_hdr = raw.getHeader(":authority") ?? raw.getHeader("host") ?? "localhost";
    const safe_host = if (isValidHostHeader(host_hdr)) host_hdr else "localhost";
    const path = if (raw.url.len == 0) "/" else if (raw.url[0] == '/') raw.url else "/";
    return std.fmt.allocPrint(allocator, "{s}://{s}{s}", .{ proto, safe_host, path });
}

pub fn nodeToServerRequest(
    allocator: std.mem.Allocator,
    raw: *const NodeRawRequest,
    trust_proxy: TrustProxyConfig,
): !ServerRequest {
    const full_url = try buildNodeRequestUrl(allocator, raw);
    errdefer allocator.free(full_url);

    let headers = try buildNodeRequestHeaders(allocator, raw);
    errdefer headers.deinit(allocator);

    let req = ServerRequest{
        method: raw.method,
        url: full_url,
        owns_url: true,
        headers: headers,
        protocol: if (raw.is_encrypted) "https" else "http",
        host: raw.getHeader("host") ?? "localhost",
        runtime: RuntimeKind.Node,
    };
    errdefer req.deinit(allocator);

    if (raw.body.len > 0) {
        try req.setBody(allocator, raw.body);
    }
    if (ip := raw.remote_address) {
        try req.setIp(allocator, ip);
    }
    try applyTrustedProxy(allocator, &req, trust_proxy);
    return req;
}

pub fn sendNodeResponse(
    allocator: std.mem.Allocator,
    node_res: *NodeRawResponse,
    web_res: *const ServerResponse,
): !void {
    if (node_res.destroyed || node_res.writable_ended) return;
    try node_res.writeHead(allocator, web_res.status, web_res.status_text, &web_res.headers);
    if (!isBodylessStatus(web_res.status) && web_res.body.len > 0) {
        try node_res.write(allocator, web_res.body);
    }
    node_res.end();
}

pub type NodeRawHandlerFn = *const fn (
    allocator: std.mem.Allocator,
    req: *const NodeRawRequest,
    res: *NodeRawResponse,
): anyerror!void;

pub fn fetchNodeHandler(
    allocator: std.mem.Allocator,
    handler: NodeRawHandlerFn,
    web_req: *const ServerRequest,
): !ServerResponse {
    let parsed = FastURL.parse(allocator, web_req.url) catch return SrvxError.InvalidUrl;
    defer parsed.deinit(allocator);

    const req_target = try std.fmt.allocPrint(allocator, "{s}{s}", .{ parsed.pathname, parsed.search });
    defer allocator.free(req_target);

    let raw_req = NodeRawRequest{
        method: web_req.method,
        url: req_target,
        remote_address: web_req.ip,
        is_encrypted: std.mem.eql(u8, parsed.protocol, "https:"),
    };
    defer raw_req.deinit(allocator);

    for (e of web_req.headers.entries.items) {
        try raw_req.addRawHeader(allocator, e.name, e.value);
    }
    if (web_req.body.len > 0) {
        raw_req.body = try allocator.dupe(u8, web_req.body);
        raw_req.owns_body = true;
    }

    let raw_res = NodeRawResponse{};
    defer raw_res.deinit(allocator);

    try handler(allocator, &raw_req, &raw_res);

    let out_headers = try raw_res.headers.clone(allocator);
    errdefer out_headers.deinit(allocator);
    stripTransferEncoding(allocator, &out_headers);

    const out_body = if (isNullBodyStatus(raw_res.status_code) || raw_res.body().len == 0)
        ""
    else
        try allocator.dupe(u8, raw_res.body());

    return ServerResponse{
        status: raw_res.status_code,
        status_text: statusTextFor(raw_res.status_code),
        headers: out_headers,
        body: out_body,
        owns_body: out_body.len > 0,
    };
}

pub fn toNodeHandler(
    allocator: std.mem.Allocator,
    fetch_handler: ServerHandlerFn,
    raw_req: *const NodeRawRequest,
    raw_res: *NodeRawResponse,
    trust_proxy: TrustProxyConfig,
    max_body_size: usize,
): !void {
    let req = try nodeToServerRequest(allocator, raw_req, trust_proxy);
    defer req.deinit(allocator);

    if (max_body_size > 0) {
        if (limited := try limitRequestBody(allocator, &req, max_body_size)) {
            let mut_lim = limited;
            defer mut_lim.deinit(allocator);
            try sendNodeResponse(allocator, raw_res, &mut_lim);
            return;
        }
    }

    let resp = fetch_handler(allocator, &req) catch {
        try raw_res.failResponse(allocator);
        return;
    };
    defer resp.deinit(allocator);
    try sendNodeResponse(allocator, raw_res, &resp);
}

pub struct NodeServer {
    pub runtime: RuntimeKind = RuntimeKind.Node,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},
    pub shutdown: GracefulShutdownController = GracefulShutdownController{},
    pub wait_tracker: WaitUntilTracker = WaitUntilTracker{},
    pub listening: bool = false,
    pub bound_port: u16 = 3000,
    pub bound_host: []const u8 = "localhost",
    pub is_tls: bool = false,

    pub static fn init(options: ServerOptions): NodeServer {
        let srv = NodeServer{
            options: options,
            shutdown: GracefulShutdownController.init(GracefulShutdownConfig{
                enabled: options.graceful_shutdown,
                graceful_timeout_sec: @intCast(options.force_timeout_ms / 1000),
                silent: options.silent,
            }),
            wait_tracker: createWaitUntil(),
            bound_port: options.port,
            bound_host: options.hostname,
            is_tls: options.tls != null,
        };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        if (!options.manual) {
            srv.listening = true;
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn serve(*_) {
        _.listening = true;
    }

    pub fn url(allocator: std.mem.Allocator): !([]u8)? {
        if (!_.listening) return null;
        return fmtURL(allocator, _.bound_host, _.bound_port, _.is_tls);
    }

    pub fn fetch(*_, allocator: std.mem.Allocator, req: *ServerRequest): !ServerResponse {
        try _.shutdown.beginRequest();
        defer _.shutdown.endRequest();

        req.runtime = RuntimeKind.Node;
        try applyTrustedProxy(allocator, req, _.options.trust_proxy);

        if (_.options.max_request_body_size > 0) {
            if (limited := try limitRequestBody(allocator, req, _.options.max_request_body_size)) {
                return limited;
            }
        }

        const handler = _.options.fetch ?? return ServerResponse.empty(404);
        return _.pipeline.dispatch(allocator, req, handler);
    }

    pub fn handleRaw(*_, allocator: std.mem.Allocator, raw_req: *const NodeRawRequest, raw_res: *NodeRawResponse): !void {
        let req = try nodeToServerRequest(allocator, raw_req, _.options.trust_proxy);
        defer req.deinit(allocator);
        let resp = _.fetch(allocator, &req) catch {
            try raw_res.failResponse(allocator);
            return;
        };
        defer resp.deinit(allocator);
        try sendNodeResponse(allocator, raw_res, &resp);
    }

    pub fn close(*_, force: bool) {
        * = _.wait_tracker.waitAll();
        if (force) {
            _.shutdown.forceClose();
        } else {
            * = _.shutdown.initiateShutdown();
        }
        _.listening = false;
    }
}
