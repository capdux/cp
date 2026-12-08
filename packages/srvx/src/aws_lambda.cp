const std = @import("std");
import { encodeStandardAlloc, decodeStandardAlloc } from "cap:base64";
import {
    SrvxError,
    RuntimeKind,
    HeaderPair,
    ServerHeaders,
    ServerRequest,
    ServerResponse,
    ServerOptions,
    ServerHandlerFn,
    TrustProxyConfig,
    statusTextFor,
} from "./types.cp";
import { FastURL, FastSearchParams } from "./url.cp";
import { forwardedHopValue, isValidHostHeader, resolveClientIP, trustedHops } from "./trust_proxy.cp";
import { MiddlewareFn, MiddlewarePipeline } from "./plugins.cp";
import { isBodylessStatus } from "./node_adapter.cp";

pub struct AwsLambdaContext {
    pub function_name: []const u8 = "local",
    pub function_version: []const u8 = "$LATEST",
    pub invoked_function_arn: []const u8 = "arn:aws:lambda:us-east-1:000000000000:function:local",
    pub memory_limit_mb: []const u8 = "128",
    pub aws_request_id: []const u8 = "00000000-0000-4000-8000-000000000000",
    pub log_group_name: []const u8 = "/aws/lambda/local",
    pub remaining_time_ms: u32 = 30000,
    pub callback_waits_for_empty_event_loop: bool = true,
}

pub fn createMockContext(): AwsLambdaContext {
    return AwsLambdaContext{};
}

pub enum AwsEventVersion: u8 {
    V1,
    V2,
    Alb,
}

pub struct AwsLambdaEvent {
    pub version: AwsEventVersion = AwsEventVersion.V2,
    pub http_method: []const u8 = "GET",
    pub path: []const u8 = "/",
    pub raw_query_string: ([]const u8)? = null,
    pub domain_name: []const u8 = "localhost",
    pub source_ip: ([]const u8)? = "127.0.0.1",
    pub headers: ServerHeaders = ServerHeaders{},
    pub query_params: std.ArrayList(HeaderPair) = .empty,
    pub cookies: std.ArrayList([]const u8) = .empty,
    pub body: ([]const u8)? = null,
    pub owns_body: bool = false,
    pub is_base64_encoded: bool = false,
    pub alb_multi_value_headers: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.headers.deinit(allocator);
        for (q of _.query_params.items) {
            if (q.name.len > 0) allocator.free(q.name);
            if (q.value.len > 0) allocator.free(q.value);
        }
        _.query_params.deinit(allocator);
        for (c of _.cookies.items) allocator.free(c);
        _.cookies.deinit(allocator);
        if (_.owns_body) {
            if (b := _.body) allocator.free(b);
        }
    }

    pub fn addQueryParam(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        const k = try allocator.dupe(u8, key);
        errdefer allocator.free(k);
        const v = try allocator.dupe(u8, value);
        errdefer allocator.free(v);
        try _.query_params.append(allocator, HeaderPair{ name: k, value: v });
    }

    pub fn addCookie(*_, allocator: std.mem.Allocator, cookie: []const u8): !void {
        try _.cookies.append(allocator, try allocator.dupe(u8, cookie));
    }
}

pub struct AwsLambdaResult {
    pub status_code: u16 = 200,
    pub headers: ServerHeaders = ServerHeaders{},
    pub multi_value_set_cookies: std.ArrayList([]u8) = .empty,
    pub cookies: std.ArrayList([]u8) = .empty,
    pub body: []const u8 = "",
    pub owns_body: bool = false,
    pub is_base64_encoded: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.headers.deinit(allocator);
        for (c of _.multi_value_set_cookies.items) allocator.free(c);
        _.multi_value_set_cookies.deinit(allocator);
        for (c of _.cookies.items) allocator.free(c);
        _.cookies.deinit(allocator);
        if (_.owns_body && _.body.len > 0) allocator.free(_.body);
    }
}

pub fn isTextContentType(content_type: []const u8): bool {
    const semi = std.mem.indexOfScalar(u8, content_type, ';');
    let raw_mime: []const u8 = content_type;
    if (i := semi) {
        raw_mime = content_type[0..i];
    }
    const mime = std.mem.trim(u8, raw_mime, " \t");
    if (mime.len == 0) return false;
    if (std.ascii.startsWithIgnoreCase(mime, "text/")) return true;
    if (std.ascii.endsWithIgnoreCase(mime, "/javascript")) return true;
    if (std.ascii.endsWithIgnoreCase(mime, "/json")) return true;
    if (std.ascii.endsWithIgnoreCase(mime, "/xml")) return true;
    if (std.ascii.endsWithIgnoreCase(mime, "+json")) return true;
    if (std.ascii.endsWithIgnoreCase(mime, "+xml")) return true;
    return false;
}

pub fn splitCookieHeader(allocator: std.mem.Allocator, value: []const u8): !std.ArrayList([]u8) {
    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (c of out.items) allocator.free(c);
        out.deinit(allocator);
    }
    let it = std.mem.splitScalar(u8, value, ';');
    while (part := it.next()) {
        const trimmed = std.mem.trim(u8, part, " \t");
        if (trimmed.len > 0) {
            try out.append(allocator, try allocator.dupe(u8, trimmed));
        }
    }
    return out;
}

pub fn stringifyAwsQuery(allocator: std.mem.Allocator, params: []const HeaderPair): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < params.len) : (i += 1) {
        if (i > 0) try out.append(allocator, '&');
        try out.appendSlice(allocator, params[i].name);
        if (params[i].value.len > 0) {
            try out.append(allocator, '=');
            try out.appendSlice(allocator, params[i].value);
        }
    }
    return out.toOwnedSlice(allocator);
}

pub fn awsEventURL(allocator: std.mem.Allocator, event: *const AwsLambdaEvent, hops: usize): ![]u8 {
    const raw_path = if (event.path.len == 0) "/" else event.path;
    const needs_slash = raw_path[0] != '/';

    const xf_host = try forwardedHopValue(allocator, event.headers.get("x-forwarded-host"), hops);
    let chosen_host: []const u8 = event.domain_name;
    if (fh := xf_host) {
        if (isValidHostHeader(fh)) {
            chosen_host = fh;
        }
    } else if (hh := event.headers.get("host")) {
        if (isValidHostHeader(hh)) {
            chosen_host = hh;
        }
    }
    const hostname = if (isValidHostHeader(chosen_host)) chosen_host else "_invalid_";

    const xf_proto = try forwardedHopValue(allocator, event.headers.get("x-forwarded-proto"), hops);
    let protocol: []const u8 = "https";
    if (p := xf_proto) {
        if (std.ascii.eqlIgnoreCase(p, "http")) protocol = "http";
    }

    let query_buf: []u8 = [];
    defer if (query_buf.len > 0) allocator.free(query_buf);
    let query: []const u8 = "";
    if (rq := event.raw_query_string) {
        query = rq;
    } else if (event.query_params.items.len > 0) {
        query_buf = try stringifyAwsQuery(allocator, event.query_params.items);
        query = query_buf;
    }

    const slash_prefix = if (needs_slash) "/" else "";
    if (query.len > 0) {
        return std.fmt.allocPrint(allocator, "{s}://{s}{s}{s}?{s}", .{
            protocol,
            hostname,
            slash_prefix,
            raw_path,
            query,
        });
    }
    return std.fmt.allocPrint(allocator, "{s}://{s}{s}{s}", .{
        protocol,
        hostname,
        slash_prefix,
        raw_path,
    });
}

pub fn awsRequest(
    allocator: std.mem.Allocator,
    event: *const AwsLambdaEvent,
    trust_proxy: TrustProxyConfig,
): !ServerRequest {
    const xff = event.headers.get("x-forwarded-for");
    const hops = try trustedHops(allocator, trust_proxy, event.source_ip, xff);
    const url = try awsEventURL(allocator, event, hops);
    errdefer allocator.free(url);

    let headers = try event.headers.clone(allocator);
    errdefer headers.deinit(allocator);

    if (event.cookies.items.len > 0) {
        * = headers.delete(allocator, "cookie");
        let joined: std.ArrayList(u8) = .empty;
        defer joined.deinit(allocator);
        let i: usize = 0;
        while (i < event.cookies.items.len) : (i += 1) {
            if (i > 0) try joined.appendSlice(allocator, "; ");
            try joined.appendSlice(allocator, event.cookies.items[i]);
        }
        try headers.set(allocator, "cookie", joined.items);
    }

    let req = ServerRequest{
        method: event.http_method,
        url: url,
        owns_url: true,
        headers: headers,
        protocol: if (std.mem.startsWith(u8, url, "http://")) "http" else "https",
        host: event.domain_name,
        runtime: RuntimeKind.AwsLambda,
    };
    errdefer req.deinit(allocator);

    if (raw_body := event.body) {
        if (event.is_base64_encoded) {
            const decoded = decodeStandardAlloc(allocator, raw_body) catch return SrvxError.HandlerFailed;
            req.body = decoded;
            req.owns_body = true;
        } else {
            try req.setBody(allocator, raw_body);
        }
    }

    if (client_ip := try resolveClientIP(allocator, trust_proxy, event.source_ip, xff)) {
        try req.setIp(allocator, client_ip);
    }
    return req;
}

pub fn responseToAwsResult(
    allocator: std.mem.Allocator,
    resp: *const ServerResponse,
    event: *const AwsLambdaEvent,
): !AwsLambdaResult {
    let result = AwsLambdaResult{
        status_code: resp.status,
    };
    errdefer result.deinit(allocator);

    let set_cookies: std.ArrayList([]const u8) = .empty;
    defer set_cookies.deinit(allocator);

    for (e of resp.headers.entries.items) {
        if (std.ascii.eqlIgnoreCase(e.name, "set-cookie")) {
            try set_cookies.append(allocator, e.value);
        } else {
            try result.headers.set(allocator, e.name, e.value);
        }
    }

    if (set_cookies.items.len > 0) {
        if (event.version == AwsEventVersion.V2) {
            for (c of set_cookies.items) {
                try result.cookies.append(allocator, try allocator.dupe(u8, c));
            }
        } else if (event.version == AwsEventVersion.Alb && !event.alb_multi_value_headers) {
            try result.headers.set(allocator, "set-cookie", set_cookies.items[set_cookies.items.len - 1]);
        } else {
            for (c of set_cookies.items) {
                try result.multi_value_set_cookies.append(allocator, try allocator.dupe(u8, c));
            }
        }
    }

    if (!isBodylessStatus(resp.status) && resp.body.len > 0) {
        const ct = resp.headers.get("content-type") ?? "";
        if (isTextContentType(ct)) {
            result.body = try allocator.dupe(u8, resp.body);
            result.owns_body = true;
            result.is_base64_encoded = false;
        } else {
            result.body = encodeStandardAlloc(allocator, resp.body) catch return SrvxError.OutOfMemory;
            result.owns_body = true;
            result.is_base64_encoded = true;
        }
    }

    return result;
}

pub fn awsResultToResponse(allocator: std.mem.Allocator, result: *const AwsLambdaResult): !ServerResponse {
    let headers = try result.headers.clone(allocator);
    errdefer headers.deinit(allocator);

    for (c of result.multi_value_set_cookies.items) {
        try headers.append(allocator, "set-cookie", c);
    }
    for (c of result.cookies.items) {
        try headers.append(allocator, "set-cookie", c);
    }

    let body: []const u8 = "";
    let owns_body = false;
    if (result.body.len > 0) {
        if (result.is_base64_encoded) {
            body = decodeStandardAlloc(allocator, result.body) catch return SrvxError.HandlerFailed;
            owns_body = true;
        } else {
            body = try allocator.dupe(u8, result.body);
            owns_body = true;
        }
    }

    return ServerResponse{
        status: result.status_code,
        status_text: statusTextFor(result.status_code),
        headers: headers,
        body: body,
        owns_body: owns_body,
    };
}

pub fn requestToAwsEvent(allocator: std.mem.Allocator, req: *const ServerRequest): !AwsLambdaEvent {
    let parsed = try FastURL.parse(allocator, req.url);
    defer parsed.deinit(allocator);

    let event = AwsLambdaEvent{
        version: AwsEventVersion.V2,
        http_method: req.method,
        path: try allocator.dupe(u8, parsed.pathname),
        domain_name: try allocator.dupe(u8, parsed.hostname),
        source_ip: req.ip ?? "127.0.0.1",
    };
    errdefer {
        allocator.free(event.path);
        allocator.free(event.domain_name);
        event.deinit(allocator);
    }

    if (parsed.search.len > 1) {
        let sp = try parsed.searchParams(allocator);
        defer sp.deinit(allocator);
        for (p of sp.params.items) {
            try event.addQueryParam(allocator, p.key, p.value);
        }
    }

    for (e of req.headers.entries.items) {
        if (std.ascii.eqlIgnoreCase(e.name, "cookie")) {
            let parts = try splitCookieHeader(allocator, e.value);
            defer {
                for (c of parts.items) allocator.free(c);
                parts.deinit(allocator);
            }
            for (c of parts.items) {
                try event.addCookie(allocator, c);
            }
        }
        try event.headers.set(allocator, e.name, e.value);
    }

    if (req.body.len > 0) {
        const ct = req.headers.get("content-type") ?? "";
        if (isTextContentType(ct)) {
            event.body = try allocator.dupe(u8, req.body);
            event.owns_body = true;
            event.is_base64_encoded = false;
        } else {
            event.body = encodeStandardAlloc(allocator, req.body) catch return SrvxError.OutOfMemory;
            event.owns_body = true;
            event.is_base64_encoded = true;
        }
    }

    return event;
}

pub fn handleLambdaEvent(
    allocator: std.mem.Allocator,
    fetch_handler: ServerHandlerFn,
    event: *const AwsLambdaEvent,
    trust_proxy: TrustProxyConfig,
): !AwsLambdaResult {
    let req = try awsRequest(allocator, event, trust_proxy);
    defer req.deinit(allocator);
    let resp = try fetch_handler(allocator, &req);
    defer resp.deinit(allocator);
    return responseToAwsResult(allocator, &resp, event);
}

pub struct AwsLambdaServer {
    pub runtime: RuntimeKind = RuntimeKind.AwsLambda,
    pub options: ServerOptions = ServerOptions{},
    pub pipeline: MiddlewarePipeline = MiddlewarePipeline{},

    pub static fn init(options: ServerOptions): AwsLambdaServer {
        let srv = AwsLambdaServer{ options: options };
        if (eh := options.on_error) {
            srv.pipeline.setErrorHandler(eh);
        }
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pipeline.deinit(allocator);
    }

    pub fn use(*_, allocator: std.mem.Allocator, mw: MiddlewareFn): !void {
        try _.pipeline.use(allocator, mw);
    }

    pub fn handleEvent(*_, allocator: std.mem.Allocator, event: *const AwsLambdaEvent): !AwsLambdaResult {
        let req = try awsRequest(allocator, event, _.options.trust_proxy);
        defer req.deinit(allocator);
        const handler = _.options.fetch ?? return AwsLambdaResult{ status_code: 404 };
        let resp = try _.pipeline.dispatch(allocator, &req, handler);
        defer resp.deinit(allocator);
        return responseToAwsResult(allocator, &resp, event);
    }
}
