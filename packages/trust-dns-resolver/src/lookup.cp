// Source: crates.io/trust-dns-resolver@0.23.2 (src/lookup.rs, src/lookup_ip.rs)
// DNS lookup result containers and typed iterators: Lookup, LookupIp, IpAddress,
// Ipv4Lookup, Ipv6Lookup, ReverseLookup, MxLookup, TxtLookup, SrvLookup, SoaLookup,
// NsLookup, TlsaLookup, CaaLookup, and NaptrLookup.

import { bytesEq } from "cap:bin";
import {
    Name,
    Query,
    Record,
    RecordType,
    RData,
    A,
    AAAA,
    PTR,
    MX,
    TXT,
    SRV,
    SOA,
    NS,
    TLSA,
    CAA,
    NAPTR,
    DnsAddr,
    IpFamily,
    parseIpv4Bytes,
    parseIpv6Bytes,
    formatIpv4BytesInto,
    formatIpv6BytesInto,
    fmtStrInto,
} from "trust-dns-proto";
import { ResolveErr } from "./error.cp";

const std = @import("std");

/// Maximum DNS cache TTL as defined in `trust-dns-resolver` (`dns_lru::MAX_TTL` = 86400s = 1 day).
pub const MAX_TTL: u32 = 86400;
/// Maximum DNS cache TTL in milliseconds.
pub const MAX_TTL_MS: u64 = 86400 * 1000;

const EMPTY_RECORDS: [0]Record = [];

// ============================================================================
// IpAddress (Unified IPv4 / IPv6 Address Value)
// ============================================================================

/// Protocol-level IPv4 or IPv6 address returned by `LookupIp` and used by `reverseLookup`.
@[Copy, Clone, Debug]
pub struct IpAddress {
    family: IpFamily = IpFamily.V4;
    octets: [16]u8 = [0; 16];

    pub static fn v4(a: u8, b: u8, c: u8, d: u8): IpAddress {
        let ip = IpAddress {
            family: IpFamily.V4,
        };
        ip.octets[0] = a;
        ip.octets[1] = b;
        ip.octets[2] = c;
        ip.octets[3] = d;
        return ip;
    }

    pub static fn fromV4Bytes(bytes: [4]u8): IpAddress {
        return IpAddress.v4(bytes[0], bytes[1], bytes[2], bytes[3]);
    }

    pub static fn fromA(a_rec: A): IpAddress {
        return IpAddress.fromV4Bytes(a_rec.octets);
    }

    pub static fn v6(bytes: [16]u8): IpAddress {
        return IpAddress {
            family: IpFamily.V6,
            octets: bytes,
        };
    }

    pub static fn fromAAAA(aaaa_rec: AAAA): IpAddress {
        return IpAddress.v6(aaaa_rec.octets);
    }

    pub static fn localhostV4(): IpAddress {
        return IpAddress.v4(127, 0, 0, 1);
    }

    pub static fn localhostV6(): IpAddress {
        let b: [16]u8 = [0; 16];
        b[15] = 1;
        return IpAddress.v6(b);
    }

    /// Parse an IPv4 or IPv6 literal string (stripping optional `%scope` suffix for IPv6).
    pub static fn parse(s: []const u8): IpAddress? {
        if (v4_bytes := parseIpv4Bytes(s) catch null) {
            return IpAddress.fromV4Bytes(v4_bytes);
        }
        // Strip optional IPv6 zone/scope suffix (e.g. `fe80::1%eth0`).
        let clean = s;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == '%') {
                clean = s[0..i];
                break;
            }
            i += 1;
        }
        if (v6_bytes := parseIpv6Bytes(clean) catch null) {
            return IpAddress.v6(v6_bytes);
        }
        return null;
    }

    pub fn isV4(): bool {
        return _.family == IpFamily.V4;
    }

    pub fn isV6(): bool {
        return _.family == IpFamily.V6;
    }

    pub fn v4Bytes(): [4]u8 {
        const out: [4]u8 = [_.octets[0], _.octets[1], _.octets[2], _.octets[3]];
        return out;
    }

    pub fn v6Bytes(): [16]u8 {
        return _.octets;
    }

    pub fn toDnsAddr(port: u16): DnsAddr {
        if (_.family == IpFamily.V4) {
            return DnsAddr.fromV4Bytes(_.v4Bytes(), port);
        }
        return DnsAddr.initV6(_.octets, port);
    }

    pub fn toRData(): RData {
        if (_.family == IpFamily.V4) {
            return RData { A: A.init(_.octets[0], _.octets[1], _.octets[2], _.octets[3]) };
        }
        return RData { AAAA: AAAA.fromOctets(_.octets) };
    }

    pub fn toRecordType(): RecordType {
        if (_.family == IpFamily.V4) {
            return RecordType.A;
        }
        return RecordType.AAAA;
    }

    /// Convert to reverse DNS `in-addr.arpa.` or `ip6.arpa.` domain `Name`.
    pub fn toReverseName(): Name {
        if (_.family == IpFamily.V4) {
            return Name.fromIpv4Reverse(_.v4Bytes()) catch Name.root();
        }
        return Name.fromIpv6Reverse(_.octets) catch Name.root();
    }

    pub fn isLoopback(): bool {
        if (_.family == IpFamily.V4) {
            return _.octets[0] == 127;
        }
        let i: usize = 0;
        while (i < 15) {
            if (_.octets[i] != 0) {
                return false;
            }
            i += 1;
        }
        return _.octets[15] == 1;
    }

    pub fn equals(other: IpAddress): bool {
        if (_.family != other.family) {
            return false;
        }
        const n: usize = if (_.family == IpFamily.V4) 4 else 16;
        let i: usize = 0;
        while (i < n) {
            if (_.octets[i] != other.octets[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    pub fn formatInto(dst: []u8): ResolveErr![]const u8 {
        if (_.family == IpFamily.V4) {
            return formatIpv4BytesInto(_.v4Bytes(), dst) catch {
                return ResolveErr.BufferTooSmall;
            };
        }
        return formatIpv6BytesInto(_.octets, dst) catch {
            return ResolveErr.BufferTooSmall;
        };
    }
}

// ============================================================================
// Lookup (Core DNS Lookup Result)
// ============================================================================

/// Result of a DNS query containing the original `Query`, matched `Record`s, and expiration deadline.
pub struct Lookup {
    query: Query = Query.new();
    records: std.ArrayListUnmanaged(Record) = std.ArrayListUnmanaged(Record).empty;
    valid_until_ms: u64 = MAX_TTL_MS;

    /// Construct an empty `Lookup` for `query` with `valid_until_ms`.
    pub static fn empty(query: Query, valid_until_ms: u64): Lookup {
        return Lookup {
            query: query,
            records: std.ArrayListUnmanaged(Record).empty,
            valid_until_ms: valid_until_ms,
        };
    }

    /// Construct a `Lookup` with a single `RData` and `MAX_TTL` expiration.
    pub static fn fromRdata(
        alloc: std.mem.Allocator,
        query: Query,
        rdata: RData,
        now_ms: u64,
    ): ResolveErr!Lookup {
        const rec = Record.fromRdata(query.getName(), MAX_TTL, rdata);
        let list = std.ArrayListUnmanaged(Record).empty;
        list.append(alloc, rec) catch {
            return ResolveErr.OutOfMemory;
        };
        return Lookup {
            query: query,
            records: list,
            valid_until_ms: now_ms + MAX_TTL_MS,
        };
    }

    /// Construct a `Lookup` cloning `recs` with `MAX_TTL` expiration from `now_ms`.
    pub static fn newWithMaxTtl(
        alloc: std.mem.Allocator,
        query: Query,
        recs: []const Record,
        now_ms: u64,
    ): ResolveErr!Lookup {
        return Lookup.newWithDeadline(alloc, query, recs, now_ms + MAX_TTL_MS);
    }

    /// Construct a `Lookup` cloning `recs` with an explicit `valid_until_ms` deadline.
    pub static fn newWithDeadline(
        alloc: std.mem.Allocator,
        query: Query,
        recs: []const Record,
        valid_until_ms: u64,
    ): ResolveErr!Lookup {
        let list = std.ArrayListUnmanaged(Record).empty;
        list.ensureTotalCapacity(alloc, recs.len) catch {
            return ResolveErr.OutOfMemory;
        };
        let i: usize = 0;
        while (i < recs.len) {
            const cloned = recs[i].clone(alloc) catch {
                let j: usize = 0;
                while (j < list.items.len) {
                    list.items[j].deinit(alloc);
                    j += 1;
                }
                list.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            list.appendAssumeCapacity(cloned);
            i += 1;
        }
        return Lookup {
            query: query,
            records: list,
            valid_until_ms: valid_until_ms,
        };
    }

    /// Construct a `Lookup` taking ownership of an existing `ArrayListUnmanaged(Record)`.
    pub static fn fromOwnedRecords(
        query: Query,
        recs: std.ArrayListUnmanaged(Record),
        valid_until_ms: u64,
    ): Lookup {
        return Lookup {
            query: query,
            records: recs,
            valid_until_ms: valid_until_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.records.items.len) {
            _.records.items[i].deinit(alloc);
            i += 1;
        }
        _.records.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ResolveErr!Lookup {
        return Lookup.newWithDeadline(alloc, _.query, _.records.items, _.valid_until_ms);
    }

    pub fn getQuery(): Query {
        return _.query;
    }

    pub fn validUntilMs(): u64 {
        return _.valid_until_ms;
    }

    pub fn isEmpty(): bool {
        return _.records.items.len == 0;
    }

    pub fn len(): usize {
        return _.records.items.len;
    }

    pub fn recordsSlice(): []const Record {
        return _.records.items;
    }

    pub fn iter(): LookupIter {
        return LookupIter {
            records: _.records.items,
            index: 0,
        };
    }

    pub fn recordIter(): LookupRecordIter {
        return LookupRecordIter {
            records: _.records.items,
            index: 0,
        };
    }

    /// Clone and append all records from `other`, choosing the sooner `valid_until_ms` deadline.
    pub fn append(alloc: std.mem.Allocator, other: *const Lookup): ResolveErr!Lookup {
        let combined = std.ArrayListUnmanaged(Record).empty;
        combined.ensureTotalCapacity(alloc, _.records.items.len + other.records.items.len) catch {
            return ResolveErr.OutOfMemory;
        };
        let i: usize = 0;
        while (i < _.records.items.len) {
            const c = _.records.items[i].clone(alloc) catch {
                let k: usize = 0;
                while (k < combined.items.len) {
                    combined.items[k].deinit(alloc);
                    k += 1;
                }
                combined.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            combined.appendAssumeCapacity(c);
            i += 1;
        }
        let j: usize = 0;
        while (j < other.records.items.len) {
            const c = other.records.items[j].clone(alloc) catch {
                let k: usize = 0;
                while (k < combined.items.len) {
                    combined.items[k].deinit(alloc);
                    k += 1;
                }
                combined.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            combined.appendAssumeCapacity(c);
            j += 1;
        }
        const deadline = if (_.valid_until_ms < other.valid_until_ms)
            _.valid_until_ms
        else
            other.valid_until_ms;
        return Lookup {
            query: _.query,
            records: combined,
            valid_until_ms: deadline,
        };
    }

    /// Rotate records in-place by `offset` positions (supporting `ResolverOpts.rotate`).
    pub fn rotateInPlace(*_, offset: usize) {
        const n = _.records.items.len;
        if (n <= 1) {
            return;
        }
        const shift = offset % n;
        if (shift == 0) {
            return;
        }
        // Standard 3-reverse in-place rotation.
        reverseRecords(_.records.items, 0, shift);
        reverseRecords(_.records.items, shift, n);
        reverseRecords(_.records.items, 0, n);
    }

    /// Return a new `Lookup` whose record TTLs are updated to `remaining_ttl_secs`.
    pub fn withUpdatedTtl(
        alloc: std.mem.Allocator,
        remaining_ttl_secs: u32,
        valid_until_ms: u64,
    ): ResolveErr!Lookup {
        let out = Lookup.newWithDeadline(alloc, _.query, _.records.items, valid_until_ms)?;
        let i: usize = 0;
        while (i < out.records.items.len) {
            out.records.items[i].setTtl(remaining_ttl_secs);
            i += 1;
        }
        return out;
    }
}

fn reverseRecords(items: []Record, start: usize, end: usize) {
    if (end <= start + 1) {
        return;
    }
    let lo = start;
    let hi = end - 1;
    while (lo < hi) {
        const tmp = items[lo];
        items[lo] = items[hi];
        items[hi] = tmp;
        lo += 1;
        hi -= 1;
    }
}

/// Borrowed iterator over `RData` values in a `Lookup`.
pub struct LookupIter {
    records: []const Record = EMPTY_RECORDS[0..];
    index: usize = 0;

    pub fn next(*_): RData? {
        while (_.index < _.records.len) {
            const idx = _.index;
            _.index += 1;
            if (rd := _.records[idx].rdata) {
                return rd;
            }
        }
        return null;
    }

    pub fn reset(*_) {
        _.index = 0;
    }
}

/// Borrowed iterator over `Record` entries in a `Lookup`.
pub struct LookupRecordIter {
    records: []const Record = EMPTY_RECORDS[0..];
    index: usize = 0;

    pub fn next(*_): (*const Record)? {
        if (_.index >= _.records.len) {
            return null;
        }
        const idx = _.index;
        _.index += 1;
        return &_.records[idx];
    }

    pub fn reset(*_) {
        _.index = 0;
    }
}

// ============================================================================
// LookupIp & LookupIpIter (Dual-Stack IP Lookup Result)
// ============================================================================

/// Result of a dual-stack A/AAAA IP lookup.
pub struct LookupIp {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): LookupIp {
        return LookupIp { inner: lookup };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ResolveErr!LookupIp {
        return LookupIp { inner: _.inner.clone(alloc)? };
    }

    pub fn getQuery(): Query {
        return _.inner.getQuery();
    }

    pub fn validUntilMs(): u64 {
        return _.inner.validUntilMs();
    }

    pub fn asLookup(*_): *const Lookup {
        return &_.inner;
    }

    pub fn isEmpty(): bool {
        return _.countIps() == 0;
    }

    pub fn iter(): LookupIpIter {
        return LookupIpIter {
            inner: _.inner.iter(),
        };
    }

    pub fn firstIp(): IpAddress? {
        let it = _.iter();
        return it.next();
    }

    pub fn countIps(): usize {
        let it = _.iter();
        let count: usize = 0;
        while (it.next() != null) {
            count += 1;
        }
        return count;
    }

    pub fn collectIps(alloc: std.mem.Allocator): ResolveErr!std.ArrayListUnmanaged(IpAddress) {
        let out = std.ArrayListUnmanaged(IpAddress).empty;
        let it = _.iter();
        while (ip := it.next()) {
            out.append(alloc, ip) catch {
                out.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
        }
        return out;
    }
}

/// Iterator yielding `IpAddress` values (A and AAAA) from a `Lookup`.
pub struct LookupIpIter {
    inner: LookupIter = LookupIter {};

    pub fn next(*_): IpAddress? {
        while (rd := _.inner.next()) {
            if (a_rec := rd.asA()) {
                return IpAddress.fromA(a_rec);
            }
            if (aaaa_rec := rd.asAAAA()) {
                return IpAddress.fromAAAA(aaaa_rec);
            }
        }
        return null;
    }
}

// ============================================================================
// Typed Lookup Wrappers (Ipv4, Ipv6, Reverse, MX, TXT, SRV, SOA, NS, TLSA, CAA, NAPTR)
// ============================================================================

/// Result of an `A` (IPv4) record lookup.
pub struct Ipv4Lookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): Ipv4Lookup { return Ipv4Lookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): Ipv4LookupIter { return Ipv4LookupIter { inner: _.inner.iter() }; }
    pub fn first(): A? { let it = _.iter(); return it.next(); }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct Ipv4LookupIter {
    inner: LookupIter = LookupIter {};
    pub fn next(*_): A? {
        while (rd := _.inner.next()) {
            if (v := rd.asA()) { return v; }
        }
        return null;
    }
}

/// Result of an `AAAA` (IPv6) record lookup.
pub struct Ipv6Lookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): Ipv6Lookup { return Ipv6Lookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): Ipv6LookupIter { return Ipv6LookupIter { inner: _.inner.iter() }; }
    pub fn first(): AAAA? { let it = _.iter(); return it.next(); }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct Ipv6LookupIter {
    inner: LookupIter = LookupIter {};
    pub fn next(*_): AAAA? {
        while (rd := _.inner.next()) {
            if (v := rd.asAAAA()) { return v; }
        }
        return null;
    }
}

/// Result of a reverse `PTR` record lookup.
pub struct ReverseLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): ReverseLookup { return ReverseLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): ReverseLookupIter { return ReverseLookupIter { inner: _.inner.iter() }; }
    pub fn first(): PTR? { let it = _.iter(); return it.next(); }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct ReverseLookupIter {
    inner: LookupIter = LookupIter {};
    pub fn next(*_): PTR? {
        while (rd := _.inner.next()) {
            if (v := rd.asPtr()) { return v; }
        }
        return null;
    }
}

/// Result of an `MX` mail-exchange record lookup.
pub struct MxLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): MxLookup { return MxLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): MxLookupIter { return MxLookupIter { inner: _.inner.iter() }; }
    pub fn first(): MX? { let it = _.iter(); return it.next(); }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct MxLookupIter {
    inner: LookupIter = LookupIter {};
    pub fn next(*_): MX? {
        while (rd := _.inner.next()) {
            if (v := rd.asMx()) { return v; }
        }
        return null;
    }
}

/// Result of a `TXT` record lookup.
pub struct TxtLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): TxtLookup { return TxtLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): TxtLookupIter { return TxtLookupIter { records: _.inner.recordsSlice(), index: 0 }; }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct TxtLookupIter {
    records: []const Record = EMPTY_RECORDS[0..];
    index: usize = 0;

    pub fn next(*_): (*const TXT)? {
        while (_.index < _.records.len) {
            const idx = _.index;
            _.index += 1;
            if (_.records[idx].rdata != null) {
                switch (_.records[idx].rdata.?) {
                    .TXT => |*t| { return t; },
                    else => {},
                }
            }
        }
        return null;
    }
}

/// Result of an `SRV` service record lookup (including any additional A/AAAA glue records).
pub struct SrvLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): SrvLookup { return SrvLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): SrvLookupIter { return SrvLookupIter { inner: _.inner.iter() }; }
    pub fn ipIter(): LookupIpIter { return LookupIpIter { inner: _.inner.iter() }; }
    pub fn first(): SRV? { let it = _.iter(); return it.next(); }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct SrvLookupIter {
    inner: LookupIter = LookupIter {};
    pub fn next(*_): SRV? {
        while (rd := _.inner.next()) {
            if (v := rd.asSrv()) { return v; }
        }
        return null;
    }
}

/// Result of an `SOA` start-of-authority record lookup.
pub struct SoaLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): SoaLookup { return SoaLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): SoaLookupIter { return SoaLookupIter { inner: _.inner.iter() }; }
    pub fn first(): SOA? { let it = _.iter(); return it.next(); }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct SoaLookupIter {
    inner: LookupIter = LookupIter {};
    pub fn next(*_): SOA? {
        while (rd := _.inner.next()) {
            if (v := rd.asSoa()) { return v; }
        }
        return null;
    }
}

/// Result of an `NS` nameserver record lookup.
pub struct NsLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): NsLookup { return NsLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): NsLookupIter { return NsLookupIter { inner: _.inner.iter() }; }
    pub fn first(): NS? { let it = _.iter(); return it.next(); }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct NsLookupIter {
    inner: LookupIter = LookupIter {};
    pub fn next(*_): NS? {
        while (rd := _.inner.next()) {
            if (v := rd.asNs()) { return v; }
        }
        return null;
    }
}

/// Result of a `TLSA` DANE certificate association record lookup.
pub struct TlsaLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): TlsaLookup { return TlsaLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): TlsaLookupIter { return TlsaLookupIter { records: _.inner.recordsSlice(), index: 0 }; }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct TlsaLookupIter {
    records: []const Record = EMPTY_RECORDS[0..];
    index: usize = 0;

    pub fn next(*_): (*const TLSA)? {
        while (_.index < _.records.len) {
            const idx = _.index;
            _.index += 1;
            if (_.records[idx].rdata != null) {
                switch (_.records[idx].rdata.?) {
                    .TLSA => |*t| { return t; },
                    else => {},
                }
            }
        }
        return null;
    }
}

/// Result of a `CAA` certification authority authorization record lookup.
pub struct CaaLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): CaaLookup { return CaaLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): CaaLookupIter { return CaaLookupIter { records: _.inner.recordsSlice(), index: 0 }; }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct CaaLookupIter {
    records: []const Record = EMPTY_RECORDS[0..];
    index: usize = 0;

    pub fn next(*_): (*const CAA)? {
        while (_.index < _.records.len) {
            const idx = _.index;
            _.index += 1;
            if (_.records[idx].rdata != null) {
                switch (_.records[idx].rdata.?) {
                    .CAA => |*c| { return c; },
                    else => {},
                }
            }
        }
        return null;
    }
}

/// Result of a `NAPTR` naming authority pointer record lookup.
pub struct NaptrLookup {
    inner: Lookup = Lookup.empty(Query.new(), MAX_TTL_MS);

    pub static fn fromLookup(lookup: Lookup): NaptrLookup { return NaptrLookup { inner: lookup }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getQuery(): Query { return _.inner.getQuery(); }
    pub fn validUntilMs(): u64 { return _.inner.validUntilMs(); }
    pub fn asLookup(*_): *const Lookup { return &_.inner; }
    pub fn iter(): NaptrLookupIter { return NaptrLookupIter { records: _.inner.recordsSlice(), index: 0 }; }
    pub fn count(): usize {
        let it = _.iter();
        let c: usize = 0;
        while (it.next() != null) { c += 1; }
        return c;
    }
}

pub struct NaptrLookupIter {
    records: []const Record = EMPTY_RECORDS[0..];
    index: usize = 0;

    pub fn next(*_): (*const NAPTR)? {
        while (_.index < _.records.len) {
            const idx = _.index;
            _.index += 1;
            if (_.records[idx].rdata != null) {
                switch (_.records[idx].rdata.?) {
                    .NAPTR => |*n| { return n; },
                    else => {},
                }
            }
        }
        return null;
    }
}
