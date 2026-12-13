// packages/soup3/src/connection_pool.cp — HTTP Connection Pool, ProxyResolver, RedirectPolicy & TLS Peer Info

const std = @import("std");
import { HTTPVersion, SoupErr } from "./enums_flags.cp";
import { Uri, appendSlice } from "./uri_functions.cp";

pub enum ConnectionState: u8 {
    Idle = 0,
    InUse = 1,
    Closed = 2,
}

pub struct ConnectionKey {
    pub host: []const u8;
    pub port: u16;
    pub is_https: bool;

    pub static fn fromUri(uri: Uri): ConnectionKey {
        return ConnectionKey {
            host: uri.host,
            port: uri.effectivePort(),
            is_https: uri.isHttps(),
        };
    }

    pub fn equals(other: ConnectionKey): bool {
        return std.ascii.eqlIgnoreCase(_.host, other.host)
            && _.port == other.port
            && _.is_https == other.is_https;
    }
}

pub struct PooledConnection {
    pub id: u64;
    pub key: ConnectionKey;
    pub state: ConnectionState;
    pub version: HTTPVersion;
    pub created_at: i64;
    pub last_used_at: i64;
    pub requests_used: u32;
    pub active: bool;

    pub static fn empty(): PooledConnection {
        return PooledConnection {
            id: 0,
            key: ConnectionKey { host: "", port: 0, is_https: false },
            state: ConnectionState.Closed,
            version: HTTPVersion.Http11,
            created_at: 0,
            last_used_at: 0,
            requests_used: 0,
            active: false,
        };
    }
}

pub const MAX_POOL_CONNS: usize = 64;

pub struct ConnectionPool {
    pub conns: [MAX_POOL_CONNS]PooledConnection;
    pub max_conns: u32;
    pub max_conns_per_host: u32;
    pub idle_timeout_secs: i64;
    pub next_id: u64;

    pub static fn init(max_conns: u32, max_per_host: u32, idle_timeout_secs: i64): ConnectionPool {
        let pool = ConnectionPool {
            conns: undefined,
            max_conns: max_conns,
            max_conns_per_host: max_per_host,
            idle_timeout_secs: idle_timeout_secs,
            next_id: 1,
        };
        let i: usize = 0;
        while (i < MAX_POOL_CONNS) {
            pool.conns[i] = PooledConnection.empty();
            i = i + 1;
        }
        return pool;
    }

    pub fn activeCount(): u32 {
        let cnt: u32 = 0;
        let i: usize = 0;
        while (i < MAX_POOL_CONNS) {
            if (_.conns[i].active && _.conns[i].state != ConnectionState.Closed) {
                cnt = cnt + 1;
            }
            i = i + 1;
        }
        return cnt;
    }

    pub fn hostCount(key: ConnectionKey): u32 {
        let cnt: u32 = 0;
        let i: usize = 0;
        while (i < MAX_POOL_CONNS) {
            if (_.conns[i].active && _.conns[i].state != ConnectionState.Closed && _.conns[i].key.equals(key)) {
                cnt = cnt + 1;
            }
            i = i + 1;
        }
        return cnt;
    }

    pub fn evictIdle(*_, now_unix: i64): u32 {
        let evicted: u32 = 0;
        let i: usize = 0;
        while (i < MAX_POOL_CONNS) {
            if (_.conns[i].active && _.conns[i].state == ConnectionState.Idle) {
                if (now_unix - _.conns[i].last_used_at >= _.idle_timeout_secs) {
                    _.conns[i].active = false;
                    _.conns[i].state = ConnectionState.Closed;
                    evicted = evicted + 1;
                }
            }
            i = i + 1;
        }
        return evicted;
    }

    pub fn acquire(*_, key: ConnectionKey, now_unix: i64): !u64 {
        * = _.evictIdle(now_unix);
        // 1. Reuse an idle connection for the same host/port/scheme
        let i: usize = 0;
        let free_slot: (usize)? = null;
        while (i < MAX_POOL_CONNS) {
            if (_.conns[i].active) {
                if (_.conns[i].state == ConnectionState.Idle && _.conns[i].key.equals(key)) {
                    _.conns[i].state = ConnectionState.InUse;
                    _.conns[i].last_used_at = now_unix;
                    _.conns[i].requests_used = _.conns[i].requests_used + 1;
                    return _.conns[i].id;
                }
            } else if (free_slot == null) {
                free_slot = i;
            }
            i = i + 1;
        }
        // 2. Enforce limits
        if (_.activeCount() >= _.max_conns || _.hostCount(key) >= _.max_conns_per_host) {
            return SoupErr.CapacityExceeded;
        }
        const slot = free_slot orelse return SoupErr.CapacityExceeded;
        const cid = _.next_id;
        _.next_id = _.next_id + 1;
        _.conns[slot] = PooledConnection {
            id: cid,
            key: key,
            state: ConnectionState.InUse,
            version: HTTPVersion.Http11,
            created_at: now_unix,
            last_used_at: now_unix,
            requests_used: 1,
            active: true,
        };
        return cid;
    }

    pub fn release(*_, conn_id: u64, reusable: bool, now_unix: i64): bool {
        let i: usize = 0;
        while (i < MAX_POOL_CONNS) {
            if (_.conns[i].active && _.conns[i].id == conn_id) {
                if (reusable) {
                    _.conns[i].state = ConnectionState.Idle;
                    _.conns[i].last_used_at = now_unix;
                } else {
                    _.conns[i].state = ConnectionState.Closed;
                    _.conns[i].active = false;
                }
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    pub fn closeAll(*_) {
        let i: usize = 0;
        while (i < MAX_POOL_CONNS) {
            _.conns[i].state = ConnectionState.Closed;
            _.conns[i].active = false;
            i = i + 1;
        }
    }
}

// Proxy Resolver (http_proxy / https_proxy / no_proxy)
pub const MAX_NO_PROXY: usize = 32;

pub struct ProxyResolver {
    pub http_proxy: []const u8;
    pub https_proxy: []const u8;
    pub no_proxy: [MAX_NO_PROXY][]const u8;
    pub no_proxy_count: usize;

    pub static fn init(http_proxy: []const u8, https_proxy: []const u8): ProxyResolver {
        let pr = ProxyResolver {
            http_proxy: http_proxy,
            https_proxy: https_proxy,
            no_proxy: undefined,
            no_proxy_count: 0,
        };
        let i: usize = 0;
        while (i < MAX_NO_PROXY) { pr.no_proxy[i] = ""; i = i + 1; }
        return pr;
    }

    pub fn addNoProxy(*_, pattern: []const u8): !void {
        if (_.no_proxy_count >= MAX_NO_PROXY) { return SoupErr.CapacityExceeded; }
        _.no_proxy[_.no_proxy_count] = pattern;
        _.no_proxy_count = _.no_proxy_count + 1;
    }

    pub fn isBypassed(host: []const u8): bool {
        let i: usize = 0;
        while (i < _.no_proxy_count) {
            const pat = std.mem.trim(u8, _.no_proxy[i], " \t");
            if (std.mem.eql(u8, pat, "*")) { return true; }
            const clean_pat = std.mem.trimStart(u8, pat, ".");
            if (std.ascii.eqlIgnoreCase(host, clean_pat)) { return true; }
            if (host.len > clean_pat.len) {
                const diff = host.len - clean_pat.len;
                if (host[diff - 1] == '.' && std.ascii.eqlIgnoreCase(host[diff..], clean_pat)) {
                    return true;
                }
            }
            i = i + 1;
        }
        return false;
    }

    pub fn lookupProxy(uri: Uri): ([]const u8)? {
        if (_.isBypassed(uri.host)) { return null; }
        if (uri.isHttps()) {
            if (_.https_proxy.len > 0) { return _.https_proxy; }
            return null;
        }
        if (_.http_proxy.len > 0) { return _.http_proxy; }
        return null;
    }
}

// Redirect Policy (RFC 9110 301/302/303/307/308 handling)
pub struct RedirectDecision {
    pub should_redirect: bool;
    pub next_method: []const u8;
    pub next_uri: Uri;
    pub strip_auth: bool;
    pub strip_body: bool;
}

pub struct RedirectPolicy {
    pub max_redirects: u32;
    pub follow_redirects: bool;
    pub strip_auth_cross_origin: bool;

    pub static fn defaultPolicy(): RedirectPolicy {
        return RedirectPolicy {
            max_redirects: 20,
            follow_redirects: true,
            strip_auth_cross_origin: true,
        };
    }

    pub fn evaluate(
        status_code: u32,
        method: []const u8,
        current_uri: Uri,
        location_header: []const u8,
        hops_so_far: u32,
    ): !RedirectDecision {
        if (!_.follow_redirects || hops_so_far >= _.max_redirects || location_header.len == 0) {
            return RedirectDecision {
                should_redirect: false,
                next_method: method,
                next_uri: current_uri,
                strip_auth: false,
                strip_body: false,
            };
        }
        if (status_code != 301 && status_code != 302 && status_code != 303 && status_code != 307 && status_code != 308) {
            return RedirectDecision {
                should_redirect: false,
                next_method: method,
                next_uri: current_uri,
                strip_auth: false,
                strip_body: false,
            };
        }
        let next_uri = current_uri;
        if (std.mem.indexOf(u8, location_header, "://") != null) {
            next_uri = try Uri.parse(location_header);
        } else if (location_header[0] == '/') {
            next_uri = current_uri.withPath(location_header);
        } else {
            next_uri = current_uri.withPath(location_header);
        }

        let next_method = method;
        let strip_body = false;
        if (status_code == 303 && !std.mem.eql(u8, method, "HEAD")) {
            next_method = "GET";
            strip_body = true;
        } else if ((status_code == 301 || status_code == 302) && std.mem.eql(u8, method, "POST")) {
            next_method = "GET";
            strip_body = true;
        }

        const cross_origin = !std.ascii.eqlIgnoreCase(current_uri.host, next_uri.host)
            || current_uri.effectivePort() != next_uri.effectivePort()
            || !std.ascii.eqlIgnoreCase(current_uri.scheme, next_uri.scheme);

        return RedirectDecision {
            should_redirect: true,
            next_method: next_method,
            next_uri: next_uri,
            strip_auth: _.strip_auth_cross_origin && cross_origin,
            strip_body: strip_body,
        };
    }
}

pub struct TlsPeerInfo {
    pub protocol_version: []const u8;
    pub ciphersuite_name: []const u8;
    pub subject_cn: []const u8;
    pub issuer_cn: []const u8;
    pub verified: bool;
    pub alpn_protocol: []const u8;

    pub static fn init(protocol_version: []const u8, ciphersuite: []const u8, subject_cn: []const u8): TlsPeerInfo {
        return TlsPeerInfo {
            protocol_version: protocol_version,
            ciphersuite_name: ciphersuite,
            subject_cn: subject_cn,
            issuer_cn: "",
            verified: true,
            alpn_protocol: "http/1.1",
        };
    }

    pub fn isHttp2(): bool {
        return std.mem.eql(u8, _.alpn_protocol, "h2");
    }
}
