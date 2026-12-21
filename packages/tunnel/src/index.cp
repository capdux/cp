// Source: npm/tunnel@0.0.6 (https://github.com/koichik/node-tunnel, MIT) | Upstream LOC: 265 -> CP LOC: 311 (117.4%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { encodeAlloc, Base64Variant } from "cap:base64";
import { eqIgnoreCase } from "cap:ascii";

pub const DEFAULT_MAX_SOCKETS: usize = 5;
pub const DEFAULT_HTTP_PORT: u16 = 80;
pub const DEFAULT_HTTPS_PORT: u16 = 443;

pub const TunnelError = error {
    ConnReset,
    IllegalProxyBody,
    InvalidStatus,
    OutOfMemory,
};

pub enum TunnelMode {
    http_over_http,
    https_over_http,
    http_over_https,
    https_over_https,
}

pub struct HeaderPair {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct ProxyOptions {
    pub host: []const u8 = "localhost",
    pub port: u16 = 3128,
    pub local_address: ([]const u8)? = null,
    pub proxy_auth: ([]const u8)? = null,
    pub headers: []const HeaderPair = &.{},
}

pub struct TunnelOptions {
    pub proxy: ProxyOptions = ProxyOptions {},
    pub max_sockets: usize = DEFAULT_MAX_SOCKETS,
    pub servername: ([]const u8)? = null,
    pub reject_unauthorized: bool = true,
}

pub struct RequestTarget {
    pub host: []const u8,
    pub port: u16,
    pub local_address: ([]const u8)? = null,
    pub host_header: ([]const u8)? = null,
    pub request_id: u64 = 0,
}

pub struct ConnectRequest {
    pub method: []const u8 = "CONNECT",
    pub path: []u8,
    pub host_header: []u8,
    pub proxy_authorization: ([]u8)? = null,
    pub local_address: ([]const u8)? = null,
    pub use_https_proxy: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.host_header); }
        if (auth := _.proxy_authorization) {
            unsafe { alloc.free(auth); }
        }
    }

    pub fn formatHttp(*_, alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(_.method);
        try out.appendSlice(" ");
        try out.appendSlice(_.path);
        try out.appendSlice(" HTTP/1.1\r\nHost: ");
        try out.appendSlice(_.host_header);
        try out.appendSlice("\r\n");
        if (auth := _.proxy_authorization) {
            try out.appendSlice("Proxy-Authorization: ");
            try out.appendSlice(auth);
            try out.appendSlice("\r\n");
        }
        try out.appendSlice("\r\n");
        return out.toOwnedSlice();
    }
}

pub struct ProxyConnectResponse {
    pub status_code: u16 = 200,
    pub head: []const u8 = "",
    pub cause: ([]const u8)? = null,
}

pub struct TunnelSocket {
    pub id: u64,
    pub host: []const u8,
    pub port: u16,
    pub is_secure: bool = false,
    pub servername: []const u8 = "",
    pub assigned_request_id: u64 = 0,
    pub active: bool = true,
    pub destroyed: bool = false,
    pub reuse_count: usize = 0,
}

pub fn stripPort(host_header: []const u8): []const u8 {
    for (i of 0..host_header.len) {
        if (host_header[i] == ':') return host_header[0..(i as usize)];
    }
    return host_header;
}

pub fn toOptions(host: []const u8, port: u16, local_address: ([]const u8)?): RequestTarget {
    return RequestTarget {
        host: host,
        port: port,
        local_address: local_address,
    };
}

pub fn mergeProxyOptions(base: ProxyOptions, overrides: ProxyOptions): ProxyOptions {
    return ProxyOptions {
        host: if (overrides.host.len > 0) overrides.host else base.host,
        port: if (overrides.port > 0) overrides.port else base.port,
        local_address: overrides.local_address ?? base.local_address,
        proxy_auth: overrides.proxy_auth ?? base.proxy_auth,
        headers: if (overrides.headers.len > 0) overrides.headers else base.headers,
    };
}

pub fn isDebugEnabled(env_val: ([]const u8)?): bool {
    const val = env_val ?? return false;
    let i: usize = 0;
    while (i < val.len) {
        while (i < val.len && (val[i] == ',' || val[i] == ' ' || val[i] == '\t')) : (i += 1) {}
        const start = i;
        while (i < val.len && val[i] != ',' && val[i] != ' ' && val[i] != '\t') : (i += 1) {}
        if (i > start && eqIgnoreCase(val[start..i], "tunnel")) return true;
    }
    return false;
}

pub struct TunnelingAgent {
    pub alloc: std.mem.Allocator,
    pub mode: TunnelMode,
    pub options: TunnelOptions,
    pub proxy_options: ProxyOptions,
    pub max_sockets: usize,
    pub default_port: u16,
    pub sockets: std.ArrayListUnmanaged(TunnelSocket) = .empty,
    pub requests: std.ArrayListUnmanaged(RequestTarget) = .empty,
    pub next_socket_id: u64 = 1,
    pub last_error: ([]const u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, mode: TunnelMode, opts: TunnelOptions): TunnelingAgent {
        const is_https_target = mode == TunnelMode.https_over_http || mode == TunnelMode.https_over_https;
        return TunnelingAgent {
            alloc: alloc,
            mode: mode,
            options: opts,
            proxy_options: opts.proxy,
            max_sockets: if (opts.max_sockets > 0) opts.max_sockets else DEFAULT_MAX_SOCKETS,
            default_port: if (is_https_target) DEFAULT_HTTPS_PORT else DEFAULT_HTTP_PORT,
        };
    }

    pub fn deinit(*_) {
        _.sockets.deinit(_.alloc);
        _.requests.deinit(_.alloc);
    }

    pub fn usesHttpsProxy(*_): bool {
        return _.mode == TunnelMode.http_over_https || _.mode == TunnelMode.https_over_https;
    }

    pub fn usesSecureSocket(*_): bool {
        return _.mode == TunnelMode.https_over_http || _.mode == TunnelMode.https_over_https;
    }

    pub fn buildConnectRequest(*_, target: RequestTarget): !ConnectRequest {
        const port = if (target.port > 0) target.port else _.default_port;
        const path = try std.fmt.allocPrint(_.alloc, "{s}:{d}", .{ target.host, port });
        errdefer { unsafe { _.alloc.free(path); } }
        const host_hdr = try unsafe { _.alloc.dupe(u8, path) };
        errdefer { unsafe { _.alloc.free(host_hdr); } }

        let auth_hdr: ([]u8)? = null;
        if (proxy_auth := _.proxy_options.proxy_auth) {
            const b64 = try encodeAlloc(_.alloc, proxy_auth, Base64Variant.Standard);
            defer { unsafe { _.alloc.free(b64); } }
            auth_hdr = try std.fmt.allocPrint(_.alloc, "Basic {s}", .{ b64 });
        }

        return ConnectRequest {
            path: path,
            host_header: host_hdr,
            proxy_authorization: auth_hdr,
            local_address: target.local_address ?? _.proxy_options.local_address,
            use_https_proxy: _.usesHttpsProxy(),
        };
    }

    pub fn addRequest(*_, target: RequestTarget, proxy_res: ProxyConnectResponse): !u64 {
        if (_.sockets.items.len >= _.max_sockets) {
            try _.requests.append(_.alloc, target);
            return 0;
        }
        return try _.createSocket(target, proxy_res);
    }

    pub fn createSocket(*_, target: RequestTarget, proxy_res: ProxyConnectResponse): !u64 {
        if (cause := proxy_res.cause) {
            _.last_error = cause;
            return TunnelError.ConnReset;
        }
        if (proxy_res.status_code != 200) {
            _.last_error = "tunneling socket could not be established";
            return TunnelError.InvalidStatus;
        }
        if (proxy_res.head.len > 0) {
            _.last_error = "got illegal response body from proxy";
            return TunnelError.IllegalProxyBody;
        }

        const sid = _.next_socket_id;
        _.next_socket_id += 1;
        const port = if (target.port > 0) target.port else _.default_port;
        const is_sec = _.usesSecureSocket();
        const sname = if (is_sec) (if (hh := target.host_header) stripPort(hh) else (_.options.servername ?? target.host)) else "";

        try _.sockets.append(_.alloc, TunnelSocket {
            id: sid,
            host: target.host,
            port: port,
            is_secure: is_sec,
            servername: sname,
            assigned_request_id: target.request_id,
            active: true,
        });
        return sid;
    }

    pub fn onFree(*_, socket_id: u64): bool {
        let sock_idx: usize? = null;
        for (i of 0.._.sockets.items.len) {
            if (_.sockets.items[i].id == socket_id) {
                sock_idx = i as usize;
                break;
            }
        }
        const idx = sock_idx ?? return false;
        const host = _.sockets.items[idx].host;
        const port = _.sockets.items[idx].port;

        for (i of 0.._.requests.items.len) {
            const pending = _.requests.items[i];
            const pport = if (pending.port > 0) pending.port else _.default_port;
            if (std.mem.eql(u8, pending.host, host) && pport == port) {
                * = _.requests.orderedRemove(i as usize);
                _.sockets.items[idx].assigned_request_id = pending.request_id;
                _.sockets.items[idx].reuse_count += 1;
                return true;
            }
        }

        _.sockets.items[idx].destroyed = true;
        _.sockets.items[idx].active = false;
        * = _.removeSocket(socket_id, ProxyConnectResponse {});
        return false;
    }

    pub fn removeSocket(*_, socket_id: u64, next_res: ProxyConnectResponse): u64 {
        let pos: usize? = null;
        for (i of 0.._.sockets.items.len) {
            if (_.sockets.items[i].id == socket_id) {
                pos = i as usize;
                break;
            }
        }
        const idx = pos ?? return 0;
        * = _.sockets.orderedRemove(idx);

        if (_.requests.items.len > 0) {
            const pending = _.requests.orderedRemove(0);
            return _.createSocket(pending, next_res) catch 0;
        }
        return 0;
    }

    pub fn findSocket(*_, socket_id: u64): (*TunnelSocket)? {
        for (i of 0.._.sockets.items.len) {
            if (_.sockets.items[i].id == socket_id) return &_.sockets.items[i];
        }
        return null;
    }
}

pub fn httpOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent {
    return TunnelingAgent.init(alloc, TunnelMode.http_over_http, opts);
}

pub fn httpsOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent {
    return TunnelingAgent.init(alloc, TunnelMode.https_over_http, opts);
}

pub fn httpOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent {
    return TunnelingAgent.init(alloc, TunnelMode.http_over_https, opts);
}

pub fn httpsOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent {
    return TunnelingAgent.init(alloc, TunnelMode.https_over_https, opts);
}
