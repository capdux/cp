// Caching DNS stub client, CNAME chasing, dual-stack IP strategy engine, and DNS-SD helpers
// Mirrors trust-dns-resolver::caching_client, lookup_ip, and dns_sd.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { bytesEq } from "cap:bin";
import {
    Name,
    LowerName,
    DNSClass,
    RecordType,
    RData,
    Record,
    Query,
    ResponseCode,
    DnsResponse,
    DnsRequestOptions,
    A,
    AAAA,
    CNAME,
    TXT,
    SRV,
} from "trust-dns-proto";
import {
    ResolveErr,
    ResolveError,
    ResolveErrorKind,
} from "./error.cp";
import {
    LookupIpStrategy,
    ResolverConfig,
    ResolverOpts,
} from "./config.cp";
import {
    IpAddress,
    Lookup,
    LookupIp,
    MAX_TTL,
} from "./lookup.cp";
import {
    TtlConfig,
    LruLookupResult,
    LruCacheStats,
    DnsLru,
} from "./dns_lru.cp";
import {
    ExchangeOutcome,
    MockUpstreamTable,
    NameServerPool,
} from "./name_server.cp";

// ============================================================================
// Constants
// ============================================================================

/// Default maximum number of CNAME hops followed during a single lookup.
pub const DEFAULT_MAX_CNAME_DEPTH: usize = 16;

/// Maximum number of visited names tracked for CNAME cycle detection.
pub const MAX_CNAME_VISITED: usize = 32;

/// Maximum key/value length for DNS-SD TXT attribute parsing (RFC 6763 Section 6).
pub const MAX_DNS_SD_KEY_LEN: usize = 64;
pub const MAX_DNS_SD_VAL_LEN: usize = 255;

// ============================================================================
// LookupOutcome & LookupIpOutcome
// ============================================================================

/// Rich outcome of a caching lookup carrying either a `Lookup` or a detailed `ResolveError`.
pub struct LookupOutcome {
    lookup: Lookup? = null;
    err: ResolveError? = null;

    pub static fn ok(lookup: Lookup): LookupOutcome {
        return LookupOutcome {
            lookup: lookup,
            err: null,
        };
    }

    pub static fn failure(err: ResolveError): LookupOutcome {
        return LookupOutcome {
            lookup: null,
            err: err,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.lookup != null) {
            _.lookup.?.deinit(alloc);
            _.lookup = null;
        }
        if (_.err != null) {
            _.err.?.deinit(alloc);
            _.err = null;
        }
    }

    pub fn isOk(): bool {
        return _.lookup != null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }

    pub fn takeLookup(*_): Lookup? {
        const l = _.lookup;
        _.lookup = null;
        return l;
    }

    pub fn takeError(*_): ResolveError? {
        const e = _.err;
        _.err = null;
        return e;
    }

    pub fn lookupRef(*_): (*const Lookup)? {
        if (_.lookup != null) {
            return &_.lookup.?;
        }
        return null;
    }

    pub fn errorRef(*_): (*const ResolveError)? {
        if (_.err != null) {
            return &_.err.?;
        }
        return null;
    }
}

/// Rich outcome of a dual-stack IP lookup carrying either a `LookupIp` or a `ResolveError`.
pub struct LookupIpOutcome {
    lookup_ip: LookupIp? = null;
    err: ResolveError? = null;

    pub static fn ok(lookup_ip: LookupIp): LookupIpOutcome {
        return LookupIpOutcome {
            lookup_ip: lookup_ip,
            err: null,
        };
    }

    pub static fn failure(err: ResolveError): LookupIpOutcome {
        return LookupIpOutcome {
            lookup_ip: null,
            err: err,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.lookup_ip != null) {
            _.lookup_ip.?.deinit(alloc);
            _.lookup_ip = null;
        }
        if (_.err != null) {
            _.err.?.deinit(alloc);
            _.err = null;
        }
    }

    pub fn isOk(): bool {
        return _.lookup_ip != null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }

    pub fn takeLookupIp(*_): LookupIp? {
        const l = _.lookup_ip;
        _.lookup_ip = null;
        return l;
    }

    pub fn takeError(*_): ResolveError? {
        const e = _.err;
        _.err = null;
        return e;
    }

    pub fn errorRef(*_): (*const ResolveError)? {
        if (_.err != null) {
            return &_.err.?;
        }
        return null;
    }
}

// ============================================================================
// DNS-SD Helpers (RFC 6763 — mirrors src/dns_sd.rs)
// ============================================================================

/// A single key/value attribute parsed from an RFC 6763 DNS-SD TXT record string.
@[Copy, Clone, Debug]
pub struct DnsSdTxtEntry {
    key_buf: [MAX_DNS_SD_KEY_LEN]u8 = [0; MAX_DNS_SD_KEY_LEN];
    key_len: usize = 0;
    val_buf: [MAX_DNS_SD_VAL_LEN]u8 = [0; MAX_DNS_SD_VAL_LEN];
    val_len: usize = 0;
    has_value: bool = false;

    pub static fn parse(raw: []const u8): DnsSdTxtEntry? {
        if (raw.len == 0) {
            return null;
        }
        let eq_pos: usize? = null;
        let i: usize = 0;
        while (i < raw.len) {
            if (raw[i] == '=') {
                eq_pos = i;
                break;
            }
            i += 1;
        }
        let entry = DnsSdTxtEntry {};
        if (pos := eq_pos) {
            if (pos == 0) {
                return null;
            }
            const klen = if (pos > MAX_DNS_SD_KEY_LEN) MAX_DNS_SD_KEY_LEN else pos;
            let j: usize = 0;
            while (j < klen) {
                entry.key_buf[j] = raw[j];
                j += 1;
            }
            entry.key_len = klen;
            const vstart = pos + 1;
            const vrem = raw.len - vstart;
            const vlen = if (vrem > MAX_DNS_SD_VAL_LEN) MAX_DNS_SD_VAL_LEN else vrem;
            j = 0;
            while (j < vlen) {
                entry.val_buf[j] = raw[vstart + j];
                j += 1;
            }
            entry.val_len = vlen;
            entry.has_value = true;
            return entry;
        }
        const klen = if (raw.len > MAX_DNS_SD_KEY_LEN) MAX_DNS_SD_KEY_LEN else raw.len;
        let k: usize = 0;
        while (k < klen) {
            entry.key_buf[k] = raw[k];
            k += 1;
        }
        entry.key_len = klen;
        entry.has_value = false;
        return entry;
    }

    pub fn key(): []const u8 {
        return _.key_buf[0.._.key_len];
    }

    pub fn value(): ([]const u8)? {
        if (!_.has_value) {
            return null;
        }
        return _.val_buf[0.._.val_len];
    }

    pub fn isBooleanFlag(): bool {
        return !_.has_value;
    }

    pub fn keyEqualsIgnoreCase(other: []const u8): bool {
        if (_.key_len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.key_len) {
            let a = _.key_buf[i];
            let b = other[i];
            if (a >= 'A' && a <= 'Z') { a = a + 32; }
            if (b >= 'A' && b <= 'Z') { b = b + 32; }
            if (a != b) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Collection of parsed RFC 6763 DNS-SD TXT attributes for a service instance.
pub struct DnsSdTxtData {
    entries: std.ArrayListUnmanaged(DnsSdTxtEntry) = std.ArrayListUnmanaged(DnsSdTxtEntry).empty;

    pub static fn init(): DnsSdTxtData {
        return DnsSdTxtData {};
    }

    pub static fn fromLookup(alloc: std.mem.Allocator, lookup: *const Lookup): ResolveErr!DnsSdTxtData {
        let out = DnsSdTxtData.init();
        errdefer out.deinit(alloc);

        const recs = lookup.recordsSlice();
        let i: usize = 0;
        while (i < recs.len) {
            if (rd := recs[i].rdata) {
                switch (rd) {
                    .TXT => |txt_val| {
                        let s_idx: usize = 0;
                        const cnt = txt_val.segmentCount();
                        while (s_idx < cnt) {
                            if (chunk := txt_val.segmentAt(s_idx)) {
                                if (parsed := DnsSdTxtEntry.parse(chunk)) {
                                    out.entries.append(alloc, parsed) catch {
                                        return ResolveErr.OutOfMemory;
                                    };
                                }
                            }
                            s_idx += 1;
                        }
                    },
                    else => {},
                }
            }
            i += 1;
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn slice(): []const DnsSdTxtEntry {
        return _.entries.items;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].keyEqualsIgnoreCase(key)) {
                return _.entries.items[i].value();
            }
            i += 1;
        }
        return null;
    }

    pub fn containsKey(key: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].keyEqualsIgnoreCase(key)) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Build the RFC 6763 DNS-SD browse domain `_services._dns-sd._udp.<domain>`.
pub fn dnsSdBrowseName(domain: Name): ResolveErr!Name {
    const prefix = Name.fromAscii("_services._dns-sd._udp") catch {
        return ResolveErr.InvalidName;
    };
    return prefix.appendDomain(domain) catch {
        return ResolveErr.InvalidName;
    };
}

// ============================================================================
// Internal Record Classification Helpers
// ============================================================================

fn extractCnameTarget(owner: Name, records: []const Record): Name? {
    let i: usize = 0;
    while (i < records.len) {
        if (records[i].getRecordType().equals(RecordType.CNAME)
            && records[i].getName().eqIgnoreCase(owner))
        {
            if (rd := records[i].rdata) {
                switch (rd) {
                    .CNAME => |cname_val| {
                        return cname_val.getName();
                    },
                    else => {},
                }
            }
        }
        i += 1;
    }
    return null;
}

fn findMatchingRecords(
    alloc: std.mem.Allocator,
    target_name: Name,
    qtype: RecordType,
    qclass: DNSClass,
    records: []const Record,
    out: *std.ArrayListUnmanaged(Record),
): ResolveErr!usize {
    let added: usize = 0;
    let i: usize = 0;
    while (i < records.len) {
        const rec = records[i];
        const type_match = qtype.equals(RecordType.ANY) || rec.getRecordType().equals(qtype);
        const class_match = qclass.equals(DNSClass.ANY) || rec.getDnsClass().equals(qclass);
        if (type_match && class_match && rec.getName().eqIgnoreCase(target_name)) {
            let cloned = rec.clone(alloc) catch {
                return ResolveErr.OutOfMemory;
            };
            out.append(alloc, cloned) catch {
                cloned.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            added += 1;
        }
        i += 1;
    }
    return added;
}

fn findCnameRecordsForOwner(
    alloc: std.mem.Allocator,
    owner: Name,
    records: []const Record,
    out: *std.ArrayListUnmanaged(Record),
): ResolveErr!usize {
    let added: usize = 0;
    let i: usize = 0;
    while (i < records.len) {
        const rec = records[i];
        if (rec.getRecordType().equals(RecordType.CNAME) && rec.getName().eqIgnoreCase(owner)) {
            let cloned = rec.clone(alloc) catch {
                return ResolveErr.OutOfMemory;
            };
            out.append(alloc, cloned) catch {
                cloned.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            added += 1;
        }
        i += 1;
    }
    return added;
}

fn freeRecordList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(Record)) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(alloc);
        i += 1;
    }
    list.deinit(alloc);
}

fn visitedContains(visited: []const LowerName, count: usize, candidate: LowerName): bool {
    let i: usize = 0;
    while (i < count) {
        if (visited[i].equals(candidate)) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// CachingClient (mirrors src/caching_client.rs)
// ============================================================================

/// Caching DNS client wrapping a `NameServerPool` and a `DnsLru` cache.
/// Handles positive & negative TTL-clamped caching, recursive CNAME chasing with loop detection,
/// intermediate CNAME preservation, and dual-stack `LookupIpStrategy` execution.
pub struct CachingClient {
    pool: NameServerPool;
    lru: DnsLru;
    opts: ResolverOpts = ResolverOpts.default();
    preserve_intermediates: bool = false;
    max_cname_depth: usize = DEFAULT_MAX_CNAME_DEPTH;
    total_queries: u64 = 0;
    upstream_queries: u64 = 0;
    cname_chases: u64 = 0;

    /// Build a `CachingClient` from a `ResolverConfig` and `ResolverOpts`.
    pub static fn fromConfig(
        alloc: std.mem.Allocator,
        config: *const ResolverConfig,
        opts: ResolverOpts,
    ): ResolveErr!CachingClient {
        let pool = NameServerPool.fromConfig(alloc, config, opts)?;
        errdefer pool.deinit(alloc);
        const ttl_cfg = TtlConfig.fromOpts(opts);
        const lru = DnsLru.init(opts.cache_size, ttl_cfg);
        return CachingClient {
            pool: pool,
            lru: lru,
            opts: opts,
            preserve_intermediates: opts.preserve_intermediates,
            max_cname_depth: DEFAULT_MAX_CNAME_DEPTH,
            total_queries: 0,
            upstream_queries: 0,
            cname_chases: 0,
        };
    }

    /// Build a `CachingClient` from an already-constructed `NameServerPool` and `DnsLru`.
    pub static fn fromParts(
        pool: NameServerPool,
        lru: DnsLru,
        opts: ResolverOpts,
    ): CachingClient {
        return CachingClient {
            pool: pool,
            lru: lru,
            opts: opts,
            preserve_intermediates: opts.preserve_intermediates,
            max_cname_depth: DEFAULT_MAX_CNAME_DEPTH,
            total_queries: 0,
            upstream_queries: 0,
            cname_chases: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pool.deinit(alloc);
        _.lru.deinit(alloc);
    }

    pub fn clearCache(*_, alloc: std.mem.Allocator) {
        _.lru.clear(alloc);
    }

    pub fn poolMut(*_): *NameServerPool {
        return &_.pool;
    }

    pub fn poolRef(*_): *const NameServerPool {
        return &_.pool;
    }

    pub fn lruMut(*_): *DnsLru {
        return &_.lru;
    }

    pub fn lruRef(*_): *const DnsLru {
        return &_.lru;
    }

    pub fn backendMut(*_): *MockUpstreamTable {
        return _.pool.backendMut();
    }

    pub fn cacheStats(): LruCacheStats {
        return _.lru.getStats();
    }

    pub fn getOpts(): ResolverOpts {
        return _.opts;
    }

    pub fn setPreserveIntermediates(*_, preserve: bool) {
        _.preserve_intermediates = preserve;
    }

    pub fn setMaxCnameDepth(*_, depth: usize) {
        _.max_cname_depth = if (depth == 0) 1 else depth;
    }

    pub fn getTotalQueries(): u64 {
        return _.total_queries;
    }

    pub fn getUpstreamQueries(): u64 {
        return _.upstream_queries;
    }

    pub fn getCnameChases(): u64 {
        return _.cname_chases;
    }

    /// Look up `query` in the LRU cache first; on miss, query the upstream `NameServerPool`,
    /// follow CNAME chains if needed, and populate the cache (both positive and negative).
    pub fn lookup(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        now_ms: u64,
    ): ResolveErr!LookupOutcome {
        return _.lookupWithDepth(alloc, query, now_ms, 0);
    }

    /// Internal recursive lookup with CNAME hop tracking.
    fn lookupWithDepth(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        now_ms: u64,
        depth: usize,
    ): ResolveErr!LookupOutcome {
        _.total_queries += 1;

        // 1. Check LRU cache first (when caching is enabled).
        if (_.lru.getCapacity() > 0) {
            const cached_opt: LruLookupResult? = _.lru.get(alloc, query, now_ms) catch |e| return e;
            if (hit_val := cached_opt) {
                let hit = hit_val;
                if (hit.isPositive()) {
                    if (l := hit.takeLookup()) {
                        hit.deinit(alloc);
                        return LookupOutcome.ok(l);
                    }
                } else if (hit.isNegative()) {
                    if (e := hit.takeNegativeError()) {
                        hit.deinit(alloc);
                        return LookupOutcome.failure(e);
                    }
                }
                hit.deinit(alloc);
            }
        }

        // 2. Cache miss -> query upstream NameServerPool with retries.
        _.upstream_queries += 1;
        let exch = _.pool.sendWithRetries(alloc, query, now_ms)?;
        if (!exch.isOk()) {
            const err_val = exch.takeError() orelse ResolveError.noConnections();
            exch.deinit(alloc);
            // Cache trusted negative errors if applicable.
            const cached_err = _.lru.negative(alloc, query, err_val, now_ms)?;
            return LookupOutcome.failure(cached_err);
        }

        let resp = exch.takeResponse() orelse {
            exch.deinit(alloc);
            return LookupOutcome.failure(ResolveError.noConnections());
        };
        exch.deinit(alloc);
        defer resp.deinit(alloc);

        // 3. Classify response RCODE / empty-answer conditions.
        const classified_opt: ResolveError? = ResolveError.classifyResponse(
            alloc,
            &resp,
            true,
        ) catch |e| return e;
        if (neg_err := classified_opt) {
            const stored_err = _.lru.negative(alloc, query, neg_err, now_ms)?;
            return LookupOutcome.failure(stored_err);
        }

        const answers = resp.answers();
        const qtype = query.getQueryType();
        const qclass = query.getQueryClass();

        // 4. Direct match for query's own name and type (or explicit CNAME query).
        let collected = ManagedVec<Record>.init(alloc);
        errdefer freeRecordList(alloc, *collected);

        const direct_count = findMatchingRecords(
            alloc,
            query.getName(),
            qtype,
            qclass,
            answers,
            *collected,
        )?;
        if (direct_count > 0 || qtype.equals(RecordType.CNAME)) {
            if (collected.items.len > 0) {
                const inserted = _.lru.insert(alloc, query, collected.items, now_ms)?;
                freeRecordList(alloc, *collected);
                return LookupOutcome.ok(inserted);
            }
        }

        // 5. Follow inline CNAME chain in `answers`, and if the chain terminates without
        //    matching target records, issue a follow-up lookup for the final CNAME target.
        let visited: [MAX_CNAME_VISITED]LowerName = [LowerName.fromName(Name.root()); MAX_CNAME_VISITED];
        let visited_len: usize = 0;
        let current_name = query.getName();
        let hops: usize = depth;
        let followed_cname: bool = false;

        while (true) {
            const cur_lower = LowerName.fromName(current_name);
            if (visitedContains(visited[0..MAX_CNAME_VISITED], visited_len, cur_lower)) {
                freeRecordList(alloc, *collected);
                return LookupOutcome.failure(
                    ResolveError.fromMessage("CNAME loop detected during resolution"),
                );
            }
            if (visited_len < MAX_CNAME_VISITED) {
                visited[visited_len] = cur_lower;
                visited_len += 1;
            }

            if (next_target := extractCnameTarget(current_name, answers)) {
                if (hops >= _.max_cname_depth) {
                    freeRecordList(alloc, *collected);
                    return LookupOutcome.failure(
                        ResolveError.fromMessage("CNAME chain depth limit exceeded"),
                    );
                }
                if (_.preserve_intermediates) {
                    * = findCnameRecordsForOwner(alloc, current_name, answers, *collected)?;
                }
                current_name = next_target;
                hops += 1;
                followed_cname = true;
                _.cname_chases += 1;
                continue;
            }
            break;
        }

        if (followed_cname) {
            // Check if the final CNAME target's records were already included in `answers`.
            const inline_target_count = findMatchingRecords(
                alloc,
                current_name,
                qtype,
                qclass,
                answers,
                *collected,
            )?;
            if (inline_target_count > 0) {
                // Also cache the target query if different.
                const inserted = _.lru.insert(alloc, query, collected.items, now_ms)?;
                freeRecordList(alloc, *collected);
                return LookupOutcome.ok(inserted);
            }

            // Otherwise recursively resolve the CNAME target.
            let target_query = Query.query(current_name, qtype);
            target_query.setQueryClass(qclass);
            let sub_out = _.lookupWithDepth(alloc, target_query, now_ms, hops)?;
            if (!sub_out.isOk()) {
                freeRecordList(alloc, *collected);
                const sub_err = sub_out.takeError() orelse ResolveError.noConnections();
                sub_out.deinit(alloc);
                return LookupOutcome.failure(sub_err);
            }
            let sub_lookup = sub_out.takeLookup() orelse {
                freeRecordList(alloc, *collected);
                sub_out.deinit(alloc);
                return LookupOutcome.failure(ResolveError.noConnections());
            };
            sub_out.deinit(alloc);
            defer sub_lookup.deinit(alloc);

            // Append target records after any preserved intermediate CNAMEs.
            const sub_recs = sub_lookup.recordsSlice();
            let k: usize = 0;
            while (k < sub_recs.len) {
                let cloned = sub_recs[k].clone(alloc) catch {
                    return ResolveErr.OutOfMemory;
                };
                collected.push(cloned) catch {
                    cloned.deinit(alloc);
                    return ResolveErr.OutOfMemory;
                };
                k += 1;
            }

            const inserted = _.lru.insert(alloc, query, collected.items, now_ms)?;
            freeRecordList(alloc, *collected);
            return LookupOutcome.ok(inserted);
        }

        // 6. Fallback: if answers contained records (e.g. wildcard match), return them directly.
        if (answers.len > 0) {
            const inserted = _.lru.insert(alloc, query, answers, now_ms)?;
            freeRecordList(alloc, *collected);
            return LookupOutcome.ok(inserted);
        }

        freeRecordList(alloc, *collected);
        const no_rec_err = ResolveError.nxError(
            query,
            null,
            null,
            ResponseCode.NoError,
            true,
        );
        const stored = _.lru.negative(alloc, query, no_rec_err, now_ms)?;
        return LookupOutcome.failure(stored);
    }

    /// Execute a dual-stack IP lookup according to `strategy` (mirrors `LookupIpFuture`).
    pub fn lookupIp(
        *_,
        alloc: std.mem.Allocator,
        name: Name,
        strategy: LookupIpStrategy,
        now_ms: u64,
    ): ResolveErr!LookupIpOutcome {
        const q_v4 = Query.query(name, RecordType.A);
        const q_v6 = Query.query(name, RecordType.AAAA);

        switch (strategy) {
            .Ipv4Only => {
                let out4 = _.lookup(alloc, q_v4, now_ms)?;
                if (!out4.isOk()) {
                    const e4 = out4.takeError() orelse ResolveError.noConnections();
                    out4.deinit(alloc);
                    return LookupIpOutcome.failure(e4);
                }
                const l4 = out4.takeLookup() orelse {
                    out4.deinit(alloc);
                    return LookupIpOutcome.failure(ResolveError.noConnections());
                };
                out4.deinit(alloc);
                return LookupIpOutcome.ok(LookupIp.fromLookup(l4));
            },
            .Ipv6Only => {
                let out6 = _.lookup(alloc, q_v6, now_ms)?;
                if (!out6.isOk()) {
                    const e6 = out6.takeError() orelse ResolveError.noConnections();
                    out6.deinit(alloc);
                    return LookupIpOutcome.failure(e6);
                }
                const l6 = out6.takeLookup() orelse {
                    out6.deinit(alloc);
                    return LookupIpOutcome.failure(ResolveError.noConnections());
                };
                out6.deinit(alloc);
                return LookupIpOutcome.ok(LookupIp.fromLookup(l6));
            },
            .Ipv4thenIpv6 => {
                let out4 = _.lookup(alloc, q_v4, now_ms)?;
                if (out4.isOk()) {
                    const l4 = out4.takeLookup() orelse {
                        out4.deinit(alloc);
                        return LookupIpOutcome.failure(ResolveError.noConnections());
                    };
                    out4.deinit(alloc);
                    return LookupIpOutcome.ok(LookupIp.fromLookup(l4));
                }
                let e4 = out4.takeError() orelse ResolveError.noConnections();
                out4.deinit(alloc);

                let out6 = _.lookup(alloc, q_v6, now_ms)?;
                if (out6.isOk()) {
                    e4.deinit(alloc);
                    const l6 = out6.takeLookup() orelse {
                        out6.deinit(alloc);
                        return LookupIpOutcome.failure(ResolveError.noConnections());
                    };
                    out6.deinit(alloc);
                    return LookupIpOutcome.ok(LookupIp.fromLookup(l6));
                }
                let e6 = out6.takeError() orelse ResolveError.noConnections();
                out6.deinit(alloc);
                // Return more specific error.
                if (e6.cmpSpecificity(&e4).isGreater()) {
                    e4.deinit(alloc);
                    return LookupIpOutcome.failure(e6);
                }
                e6.deinit(alloc);
                return LookupIpOutcome.failure(e4);
            },
            .Ipv6thenIpv4 => {
                let out6 = _.lookup(alloc, q_v6, now_ms)?;
                if (out6.isOk()) {
                    const l6 = out6.takeLookup() orelse {
                        out6.deinit(alloc);
                        return LookupIpOutcome.failure(ResolveError.noConnections());
                    };
                    out6.deinit(alloc);
                    return LookupIpOutcome.ok(LookupIp.fromLookup(l6));
                }
                let e6 = out6.takeError() orelse ResolveError.noConnections();
                out6.deinit(alloc);

                let out4 = _.lookup(alloc, q_v4, now_ms)?;
                if (out4.isOk()) {
                    e6.deinit(alloc);
                    const l4 = out4.takeLookup() orelse {
                        out4.deinit(alloc);
                        return LookupIpOutcome.failure(ResolveError.noConnections());
                    };
                    out4.deinit(alloc);
                    return LookupIpOutcome.ok(LookupIp.fromLookup(l4));
                }
                let e4 = out4.takeError() orelse ResolveError.noConnections();
                out4.deinit(alloc);
                if (e4.cmpSpecificity(&e6).isGreater()) {
                    e6.deinit(alloc);
                    return LookupIpOutcome.failure(e4);
                }
                e4.deinit(alloc);
                return LookupIpOutcome.failure(e6);
            },
            .Ipv4AndIpv6 => {
                let out4 = _.lookup(alloc, q_v4, now_ms)?;
                let out6 = _.lookup(alloc, q_v6, now_ms)?;

                if (out4.isOk() && out6.isOk()) {
                    let l4 = out4.takeLookup() orelse {
                        out4.deinit(alloc);
                        out6.deinit(alloc);
                        return LookupIpOutcome.failure(ResolveError.noConnections());
                    };
                    let l6 = out6.takeLookup() orelse {
                        l4.deinit(alloc);
                        out4.deinit(alloc);
                        out6.deinit(alloc);
                        return LookupIpOutcome.failure(ResolveError.noConnections());
                    };
                    out4.deinit(alloc);
                    out6.deinit(alloc);
                    defer l4.deinit(alloc);
                    defer l6.deinit(alloc);
                    const merged = l4.append(alloc, &l6)?;
                    return LookupIpOutcome.ok(LookupIp.fromLookup(merged));
                }
                if (out4.isOk()) {
                    const l4 = out4.takeLookup() orelse {
                        out4.deinit(alloc);
                        out6.deinit(alloc);
                        return LookupIpOutcome.failure(ResolveError.noConnections());
                    };
                    out4.deinit(alloc);
                    out6.deinit(alloc);
                    return LookupIpOutcome.ok(LookupIp.fromLookup(l4));
                }
                if (out6.isOk()) {
                    const l6 = out6.takeLookup() orelse {
                        out4.deinit(alloc);
                        out6.deinit(alloc);
                        return LookupIpOutcome.failure(ResolveError.noConnections());
                    };
                    out4.deinit(alloc);
                    out6.deinit(alloc);
                    return LookupIpOutcome.ok(LookupIp.fromLookup(l6));
                }

                let e4 = out4.takeError() orelse ResolveError.noConnections();
                let e6 = out6.takeError() orelse ResolveError.noConnections();
                out4.deinit(alloc);
                out6.deinit(alloc);
                if (e6.cmpSpecificity(&e4).isGreater()) {
                    e4.deinit(alloc);
                    return LookupIpOutcome.failure(e6);
                }
                e6.deinit(alloc);
                return LookupIpOutcome.failure(e4);
            },
        }
    }

    /// Perform a DNS-SD TXT query and parse its RFC 6763 key/value attributes.
    pub fn lookupDnsSdTxt(
        *_,
        alloc: std.mem.Allocator,
        service_name: Name,
        now_ms: u64,
    ): ResolveErr!DnsSdTxtData {
        let out = _.lookup(alloc, Query.query(service_name, RecordType.TXT), now_ms)?;
        defer out.deinit(alloc);
        if (!out.isOk()) {
            if (e := out.errorRef()) {
                return e.getKind().toResolveErr();
            }
            return ResolveErr.NoRecordsFound;
        }
        if (l := out.lookupRef()) {
            return DnsSdTxtData.fromLookup(alloc, l);
        }
        return ResolveErr.NoRecordsFound;
    }
}
