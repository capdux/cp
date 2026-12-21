const std = @import("std");
import { Base64Variant, encodeAlloc } from "cap:base64";
import { Http2WrapperError } from "./errors.cp";
import {
    HTTP2_HEADER_METHOD,
    HTTP2_HEADER_AUTHORITY,
    HTTP2_METHOD_CONNECT,
    HeaderEntry,
    HeaderMap,
    ParsedUrl,
    parseHttpUrl,
    ProxySocketHandle,
} from "./utils.cp";
import { Http2Agent, AgentOptions, Http2Stream, SessionConnectOptions } from "./h2_agent.cp";

pub struct ProxyOptions {
    pub url: []const u8 = "",
    pub headers: []const HeaderEntry = [],
    pub raw: bool = true,
    pub reject_unauthorized: bool = true,
}

pub struct ProxyConnectResponse {
    pub status_code: u16 = 200,
    pub status_message: []const u8 = "Connection Established",
}

pub type ProxyConnectFn = *const fn (
    proxy_url: ParsedUrl,
    target_authority: []const u8,
    headers: HeaderMap,
): Http2WrapperError!ProxyConnectResponse;

pub struct ProxyTunnelResult {
    pub target_authority: []const u8 = "",
    pub proxy_protocol: []const u8 = "https:",
    pub status_code: u16 = 200,
    pub encrypted: bool = false,
    pub raw_tunnel: bool = true,
    pub proxy_authorization: ([]const u8)? = null,
    pub socket: ProxySocketHandle = ProxySocketHandle{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.target_authority.len > 0) unsafe { allocator.free(_.target_authority); }
        if (auth := _.proxy_authorization) unsafe { allocator.free(auth); }
    }
}

pub fn getAuthorizationHeaderValue(allocator: std.mem.Allocator, parsed_proxy: ParsedUrl): !([]const u8)? {
    if (parsed_proxy.username.len == 0 && parsed_proxy.password.len == 0) return null;
    const raw = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ parsed_proxy.username, parsed_proxy.password });
    defer { unsafe { allocator.free(raw); } }
    const b64 = try encodeAlloc(allocator, raw, Base64Variant.Standard);
    defer { unsafe { allocator.free(b64); } }
    const header_val = try std.fmt.allocPrint(allocator, "Basic {s}", .{b64});
    return header_val;
}

pub fn validateProxyOptions(options: ProxyOptions): Http2WrapperError!ParsedUrl {
    if (options.url.len == 0) return Http2WrapperError.InvalidProxyOptions;
    return parseHttpUrl(options.url);
}

fn buildConnectHeaders(
    allocator: std.mem.Allocator,
    parsed_proxy: ParsedUrl,
    extra_headers: []const HeaderEntry,
    authority: []const u8,
    use_h2_pseudo: bool,
): !HeaderMap {
    let hdrs = HeaderMap{};
    errdefer hdrs.deinit(allocator);
    if (auth := try getAuthorizationHeaderValue(allocator, parsed_proxy)) {
        defer { unsafe { allocator.free(auth); } }
        try hdrs.setRaw(allocator, "proxy-authorization", auth);
    }
    for (h of extra_headers) {
        try hdrs.setRaw(allocator, h.name, h.value);
    }
    if (use_h2_pseudo) {
        try hdrs.setRaw(allocator, HTTP2_HEADER_METHOD, HTTP2_METHOD_CONNECT);
        try hdrs.setRaw(allocator, HTTP2_HEADER_AUTHORITY, authority);
    } else {
        try hdrs.setRaw(allocator, "host", authority);
    }
    return hdrs;
}

pub struct HttpOverHttp2 {
    pub proxy_options: ProxyOptions,
    pub encrypted_target: bool = false,

    pub static fn init(proxy_options: ProxyOptions, encrypted_target: bool): Http2WrapperError!HttpOverHttp2 {
        * = try validateProxyOptions(proxy_options);
        return HttpOverHttp2{
            proxy_options: proxy_options,
            encrypted_target: encrypted_target,
        };
    }

    pub fn createConnection(
        allocator: std.mem.Allocator,
        target_host: []const u8,
        target_port: u16,
        agent: *Http2Agent,
        connect_fn: ProxyConnectFn?,
    ): !ProxyTunnelResult {
        const parsed_proxy = try validateProxyOptions(_.proxy_options);
        const authority = try std.fmt.allocPrint(allocator, "{s}:{d}", .{ target_host, target_port });
        errdefer { unsafe { allocator.free(authority); } }

        let hdrs = try buildConnectHeaders(allocator, parsed_proxy, _.proxy_options.headers, authority, true);
        defer hdrs.deinit(allocator);

        let stream = try agent.request(allocator, _.proxy_options.url, SessionConnectOptions{
            reject_unauthorized: _.proxy_options.reject_unauthorized,
        }, hdrs);
        defer {
            agent.releaseStream(stream.session_id);
            stream.deinit(allocator);
        }

        let resp = ProxyConnectResponse{ status_code: 200 };
        if (cb := connect_fn) {
            resp = try cb(parsed_proxy, authority, hdrs);
        }
        if (resp.status_code != 200) return Http2WrapperError.UnexpectedStatusCode;

        const auth_copy = if (a := hdrs.get("proxy-authorization")) try unsafe { allocator.dupe(u8, a) } else null;
        return ProxyTunnelResult{
            target_authority: authority,
            proxy_protocol: parsed_proxy.protocol,
            status_code: resp.status_code,
            encrypted: _.encrypted_target && _.proxy_options.raw,
            raw_tunnel: _.proxy_options.raw,
            proxy_authorization: auth_copy,
            socket: ProxySocketHandle{
                encrypted: _.encrypted_target && _.proxy_options.raw,
                alpn_protocol: "http/1.1",
            },
        };
    }
}

pub fn createHttpsOverHttp2(proxy_options: ProxyOptions): Http2WrapperError!HttpOverHttp2 {
    return HttpOverHttp2.init(proxy_options, true);
}

pub struct Http2OverHttp {
    pub agent: Http2Agent,
    pub proxy_options: ProxyOptions,

    pub static fn init(agent_options: AgentOptions, proxy_options: ProxyOptions): Http2WrapperError!Http2OverHttp {
        * = try validateProxyOptions(proxy_options);
        return Http2OverHttp{
            agent: Http2Agent.init(agent_options),
            proxy_options: proxy_options,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.agent.deinit(allocator);
    }

    pub fn createConnection(
        allocator: std.mem.Allocator,
        origin_url: []const u8,
        connect_fn: ProxyConnectFn?,
    ): !ProxyTunnelResult {
        const parsed_proxy = try validateProxyOptions(_.proxy_options);
        const parsed_target = try parseHttpUrl(origin_url);
        const authority = try std.fmt.allocPrint(allocator, "{s}:{d}", .{ parsed_target.hostname, parsed_target.port });
        errdefer { unsafe { allocator.free(authority); } }

        let hdrs = try buildConnectHeaders(allocator, parsed_proxy, _.proxy_options.headers, authority, false);
        defer hdrs.deinit(allocator);

        let resp = ProxyConnectResponse{ status_code: 200 };
        if (cb := connect_fn) {
            resp = try cb(parsed_proxy, authority, hdrs);
        }
        if (resp.status_code != 200) return Http2WrapperError.UnexpectedStatusCode;

        const auth_copy = if (a := hdrs.get("proxy-authorization")) try unsafe { allocator.dupe(u8, a) } else null;
        return ProxyTunnelResult{
            target_authority: authority,
            proxy_protocol: parsed_proxy.protocol,
            status_code: resp.status_code,
            encrypted: _.proxy_options.raw,
            raw_tunnel: _.proxy_options.raw,
            proxy_authorization: auth_copy,
            socket: ProxySocketHandle{
                encrypted: _.proxy_options.raw,
                alpn_protocol: "h2",
            },
        };
    }
}

pub struct Http2OverHttp2 {
    pub agent: Http2Agent,
    pub proxy_options: ProxyOptions,

    pub static fn init(agent_options: AgentOptions, proxy_options: ProxyOptions): Http2WrapperError!Http2OverHttp2 {
        * = try validateProxyOptions(proxy_options);
        return Http2OverHttp2{
            agent: Http2Agent.init(agent_options),
            proxy_options: proxy_options,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.agent.deinit(allocator);
    }

    pub fn createConnection(
        *_,
        allocator: std.mem.Allocator,
        origin_url: []const u8,
        connect_fn: ProxyConnectFn?,
    ): !ProxyTunnelResult {
        const parsed_proxy = try validateProxyOptions(_.proxy_options);
        const parsed_target = try parseHttpUrl(origin_url);
        const authority = try std.fmt.allocPrint(allocator, "{s}:{d}", .{ parsed_target.hostname, parsed_target.port });
        errdefer { unsafe { allocator.free(authority); } }

        let hdrs = try buildConnectHeaders(allocator, parsed_proxy, _.proxy_options.headers, authority, true);
        defer hdrs.deinit(allocator);

        let stream = try _.agent.request(allocator, _.proxy_options.url, SessionConnectOptions{
            reject_unauthorized: _.proxy_options.reject_unauthorized,
        }, hdrs);
        defer {
            _.agent.releaseStream(stream.session_id);
            stream.deinit(allocator);
        }

        let resp = ProxyConnectResponse{ status_code: 200 };
        if (cb := connect_fn) {
            resp = try cb(parsed_proxy, authority, hdrs);
        }
        if (resp.status_code != 200) return Http2WrapperError.UnexpectedStatusCode;

        const auth_copy = if (a := hdrs.get("proxy-authorization")) try unsafe { allocator.dupe(u8, a) } else null;
        return ProxyTunnelResult{
            target_authority: authority,
            proxy_protocol: parsed_proxy.protocol,
            status_code: resp.status_code,
            encrypted: _.proxy_options.raw,
            raw_tunnel: _.proxy_options.raw,
            proxy_authorization: auth_copy,
            socket: ProxySocketHandle{
                encrypted: _.proxy_options.raw,
                alpn_protocol: "h2",
            },
        };
    }
}
