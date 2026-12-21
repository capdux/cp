const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Http2WrapperError } from "./errors.cp";
import { parseHttpUrl, calculateServerName } from "./utils.cp";
import { RequestOptions, ClientRequest } from "./client_request.cp";

pub enum ProtocolKind: u8 {
    Http1,
    Https1,
    Http2,
}

pub struct ResolveProtocolResult {
    pub alpn_protocol: []const u8 = "http/1.1",
    pub timeout: bool = false,
    pub reused_socket: bool = false,
}

pub type AlpnProbeFn = *const fn (
    host: []const u8,
    port: u16,
    servername: []const u8,
    alpn_protocols: []const []const u8,
): Http2WrapperError!ResolveProtocolResult;

pub struct ProtocolCacheEntry {
    pub key: []const u8 = "",
    pub alpn_protocol: []const u8 = "",
    pub seq: u64 = 0,
}

pub struct ProtocolCache {
    pub max_size: usize = 100,
    pub entries: std.ArrayList(ProtocolCacheEntry) = .empty,
    pub seq: u64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.key); }
            unsafe { allocator.free(e.alpn_protocol); }
        }
        _.entries.deinit(allocator);
    }

    pub fn get(*_, key: []const u8): ([]const u8)? {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                _.seq += 1;
                e.seq = _.seq;
                return e.alpn_protocol;
            }
        }
        return null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, proto: []const u8): !void {
        if (_.max_size == 0) return;
        _.seq += 1;
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                unsafe { allocator.free(e.alpn_protocol); }
                e.alpn_protocol = try unsafe { allocator.dupe(u8, proto) };
                e.seq = _.seq;
                return;
            }
        }
        if (_.entries.items.len >= _.max_size) {
            let lru_idx: usize = 0;
            let min_seq = _.entries.items[0].seq;
            let i: usize = 1;
            while (i < _.entries.items.len) : (i += 1) {
                if (_.entries.items[i].seq < min_seq) {
                    min_seq = _.entries.items[i].seq;
                    lru_idx = i;
                }
            }
            unsafe { allocator.free(_.entries.items[lru_idx].key); }
            unsafe { allocator.free(_.entries.items[lru_idx].alpn_protocol); }
            * = _.entries.swapRemove(lru_idx);
        }
        try _.entries.append(allocator, ProtocolCacheEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            alpn_protocol: try unsafe { allocator.dupe(u8, proto) },
            seq: _.seq,
        });
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.key); }
            unsafe { allocator.free(e.alpn_protocol); }
        }
        _.entries.clearRetainingCapacity();
    }
}

pub struct AutoRequestOptions {
    pub request: RequestOptions = RequestOptions{},
    pub resolve_protocol: AlpnProbeFn? = null,
    pub resolve_protocol_timeout_ms: u64 = 0,
}

pub struct AutoRequestResult {
    pub protocol_kind: ProtocolKind = ProtocolKind.Http2,
    pub alpn_protocol: []const u8 = "h2",
    pub request: ClientRequest,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.request.deinit(allocator);
    }
}

pub struct AutoResolver {
    pub protocol_cache: ProtocolCache = ProtocolCache{ max_size: 100 },
    pub probe_count: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.protocol_cache.deinit(allocator);
    }

    pub fn buildCacheKey(
        allocator: std.mem.Allocator,
        host: []const u8,
        port: u16,
        alpn_protocols: []const []const u8,
    ): ![]u8 {
        let out = OwnedBytes.init(allocator);
        const prefix = try std.fmt.allocPrint(allocator, "{s}:{d}:", .{ host, port });
        defer { unsafe { allocator.free(prefix); } }
        try out.appendSlice(prefix);
        let i: usize = 0;
        while (i < alpn_protocols.len) : (i += 1) {
            if (i > 0) try out.appendByte(',');
            try out.appendSlice(alpn_protocols[i]);
        }
        return out.toOwnedSlice();
    }

    pub fn resolveProtocol(
        *_,
        allocator: std.mem.Allocator,
        host: []const u8,
        port: u16,
        servername: ([]const u8)?,
        alpn_protocols: []const []const u8,
        probe: AlpnProbeFn?,
    ): !ResolveProtocolResult {
        const default_alpn: [2][]const u8 = [ "h2", "http/1.1" ];
        const protos = if (alpn_protocols.len > 0) alpn_protocols else &default_alpn;
        const key = try _.buildCacheKey(allocator, host, port, protos);
        defer { unsafe { allocator.free(key); } }

        if (cached := _.protocol_cache.get(key)) {
            return ResolveProtocolResult{ alpn_protocol: cached, timeout: false, reused_socket: false };
        }

        const sname = servername ?? calculateServerName(host);
        let res = ResolveProtocolResult{ alpn_protocol: "h2" };
        if (probe_fn := probe) {
            _.probe_count += 1;
            res = try probe_fn(host, port, sname, protos);
        }
        if (res.timeout) return Http2WrapperError.AlpnTimeout;
        try _.protocol_cache.set(allocator, key, res.alpn_protocol);
        return res;
    }

    pub fn autoRequest(
        *_,
        allocator: std.mem.Allocator,
        url_str: []const u8,
        options: AutoRequestOptions,
    ): !AutoRequestResult {
        const parsed = try parseHttpUrl(url_str);
        const is_https = std.mem.eql(u8, parsed.protocol, "https:");
        let req = try ClientRequest.init(allocator, url_str, options.request);
        errdefer req.deinit(allocator);

        if (!is_https) {
            req.socket.encrypted = false;
            req.socket.alpn_protocol = "http/1.1";
            return AutoRequestResult{
                protocol_kind: ProtocolKind.Http1,
                alpn_protocol: "http/1.1",
                request: req,
            };
        }

        const resolved = try _.resolveProtocol(
            allocator,
            parsed.hostname,
            parsed.port,
            options.request.servername,
            options.request.alpn_protocols,
            options.resolve_protocol,
        );
        const is_h2 = std.mem.eql(u8, resolved.alpn_protocol, "h2");
        req.socket.alpn_protocol = resolved.alpn_protocol;
        return AutoRequestResult{
            protocol_kind: if (is_h2) ProtocolKind.Http2 else ProtocolKind.Https1,
            alpn_protocol: resolved.alpn_protocol,
            request: req,
        };
    }
}
