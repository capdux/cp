// Source: npm/cacheable-request@13.0.19 (https://github.com/jaredwray/cacheable, MIT) | Upstream LOC: 368 -> CP LOC: 339 (92.1%)
const std = @import("std");
import { toLowerByte, eqIgnoreCase } from "cap:ascii";
import { Response, ResponseOptions, HeaderInput } from "../../responselike/src/index.cp";
import { CacheControl } from "../../cache-control-parser/src/index.cp";

pub const ON_RESPONSE_HOOK: []const u8 = "onResponse";
pub const DEFAULT_NAMESPACE: []const u8 = "cacheable-request";
pub const PRESERVE_HEADERS: [6][]const u8 = [
    "content-encoding", "content-type", "content-length",
    "content-language", "content-location", "etag",
];

pub const CacheableError = error { RequestError, CacheError, InvalidUrl, OutOfMemory };

pub struct ParsedUrl {
    pub protocol: []const u8 = "http:",
    pub auth: ([]const u8)? = null,
    pub hostname: []const u8 = "localhost",
    pub port: ([]const u8)? = null,
    pub pathname: []const u8 = "/",
    pub search: []const u8 = "",
    pub hash: []const u8 = "",
}

pub fn parseWithWhatwg(raw: []const u8): !ParsedUrl {
    const scheme_sep = std.mem.indexOf(u8, raw, "://") ?? return CacheableError.InvalidUrl;
    const protocol = raw[0 .. scheme_sep + 1];
    let rest = raw[scheme_sep + 3 ..];
    let hash: []const u8 = "";
    if (h_idx := std.mem.indexOfScalar(u8, rest, '#')) { hash = rest[h_idx..]; rest = rest[0..h_idx]; }
    let search: []const u8 = "";
    if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) { search = rest[q_idx..]; rest = rest[0..q_idx]; }
    let authority = rest;
    let pathname: []const u8 = "/";
    if (s_idx := std.mem.indexOfScalar(u8, rest, '/')) { authority = rest[0..s_idx]; pathname = rest[s_idx..]; }
    let auth: ([]const u8)? = null;
    if (at_idx := std.mem.indexOfScalar(u8, authority, '@')) { auth = authority[0..at_idx]; authority = authority[at_idx + 1 ..]; }
    let hostname = authority;
    let port: ([]const u8)? = null;
    if (c_idx := std.mem.lastIndexOfScalar(u8, authority, ':')) {
        hostname = authority[0..c_idx];
        if (c_idx + 1 < authority.len) port = authority[c_idx + 1 ..];
    }
    return ParsedUrl {
        protocol: protocol, auth: auth,
        hostname: if (hostname.len > 0) hostname else "localhost",
        port: port, pathname: if (pathname.len > 0) pathname else "/", search: search, hash: hash,
    };
}

pub fn normalizeUrlObject(u: ParsedUrl): ParsedUrl {
    return ParsedUrl {
        protocol: if (u.protocol.len > 0) u.protocol else "http:",
        auth: u.auth,
        hostname: if (u.hostname.len > 0) u.hostname else "localhost",
        port: u.port,
        pathname: if (u.pathname.len > 0) u.pathname else "/",
        search: u.search,
        hash: "",
    };
}

pub fn formatNormalizedUrl(alloc: std.mem.Allocator, u: ParsedUrl): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (ch of u.protocol) try out.append(alloc, toLowerByte(ch));
    try out.appendSlice(alloc, "//");
    if (a := u.auth) { try out.appendSlice(alloc, a); try out.append(alloc, '@'); }
    for (ch of u.hostname) try out.append(alloc, toLowerByte(ch));
    if (p := u.port) {
        const is_default = (eqIgnoreCase(u.protocol, "http:") && std.mem.eql(u8, p, "80")) ||
            (eqIgnoreCase(u.protocol, "https:") && std.mem.eql(u8, p, "443"));
        if (!is_default && p.len > 0) { try out.append(alloc, ':'); try out.appendSlice(alloc, p); }
    }
    try out.appendSlice(alloc, if (u.pathname.len > 0) u.pathname else "/");
    try out.appendSlice(alloc, u.search);
    return out.toOwnedSlice(alloc);
}

pub struct RequestOptions {
    pub url: ([]const u8)? = null,
    pub method: []const u8 = "GET",
    pub protocol: []const u8 = "http:",
    pub hostname: []const u8 = "localhost",
    pub port: ([]const u8)? = null,
    pub path: []const u8 = "/",
    pub headers: []const HeaderInput = &.{},
    pub body: ([]const u8)? = null,
    pub body_is_stream: bool = false,
    pub cache: bool = true,
    pub strict_ttl: bool = false,
    pub max_ttl_ms: u64 = 0,
    pub force_refresh: bool = false,
    pub automatic_failover: bool = false,
}

pub struct UpstreamResponse {
    pub status_code: u16 = 200,
    pub headers: []const HeaderInput = &.{},
    pub body: []const u8 = "",
    pub url: []const u8 = "",
}

pub struct CachePolicy {
    pub status_code: u16 = 200,
    pub created_at_ms: i64 = 0,
    pub max_age_sec: i64 = 0,
    pub no_store: bool = false,
    pub no_cache: bool = false,
    pub must_revalidate: bool = false,
    pub etag: []u8,
    pub last_modified: []u8,
    pub headers: std.ArrayListUnmanaged(HeaderInput) = .empty,

    pub static fn init(alloc: std.mem.Allocator, req_headers: []const HeaderInput, res_status: u16, res_headers: []const HeaderInput, now_ms: i64): !CachePolicy {
        let no_store = false;
        for (h of req_headers) {
            if (eqIgnoreCase(h.name, "cache-control") && CacheControl.parse(h.value).no_store) no_store = true;
        }
        let max_age: i64 = 0;
        let no_cache = false;
        let must_reval = false;
        let etag_val: []const u8 = "";
        let lm_val: []const u8 = "";
        let hdrs: std.ArrayListUnmanaged(HeaderInput) = .empty;
        errdefer hdrs.deinit(alloc);
        for (h of res_headers) {
            try hdrs.append(alloc, h);
            if (eqIgnoreCase(h.name, "cache-control")) {
                const cc = CacheControl.parse(h.value);
                if (cc.no_store) no_store = true;
                if (cc.no_cache) no_cache = true;
                if (cc.must_revalidate) must_reval = true;
                if (cc.max_age >= 0) max_age = cc.max_age;
            } else if (eqIgnoreCase(h.name, "etag")) { etag_val = h.value; }
            else if (eqIgnoreCase(h.name, "last-modified")) { lm_val = h.value; }
        }
        const etag_copy = try alloc.dupe(u8, etag_val);
        errdefer alloc.free(etag_copy);
        const lm_copy = try alloc.dupe(u8, lm_val);
        return CachePolicy {
            status_code: res_status, created_at_ms: now_ms, max_age_sec: max_age,
            no_store: no_store, no_cache: no_cache, must_revalidate: must_reval,
            etag: etag_copy, last_modified: lm_copy, headers: hdrs,
        };
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { alloc.free(_.etag); alloc.free(_.last_modified); _.headers.deinit(alloc); }
    pub fn storable(*_): bool {
        if (_.no_store) return false;
        return _.status_code == 200 || _.status_code == 203 || _.status_code == 204 ||
            _.status_code == 206 || _.status_code == 300 || _.status_code == 301 ||
            _.status_code == 404 || _.status_code == 410;
    }
    pub fn timeToLive(*_, now_ms: i64): u64 {
        if (_.max_age_sec <= 0) return 0;
        const exp = _.created_at_ms + (_.max_age_sec * 1000);
        return if (now_ms >= exp) 0 else (exp - now_ms) as u64;
    }
    pub fn satisfiesWithoutRevalidation(*_, now_ms: i64): bool {
        return !_.no_cache && _.timeToLive(now_ms) > 0;
    }
    pub fn getHeader(*_, name: []const u8): ([]const u8)? {
        for (h of _.headers.items) { if (eqIgnoreCase(h.name, name)) return h.value; }
        return null;
    }
}

pub struct CacheEntry {
    pub key: []u8,
    pub url: []u8,
    pub status_code: u16,
    pub body: []u8,
    pub policy: CachePolicy,
    pub expires_at_ms: i64 = 0,
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.key); alloc.free(_.url); alloc.free(_.body); _.policy.deinit(alloc);
    }
}

pub struct CacheableResponse {
    pub response: Response,
    pub from_cache: bool = false,
    pub revalidated: bool = false,
    pub cache_key: []u8,
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.response.deinit(); alloc.free(_.cache_key); }
}

pub type UpstreamFn = *const fn (req: RequestOptions, if_none_match: ([]const u8)?, if_modified_since: ([]const u8)?) UpstreamResponse;
pub type HookFn = *const fn (body: []const u8) bool;
pub struct HookEntry { pub name: []const u8, pub func: HookFn }

pub struct CacheableRequest {
    pub alloc: std.mem.Allocator,
    pub namespace: []const u8 = DEFAULT_NAMESPACE,
    pub entries: std.ArrayListUnmanaged(CacheEntry) = .empty,
    pub hooks: std.ArrayListUnmanaged(HookEntry) = .empty,
    pub simulate_cache_error: bool = false,

    pub static fn init(alloc: std.mem.Allocator): CacheableRequest { return CacheableRequest { alloc: alloc }; }
    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) _.entries.items[i].deinit(_.alloc);
        _.entries.deinit(_.alloc);
        _.hooks.deinit(_.alloc);
    }
    pub fn addHook(*_, name: []const u8, func: HookFn): !void {
        for (h of _.hooks.items) { if (std.mem.eql(u8, h.name, name)) return; }
        try _.hooks.append(_.alloc, HookEntry { name: name, func: func });
    }
    pub fn removeHook(*_, name: []const u8): bool {
        for (i of 0.._.hooks.items.len) {
            if (std.mem.eql(u8, _.hooks.items[i].name, name)) { * = _.hooks.orderedRemove(i as usize); return true; }
        }
        return false;
    }
    pub fn getHook(*_, name: []const u8): HookFn? {
        for (h of _.hooks.items) { if (std.mem.eql(u8, h.name, name)) return h.func; }
        return null;
    }

    pub fn buildCacheKey(*_, opts: RequestOptions): ![]u8 {
        const parsed = if (raw := opts.url) normalizeUrlObject(try parseWithWhatwg(raw)) else normalizeUrlObject(ParsedUrl {
            protocol: opts.protocol, hostname: opts.hostname, port: opts.port, pathname: opts.path,
        });
        const norm_url = try formatNormalizedUrl(_.alloc, parsed);
        defer _.alloc.free(norm_url);
        const is_write = eqIgnoreCase(opts.method, "POST") || eqIgnoreCase(opts.method, "PATCH") || eqIgnoreCase(opts.method, "PUT");
        if (is_write && !opts.body_is_stream) {
            if (body := opts.body) {
                let digest: [16]u8 = undefined;
                std.crypto.hash.Md5.hash(body, &digest, .{});
                const hex = std.fmt.bytesToHex(digest, .lower);
                return try std.fmt.allocPrint(_.alloc, "{s}:{s}:{s}:{s}", .{ _.namespace, opts.method, norm_url, hex });
            }
        }
        return try std.fmt.allocPrint(_.alloc, "{s}:{s}:{s}", .{ _.namespace, opts.method, norm_url });
    }

    fn findEntryIndex(*_, key: []const u8, now_ms: i64): usize? {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                const exp = _.entries.items[i].expires_at_ms;
                if (exp > 0 && now_ms >= exp) {
                    let removed = _.entries.orderedRemove(i as usize);
                    removed.deinit(_.alloc);
                    return null;
                }
                return i as usize;
            }
        }
        return null;
    }

    pub fn deleteKey(*_, key: []const u8): bool {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                let removed = _.entries.orderedRemove(i as usize);
                removed.deinit(_.alloc);
                return true;
            }
        }
        return false;
    }

    pub fn execute(*_, opts: RequestOptions, now_ms: i64, upstream: UpstreamFn): !CacheableResponse {
        const use_cache = opts.cache && !opts.body_is_stream;
        const key = try _.buildCacheKey(opts);
        errdefer _.alloc.free(key);

        if (use_cache && _.simulate_cache_error) {
            if (!opts.automatic_failover) return CacheableError.CacheError;
            const raw_res = upstream(opts, null, null);
            const resp = try Response.init(_.alloc, ResponseOptions { status_code: raw_res.status_code, headers: raw_res.headers, body: raw_res.body, url: raw_res.url });
            return CacheableResponse { response: resp, from_cache: false, revalidated: false, cache_key: key };
        }

        let if_none_match: ([]const u8)? = null;
        let if_modified_since: ([]const u8)? = null;
        let cached_idx: usize? = null;
        if (use_cache) {
            if (idx := _.findEntryIndex(key, now_ms)) {
                cached_idx = idx;
                const entry = &_.entries.items[idx];
                if (entry.policy.satisfiesWithoutRevalidation(now_ms) && !opts.force_refresh) {
                    const resp = try Response.init(_.alloc, ResponseOptions { status_code: entry.status_code, headers: entry.policy.headers.items, body: entry.body, url: entry.url });
                    return CacheableResponse { response: resp, from_cache: true, revalidated: false, cache_key: key };
                }
                if (entry.policy.etag.len > 0) if_none_match = entry.policy.etag;
                if (entry.policy.last_modified.len > 0) if_modified_since = entry.policy.last_modified;
            }
        }

        const up = upstream(opts, if_none_match, if_modified_since);
        if (up.status_code == 304) {
            if (idx := cached_idx) {
                let merged: std.ArrayListUnmanaged(HeaderInput) = .empty;
                defer merged.deinit(_.alloc);
                for (h of up.headers) try merged.append(_.alloc, h);
                for (pname of PRESERVE_HEADERS) {
                    let has_in_304 = false;
                    for (h of up.headers) { if (eqIgnoreCase(h.name, pname)) has_in_304 = true; }
                    if (!has_in_304) {
                        if (orig := _.entries.items[idx].policy.getHeader(pname)) {
                            try merged.append(_.alloc, HeaderInput { name: pname, value: orig });
                        }
                    }
                }
                const new_policy = try CachePolicy.init(_.alloc, opts.headers, _.entries.items[idx].status_code, merged.items, now_ms);
                _.entries.items[idx].policy.deinit(_.alloc);
                _.entries.items[idx].policy = new_policy;
                const resp = try Response.init(_.alloc, ResponseOptions { status_code: _.entries.items[idx].status_code, headers: merged.items, body: _.entries.items[idx].body, url: _.entries.items[idx].url });
                return CacheableResponse { response: resp, from_cache: true, revalidated: true, cache_key: key };
            }
        }

        let policy = try CachePolicy.init(_.alloc, opts.headers, up.status_code, up.headers, now_ms);
        if (use_cache && policy.storable()) {
            let allow_store = true;
            for (h of _.hooks.items) { if (!h.func(up.body)) allow_store = false; }
            if (allow_store) {
                * = _.deleteKey(key);
                let ttl_ms: u64 = if (opts.strict_ttl) policy.timeToLive(now_ms) else 0;
                if (opts.max_ttl_ms > 0) ttl_ms = if (ttl_ms > 0 && ttl_ms < opts.max_ttl_ms) ttl_ms else opts.max_ttl_ms;
                const exp_ms: i64 = if (ttl_ms > 0) now_ms + (ttl_ms as i64) else 0;
                try _.entries.append(_.alloc, CacheEntry {
                    key: try _.alloc.dupe(u8, key), url: try _.alloc.dupe(u8, up.url),
                    status_code: up.status_code, body: try _.alloc.dupe(u8, up.body),
                    policy: policy, expires_at_ms: exp_ms,
                });
            } else { policy.deinit(_.alloc); }
        } else {
            if (use_cache && cached_idx != null) * = _.deleteKey(key);
            policy.deinit(_.alloc);
        }

        const resp = try Response.init(_.alloc, ResponseOptions { status_code: up.status_code, headers: up.headers, body: up.body, url: up.url });
        return CacheableResponse { response: resp, from_cache: false, revalidated: false, cache_key: key };
    }
}
