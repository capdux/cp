// Source: npm/cacheable-lookup@7.0.0 (https://github.com/szmarczak/cacheable-lookup, MIT) | Upstream LOC: 452 -> CP LOC: 458 (101.3%)
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

pub const V4MAPPED: u32 = 0x0008;
pub const ALL: u32 = 0x0010;
pub const ADDRCONFIG: u32 = 0x0020;

pub const LookupError = error {
    NotFound,
    AlreadyInstalled,
    NotOwned,
    InvalidAgent,
    CacheFailed,
    OutOfMemory,
};

pub enum LookupSource {
    cache,
    query,
    fallback,
}

pub struct RawDnsRecord {
    pub address: []const u8,
    pub ttl: u64 = 60,
    pub family: u8 = 4,
}

pub struct DnsEntry {
    pub address: []u8,
    pub family: u8 = 4,
    pub ttl: u64 = 0,
    pub expires: i64 = 0,
    pub source: LookupSource = LookupSource.query,

    pub fn clone(alloc: std.mem.Allocator, src: LookupSource): !DnsEntry {
        return DnsEntry {
            address: try unsafe { alloc.dupe(u8, _.address) },
            family: _.family,
            ttl: _.ttl,
            expires: _.expires,
            source: src,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.address); }
    }
}

pub struct IfaceInfo {
    pub has4: bool = true,
    pub has6: bool = true,
}

pub struct LookupOptions {
    pub family: u8 = 0,
    pub hints: u32 = 0,
    pub all: bool = false,
}

pub struct LookupStats {
    pub cache: usize = 0,
    pub query: usize = 0,
}

pub struct CacheableLookupOptions {
    pub max_ttl_sec: u64 = 86400 * 365,
    pub fallback_duration_sec: u64 = 3600,
    pub error_ttl_ms: u64 = 150,
    pub iface: IfaceInfo = IfaceInfo {},
}

pub type ResolveFn = *const fn (hostname: []const u8) []const RawDnsRecord;

pub struct ResolverBackend {
    pub resolve4: ResolveFn? = null,
    pub resolve6: ResolveFn? = null,
    pub dns_lookup: ResolveFn? = null,
    pub servers: std.ArrayListUnmanaged([]u8) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.servers.items) unsafe { alloc.free(s); }
        _.servers.deinit(alloc);
    }

    pub fn setServers(*_, alloc: std.mem.Allocator, list: []const []const u8): !void {
        for (s of _.servers.items) unsafe { alloc.free(s); }
        _.servers.clearRetainingCapacity();
        for (srv of list) {
            try _.servers.append(alloc, try unsafe { alloc.dupe(u8, srv) });
        }
    }

    pub fn getServers(*_): []const []u8 {
        return _.servers.items;
    }
}

pub struct CachedHost {
    pub hostname: []u8,
    pub entries: std.ArrayListUnmanaged(DnsEntry) = .empty,
    pub expires_ms: i64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.hostname); }
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
    }
}

pub struct HttpAgentStub {
    pub has_create_connection: bool = true,
    pub installed_instance_id: u64 = 0,
    pub lookup_hooked: bool = false,
}

pub fn map4to6(alloc: std.mem.Allocator, entries: *std.ArrayListUnmanaged(DnsEntry)): !void {
    for (i of 0..entries.items.len) {
        if (entries.items[i].family == 6) continue;
        const mapped = try std.fmt.allocPrint(alloc, "::ffff:{s}", .{ entries.items[i].address });
        unsafe { alloc.free(entries.items[i].address); }
        entries.items[i].address = mapped;
        entries.items[i].family = 6;
    }
}

pub fn freeEntries(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(DnsEntry)) {
    for (i of 0..list.items.len) {
        list.items[i].deinit(alloc);
    }
    list.deinit(alloc);
}

pub struct CacheableLookup {
    pub alloc: std.mem.Allocator,
    pub instance_id: u64 = 1,
    pub max_ttl_sec: u64,
    pub fallback_duration_sec: u64,
    pub error_ttl_ms: u64,
    pub iface: IfaceInfo,
    pub stats: LookupStats = LookupStats {},
    pub resolver: ResolverBackend = ResolverBackend {},
    pub cache: std.ArrayListUnmanaged(CachedHost) = .empty,
    pub hostnames_to_fallback: std.ArrayListUnmanaged([]u8) = .empty,
    pub next_removal_time_ms: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, opts: CacheableLookupOptions, resolver: ResolverBackend): CacheableLookup {
        return CacheableLookup {
            alloc: alloc,
            max_ttl_sec: opts.max_ttl_sec,
            fallback_duration_sec: opts.fallback_duration_sec,
            error_ttl_ms: opts.error_ttl_ms,
            iface: opts.iface,
            resolver: resolver,
        };
    }

    pub fn deinit(*_) {
        _.clearAll();
        _.cache.deinit(_.alloc);
        for (h of _.hostnames_to_fallback.items) unsafe { _.alloc.free(h); }
        _.hostnames_to_fallback.deinit(_.alloc);
        _.resolver.deinit(_.alloc);
    }

    pub fn setServers(*_, list: []const []const u8): !void {
        _.clearAll();
        try _.resolver.setServers(_.alloc, list);
    }

    pub fn getServers(*_): []const []u8 {
        return _.resolver.getServers();
    }

    fn isFallbackHost(*_, hostname: []const u8): bool {
        for (h of _.hostnames_to_fallback.items) {
            if (eqIgnoreCase(h, hostname)) return true;
        }
        return false;
    }

    fn addFallbackHost(*_, hostname: []const u8): !void {
        if (_.isFallbackHost(hostname)) return;
        try _.hostnames_to_fallback.append(_.alloc, try unsafe { _.alloc.dupe(u8, hostname) });
    }

    pub fn resetFallbacks(*_) {
        for (h of _.hostnames_to_fallback.items) unsafe { _.alloc.free(h); }
        _.hostnames_to_fallback.clearRetainingCapacity();
    }

    fn findCachedIndex(*_, hostname: []const u8, now_ms: i64): usize? {
        for (i of 0.._.cache.items.len) {
            if (eqIgnoreCase(_.cache.items[i].hostname, hostname)) {
                if (_.cache.items[i].expires_ms > 0 && now_ms >= _.cache.items[i].expires_ms) {
                    let removed = _.cache.orderedRemove(i as usize);
                    removed.deinit(_.alloc);
                    return null;
                }
                return i as usize;
            }
        }
        return null;
    }

    pub fn purgeExpired(*_, now_ms: i64): usize {
        let removed_count: usize = 0;
        let next_expiry: i64 = 0;
        let i: usize = 0;
        while (i < _.cache.items.len) {
            const exp = _.cache.items[i].expires_ms;
            if (exp > 0 && now_ms >= exp) {
                let item = _.cache.orderedRemove(i);
                item.deinit(_.alloc);
                removed_count += 1;
            } else {
                if (exp > 0 && (next_expiry == 0 || exp < next_expiry)) {
                    next_expiry = exp;
                }
                i += 1;
            }
        }
        _.next_removal_time_ms = next_expiry;
        return removed_count;
    }

    fn storeCache(*_, hostname: []const u8, entries: []const DnsEntry, ttl_ms: u64, now_ms: i64): !void {
        if (_.max_ttl_sec == 0 || ttl_ms == 0) return;
        const max_ms = _.max_ttl_sec * 1000;
        const eff_ms = if (ttl_ms < max_ms) ttl_ms else max_ms;
        const expires_ms = now_ms + (eff_ms as i64);

        _.clearHost(hostname);
        let stored_entries: std.ArrayListUnmanaged(DnsEntry) = .empty;
        errdefer freeEntries(_.alloc, &stored_entries);
        for (e of entries) {
            try stored_entries.append(_.alloc, try e.clone(_.alloc, LookupSource.cache));
        }

        const hcopy = try unsafe { _.alloc.dupe(u8, hostname) };
        errdefer { unsafe { _.alloc.free(hcopy); } }
        try _.cache.append(_.alloc, CachedHost {
            hostname: hcopy,
            entries: stored_entries,
            expires_ms: expires_ms,
        });
        if (_.next_removal_time_ms == 0 || expires_ms < _.next_removal_time_ms) {
            _.next_removal_time_ms = expires_ms;
        }
    }

    fn resolveFromBackend(*_, hostname: []const u8, now_ms: i64, out_ttl_sec: *u64): !std.ArrayListUnmanaged(DnsEntry) {
        let list: std.ArrayListUnmanaged(DnsEntry) = .empty;
        errdefer freeEntries(_.alloc, &list);

        let a_ttl: u64 = 0;
        let a_count: usize = 0;
        if (r4 := _.resolver.resolve4) {
            const recs = r4(hostname);
            for (rec of recs) {
                if (rec.ttl > a_ttl) a_ttl = rec.ttl;
                try list.append(_.alloc, DnsEntry {
                    address: try unsafe { _.alloc.dupe(u8, rec.address) },
                    family: 4,
                    ttl: rec.ttl,
                    expires: now_ms + ((rec.ttl * 1000) as i64),
                    source: LookupSource.query,
                });
                a_count += 1;
            }
        }

        let aaaa_ttl: u64 = 0;
        let aaaa_count: usize = 0;
        if (r6 := _.resolver.resolve6) {
            const recs = r6(hostname);
            for (rec of recs) {
                if (rec.ttl > aaaa_ttl) aaaa_ttl = rec.ttl;
                try list.append(_.alloc, DnsEntry {
                    address: try unsafe { _.alloc.dupe(u8, rec.address) },
                    family: 6,
                    ttl: rec.ttl,
                    expires: now_ms + ((rec.ttl * 1000) as i64),
                    source: LookupSource.query,
                });
                aaaa_count += 1;
            }
        }

        if (a_count > 0) {
            if (aaaa_count > 0) {
                out_ttl_sec.* = if (a_ttl < aaaa_ttl) a_ttl else aaaa_ttl;
            } else {
                out_ttl_sec.* = a_ttl;
            }
        } else {
            out_ttl_sec.* = aaaa_ttl;
        }
        return list;
    }

    fn lookupFallback(*_, hostname: []const u8): !std.ArrayListUnmanaged(DnsEntry) {
        let list: std.ArrayListUnmanaged(DnsEntry) = .empty;
        errdefer freeEntries(_.alloc, &list);
        if (fb := _.resolver.dns_lookup) {
            const recs = fb(hostname);
            for (rec of recs) {
                try list.append(_.alloc, DnsEntry {
                    address: try unsafe { _.alloc.dupe(u8, rec.address) },
                    family: rec.family,
                    ttl: 0,
                    expires: 0,
                    source: LookupSource.fallback,
                });
            }
        }
        return list;
    }

    pub fn queryAndCache(*_, hostname: []const u8, now_ms: i64): !std.ArrayListUnmanaged(DnsEntry) {
        if (_.isFallbackHost(hostname)) {
            return try _.lookupFallback(hostname);
        }

        let ttl_sec: u64 = 0;
        let entries = try _.resolveFromBackend(hostname, now_ms, &ttl_sec);
        errdefer freeEntries(_.alloc, &entries);

        if (entries.items.len == 0 && _.resolver.dns_lookup != null) {
            freeEntries(_.alloc, &entries);
            entries = try _.lookupFallback(hostname);
            if (entries.items.len > 0 && _.fallback_duration_sec > 0) {
                try _.addFallbackHost(hostname);
            }
            return entries;
        }

        const ttl_ms: u64 = if (entries.items.len == 0) _.error_ttl_ms else (ttl_sec * 1000);
        try _.storeCache(hostname, entries.items, ttl_ms, now_ms);
        return entries;
    }

    pub fn query(*_, hostname: []const u8, now_ms: i64): !std.ArrayListUnmanaged(DnsEntry) {
        if (idx := _.findCachedIndex(hostname, now_ms)) {
            _.stats.cache += 1;
            let copy: std.ArrayListUnmanaged(DnsEntry) = .empty;
            errdefer freeEntries(_.alloc, &copy);
            for (e of _.cache.items[idx].entries.items) {
                try copy.append(_.alloc, try e.clone(_.alloc, LookupSource.cache));
            }
            return copy;
        }
        _.stats.query += 1;
        return try _.queryAndCache(hostname, now_ms);
    }

    pub fn lookupAll(*_, hostname: []const u8, opts: LookupOptions, now_ms: i64): !std.ArrayListUnmanaged(DnsEntry) {
        let raw = try _.query(hostname, now_ms);
        defer freeEntries(_.alloc, &raw);

        let filtered: std.ArrayListUnmanaged(DnsEntry) = .empty;
        errdefer freeEntries(_.alloc, &filtered);

        if (opts.family == 6) {
            let has6 = false;
            for (e of raw.items) {
                if (e.family == 6) has6 = true;
            }
            if ((opts.hints & V4MAPPED) != 0 && ((opts.hints & ALL) != 0 || !has6)) {
                try map4to6(_.alloc, &raw);
                for (e of raw.items) {
                    try filtered.append(_.alloc, try e.clone(_.alloc, e.source));
                }
            } else {
                for (e of raw.items) {
                    if (e.family == 6) try filtered.append(_.alloc, try e.clone(_.alloc, e.source));
                }
            }
        } else if (opts.family == 4) {
            for (e of raw.items) {
                if (e.family == 4) try filtered.append(_.alloc, try e.clone(_.alloc, e.source));
            }
        } else {
            for (e of raw.items) {
                try filtered.append(_.alloc, try e.clone(_.alloc, e.source));
            }
        }

        if ((opts.hints & ADDRCONFIG) != 0) {
            let i: usize = 0;
            while (i < filtered.items.len) {
                const fam = filtered.items[i].family;
                const ok = if (fam == 6) _.iface.has6 else _.iface.has4;
                if (!ok) {
                    let rem = filtered.orderedRemove(i);
                    rem.deinit(_.alloc);
                } else {
                    i += 1;
                }
            }
        }

        if (filtered.items.len == 0) {
            return LookupError.NotFound;
        }
        return filtered;
    }

    pub fn lookupOne(*_, hostname: []const u8, opts: LookupOptions, now_ms: i64): !DnsEntry {
        let all_res = try _.lookupAll(hostname, opts, now_ms);
        defer freeEntries(_.alloc, &all_res);
        return try all_res.items[0].clone(_.alloc, all_res.items[0].source);
    }

    pub fn install(*_, agent: *HttpAgentStub): !void {
        if (!agent.has_create_connection) return LookupError.InvalidAgent;
        if (agent.installed_instance_id != 0) return LookupError.AlreadyInstalled;
        agent.installed_instance_id = _.instance_id;
        agent.lookup_hooked = true;
    }

    pub fn uninstall(*_, agent: *HttpAgentStub): !void {
        if (!agent.has_create_connection) return LookupError.InvalidAgent;
        if (agent.installed_instance_id == 0) return;
        if (agent.installed_instance_id != _.instance_id) return LookupError.NotOwned;
        agent.installed_instance_id = 0;
        agent.lookup_hooked = false;
    }

    pub fn updateInterfaceInfo(*_, new_iface: IfaceInfo) {
        const prev = _.iface;
        _.iface = new_iface;
        if ((prev.has4 && !new_iface.has4) || (prev.has6 && !new_iface.has6)) {
            _.clearAll();
        }
    }

    pub fn clearHost(*_, hostname: []const u8) {
        for (i of 0.._.cache.items.len) {
            if (eqIgnoreCase(_.cache.items[i].hostname, hostname)) {
                let item = _.cache.orderedRemove(i as usize);
                item.deinit(_.alloc);
                return;
            }
        }
    }

    pub fn clearAll(*_) {
        for (i of 0.._.cache.items.len) {
            _.cache.items[i].deinit(_.alloc);
        }
        _.cache.clearRetainingCapacity();
    }
}
