// packages/soup3/src/hsts_cache_logger.cp — HSTSPolicy, HSTSEnforcer, HTTP Cache & Logger

const std = @import("std");
import { CacheType, LoggerLogLevel, SoupErr } from "./enums_flags.cp";
import { Uri, appendSlice } from "./uri_functions.cp";

pub struct HSTSPolicy {
    pub domain: []const u8;
    pub max_age: u64;
    pub expires_unix: i64;
    pub include_subdomains: bool;
    pub is_session: bool;

    pub static fn init(domain: []const u8, max_age: u64, include_subdomains: bool, now_unix: i64): HSTSPolicy {
        return HSTSPolicy {
            domain: domain,
            max_age: max_age,
            expires_unix: now_unix + @as(i64, @intCast(max_age)),
            include_subdomains: include_subdomains,
            is_session: false,
        };
    }

    pub static fn initSessionPolicy(domain: []const u8, include_subdomains: bool): HSTSPolicy {
        return HSTSPolicy {
            domain: domain,
            max_age: 0,
            expires_unix: 0,
            include_subdomains: include_subdomains,
            is_session: true,
        };
    }

    pub static fn parseHeader(domain: []const u8, sts_header: []const u8, now_unix: i64): !HSTSPolicy {
        let max_age: (u64)? = null;
        let inc_sub = false;
        let pos: usize = 0;
        while (pos < sts_header.len) {
            const semi = std.mem.indexOfScalarPos(u8, sts_header, pos, ';') orelse sts_header.len;
            const part = std.mem.trim(u8, sts_header[pos..semi], " \t");
            if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                const k = std.mem.trim(u8, part[0..eq], " \t");
                const v = std.mem.trim(u8, part[(eq + 1)..], " \t\"");
                if (std.ascii.eqlIgnoreCase(k, "max-age")) {
                    max_age = std.fmt.parseInt(u64, v, 10) catch return SoupErr.InvalidHeader;
                }
            } else if (std.ascii.eqlIgnoreCase(part, "includeSubDomains")) {
                inc_sub = true;
            }
            if (semi >= sts_header.len) { break; }
            pos = semi + 1;
        }
        const ma = max_age orelse return SoupErr.InvalidHeader;
        return HSTSPolicy.init(domain, ma, inc_sub, now_unix);
    }

    pub fn isExpired(now_unix: i64): bool {
        if (_.is_session) { return false; }
        return _.max_age == 0 || _.expires_unix <= now_unix;
    }

    pub fn matchesHost(host: []const u8): bool {
        if (std.ascii.eqlIgnoreCase(host, _.domain)) { return true; }
        if (!_.include_subdomains) { return false; }
        if (host.len > _.domain.len) {
            const diff = host.len - _.domain.len;
            return host[diff - 1] == '.' && std.ascii.eqlIgnoreCase(host[diff..], _.domain);
        }
        return false;
    }

    pub fn equal(other: HSTSPolicy): bool {
        return std.ascii.eqlIgnoreCase(_.domain, other.domain)
            && _.max_age == other.max_age
            && _.include_subdomains == other.include_subdomains
            && _.is_session == other.is_session;
    }
}

pub const MAX_HSTS_POLICIES: usize = 64;

pub struct HSTSEnforcer {
    pub policies: [MAX_HSTS_POLICIES]HSTSPolicy;
    pub len: usize;
    pub persistent: bool;

    pub static fn init(): HSTSEnforcer {
        let e = HSTSEnforcer { policies: undefined, len: 0, persistent: false };
        let i: usize = 0;
        while (i < MAX_HSTS_POLICIES) {
            e.policies[i] = HSTSPolicy.initSessionPolicy("", false);
            i = i + 1;
        }
        return e;
    }

    pub static fn initDb(): HSTSEnforcer {
        let e = HSTSEnforcer.init();
        e.persistent = true;
        return e;
    }

    pub fn isPersistent(): bool { return _.persistent; }
    pub fn count(): usize { return _.len; }

    pub fn setPolicy(*_, policy: HSTSPolicy): !void {
        let i: usize = 0;
        while (i < _.len) {
            if (std.ascii.eqlIgnoreCase(_.policies[i].domain, policy.domain)) {
                _.policies[i] = policy;
                return;
            }
            i = i + 1;
        }
        if (_.len >= MAX_HSTS_POLICIES) { return SoupErr.CapacityExceeded; }
        _.policies[_.len] = policy;
        _.len = _.len + 1;
    }

    pub fn hasValidPolicy(host: []const u8, now_unix: i64): bool {
        let i: usize = 0;
        while (i < _.len) {
            const p = _.policies[i];
            if (!p.isExpired(now_unix) && p.matchesHost(host)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    pub fn upgradeUri(uri: Uri, now_unix: i64): Uri {
        if (std.ascii.eqlIgnoreCase(uri.scheme, "http") && _.hasValidPolicy(uri.host, now_unix)) {
            return uri.withScheme("https");
        }
        return uri;
    }
}

// HTTP Response Cache (cache.rs)
pub const MAX_CACHE_ENTRIES: usize = 64;

pub struct CacheEntry {
    pub uri_key: []const u8;
    pub status_code: u32;
    pub etag: []const u8;
    pub content_type: []const u8;
    pub body: []const u8;
    pub expires_unix: i64;
    pub last_used: u64;
    pub active: bool;
}

pub struct Cache {
    pub cache_type: CacheType;
    pub max_size: u64;
    pub current_size: u64;
    pub clock: u64;
    pub entries: [MAX_CACHE_ENTRIES]CacheEntry;

    pub static fn init(cache_type: CacheType, max_size: u64): Cache {
        let c = Cache {
            cache_type: cache_type,
            max_size: max_size,
            current_size: 0,
            clock: 0,
            entries: undefined,
        };
        let i: usize = 0;
        while (i < MAX_CACHE_ENTRIES) {
            c.entries[i] = CacheEntry {
                uri_key: "",
                status_code: 0,
                etag: "",
                content_type: "",
                body: "",
                expires_unix: 0,
                last_used: 0,
                active: false,
            };
            i = i + 1;
        }
        return c;
    }

    pub fn getMaxSize(): u64 { return _.max_size; }
    pub fn setMaxSize(*_, sz: u64) { _.max_size = sz; }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < MAX_CACHE_ENTRIES) {
            _.entries[i].active = false;
            i = i + 1;
        }
        _.current_size = 0;
    }

    pub fn store(
        *_,
        uri_key: []const u8,
        status_code: u32,
        etag: []const u8,
        content_type: []const u8,
        body: []const u8,
        expires_unix: i64,
    ): bool {
        const entry_sz: u64 = @intCast(body.len);
        if (entry_sz > _.max_size) { return false; }
        _.clock = _.clock + 1;

        // Replace existing key if present
        let i: usize = 0;
        let free_slot: (usize)? = null;
        while (i < MAX_CACHE_ENTRIES) {
            if (_.entries[i].active) {
                if (std.mem.eql(u8, _.entries[i].uri_key, uri_key)) {
                    _.current_size = _.current_size - @as(u64, @intCast(_.entries[i].body.len)) + entry_sz;
                    _.entries[i] = CacheEntry {
                        uri_key: uri_key,
                        status_code: status_code,
                        etag: etag,
                        content_type: content_type,
                        body: body,
                        expires_unix: expires_unix,
                        last_used: _.clock,
                        active: true,
                    };
                    return true;
                }
            } else if (free_slot == null) {
                free_slot = i;
            }
            i = i + 1;
        }

        // Evict LRU if needed
        while (_.current_size + entry_sz > _.max_size || free_slot == null) {
            let lru_idx: (usize)? = null;
            let lru_time: u64 = 0xFFFFFFFFFFFFFFFF;
            let j: usize = 0;
            while (j < MAX_CACHE_ENTRIES) {
                if (_.entries[j].active && _.entries[j].last_used < lru_time) {
                    lru_time = _.entries[j].last_used;
                    lru_idx = j;
                }
                j = j + 1;
            }
            if (ev := lru_idx) {
                _.current_size = _.current_size - @as(u64, @intCast(_.entries[ev].body.len));
                _.entries[ev].active = false;
                if (free_slot == null) { free_slot = ev; }
            } else {
                break;
            }
        }

        if (slot := free_slot) {
            _.entries[slot] = CacheEntry {
                uri_key: uri_key,
                status_code: status_code,
                etag: etag,
                content_type: content_type,
                body: body,
                expires_unix: expires_unix,
                last_used: _.clock,
                active: true,
            };
            _.current_size = _.current_size + entry_sz;
            return true;
        }
        return false;
    }

    pub fn lookup(*_, uri_key: []const u8, now_unix: i64): (CacheEntry)? {
        let i: usize = 0;
        while (i < MAX_CACHE_ENTRIES) {
            if (_.entries[i].active && std.mem.eql(u8, _.entries[i].uri_key, uri_key)) {
                if (_.entries[i].expires_unix > now_unix) {
                    _.clock = _.clock + 1;
                    _.entries[i].last_used = _.clock;
                    return _.entries[i];
                }
            }
            i = i + 1;
        }
        return null;
    }
}

// HTTP Traffic Logger (logger.rs)
pub const MAX_LOG_RECORDS: usize = 64;

pub struct LogRecord {
    pub direction: u8; // '>' request, '<' response, '-' informational
    pub summary: []const u8;
    pub body_bytes: usize;
}

pub struct Logger {
    pub level: LoggerLogLevel;
    pub max_body_size: i32;
    pub records: [MAX_LOG_RECORDS]LogRecord;
    pub count: usize;

    pub static fn init(level: LoggerLogLevel, max_body_size: i32): Logger {
        let l = Logger {
            level: level,
            max_body_size: max_body_size,
            records: undefined,
            count: 0,
        };
        let i: usize = 0;
        while (i < MAX_LOG_RECORDS) {
            l.records[i] = LogRecord { direction: '-', summary: "", body_bytes: 0 };
            i = i + 1;
        }
        return l;
    }

    pub fn setMaxBodySize(*_, sz: i32) { _.max_body_size = sz; }
    pub fn getMaxBodySize(): i32 { return _.max_body_size; }
    pub fn setLogLevel(*_, lvl: LoggerLogLevel) { _.level = lvl; }

    pub fn record(*_, direction: u8, summary: []const u8, body_bytes: usize) {
        if (_.level == LoggerLogLevel.None) { return; }
        const idx = _.count % MAX_LOG_RECORDS;
        _.records[idx] = LogRecord {
            direction: direction,
            summary: summary,
            body_bytes: body_bytes,
        };
        _.count = _.count + 1;
    }

    pub fn totalLogged(): usize { return _.count; }
}
