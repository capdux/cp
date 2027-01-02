// Source: crates.io/trust-dns-proto@0.23.2 (RFC 1034, RFC 2308 negative caching, RFC 8767 serve-stale, NameServerPool)
// DNS Response Cache (positive + negative + serve-stale), NameServerPool with EWMA latency & circuit breaker,
// and StubResolver configuration with search-domain expansion and ndots rules.

import { bytesEq } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { Name, LowerName } from "./rr_domain.cp";
import { DNSClass, RecordType } from "./rr_types.cp";
import { Proof } from "./rr_dnssec_types.cp";
import { Record } from "./rr_resource.cp";
import { MessageType, OpCode, ResponseCode } from "./op_header.cp";
import { Query, LowerQuery } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DnsAddr,
    Protocol,
    DnsRequestOptions,
    DnsRequest,
    DnsResponse,
} from "./xfer_request.cp";
import { extractSoaData } from "./xfer_zone_transfer.cp";

const std = @import("std");

/// Default maximum cached entries in `DnsResponseCache`.
pub const DEFAULT_CACHE_CAPACITY: usize = 1024;
/// Default minimum TTL floor in seconds (0 = honor upstream TTL).
pub const DEFAULT_MIN_TTL_SECS: u32 = 0;
/// Default maximum TTL cap in seconds (1 day = 86400s).
pub const DEFAULT_MAX_TTL_SECS: u32 = 86400;
/// Default RFC 2308 negative cache TTL cap (15 minutes = 900s).
pub const DEFAULT_MAX_NEGATIVE_TTL_SECS: u32 = 900;
/// Default RFC 8767 Serve-Stale grace window (3 days = 259200s).
pub const DEFAULT_STALE_GRACE_SECS: u32 = 259200;
/// Default RFC 8767 stale response client TTL (30 seconds).
pub const DEFAULT_STALE_CLIENT_TTL_SECS: u32 = 30;

// ============================================================================
// CacheLookupStatus & DnsCacheEntry
// ============================================================================

/// Outcome of querying `DnsResponseCache`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CacheLookupStatus: u8 {
    Miss = 0,
    PositiveHit = 1,
    NegativeHit = 2,
    StaleHit = 3,

    pub fn isHit(): bool { return _ != CacheLookupStatus.Miss; }
    pub fn isFresh(): bool { return _ == CacheLookupStatus.PositiveHit || _ == CacheLookupStatus.NegativeHit; }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Miss => "Miss",
            .PositiveHit => "PositiveHit",
            .NegativeHit => "NegativeHit",
            .StaleHit => "StaleHit",
        };
    }
}

/// Configuration for `DnsResponseCache`.
@[Copy, Clone, Debug]
pub struct DnsCacheConfig {
    max_entries: usize = DEFAULT_CACHE_CAPACITY;
    min_positive_ttl_secs: u32 = DEFAULT_MIN_TTL_SECS;
    max_positive_ttl_secs: u32 = DEFAULT_MAX_TTL_SECS;
    max_negative_ttl_secs: u32 = DEFAULT_MAX_NEGATIVE_TTL_SECS;
    enable_serve_stale: bool = true;
    stale_grace_secs: u32 = DEFAULT_STALE_GRACE_SECS;

    pub static fn defaultConfig(): DnsCacheConfig {
        return DnsCacheConfig {};
    }

    pub static fn strictNoStale(max_entries: usize): DnsCacheConfig {
        return DnsCacheConfig {
            max_entries: if (max_entries == 0) DEFAULT_CACHE_CAPACITY else max_entries,
            enable_serve_stale: false,
            stale_grace_secs: 0,
        };
    }
}

/// Single cached DNS response entry (positive or RFC 2308 negative) with TTL aging metadata.
pub struct DnsCacheEntry {
    key: LowerQuery;
    is_negative: bool = false;
    response_code: ResponseCode = ResponseCode.NoError;
    proof: Proof = Proof.Indeterminate;
    inserted_at_sec: u64 = 0;
    original_ttl_secs: u32 = 0;
    expires_at_sec: u64 = 0;
    stale_until_sec: u64 = 0;
    hit_count: u64 = 0;
    records: ManagedVec<Record>? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.records != null) {
            let i: usize = 0;
            while (i < _.records.?.items.len) {
                _.records.?.items[i].deinit(alloc);
                i += 1;
            }
            _.records.?.deinit();
            _.records = null;
        }
    }

    pub fn isFreshAt(now_sec: u64): bool {
        return now_sec < _.expires_at_sec;
    }

    pub fn isStaleUsableAt(now_sec: u64): bool {
        return now_sec >= _.expires_at_sec && now_sec < _.stale_until_sec;
    }

    pub fn remainingTtlAt(now_sec: u64): u32 {
        if (now_sec >= _.expires_at_sec) {
            return 0;
        }
        const rem = _.expires_at_sec - now_sec;
        return if (rem > 0xFFFFFFFF) 0xFFFFFFFF else (rem as u32);
    }

    /// Synthesize a fresh DNS response `DnsMessage` with decremented TTLs (or stale client TTL=30s).
    pub fn buildResponseMessage(
        alloc: std.mem.Allocator,
        request_id: u16,
        now_sec: u64,
        as_stale: bool,
    ): ProtoErr!DnsMessage {
        let msg = DnsMessage.new();
        errdefer msg.deinit(alloc);
        msg.setId(request_id);
        msg.setMessageType(MessageType.Response);
        msg.setOpCode(OpCode.Query);
        msg.setRecursionDesired(true);
        msg.setRecursionAvailable(true);
        msg.setAuthenticData(_.proof == Proof.Secure);
        msg.setResponseCode(_.response_code);
        msg.addQuery(alloc, _.key.getOriginal())?;

        const adj_ttl: u32 = if (as_stale) DEFAULT_STALE_CLIENT_TTL_SECS else _.remainingTtlAt(now_sec);
        if (_.records != null) {
            let i: usize = 0;
            while (i < _.records.?.items.len) {
                let rec = _.records.?.items[i].clone(alloc)?;
                rec.setTtl(adj_ttl);
                if (_.is_negative) {
                    msg.addNameServer(alloc, rec)?;
                } else {
                    msg.addAnswer(alloc, rec)?;
                }
                i += 1;
            }
        }
        return msg;
    }
}

/// Telemetry counters for `DnsResponseCache`.
@[Copy, Clone, Debug]
pub struct DnsCacheStats {
    lookups_total: u64 = 0;
    positive_hits: u64 = 0;
    negative_hits: u64 = 0;
    stale_hits: u64 = 0;
    misses: u64 = 0;
    insertions: u64 = 0;
    evictions: u64 = 0;

    pub static fn zero(): DnsCacheStats {
        return DnsCacheStats {};
    }

    pub fn hitRatePermille(): u64 {
        if (_.lookups_total == 0) { return 0; }
        const hits = _.positive_hits + _.negative_hits + _.stale_hits;
        return (hits * 1000) / _.lookups_total;
    }
}

/// Compute the RFC 2308 negative cache TTL from an Authority SOA record: `min(SOA.TTL, SOA.MINIMUM)`.
pub fn computeNegativeCacheTtl(msg: *const DnsMessage, max_negative_ttl: u32): u32 {
    const ns_recs = msg.nameServersSlice();
    let i: usize = 0;
    while (i < ns_recs.len) {
        const rec = &ns_recs[i];
        if (rec.getRecordType().isSoa()) {
            let min_ttl = rec.getTtl();
            if (soa_data := extractSoaData(rec)) {
                if (soa_data.getMinimum() < min_ttl) {
                    min_ttl = soa_data.getMinimum();
                }
            }
            return if (min_ttl > max_negative_ttl) max_negative_ttl else min_ttl;
        }
        i += 1;
    }
    return if (60 < max_negative_ttl) 60 else max_negative_ttl;
}

/// Bounded in-memory DNS response cache supporting positive caching, RFC 2308 negative caching,
/// TTL countdown, and RFC 8767 Serve-Stale fallback.
pub struct DnsResponseCache {
    config: DnsCacheConfig = DnsCacheConfig.defaultConfig();
    entries: ManagedVec<DnsCacheEntry>? = null;
    stats: DnsCacheStats = DnsCacheStats.zero();

    pub static fn init(config: DnsCacheConfig): DnsResponseCache {
        return DnsResponseCache { config: config };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entries != null) {
            let i: usize = 0;
            while (i < _.entries.?.items.len) {
                _.entries.?.items[i].deinit(alloc);
                i += 1;
            }
            _.entries.?.deinit();
            _.entries = null;
        }
    }

    pub fn len(): usize {
        if (_.entries == null) { return 0; }
        return _.entries.?.items.len;
    }
    pub fn getStats(): DnsCacheStats { return _.stats; }

    /// Insert a DNS response `DnsMessage` into the cache at timestamp `now_sec`.
    pub fn insertMessage(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        msg: *const DnsMessage,
        now_sec: u64,
    ): ProtoErr!bool {
        const rcode = msg.getResponseCode();
        // Only cache NoError or NXDomain responses
        if (!rcode.isNoError() && !rcode.isNxDomain()) {
            return false;
        }
        const is_neg = msg.isNegativeResponse();
        let ttl: u32 = 0;
        if (is_neg) {
            ttl = computeNegativeCacheTtl(msg, _.config.max_negative_ttl_secs);
        } else {
            ttl = msg.minTtl() orelse 0;
            if (ttl < _.config.min_positive_ttl_secs) {
                ttl = _.config.min_positive_ttl_secs;
            }
            if (ttl > _.config.max_positive_ttl_secs) {
                ttl = _.config.max_positive_ttl_secs;
            }
        }
        if (ttl == 0) {
            return false;
        }

        const key = query.toLower();
        let entry = DnsCacheEntry {
            key: key,
            is_negative: is_neg,
            response_code: rcode,
            proof: if (msg.isAuthenticData()) Proof.Secure else Proof.Indeterminate,
            inserted_at_sec: now_sec,
            original_ttl_secs: ttl,
            expires_at_sec: now_sec + (ttl as u64),
            stale_until_sec: if (_.config.enable_serve_stale)
                (now_sec + (ttl as u64) + (_.config.stale_grace_secs as u64))
            else
                (now_sec + (ttl as u64)),
        };
        errdefer entry.deinit(alloc);

        const src_recs = if (is_neg) msg.nameServersSlice() else msg.answersSlice();
        if (src_recs.len > 0) {
            entry.records = ManagedVec<Record>.init(alloc);
            let r: usize = 0;
            while (r < src_recs.len) {
                const cloned = src_recs[r].clone(alloc)?;
                entry.records.?.push(cloned) catch {
                    let tmp = cloned;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                r += 1;
            }
        }

        if (_.entries == null) {
            _.entries = ManagedVec<DnsCacheEntry>.init(alloc);
        }

        // Replace existing entry if key already present
        let i: usize = 0;
        while (i < _.entries.?.items.len) {
            if (_.entries.?.items[i].key.equals(key)) {
                _.entries.?.items[i].deinit(alloc);
                _.entries.?.items[i] = entry;
                _.stats.insertions += 1;
                return true;
            }
            i += 1;
        }

        // Evict oldest entry if at capacity
        if (_.entries.?.items.len >= _.config.max_entries && _.entries.?.items.len > 0) {
            _.entries.?.items[0].deinit(alloc);
            * = _.entries.?.orderedRemove(0);
            _.stats.evictions += 1;
        }

        _.entries.?.push(entry) catch {
            entry.deinit(alloc);
            return error.OutOfMemory;
        };
        _.stats.insertions += 1;
        return true;
    }

    /// Look up `query` at `now_sec`. If `allow_stale` is true and the entry is within
    /// the RFC 8767 serve-stale grace window, returns `CacheLookupStatus.StaleHit`.
    pub fn lookup(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        request_id: u16,
        now_sec: u64,
        allow_stale: bool,
        out_status: *CacheLookupStatus,
    ): ProtoErr!(DnsMessage?) {
        _.stats.lookups_total += 1;
        if (_.entries == null) {
            _.stats.misses += 1;
            out_status.* = CacheLookupStatus.Miss;
            return null;
        }
        const key = query.toLower();
        let i: usize = 0;
        while (i < _.entries.?.items.len) {
            if (_.entries.?.items[i].key.equals(key)) {
                if (_.entries.?.items[i].isFreshAt(now_sec)) {
                    _.entries.?.items[i].hit_count += 1;
                    if (_.entries.?.items[i].is_negative) {
                        _.stats.negative_hits += 1;
                        out_status.* = CacheLookupStatus.NegativeHit;
                    } else {
                        _.stats.positive_hits += 1;
                        out_status.* = CacheLookupStatus.PositiveHit;
                    }
                    return _.entries.?.items[i].buildResponseMessage(alloc, request_id, now_sec, false)?;
                }
                if (allow_stale && _.config.enable_serve_stale && _.entries.?.items[i].isStaleUsableAt(now_sec)) {
                    _.entries.?.items[i].hit_count += 1;
                    _.stats.stale_hits += 1;
                    out_status.* = CacheLookupStatus.StaleHit;
                    return _.entries.?.items[i].buildResponseMessage(alloc, request_id, now_sec, true)?;
                }
                break;
            }
            i += 1;
        }
        _.stats.misses += 1;
        out_status.* = CacheLookupStatus.Miss;
        return null;
    }

    /// Purge all entries that have passed both their fresh TTL and stale grace window.
    pub fn purgeExpired(*_, alloc: std.mem.Allocator, now_sec: u64): usize {
        if (_.entries == null) { return 0; }
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.?.items.len) {
            if (now_sec >= _.entries.?.items[i].stale_until_sec) {
                _.entries.?.items[i].deinit(alloc);
                * = _.entries.?.orderedRemove(i);
                _.stats.evictions += 1;
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }
}

// ============================================================================
// NameServerPool (Latency EWMA Scoring & Circuit-Breaker Health Tracking)
// ============================================================================

/// Upstream nameserver configuration & live health/latency telemetry.
@[Copy, Clone, Debug]
pub struct NameServerEntry {
    addr: DnsAddr = DnsAddr.initV4(1, 1, 1, 1, 53);
    protocol: Protocol = Protocol.Udp;
    /// Exponentially Weighted Moving Average RTT in microseconds (default 50ms = 50000us).
    ewma_rtt_us: u64 = 50000;
    consecutive_failures: u32 = 0;
    total_queries: u64 = 0;
    total_failures: u64 = 0;
    cooldown_until_ms: u64 = 0;
    trust_negative_responses: bool = true;

    pub static fn init(addr: DnsAddr, protocol: Protocol): NameServerEntry {
        return NameServerEntry {
            addr: addr,
            protocol: protocol,
        };
    }

    pub fn isHealthyAt(now_ms: u64): bool {
        return _.cooldown_until_ms == 0 || now_ms >= _.cooldown_until_ms;
    }

    /// Record a successful query with observed `rtt_us`, updating EWMA (alpha = 1/4) and clearing failures.
    pub fn recordSuccess(*_, rtt_us: u64) {
        _.total_queries += 1;
        _.consecutive_failures = 0;
        _.cooldown_until_ms = 0;
        _.ewma_rtt_us = (_.ewma_rtt_us * 3 + rtt_us) / 4;
    }

    /// Record a failed query; trips circuit-breaker cooldown after 3 consecutive failures.
    pub fn recordFailure(*_, now_ms: u64) {
        _.total_queries += 1;
        _.total_failures += 1;
        _.consecutive_failures += 1;
        if (_.consecutive_failures >= 3) {
            const backoff_ms: u64 = if (_.consecutive_failures >= 6) 30000 else (5000 * (_.consecutive_failures as u64 - 2));
            _.cooldown_until_ms = now_ms + backoff_ms;
        }
    }
}

/// Adaptive upstream nameserver pool selecting the lowest-EWMA healthy server.
pub struct NameServerPool {
    servers: ManagedVec<NameServerEntry>? = null;

    pub static fn empty(): NameServerPool {
        return NameServerPool {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.servers != null) {
            _.servers.?.deinit();
            _.servers = null;
        }
    }

    pub fn len(): usize {
        if (_.servers == null) { return 0; }
        return _.servers.?.items.len;
    }

    pub fn addServer(*_, alloc: std.mem.Allocator, entry: NameServerEntry): ProtoErr!void {
        if (_.servers == null) {
            _.servers = ManagedVec<NameServerEntry>.init(alloc);
        }
        _.servers.?.push(entry) catch return error.OutOfMemory;
    }

    /// Select the index of the lowest-latency healthy nameserver at `now_ms`.
    /// Falls back to index 0 if all servers are in cooldown.
    pub fn selectBestIndex(now_ms: u64): usize? {
        if (_.servers == null || _.servers.?.items.len == 0) {
            return null;
        }
        let best_idx: usize? = null;
        let best_rtt: u64 = 0xFFFFFFFFFFFFFFFF;
        let i: usize = 0;
        while (i < _.servers.?.items.len) {
            if (_.servers.?.items[i].isHealthyAt(now_ms)) {
                if (_.servers.?.items[i].ewma_rtt_us < best_rtt) {
                    best_rtt = _.servers.?.items[i].ewma_rtt_us;
                    best_idx = i;
                }
            }
            i += 1;
        }
        return best_idx orelse 0;
    }

    pub fn serverMut(*_, idx: usize): (*NameServerEntry)? {
        if (_.servers == null || idx >= _.servers.?.items.len) {
            return null;
        }
        return &_.servers.?.items[idx];
    }
}

// ============================================================================
// StubResolverConfig (resolv.conf Search Domain Expansion & ndots)
// ============================================================================

/// Stub resolver search-domain and `ndots` configuration (mirrors `resolv.conf` semantics).
pub struct StubResolverConfig {
    ndots: usize = 1;
    search_domains: ManagedVec<Name>? = null;

    pub static fn init(ndots: usize): StubResolverConfig {
        return StubResolverConfig { ndots: ndots };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.search_domains != null) {
            _.search_domains.?.deinit();
            _.search_domains = null;
        }
    }

    pub fn addSearchDomain(*_, alloc: std.mem.Allocator, domain: Name): ProtoErr!void {
        if (_.search_domains == null) {
            _.search_domains = ManagedVec<Name>.init(alloc);
        }
        _.search_domains.?.push(domain) catch return error.OutOfMemory;
    }

    /// Count dots in a raw hostname string.
    pub static fn countDots(host: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < host.len) {
            if (host[i] == '.') { count += 1; }
            i += 1;
        }
        return count;
    }

    /// Expand a user-supplied hostname into an ordered list of candidate FQDNs
    /// following standard `ndots` + `search` list rules.
    pub fn expandCandidates(
        alloc: std.mem.Allocator,
        raw_host: []const u8,
        out_names: *ManagedVec<Name>,
    ): ProtoErr!usize {
        * = alloc;
        if (raw_host.len == 0) {
            return error.InvalidName;
        }
        // Trailing dot => already absolute FQDN; no search expansion
        if (raw_host[raw_host.len - 1] == '.') {
            const fqdn = Name.fromAscii(raw_host)?;
            out_names.push(fqdn) catch return error.OutOfMemory;
            return 1;
        }

        const dots = StubResolverConfig.countDots(raw_host);
        let added: usize = 0;

        // If dots >= ndots, try as FQDN first
        if (dots >= _.ndots) {
            const as_fqdn = Name.fromAscii(raw_host)?;
            out_names.push(as_fqdn) catch return error.OutOfMemory;
            added += 1;
        }

        // Append each search domain
        if (_.search_domains != null) {
            let i: usize = 0;
            while (i < _.search_domains.?.items.len) {
                let sbuf: [260]u8 = [0; 260];
                const sstr = _.search_domains.?.items[i].formatInto(sbuf[0..260])?;
                let comb: [260]u8 = [0; 260];
                if (raw_host.len + 1 + sstr.len < 260) {
                    let pos = fmtStrInto(comb[0..260], 0, raw_host);
                    pos = fmtStrInto(comb[0..260], pos, ".");
                    pos = fmtStrInto(comb[0..260], pos, sstr);
                    const cand = Name.fromAscii(comb[0..pos])?;
                    out_names.push(cand) catch return error.OutOfMemory;
                    added += 1;
                }
                i += 1;
            }
        }

        // If dots < ndots, try as FQDN last
        if (dots < _.ndots) {
            const as_fqdn = Name.fromAscii(raw_host)?;
            out_names.push(as_fqdn) catch return error.OutOfMemory;
            added += 1;
        }
        return added;
    }
}
