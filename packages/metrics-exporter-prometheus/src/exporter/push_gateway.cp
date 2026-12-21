// packages/metrics-exporter-prometheus/src/exporter/push_gateway.cp
// Prometheus Push Gateway configuration, endpoint validation, and HTTP PUT/POST request builder.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Base64 } from "cap:encoding";
import { PrometheusRecorder } from "../recorder.cp";
import pbMod from "../protobuf.cp";

pub struct ParsedEndpoint {
    pub scheme: []const u8,
    pub host: []const u8,
    pub path: []const u8,
}

/// Validate a Push Gateway HTTP/HTTPS endpoint URL and extract `(scheme, host, path)`.
pub fn parsePushEndpoint(endpoint: []const u8): !ParsedEndpoint {
    let rest: []const u8 = "";
    let scheme: []const u8 = "";
    if (std.mem.startsWith(u8, endpoint, "http://")) {
        scheme = "http";
        rest = endpoint[7..];
    } else if (std.mem.startsWith(u8, endpoint, "https://")) {
        scheme = "https";
        rest = endpoint[8..];
    } else {
        return error.InvalidPushGatewayEndpoint;
    }
    if (rest.len == 0) return error.InvalidPushGatewayEndpoint;
    const slash = std.mem.indexOfScalar(u8, rest, '/');
    const host = if (idx := slash) rest[0..idx] else rest;
    const path = if (idx := slash) rest[idx..] else "/";
    if (host.len == 0) return error.InvalidPushGatewayEndpoint;
    return ParsedEndpoint{
        .scheme = scheme,
        .host = host,
        .path = path,
    };
}

/// Configuration for periodically pushing metrics to a Prometheus Push Gateway.
pub struct PushGatewayConfig {
    pub endpoint: []u8,
    pub interval_ms: u64 = 10_000,
    pub username: ([]u8)? = null,
    pub password: ([]u8)? = null,
    pub use_http_post: bool = false,
    pub timeout_ms: u64 = 5_000,
    alloc: std.mem.Allocator,

    pub static fn init(
        alloc: std.mem.Allocator,
        endpoint: []const u8,
        interval_ms: u64,
        username: ([]const u8)?,
        password: ([]const u8)?,
        use_http_post: bool,
    ): !PushGatewayConfig {
        * = parsePushEndpoint(endpoint)?;
        const ep = unsafe { alloc.dupe(u8, endpoint) }?;
        errdefer { unsafe { alloc.free(ep); } }
        const u: ([]u8)? = if (un := username) unsafe { alloc.dupe(u8, un) }? else null;
        errdefer if (u != null) { unsafe { alloc.free(u.?); } }
        const p: ([]u8)? = if (pw := password) unsafe { alloc.dupe(u8, pw) }? else null;
        return PushGatewayConfig{
            .endpoint = ep,
            .interval_ms = if (interval_ms == 0) 10_000 else interval_ms,
            .username = u,
            .password = p,
            .use_http_post = use_http_post,
            .alloc = alloc,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.endpoint); }
        if (u := _.username) unsafe { _.alloc.free(u); }
        if (p := _.password) unsafe { _.alloc.free(p); }
    }

    /// Build a complete HTTP/1.1 PUT (default) or POST push request with optional Basic Auth
    /// and the rendered Prometheus exposition payload.
    pub fn buildPushRequest(alloc: std.mem.Allocator, recorder: *PrometheusRecorder): ![]u8 {
        const parsed = parsePushEndpoint(_.endpoint)?;
        const payload = recorder.render(alloc)?;
        defer { unsafe { alloc.free(payload); } }

        const method: []const u8 = if (_.use_http_post) "POST" else "PUT";
        let out = OwnedBytes.init(alloc);

        const req_line = std.fmt.allocPrint(
            alloc,
            "{s} {s} HTTP/1.1\r\nHost: {s}\r\nContent-Type: {s}\r\nContent-Length: {d}\r\n",
            .{ method, parsed.path, parsed.host, pbMod.TEXT_CONTENT_TYPE, payload.len },
        )?;
        defer { unsafe { alloc.free(req_line); } }
        out.appendSlice(req_line)?;

        if (u := _.username) {
            const p = _.password orelse "";
            const raw_creds = std.fmt.allocPrint(alloc, "{s}:{s}", .{ u, p })?;
            defer { unsafe { alloc.free(raw_creds); } }
            const enc_len = Base64.encodeLen(raw_creds.len);
            const enc_buf = unsafe { alloc.alloc(u8, enc_len) }?;
            defer { unsafe { alloc.free(enc_buf); } }
            const written = Base64.encode(enc_buf, raw_creds);
            out.appendSlice("Authorization: Basic ")?;
            out.appendSlice(enc_buf[0..written])?;
            out.appendSlice("\r\n")?;
        }

        out.appendSlice("Connection: close\r\n\r\n")?;
        out.appendSlice(payload)?;
        return out.toOwnedSlice();
    }
}
