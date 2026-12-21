// Source: npm/proxy-agent@8.0.3 (https://github.com/TooTallNate/proxy-agents, MIT) | Upstream LOC: 108 -> CP LOC: 112 (103.7%)
// Protocol-aware proxy agent router supporting http/https/socks/pac schemes with LRU cache.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

pub enum AgentKind { DirectHttp, DirectHttps, HttpProxy, HttpsProxy, SocksProxy, PacProxy }

pub const SUPPORTED_PROTOCOLS: [12][]const u8 = [
    "http", "https", "socks", "socks4", "socks4a", "socks5", "socks5h",
    "pac+data", "pac+file", "pac+ftp", "pac+http", "pac+https",
];

/// Return true if `protocol` (without trailing colon) is a supported proxy protocol.
pub fn isValidProtocol(protocol: []const u8): bool {
    for (p of SUPPORTED_PROTOCOLS) {
        if (eqIgnoreCase(protocol, p)) return true;
    }
    return false;
}

/// Resolve the proxy agent kind for a given proxy protocol and target security/WebSocket flag.
pub fn resolveAgentKind(proxy_proto: []const u8, secure_or_ws: bool): !AgentKind {
    if (!isValidProtocol(proxy_proto)) return error.UnsupportedProxyProtocol;
    if (eqIgnoreCase(proxy_proto, "http") || eqIgnoreCase(proxy_proto, "https")) {
        return if (secure_or_ws) AgentKind.HttpsProxy else AgentKind.HttpProxy;
    }
    if (std.mem.startsWith(u8, proxy_proto, "pac+") || std.mem.startsWith(u8, proxy_proto, "PAC+")) {
        return AgentKind.PacProxy;
    }
    return AgentKind.SocksProxy;
}

pub struct CachedAgent {
    pub cache_key: []u8;
    pub proxy_url: []u8;
    pub kind: AgentKind;
    pub destroyed: bool;
}

pub struct ConnectMeta {
    pub secure_endpoint: bool = false;
    pub is_websocket: bool = false;
    pub host: []const u8;
    pub path: []const u8 = "/";
}

pub const GetProxyFn = *const fn ([]const u8) []const u8;

/// Bounded LRU-cached proxy agent dispatcher (max 20 entries by default).
pub struct ProxyAgent {
    pub max_cache: usize;
    pub cache: std.ArrayList(CachedAgent);
    pub get_proxy_fn: GetProxyFn?;
    pub cache_hits: usize;

    pub static fn init(get_proxy_fn: GetProxyFn?): ProxyAgent {
        return ProxyAgent{ max_cache: 20, cache: std.ArrayList(CachedAgent).empty, get_proxy_fn: get_proxy_fn, cache_hits: 0 };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (entry of _.cache.items) { unsafe { allocator.free(entry.cache_key); } unsafe { allocator.free(entry.proxy_url); } }
        _.cache.deinit(allocator);
    }

    /// Resolve and cache the target `AgentKind` for a request.
    pub fn connect(*_, allocator: std.mem.Allocator, meta: ConnectMeta): !AgentKind {
        const proto: []const u8 = if (meta.secure_endpoint)
            (if (meta.is_websocket) "wss:" else "https:")
        else
            (if (meta.is_websocket) "ws:" else "http:");
        const full_url = try std.fmt.allocPrint(allocator, "{s}//{s}{s}", .{ proto, meta.host, meta.path });
        defer { unsafe { allocator.free(full_url); } }

        let purl: []const u8 = "";
        if (f := _.get_proxy_fn) purl = f(full_url);
        if (purl.len == 0) {
            return if (meta.secure_endpoint) AgentKind.DirectHttps else AgentKind.DirectHttp;
        }
        const cache_key = try std.fmt.allocPrint(allocator, "{s}+{s}", .{ proto, purl });
        errdefer { unsafe { allocator.free(cache_key); } }

        for (i of 0.._.cache.items.len) {
            if (std.mem.eql(u8, _.cache.items[i].cache_key, cache_key)) {
                unsafe { allocator.free(cache_key); }
                _.cache_hits += 1;
                return _.cache.items[i].kind;
            }
        }

        const colon = std.mem.indexOfScalar(u8, purl, ':') orelse return error.InvalidProxyUrl;
        const kind = try resolveAgentKind(purl[0..colon], meta.secure_endpoint || meta.is_websocket);
        if (_.cache.items.len >= _.max_cache) {
            const evicted = _.cache.orderedRemove(0);
            unsafe { allocator.free(evicted.cache_key); }
            unsafe { allocator.free(evicted.proxy_url); }
        }
        try _.cache.append(allocator, CachedAgent{
            cache_key: cache_key,
            proxy_url: try unsafe { allocator.dupe(u8, purl) },
            kind: kind,
            destroyed: false,
        });
        return kind;
    }

    pub fn destroy(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.cache.items.len) _.cache.items[i].destroyed = true;
        _.deinit(allocator);
        _.cache = std.ArrayList(CachedAgent).empty;
    }
}
