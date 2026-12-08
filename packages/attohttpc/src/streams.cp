// attohttpc/src/streams.cp
// Happy Eyeballs (RFC 8305) address ordering, TLS config, and HTTP/1.1 transport & redirect engine
// matching crates.io/attohttpc@0.32.0 (src/happy.rs, src/streams.rs, src/tls/).

const std = @import("std");
import { AttoError, AttoErrorSet, InvalidResponseKind } from "./error.cp";
import { Method, HEADER_LOCATION } from "./headers.cp";
import { ParsedUrl } from "./url_util.cp";
import { buildConnectRequestAlloc, parseConnectResponse } from "./proxy.cp";
import { Response } from "./parsing.cp";
import { PreparedRequest } from "./request.cp";

/// Address family tag for Happy Eyeballs (RFC 8305) interleaving.
pub enum IpFamily: u8 {
    V4 = 4,
    V6 = 6,
}

/// Candidate socket endpoint for Happy Eyeballs sorting.
pub struct SocketCandidate {
    pub family: IpFamily,
    pub addr: []const u8,
    pub port: u16,
}

/// Interleaves IPv6 and IPv4 candidates per RFC 8305 (Happy Eyeballs v2: V6, V4, V6, V4, ...).
pub fn happyEyeballsInterleaveAlloc(allocator: std.mem.Allocator, candidates: []const SocketCandidate): ![]SocketCandidate {
    let v6: std.ArrayList(SocketCandidate) = .empty;
    defer v6.deinit(allocator);
    let v4: std.ArrayList(SocketCandidate) = .empty;
    defer v4.deinit(allocator);

    for (c of candidates) {
        if (c.family == IpFamily.V6) {
            try v6.append(allocator, c);
        } else {
            try v4.append(allocator, c);
        }
    }

    let out: std.ArrayList(SocketCandidate) = .empty;
    errdefer out.deinit(allocator);
    let idx6: usize = 0;
    let idx4: usize = 0;
    while (idx6 < v6.items.len or idx4 < v4.items.len) {
        if (idx6 < v6.items.len) {
            try out.append(allocator, v6.items[idx6]);
            idx6 += 1;
        }
        if (idx4 < v4.items.len) {
            try out.append(allocator, v4.items[idx4]);
            idx4 += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// TLS backend selection & certificate verification configuration (`src/tls/`).
pub enum TlsBackend: u8 {
    None = 0,
    NativeTls = 1,
    Rustls = 2,
}

pub struct TlsConfig {
    pub backend: TlsBackend,
    pub accept_invalid_certs: bool,
    pub accept_invalid_hostnames: bool,
    pub sni_hostname: ([]const u8)?,

    pub static fn defaultConfig(): TlsConfig {
        return TlsConfig {
            backend: TlsBackend.NativeTls,
            accept_invalid_certs: false,
            accept_invalid_hostnames: false,
            sni_hostname: null,
        };
    }

    pub fn validateForHost(host: []const u8): !void {
        if (_.backend == TlsBackend.None) return AttoErrorSet.TlsDisabled;
        if (host.len == 0) return AttoErrorSet.InvalidDnsName;
        for (b of host) {
            if (b <= 0x20 or b >= 0x7F) return AttoErrorSet.InvalidDnsName;
        }
    }
}

/// Pluggable transport callback: given a target host, port, use_tls flag, and wire request bytes,
/// returns the raw HTTP/1.1 wire response bytes (owned by caller using `allocator`).
pub type ExchangeFn = *const fn (
    ctx: *anyopaque,
    allocator: std.mem.Allocator,
    host: []const u8,
    port: u16,
    use_tls: bool,
    wire_request: []const u8,
) ![]u8;

/// Executes a `PreparedRequest` over `exchange_fn`, handling proxy routing, CONNECT tunnels,
/// and RFC 9110 redirect following up to `settings.max_redirections`.
pub fn executePrepared(
    allocator: std.mem.Allocator,
    req: *PreparedRequest,
    ctx: *anyopaque,
    exchange_fn: ExchangeFn,
    err_out: *AttoError,
): !Response {
    let hops: u32 = 0;
    while (true) {
        const proxy_url_opt = req.settings.proxy_settings.proxyForUrl(&req.url);
        let connect_host: []const u8 = req.url.host;
        let connect_port: u16 = try req.url.effectivePort();
        let use_tls = req.url.isHttps();
        let use_absolute_form = false;

        let parsed_proxy_opt: ParsedUrl? = null;
        defer {
            if (pp := parsed_proxy_opt) {
                let mut_pp = pp;
                mut_pp.deinit();
            }
        }

        if (proxy_str := proxy_url_opt) {
            let pp = try ParsedUrl.parse(allocator, proxy_str);
            connect_host = pp.host;
            connect_port = try pp.effectivePort();
            if (req.url.isHttps()) {
                // HTTPS over HTTP proxy: issue CONNECT tunnel handshake first
                const target_port = try req.url.effectivePort();
                const connect_req = try buildConnectRequestAlloc(allocator, req.url.host, target_port, pp.username, pp.password);
                defer allocator.free(connect_req);
                const connect_resp = try exchange_fn(ctx, allocator, connect_host, connect_port, pp.isHttps(), connect_req);
                defer allocator.free(connect_resp);
                * = parseConnectResponse(connect_resp) catch |e| {
                    err_out.* = AttoError.connectError(502, "proxy CONNECT rejected");
                    pp.deinit();
                    return e;
                };
            } else {
                // Plain HTTP over HTTP proxy: absolute-form request target
                use_tls = pp.isHttps();
                use_absolute_form = true;
            }
            parsed_proxy_opt = pp;
        }

        const wire_req = try req.serializeWireAlloc(allocator, use_absolute_form);
        defer allocator.free(wire_req);

        const raw_resp = try exchange_fn(ctx, allocator, connect_host, connect_port, use_tls, wire_req);
        defer allocator.free(raw_resp);

        let resp = try Response.parseFromBytes(
            allocator,
            raw_resp,
            req.method == Method.HEAD,
            req.settings.default_charset,
            err_out,
        );

        const code = resp.status().asU16();
        const is_redirect = code == 301 or code == 302 or code == 303 or code == 307 or code == 308;
        if (is_redirect and req.settings.follow_redirects) {
            if (hops >= req.settings.max_redirections) {
                resp.deinit();
                err_out.* = AttoError.tooManyRedirections();
                return AttoErrorSet.TooManyRedirections;
            }
            const loc_opt = resp.headers.get(HEADER_LOCATION);
            if (loc_opt == null) {
                resp.deinit();
                err_out.* = AttoError.invalidResponse(InvalidResponseKind.LocationHeader);
                return AttoErrorSet.InvalidResponse;
            }
            const loc = loc_opt.?;
            const loc_copy = try allocator.dupe(u8, loc);
            defer allocator.free(loc_copy);
            resp.deinit();

            try req.applyRedirect(code, loc_copy);
            hops += 1;
            continue;
        }

        return resp;
    }
}

export {
    IpFamily,
    SocketCandidate,
    happyEyeballsInterleaveAlloc,
    TlsBackend,
    TlsConfig,
    ExchangeFn,
    executePrepared,
};
