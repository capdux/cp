// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/resource.rs, src/rr/rr_set.rs)
// DNS Resource Record (`Record`), RRset (`RecordSet`), and Zone RRset collection (`RrsetMap`).

import { ProtoErr, fmtU64Into, fmtStrInto } from "./error.cp";
import { BinEncoder, BinDecoder, EncodeMode } from "./serialize_binary.cp";
import { Name, LowerName } from "./rr_domain.cp";
import { DNSClass, RecordType, RrKey } from "./rr_types.cp";
import { Proof } from "./rr_dnssec_types.cp";
import { RData } from "./rr_record_data.cp";

import { ManagedVec } from "cap:col";
const std = @import("std");

/// A DNS Resource Record (RFC 1035 §3.2.1): `(NAME, TYPE, CLASS, TTL, RDATA)` plus DNSSEC `Proof`.
pub struct Record {
    name_labels: Name = Name.root();
    rr_type: RecordType = RecordType.ZERO;
    dns_class: DNSClass = DNSClass.IN;
    ttl: u32 = 0;
    rdata: RData? = null;
    proof: Proof = Proof.Indeterminate;

    pub static fn new(): Record {
        return Record {};
    }

    pub static fn with(name: Name, record_type: RecordType, ttl: u32): Record {
        return Record {
            name_labels: name,
            rr_type: record_type,
            dns_class: DNSClass.IN,
            ttl: ttl,
            rdata: null,
            proof: Proof.Indeterminate,
        };
    }

    pub static fn fromRdata(name: Name, ttl: u32, rdata: RData): Record {
        return Record {
            name_labels: name,
            rr_type: rdata.recordType(),
            dns_class: DNSClass.IN,
            ttl: ttl,
            rdata: rdata,
            proof: Proof.Indeterminate,
        };
    }

    /// Create a zero-RDATA update record (RFC 2136 Dynamic Update).
    pub static fn update0(name: Name, ttl: u32, record_type: RecordType): Record {
        return Record {
            name_labels: name,
            rr_type: record_type,
            dns_class: DNSClass.IN,
            ttl: ttl,
            rdata: RData.zero(),
            proof: Proof.Indeterminate,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.rdata != null) {
            _.rdata.?.deinit(alloc);
            _.rdata = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!Record {
        let cloned_rdata: RData? = null;
        if (rd := _.rdata) {
            cloned_rdata = rd.clone(alloc)?;
        }
        return Record {
            name_labels: _.name_labels,
            rr_type: _.rr_type,
            dns_class: _.dns_class,
            ttl: _.ttl,
            rdata: cloned_rdata,
            proof: _.proof,
        };
    }

    // --- Accessors & Mutators ---
    pub fn getName(): Name { return _.name_labels; }
    pub fn getRecordType(): RecordType { return _.rr_type; }
    pub fn getDnsClass(): DNSClass { return _.dns_class; }
    pub fn getTtl(): u32 { return _.ttl; }
    pub fn getProof(): Proof { return _.proof; }

    pub fn data(*_): (*const RData)? {
        if (_.rdata != null) {
            return &_.rdata.?;
        }
        return null;
    }

    pub fn setName(*_, name: Name) { _.name_labels = name; }
    pub fn setRecordType(*_, rt: RecordType) { _.rr_type = rt; }
    pub fn setDnsClass(*_, cls: DNSClass) { _.dns_class = cls; }
    pub fn setTtl(*_, ttl: u32) { _.ttl = ttl; }
    pub fn setProof(*_, proof: Proof) { _.proof = proof; }

    pub fn setData(*_, alloc: std.mem.Allocator, rdata: RData?) {
        if (_.rdata != null) {
            _.rdata.?.deinit(alloc);
        }
        if (rd := rdata) {
            _.rr_type = rd.recordType();
            _.rdata = rd;
        } else {
            _.rdata = null;
        }
    }

    pub fn isDnssec(): bool {
        return _.rr_type.isDnssec();
    }

    pub fn isEmpty(): bool {
        if (rd := _.rdata) {
            return rd.isZero();
        }
        return true;
    }

    pub fn key(): RrKey {
        return RrKey.fromName(_.name_labels, _.rr_type);
    }

    /// Emit this Resource Record in DNS wire format (`NAME | TYPE | CLASS | TTL | RDLENGTH | RDATA`).
    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        _.name_labels.emit(encoder)?;
        _.rr_type.emit(encoder)?;
        _.dns_class.emit(encoder)?;
        encoder.emitU32(_.ttl)?;
        const len_place = encoder.placeU16()?;
        if (rd := _.rdata) {
            rd.emit(encoder)?;
        }
        * = encoder.patchLenU16(len_place)?;
    }

    /// Emit this record in RFC 4034 §6.2 canonical signing form with explicit owner name & original TTL.
    pub fn emitCanonicalForSigning(
        encoder: *BinEncoder,
        owner_override: Name,
        original_ttl: u32,
    ): ProtoErr!void {
        const prev_mode = encoder.getMode();
        const prev_canon = encoder.isCanonicalNames();
        encoder.setMode(EncodeMode.Signing);
        encoder.setCanonicalNames(true);
        defer {
            encoder.setMode(prev_mode);
            encoder.setCanonicalNames(prev_canon);
        }

        owner_override.emitAsCanonical(encoder, true)?;
        _.rr_type.emit(encoder)?;
        _.dns_class.emit(encoder)?;
        encoder.emitU32(original_ttl)?;
        const len_place = encoder.placeU16()?;
        if (rd := _.rdata) {
            rd.emit(encoder)?;
        }
        * = encoder.patchLenU16(len_place)?;
    }

    /// Decode a DNS Resource Record from `decoder` (handles EDNS0 OPT pseudo-RR per RFC 6891).
    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder): ProtoErr!Record {
        const name = Name.read(decoder)?;
        const record_type = RecordType.read(decoder)?;
        const dns_class = if (record_type.equals(RecordType.OPT))
            DNSClass.readForOpt(decoder)?
        else
            DNSClass.read(decoder)?;
        const ttl = (decoder.readU32()?).unverified();
        const rdata_len = (decoder.readU16()?).unverified() as usize;

        if (record_type.equals(RecordType.OPT) && !name.isRoot()) {
            return error.EdnsNameNotRoot;
        }

        const rdata = RData.read(alloc, record_type, decoder, rdata_len)?;
        return Record {
            name_labels: name,
            rr_type: record_type,
            dns_class: dns_class,
            ttl: ttl,
            rdata: rdata,
            proof: Proof.Indeterminate,
        };
    }

    /// Format this record in BIND zone presentation format (`NAME TTL CLASS TYPE RDATA`).
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        const name_s = _.name_labels.formatInto(dst[pos..dst.len])?;
        pos += name_s.len;
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.ttl as u64);
        pos = fmtStrInto(dst, pos, " ");
        const cls_s = _.dns_class.formatInto(dst[pos..dst.len])?;
        pos += cls_s.len;
        pos = fmtStrInto(dst, pos, " ");
        const rt_s = _.rr_type.formatInto(dst[pos..dst.len])?;
        pos += rt_s.len;
        if (rd := _.rdata) {
            if (!rd.isZero()) {
                pos = fmtStrInto(dst, pos, " ");
                const rd_s = rd.formatInto(dst[pos..dst.len])?;
                pos += rd_s.len;
            }
        }
        return dst[0..pos];
    }

    /// Semantic equality check (ignoring TTL and Proof for RRset deduplication if needed; `equals` checks full fields).
    pub fn equals(other: Record): bool {
        if (_.ttl != other.ttl
            || !_.rr_type.equals(other.rr_type)
            || !_.dns_class.equals(other.dns_class)
            || !_.name_labels.eqIgnoreCase(other.name_labels))
        {
            return false;
        }
        return _.rdataEquals(other);
    }

    /// Compare only owner name, class, type, and RDATA (ignoring TTL — used for RFC 2136 / RRset deduplication).
    pub fn rdataEquals(other: Record): bool {
        if (!_.rr_type.equals(other.rr_type)
            || !_.dns_class.equals(other.dns_class)
            || !_.name_labels.eqIgnoreCase(other.name_labels))
        {
            return false;
        }
        if (a := _.rdata) {
            if (b := other.rdata) {
                return a.equals(b);
            }
            return a.isZero();
        }
        if (b := other.rdata) {
            return b.isZero();
        }
        return true;
    }

    /// RFC 4034 §6.3 canonical ordering between two records.
    pub fn cmpCanonical(alloc: std.mem.Allocator, other: Record): ProtoErr!i32 {
        const nc = _.name_labels.cmpCanonical(other.name_labels);
        if (nc != 0) { return nc; }
        const tc = _.rr_type.cmp(other.rr_type);
        if (tc != 0) { return tc; }
        const cc = _.dns_class.cmp(other.dns_class);
        if (cc != 0) { return cc; }
        if (a := _.rdata) {
            if (b := other.rdata) {
                return a.cmpCanonical(alloc, b);
            }
            return 1;
        }
        if (other.rdata != null) {
            return -1;
        }
        return 0;
    }
}

// ============================================================================
// RecordSet (RRset) — Collection of Resource Records sharing (Name, Type, Class)
// ============================================================================

/// A DNS RRset: all records sharing `(name, record_type, dns_class)` plus covering `RRSIG`s.
pub struct RecordSet {
    name: Name = Name.root();
    record_type: RecordType = RecordType.ZERO;
    dns_class: DNSClass = DNSClass.IN;
    ttl: u32 = 0;
    records: ManagedVec<Record>? = null;
    rrsigs: ManagedVec<Record>? = null;
    serial: u32 = 0;

    pub static fn init(name: Name, record_type: RecordType, serial: u32): RecordSet {
        return RecordSet {
            name: name,
            record_type: record_type,
            dns_class: DNSClass.IN,
            ttl: 0,
            serial: serial,
        };
    }

    pub static fn withTtl(name: Name, record_type: RecordType, ttl: u32): RecordSet {
        return RecordSet {
            name: name,
            record_type: record_type,
            dns_class: DNSClass.IN,
            ttl: ttl,
            serial: 0,
        };
    }

    pub static fn fromRecord(alloc: std.mem.Allocator, record: Record): ProtoErr!RecordSet {
        let rrset = RecordSet {
            name: record.name_labels,
            record_type: record.rr_type,
            dns_class: record.dns_class,
            ttl: record.ttl,
            serial: 0,
        };
        errdefer rrset.deinit(alloc);
        * = rrset.insert(alloc, record, 0)?;
        return rrset;
    }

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
        if (_.rrsigs != null) {
            let i: usize = 0;
            while (i < _.rrsigs.?.items.len) {
                _.rrsigs.?.items[i].deinit(alloc);
                i += 1;
            }
            _.rrsigs.?.deinit();
            _.rrsigs = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!RecordSet {
        let copy = RecordSet {
            name: _.name,
            record_type: _.record_type,
            dns_class: _.dns_class,
            ttl: _.ttl,
            serial: _.serial,
        };
        errdefer copy.deinit(alloc);
        if (_.records != null) {
            let i: usize = 0;
            while (i < _.records.?.items.len) {
                const rec = _.records.?.items[i].clone(alloc)?;
                if (copy.records == null) {
                    copy.records = ManagedVec<Record>.init(alloc);
                }
                copy.records.?.push(rec) catch {
                    let tmp = rec;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                i += 1;
            }
        }
        if (_.rrsigs != null) {
            let i: usize = 0;
            while (i < _.rrsigs.?.items.len) {
                const sig = _.rrsigs.?.items[i].clone(alloc)?;
                if (copy.rrsigs == null) {
                    copy.rrsigs = ManagedVec<Record>.init(alloc);
                }
                copy.rrsigs.?.push(sig) catch {
                    let tmp = sig;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                i += 1;
            }
        }
        return copy;
    }

    pub fn getName(): Name { return _.name; }
    pub fn getRecordType(): RecordType { return _.record_type; }
    pub fn getDnsClass(): DNSClass { return _.dns_class; }
    pub fn getTtl(): u32 { return _.ttl; }
    pub fn getSerial(): u32 { return _.serial; }
    pub fn setDnsClass(*_, cls: DNSClass) { _.dns_class = cls; }
    pub fn setTtl(*_, ttl: u32) { _.ttl = ttl; }
    pub fn isEmpty(): bool { return _.len() == 0; }
    pub fn len(): usize {
        if (_.records == null) { return 0; }
        return _.records.?.items.len;
    }
    pub fn rrsigCount(): usize {
        if (_.rrsigs == null) { return 0; }
        return _.rrsigs.?.items.len;
    }
    pub fn recordsSlice(): []const Record {
        if (_.records == null) { return &.{}; }
        return _.records.?.items;
    }
    pub fn rrsigsSlice(): []const Record {
        if (_.rrsigs == null) { return &.{}; }
        return _.rrsigs.?.items;
    }
    pub fn key(): RrKey { return RrKey.fromName(_.name, _.record_type); }

    /// Insert a record into this RRset with RFC 2136 deduplication and singleton (SOA/CNAME) replacement.
    /// Returns `true` if the RRset was modified.
    pub fn insert(*_, alloc: std.mem.Allocator, record: Record, serial: u32): ProtoErr!bool {
        if (!record.name_labels.eqIgnoreCase(_.name) || !record.rr_type.equals(_.record_type)) {
            return false;
        }
        if (_.records == null) {
            _.records = ManagedVec<Record>.init(alloc);
        }
        // RFC 2181 §5.2: All records in an RRset share the same TTL; adopt the new TTL if lower or first.
        if (_.records.?.items.len == 0 || record.ttl < _.ttl) {
            _.ttl = record.ttl;
        }
        if (serial > _.serial) {
            _.serial = serial;
        }

        // Singleton record types (SOA, CNAME) replace any existing record.
        if (_.record_type.isSoa() || _.record_type.isCname()) {
            let copy = record.clone(alloc)?;
            copy.ttl = _.ttl;
            let i: usize = 0;
            while (i < _.records.?.items.len) {
                _.records.?.items[i].deinit(alloc);
                i += 1;
            }
            _.records.?.clearRetainingCapacity();
            _.records.?.push(copy) catch {
                copy.deinit(alloc);
                return error.OutOfMemory;
            };
            return true;
        }

        // Check for duplicate RDATA
        let i: usize = 0;
        while (i < _.records.?.items.len) {
            if (_.records.?.items[i].rdataEquals(record)) {
                _.records.?.items[i].ttl = _.ttl;
                return false;
            }
            i += 1;
        }

        let copy = record.clone(alloc)?;
        copy.ttl = _.ttl;
        _.records.?.push(copy) catch {
            copy.deinit(alloc);
            return error.OutOfMemory;
        };
        return true;
    }

    /// Remove a matching record (by RDATA) from this RRset. Returns `true` if removed.
    pub fn remove(*_, alloc: std.mem.Allocator, target: Record): bool {
        if (_.records == null) { return false; }
        let i: usize = 0;
        while (i < _.records.?.items.len) {
            if (_.records.?.items[i].rdataEquals(target)) {
                _.records.?.items[i].deinit(alloc);
                * = _.records.?.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Attach a covering `RRSIG` record to this RRset.
    pub fn insertRrsig(*_, alloc: std.mem.Allocator, rrsig_rec: Record): ProtoErr!void {
        if (!rrsig_rec.rr_type.equals(RecordType.RRSIG)) {
            return error.InvalidSignature;
        }
        if (_.rrsigs == null) {
            _.rrsigs = ManagedVec<Record>.init(alloc);
        }
        let copy = rrsig_rec.clone(alloc)?;
        _.rrsigs.?.push(copy) catch {
            copy.deinit(alloc);
            return error.OutOfMemory;
        };
    }

    pub fn clearRrsigs(*_, alloc: std.mem.Allocator) {
        if (_.rrsigs == null) { return; }
        let i: usize = 0;
        while (i < _.rrsigs.?.items.len) {
            _.rrsigs.?.items[i].deinit(alloc);
            i += 1;
        }
        _.rrsigs.?.clearRetainingCapacity();
    }

    /// Sort records in this RRset into RFC 4034 §6.3 canonical RDATA wire order.
    pub fn sortCanonical(*_, alloc: std.mem.Allocator): ProtoErr!void {
        if (_.records == null) { return; }
        const n = _.records.?.items.len;
        if (n <= 1) { return; }
        let i: usize = 1;
        while (i < n) {
            let j = i;
            while (j > 0) {
                const cmp = _.records.?.items[j - 1].cmpCanonical(alloc, _.records.?.items[j])?;
                if (cmp <= 0) { break; }
                const tmp = _.records.?.items[j - 1];
                _.records.?.items[j - 1] = _.records.?.items[j];
                _.records.?.items[j] = tmp;
                j -= 1;
            }
            i += 1;
        }
    }

    /// Emit all records (and optionally RRSIGs) in this RRset to `encoder`.
    pub fn emitAll(encoder: *BinEncoder, include_rrsigs: bool): ProtoErr!void {
        if (_.records != null) {
            let i: usize = 0;
            while (i < _.records.?.items.len) {
                _.records.?.items[i].emit(encoder)?;
                i += 1;
            }
        }
        if (include_rrsigs && _.rrsigs != null) {
            let i: usize = 0;
            while (i < _.rrsigs.?.items.len) {
                _.rrsigs.?.items[i].emit(encoder)?;
                i += 1;
            }
        }
    }
}

// ============================================================================
// RrsetMap — Zone / Authority RRset Collection keyed by RrKey
// ============================================================================

pub struct RrsetEntry {
    key: RrKey;
    rrset: RecordSet;
}

/// Ordered collection of `RecordSet`s indexed by `RrKey` (used by `ZoneParser` and authorities).
pub struct RrsetMap {
    entries: ManagedVec<RrsetEntry>? = null;

    pub static fn empty(): RrsetMap {
        return RrsetMap {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entries != null) {
            let i: usize = 0;
            while (i < _.entries.?.items.len) {
                _.entries.?.items[i].rrset.deinit(alloc);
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
    pub fn isEmpty(): bool { return _.len() == 0; }
    pub fn items(): []const RrsetEntry {
        if (_.entries == null) { return &.{}; }
        return _.entries.?.items;
    }

    pub fn getIndex(key: RrKey): usize? {
        if (_.entries == null) { return null; }
        let i: usize = 0;
        while (i < _.entries.?.items.len) {
            if (_.entries.?.items[i].key.equals(key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn get(*_, key: RrKey): (*const RecordSet)? {
        if (idx := _.getIndex(key)) {
            return &_.entries.?.items[idx].rrset;
        }
        return null;
    }

    pub fn getByNameAndType(*_, name: Name, rt: RecordType): (*const RecordSet)? {
        return _.get(RrKey.fromName(name, rt));
    }

    /// Insert a single `Record` into the matching `RecordSet`, creating a new `RecordSet` if absent.
    pub fn insertRecord(*_, alloc: std.mem.Allocator, record: Record, serial: u32): ProtoErr!bool {
        const k = record.key();
        if (idx := _.getIndex(k)) {
            return _.entries.?.items[idx].rrset.insert(alloc, record, serial);
        }
        let rrset = RecordSet.init(record.name_labels, record.rr_type, serial);
        rrset.setDnsClass(record.dns_class);
        errdefer rrset.deinit(alloc);
        const added = rrset.insert(alloc, record, serial)?;
        if (_.entries == null) {
            _.entries = ManagedVec<RrsetEntry>.init(alloc);
        }
        _.entries.?.push(RrsetEntry { key: k, rrset: rrset }) catch {
            rrset.deinit(alloc);
            return error.OutOfMemory;
        };
        return added;
    }

    /// Count total individual records across all RRsets in this map.
    pub fn totalRecordCount(): usize {
        if (_.entries == null) { return 0; }
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.entries.?.items.len) {
            total += _.entries.?.items[i].rrset.len();
            i += 1;
        }
        return total;
    }
}

// ============================================================================
// Record Query Matching, TTL Decay, RFC 2136 Dynamic Updates & Authoritative Lookup
// ============================================================================

/// Decrement a record's TTL by `elapsed_secs`, saturating at 0. Returns `true` if expired (TTL == 0).
pub fn recordDecrementTtl(rec: *Record, elapsed_secs: u32): bool {
    if (elapsed_secs >= rec.ttl) {
        rec.ttl = 0;
        return true;
    }
    rec.ttl -= elapsed_secs;
    return false;
}

/// Returns true if `rec` matches a DNS query `(qname, qtype, qclass)` (handling `ANY` wildcards).
pub fn recordMatchesQuery(rec: *const Record, qname: Name, qtype: RecordType, qclass: DNSClass): bool {
    if (!rec.name_labels.eqIgnoreCase(qname)) {
        return false;
    }
    if (!qclass.equals(DNSClass.ANY) && !rec.dns_class.equals(qclass)) {
        return false;
    }
    if (!qtype.isAny() && !rec.rr_type.equals(qtype)) {
        return false;
    }
    return true;
}

/// Apply an RFC 2136 Dynamic Update record to an `RrsetMap`:
/// - `CLASS == IN/CH/HS`: add RR to RRset (RFC 2136 §2.5.1)
/// - `CLASS == ANY, RDLENGTH == 0, TYPE == ANY`: delete all RRsets at owner name (RFC 2136 §2.5.3)
/// - `CLASS == ANY, RDLENGTH == 0, TYPE != ANY`: delete specific RRset (RFC 2136 §2.5.2)
/// - `CLASS == NONE`: delete specific RR matching RDATA (RFC 2136 §2.5.4)
pub fn applyRfc2136Update(
    alloc: std.mem.Allocator,
    map: *RrsetMap,
    update_rec: Record,
    serial: u32,
): ProtoErr!bool {
    const cls = update_rec.getDnsClass();
    const rt = update_rec.getRecordType();
    const owner = update_rec.getName();

    if (cls.equals(DNSClass.ANY)) {
        if (rt.isAny()) {
            return removeAllAtName(alloc, map, owner);
        }
        return removeRrsetByKey(alloc, map, RrKey.fromName(owner, rt));
    }

    if (cls.equals(DNSClass.NONE)) {
        const k = RrKey.fromName(owner, rt);
        if (idx := map.getIndex(k)) {
            let target = update_rec.clone(alloc)?;
            defer target.deinit(alloc);
            target.setDnsClass(map.entries.?.items[idx].rrset.getDnsClass());
            const removed = map.entries.?.items[idx].rrset.remove(alloc, target);
            if (map.entries.?.items[idx].rrset.isEmpty()) {
                * = removeRrsetByIndex(alloc, map, idx);
            }
            return removed;
        }
        return false;
    }

    return map.insertRecord(alloc, update_rec, serial);
}

/// Check an RFC 2136 §2.4 prerequisite record against an `RrsetMap`.
pub fn checkRfc2136Prerequisite(map: *RrsetMap, prereq: Record): bool {
    const cls = prereq.getDnsClass();
    const rt = prereq.getRecordType();
    const owner = prereq.getName();

    if (cls.equals(DNSClass.ANY)) {
        if (rt.isAny()) {
            // Name is in use
            return hasAnyAtName(map, owner);
        }
        // RRset exists (value independent)
        return map.getByNameAndType(owner, rt) != null;
    }

    if (cls.equals(DNSClass.NONE)) {
        if (rt.isAny()) {
            // Name is not in use
            return !hasAnyAtName(map, owner);
        }
        // RRset does not exist
        return map.getByNameAndType(owner, rt) == null;
    }

    // Specific RR exists (value dependent)
    if (rrset := map.getByNameAndType(owner, rt)) {
        const recs = rrset.recordsSlice();
        let i: usize = 0;
        while (i < recs.len) {
            if (recs[i].rdataEquals(prereq)) {
                return true;
            }
            i += 1;
        }
    }
    return false;
}

/// Returns true if any RRset exists in `map` at `owner`.
pub fn hasAnyAtName(map: *const RrsetMap, owner: Name): bool {
    if (map.entries == null) { return false; }
    let i: usize = 0;
    while (i < map.entries.?.items.len) {
        if (map.entries.?.items[i].rrset.getName().eqIgnoreCase(owner)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn removeRrsetByIndex(alloc: std.mem.Allocator, map: *RrsetMap, idx: usize): bool {
    if (map.entries == null || idx >= map.entries.?.items.len) { return false; }
    map.entries.?.items[idx].rrset.deinit(alloc);
    * = map.entries.?.orderedRemove(idx);
    return true;
}

/// Remove an entire RRset by `RrKey`. Returns `true` if removed.
pub fn removeRrsetByKey(alloc: std.mem.Allocator, map: *RrsetMap, key: RrKey): bool {
    if (idx := map.getIndex(key)) {
        return removeRrsetByIndex(alloc, map, idx);
    }
    return false;
}

/// Remove all RRsets sharing `owner` name. Returns `true` if any were removed.
pub fn removeAllAtName(alloc: std.mem.Allocator, map: *RrsetMap, owner: Name): bool {
    if (map.entries == null) { return false; }
    let removed_any = false;
    let i: usize = 0;
    while (i < map.entries.?.items.len) {
        if (map.entries.?.items[i].rrset.getName().eqIgnoreCase(owner)) {
            * = removeRrsetByIndex(alloc, map, i);
            removed_any = true;
        } else {
            i += 1;
        }
    }
    return removed_any;
}

/// Authoritative RFC 4592 wildcard lookup in `map` for `(qname, qtype)` within `zone_origin`.
/// Walks up parent labels checking `*.<ancestor>` until reaching `zone_origin`.
pub fn lookupWildcardRrset(
    map: *RrsetMap,
    zone_origin: Name,
    qname: Name,
    qtype: RecordType,
): (*const RecordSet)? {
    if (!zone_origin.zoneOf(qname)) {
        return null;
    }
    let ancestor = qname.baseName();
    while (zone_origin.zoneOf(ancestor)) {
        const wc = ancestor.prependWildcard() catch return null;
        if (rrset := map.getByNameAndType(wc, qtype)) {
            return rrset;
        }
        if (ancestor.eqIgnoreCase(zone_origin) || ancestor.isRoot()) {
            break;
        }
        ancestor = ancestor.baseName();
    }
    return null;
}

/// Collect all `A` and `AAAA` glue records for `target_name` from `map` into an allocated list.
pub fn collectGlueRecords(
    alloc: std.mem.Allocator,
    map: *RrsetMap,
    target_name: Name,
): ProtoErr!ManagedVec<Record> {
    let out = ManagedVec<Record>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) { out.items[k].deinit(alloc); k += 1; }
    }

    if (a_set := map.getByNameAndType(target_name, RecordType.A)) {
        const recs = a_set.recordsSlice();
        let i: usize = 0;
        while (i < recs.len) {
            const c = recs[i].clone(alloc)?;
            out.push(c) catch {
                let tmp = c;
                tmp.deinit(alloc);
                return error.OutOfMemory;
            };
            i += 1;
        }
    }
    if (aaaa_set := map.getByNameAndType(target_name, RecordType.AAAA)) {
        const recs = aaaa_set.recordsSlice();
        let i: usize = 0;
        while (i < recs.len) {
            const c = recs[i].clone(alloc)?;
            out.push(c) catch {
                let tmp = c;
                tmp.deinit(alloc);
                return error.OutOfMemory;
            };
            i += 1;
        }
    }
    return out;
}

/// Return all `RrKey`s in `map` sorted in RFC 4034 §6.1 canonical DNS order.
pub fn sortedRrsetKeysAlloc(alloc: std.mem.Allocator, map: *const RrsetMap): ProtoErr![]RrKey {
    const n = map.len();
    let keys = unsafe { alloc.alloc(RrKey, n) } catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < n) {
        keys[i] = map.entries.?.items[i].key;
        i += 1;
    }
    let s: usize = 1;
    while (s < keys.len) {
        let j = s;
        while (j > 0 && keys[j - 1].cmp(keys[j]) > 0) {
            const tmp = keys[j - 1];
            keys[j - 1] = keys[j];
            keys[j] = tmp;
            j -= 1;
        }
        s += 1;
    }
    return keys;
}
