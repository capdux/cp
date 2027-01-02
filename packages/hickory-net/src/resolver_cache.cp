// Positive & RFC 2308 negative DNS response cache with TTL decrement and serve-stale support.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { ResponseCode } from "./error.cp";
import { DnsMessage, RecordType } from "./wire_dns.cp";

pub struct DnsCacheEntry {
    qname: []u8 = [],
    qtype: RecordType = .A,
    response: DnsMessage,
    inserted_at_secs: u32 = 0,
    ttl_secs: u32 = 300,
    is_negative: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.qname.len > 0) unsafe { alloc.free(_.qname); }
        _.response.deinit(alloc);
    }

    pub fn remainingTtl(now_secs: u32): u32 {
        if (now_secs < _.inserted_at_secs) return _.ttl_secs;
        const elapsed = now_secs - _.inserted_at_secs;
        if (elapsed >= _.ttl_secs) return 0;
        return _.ttl_secs - elapsed;
    }

    pub fn isExpired(now_secs: u32): bool {
        return _.remainingTtl(now_secs) == 0;
    }

    pub fn isWithinStaleWindow(now_secs: u32, max_stale_secs: u32): bool {
        if (now_secs < _.inserted_at_secs) return true;
        const elapsed = now_secs - _.inserted_at_secs;
        return elapsed <= _.ttl_secs +| max_stale_secs;
    }
}

/// Bounded DNS resolver cache supporting positive answers, negative NXDOMAIN/NODATA
/// caching (RFC 2308), live TTL adjustment, and RFC 8767 serve-stale fallback.
pub struct DnsResolverCache {
    entries: ManagedVec<DnsCacheEntry> = ManagedVec<DnsCacheEntry>.init(std.heap.page_allocator),
    max_entries: usize = 1024,
    min_positive_ttl: u32 = 0,
    max_positive_ttl: u32 = 86400,
    max_negative_ttl: u32 = 3600,
    serve_stale_secs: u32 = 0,
    hits: u64 = 0,
    stale_hits: u64 = 0,
    misses: u64 = 0,

    pub static fn init(max_entries: usize): DnsResolverCache {
        return DnsResolverCache{ max_entries: if (max_entries == 0) 64 else max_entries };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit();
    }

    pub fn withServeStaleSecs(*_, secs: u32): *DnsResolverCache { _.serve_stale_secs = secs; return _; }

    pub fn insert(*_, alloc: std.mem.Allocator, qname: []const u8, qtype: RecordType, resp: *const DnsMessage, raw_ttl: u32, now_secs: u32): !void {
        const is_neg = resp.header.response_code == .NXDomain || resp.answers.items.len == 0;
        let ttl = raw_ttl;
        if (is_neg) {
            if (ttl > _.max_negative_ttl) ttl = _.max_negative_ttl;
        } else {
            if (ttl < _.min_positive_ttl) ttl = _.min_positive_ttl;
            if (ttl > _.max_positive_ttl) ttl = _.max_positive_ttl;
        }

        for (*e of _.entries.items) {
            if (e.qtype == qtype && eqIgnoreCase(e.qname, qname)) {
                e.response.deinit(alloc);
                e.response = resp.clone(alloc)?;
                e.inserted_at_secs = now_secs;
                e.ttl_secs = ttl;
                e.is_negative = is_neg;
                return;
            }
        }

        if (_.entries.items.len >= _.max_entries) {
            _.entries.items[0].deinit(alloc);
            * = _.entries.orderedRemove(0);
        }
        const qn = unsafe { alloc.dupe(u8, qname) }?;
        errdefer { unsafe { alloc.free(qn); } }
        if (_.entries.capacity() == 0) {
            _.entries.alloc = alloc;
        }
        _.entries.push(DnsCacheEntry{
            qname: qn,
            qtype: qtype,
            response: resp.clone(alloc)?,
            inserted_at_secs: now_secs,
            ttl_secs: ttl,
            is_negative: is_neg,
        })?;
    }

    /// Look up a fresh cached response (adjusting record TTLs to remaining lifetime).
    pub fn lookup(*_, alloc: std.mem.Allocator, qname: []const u8, qtype: RecordType, now_secs: u32): DnsMessage?! {
        for (e of _.entries.items) {
            if (e.qtype == qtype && eqIgnoreCase(e.qname, qname)) {
                const rem = e.remainingTtl(now_secs);
                if (rem > 0) {
                    _.hits += 1;
                    let out = e.response.clone(alloc)?;
                    for (*ans of out.answers.items) ans.ttl = rem;
                    return out;
                }
                if (_.serve_stale_secs > 0 && e.isWithinStaleWindow(now_secs, _.serve_stale_secs)) {
                    _.stale_hits += 1;
                    let out = e.response.clone(alloc)?;
                    for (*ans of out.answers.items) ans.ttl = 30; // RFC 8767 stale TTL
                    return out;
                }
            }
        }
        _.misses += 1;
        return null;
    }

    pub fn evictExpired(*_, alloc: std.mem.Allocator, now_secs: u32): usize {
        let write_idx: usize = 0;
        let evicted: usize = 0;
        for (i of 0.._.entries.items.len) {
            if (!_.entries.items[i].isWithinStaleWindow(now_secs, _.serve_stale_secs)) {
                _.entries.items[i].deinit(alloc);
                evicted += 1;
            } else {
                if (write_idx != i) {
                    _.entries.items[write_idx] = _.entries.items[i];
                }
                write_idx += 1;
            }
        }
        _.entries.truncate(write_idx);
        return evicted;
    }

    pub fn len(): usize { return _.entries.items.len; }
}
