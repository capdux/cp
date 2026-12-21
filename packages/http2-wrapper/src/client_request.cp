const std = @import("std");
import { Http2WrapperError } from "./errors.cp";
import {
    HTTP2_HEADER_METHOD,
    HTTP2_HEADER_SCHEME,
    HTTP2_HEADER_AUTHORITY,
    HTTP2_HEADER_PATH,
    HTTP2_METHOD_CONNECT,
    HTTP2_METHOD_GET,
    HTTP2_METHOD_HEAD,
    HTTP2_METHOD_DELETE,
    HeaderEntry,
    HeaderMap,
    ParsedUrl,
    parseHttpUrl,
    isForbiddenHttp2Header,
    validateHeaderName,
    validateHeaderValue,
    toLowerAlloc,
    ProxySocketHandle,
} from "./utils.cp";
import { IncomingMessage } from "./incoming_message.cp";
import { Http2Agent, Http2Stream, SessionConnectOptions } from "./h2_agent.cp";

pub struct RequestOptions {
    pub protocol: ([]const u8)? = null,
    pub hostname: ([]const u8)? = null,
    pub host: ([]const u8)? = null,
    pub port: u16? = null,
    pub path: ([]const u8)? = null,
    pub method: ([]const u8)? = null,
    pub headers: []const HeaderEntry = [],
    pub timeout_ms: u64 = 0,
    pub reject_unauthorized: bool = true,
    pub servername: ([]const u8)? = null,
    pub alpn_protocols: []const []const u8 = [],
}

pub struct ClientRequest {
    pub origin: []const u8 = "",
    pub headers: HeaderMap = HeaderMap{},
    pub body: std.ArrayList(u8) = .empty,
    pub headers_sent: bool = false,
    pub finished: bool = false,
    pub aborted: bool = false,
    pub destroyed: bool = false,
    pub timeout_ms: u64 = 0,
    pub no_delay: bool = false,
    pub keep_alive: bool = false,
    pub socket: ProxySocketHandle = ProxySocketHandle{},
    pub stream: Http2Stream? = null,
    pub response: IncomingMessage? = null,
    pub connect_options: SessionConnectOptions = SessionConnectOptions{},

    pub static fn init(allocator: std.mem.Allocator, url_str: ([]const u8)?, options: RequestOptions): !ClientRequest {
        let parsed = ParsedUrl{};
        if (u := url_str) {
            parsed = try parseHttpUrl(u);
        }
        const proto = options.protocol ?? parsed.protocol;
        if (!std.mem.eql(u8, proto, "https:") && !std.mem.eql(u8, proto, "http:")) {
            return Http2WrapperError.ErrInvalidProtocol;
        }
        const hostname = options.hostname ?? options.host ?? (if (parsed.hostname.len > 0) parsed.hostname else "localhost");
        const default_port: u16 = if (std.mem.eql(u8, proto, "https:")) 443 else 80;
        const port = options.port ?? (if (parsed.hostname.len > 0) parsed.port else default_port);
        const req_path = options.path ?? parsed.path;
        const req_method = options.method ?? HTTP2_METHOD_GET;

        const scheme = if (std.mem.eql(u8, proto, "https:")) "https" else "http";
        const authority = if (port == default_port)
            try unsafe { allocator.dupe(u8, hostname) }
        else
            try std.fmt.allocPrint(allocator, "{s}:{d}", .{ hostname, port });
        defer { unsafe { allocator.free(authority); } }

        const origin = try std.fmt.allocPrint(allocator, "{s}//{s}:{d}", .{ proto, hostname, port });
        errdefer { unsafe { allocator.free(origin); } }

        let req = ClientRequest{
            origin: origin,
            timeout_ms: options.timeout_ms,
            socket: ProxySocketHandle{
                encrypted: std.mem.eql(u8, proto, "https:"),
                remote_address: hostname,
                remote_port: port,
            },
            connect_options: SessionConnectOptions{
                servername: options.servername,
                reject_unauthorized: options.reject_unauthorized,
            },
        };
        errdefer req.deinit(allocator);

        try req.headers.set(allocator, HTTP2_HEADER_METHOD, req_method);
        try req.headers.set(allocator, HTTP2_HEADER_SCHEME, scheme);
        try req.headers.set(allocator, HTTP2_HEADER_AUTHORITY, authority);
        if (!std.mem.eql(u8, req_method, HTTP2_METHOD_CONNECT)) {
            try req.headers.set(allocator, HTTP2_HEADER_PATH, req_path);
        } else {
            try req.headers.set(allocator, HTTP2_HEADER_AUTHORITY, req_path);
        }

        for (h of options.headers) {
            try req.setHeader(allocator, h.name, h.value);
        }
        return req;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.origin.len > 0) unsafe { allocator.free(_.origin); }
        _.headers.deinit(allocator);
        _.body.deinit(allocator);
        if (_.stream != null) {
            _.stream.?.deinit(allocator);
            _.stream = null;
        }
        if (_.response != null) {
            _.response.?.deinit(allocator);
            _.response = null;
        }
    }

    pub fn method(): []const u8 {
        return _.headers.get(HTTP2_HEADER_METHOD) ?? HTTP2_METHOD_GET;
    }

    pub fn setMethod(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        if (_.headers_sent) return Http2WrapperError.ErrHttpHeadersSent;
        try _.headers.set(allocator, HTTP2_HEADER_METHOD, value);
    }

    pub fn path(): []const u8 {
        const hdr = if (std.mem.eql(u8, _.method(), HTTP2_METHOD_CONNECT)) HTTP2_HEADER_AUTHORITY else HTTP2_HEADER_PATH;
        return _.headers.get(hdr) ?? "/";
    }

    pub fn setPath(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        if (_.headers_sent) return Http2WrapperError.ErrHttpHeadersSent;
        const hdr = if (std.mem.eql(u8, _.method(), HTTP2_METHOD_CONNECT)) HTTP2_HEADER_AUTHORITY else HTTP2_HEADER_PATH;
        try _.headers.set(allocator, hdr, value);
    }

    pub fn host(): []const u8 {
        return _.headers.get(HTTP2_HEADER_AUTHORITY) ?? "";
    }

    pub fn mustNotHaveABody(): bool {
        const m = _.method();
        return std.mem.eql(u8, m, HTTP2_METHOD_GET) ||
            std.mem.eql(u8, m, HTTP2_METHOD_HEAD) ||
            std.mem.eql(u8, m, HTTP2_METHOD_DELETE);
    }

    pub fn setHeader(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        if (_.headers_sent) return Http2WrapperError.ErrHttpHeadersSent;
        try validateHeaderName(name);
        try validateHeaderValue(name, value);
        const lower = try toLowerAlloc(allocator, name);
        defer { unsafe { allocator.free(lower); } }
        if (isForbiddenHttp2Header(lower)) return;
        if (std.mem.eql(u8, lower, "host")) {
            try _.headers.set(allocator, HTTP2_HEADER_AUTHORITY, value);
            return;
        }
        try _.headers.set(allocator, lower, value);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        if (std.ascii.eqlIgnoreCase(name, "host")) {
            return _.headers.get(HTTP2_HEADER_AUTHORITY);
        }
        return _.headers.get(name);
    }

    pub fn hasHeader(name: []const u8): bool {
        return _.getHeader(name) != null;
    }

    pub fn removeHeader(*_, allocator: std.mem.Allocator, name: []const u8): !bool {
        if (_.headers_sent) return Http2WrapperError.ErrHttpHeadersSent;
        return _.headers.remove(allocator, name);
    }

    pub fn getHeaderNames(allocator: std.mem.Allocator): ![][]const u8 {
        return _.headers.getHeaderNames(allocator);
    }

    pub fn write(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (_.destroyed || _.aborted) return Http2WrapperError.RequestDestroyed;
        if (_.mustNotHaveABody() && chunk.len > 0) return Http2WrapperError.BodyNotAllowedForMethod;
        try _.body.appendSlice(allocator, chunk);
        if (_.stream != null) {
            try _.stream.?.write(allocator, chunk);
        }
    }

    pub fn flushHeaders(*_, allocator: std.mem.Allocator, agent: *Http2Agent): !void {
        if (_.headers_sent) return;
        if (_.destroyed || _.aborted) return Http2WrapperError.RequestDestroyed;
        _.headers_sent = true;
        let stream = try agent.request(allocator, _.origin, _.connect_options, _.headers);
        if (_.body.items.len > 0) {
            try stream.write(allocator, _.body.items);
        }
        _.stream = stream;
    }

    pub fn end(*_, allocator: std.mem.Allocator, agent: *Http2Agent, final_chunk: ([]const u8)?): !void {
        if (chunk := final_chunk) {
            try _.write(allocator, chunk);
        }
        if (!_.headers_sent) {
            try _.flushHeaders(allocator, agent);
        }
        _.finished = true;
        if (_.stream != null) {
            _.stream.?.end();
        }
    }

    pub fn deliverResponse(
        *_,
        allocator: std.mem.Allocator,
        status_code: u16,
        resp_headers: []const HeaderEntry,
        resp_body: []const u8,
        trailers: []const HeaderEntry,
    ): !*IncomingMessage {
        let msg = IncomingMessage.init(_.socket, 16384);
        errdefer msg.deinit(allocator);
        msg.setStatus(status_code);
        for (h of resp_headers) {
            try msg.addHeader(allocator, h.name, h.value);
        }
        if (resp_body.len > 0) try msg.pushBody(allocator, resp_body);
        for (t of trailers) {
            try msg.addTrailer(allocator, t.name, t.value);
        }
        msg.finish();
        if (_.response != null) _.response.?.deinit(allocator);
        _.response = msg;
        return &_.response.?;
    }

    pub fn setTimeout(*_, ms: u64) {
        _.timeout_ms = ms;
        _.socket.timeout_ms = ms;
    }

    pub fn setNoDelay(*_, no_delay: bool) {
        _.no_delay = no_delay;
        _.socket.no_delay = no_delay;
    }

    pub fn setSocketKeepAlive(*_, enable: bool) {
        _.keep_alive = enable;
        _.socket.keep_alive = enable;
    }

    pub fn abort(*_) {
        if (_.aborted) return;
        _.aborted = true;
        _.destroyed = true;
        if (_.stream != null) _.stream.?.destroy();
    }

    pub fn destroy(*_) {
        _.destroyed = true;
        if (_.stream != null) _.stream.?.destroy();
    }
}

pub fn request(allocator: std.mem.Allocator, url_str: []const u8, options: RequestOptions): !ClientRequest {
    return ClientRequest.init(allocator, url_str, options);
}

pub fn get(allocator: std.mem.Allocator, url_str: []const u8, options: RequestOptions, agent: *Http2Agent): !ClientRequest {
    let req = try ClientRequest.init(allocator, url_str, options);
    errdefer req.deinit(allocator);
    try req.end(allocator, agent, null);
    return req;
}
