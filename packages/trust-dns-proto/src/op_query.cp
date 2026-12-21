// Source: crates.io/trust-dns-proto@0.23.2 (src/op/query.rs, src/op/lower_query.rs, src/op/edns.rs)
// DNS Question section (`Query`, `LowerQuery`) and EDNS0 (`Edns`, `EdnsFlags`, OPT pseudo-RR conversion).

import { bytesEq, readU16BE, writeU16BE } from "cap:bin";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { BinEncoder, BinDecoder } from "./serialize_binary.cp";
import { Name, LowerName } from "./rr_domain.cp";
import { DNSClass, RecordType } from "./rr_types.cp";
import {
    OPT,
    EdnsCode,
    EdnsOption,
    ClientSubnet,
    EdnsKeepalive,
} from "./rr_rdata_ext.cp";
import { RData } from "./rr_record_data.cp";
import { Record } from "./rr_resource.cp";
import { ExtendedDnsErrorCode } from "./op_header.cp";

const std = @import("std");

/// Standard DNS UDP payload size without EDNS0 (RFC 1035).
pub const MIN_EDNS_PAYLOAD_SIZE: u16 = 512;
/// Recommended default EDNS0 UDP payload size (RFC 6891 / DNS Flag Day 2020 = 1232 bytes).
pub const DEFAULT_EDNS_PAYLOAD_SIZE: u16 = 1232;
/// Maximum EDNS0 UDP payload size (4096 bytes typical upper bound).
pub const MAX_RECOMMENDED_EDNS_PAYLOAD: u16 = 4096;
/// Current EDNS version (RFC 6891 §6.1.3 = 0).
pub const EDNS_VERSION_ZERO: u8 = 0;
/// DNSSEC OK (DO) bit in the 16-bit EDNS0 Z-flags field (RFC 3225 / RFC 4035).
pub const EDNS_FLAG_DO: u16 = 0x8000;
/// Compact Answers OK (CO) bit (draft-ietf-dnsop-compact-denial-of-existence).
pub const EDNS_FLAG_CO: u16 = 0x4000;
/// mDNS unicast-response (QU) bit in QCLASS high bit (RFC 6762 §5.4).
pub const MDNS_UNICAST_RESPONSE_BIT: u16 = 0x8000;

// ============================================================================
// Query (RFC 1035 §4.1.2 Question Section Entry)
// ============================================================================

/// DNS Question section entry: `(QNAME, QTYPE, QCLASS)` plus optional mDNS QU flag.
@[Copy, Clone, Debug]
pub struct Query {
    name: Name = Name.root();
    query_type: RecordType = RecordType.A;
    query_class: DNSClass = DNSClass.IN;
    mdns_unicast_response: bool = false;

    /// Create a default query (root `.`, `A`, `IN`).
    pub static fn new(): Query {
        return Query {};
    }

    /// Create a query for `(name, query_type)` with class `IN`.
    pub static fn query(name: Name, query_type: RecordType): Query {
        return Query {
            name: name,
            query_type: query_type,
            query_class: DNSClass.IN,
            mdns_unicast_response: false,
        };
    }

    /// Create a query with explicit name, type, and class.
    pub static fn init(name: Name, query_type: RecordType, query_class: DNSClass): Query {
        return Query {
            name: name,
            query_type: query_type,
            query_class: query_class,
            mdns_unicast_response: false,
        };
    }

    /// Create a query from an ASCII domain name string and record type.
    pub static fn fromAscii(name_str: []const u8, query_type: RecordType): ProtoErr!Query {
        const parsed = Name.fromAscii(name_str)?;
        return Query.query(parsed, query_type);
    }

    // --- Accessors ---
    pub fn getName(): Name { return _.name; }
    pub fn getQueryType(): RecordType { return _.query_type; }
    pub fn getQueryClass(): DNSClass { return _.query_class; }
    pub fn isMdnsUnicastResponse(): bool { return _.mdns_unicast_response; }

    // --- Mutators ---
    pub fn setName(*_, name: Name) { _.name = name; }
    pub fn setQueryType(*_, rt: RecordType) { _.query_type = rt; }
    pub fn setQueryClass(*_, cls: DNSClass) { _.query_class = cls; }
    pub fn setMdnsUnicastResponse(*_, qu: bool) { _.mdns_unicast_response = qu; }

    /// Convert to a canonical lowercase `LowerQuery` suitable for hash-keyed lookups and caching.
    pub fn toLower(): LowerQuery {
        return LowerQuery.fromQuery(_);
    }

    /// Compute the uncompressed wire size of this Query entry (`QNAME + 2B QTYPE + 2B QCLASS`).
    pub fn wireLen(): usize {
        return _.name.wireLen() + 4;
    }

    /// Emit the Query entry to a `BinEncoder` (RFC 1035 §4.1.2).
    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        _.name.emit(encoder)?;
        encoder.emitU16(_.query_type.toU16())?;
        let cls_raw = _.query_class.toU16();
        if (_.mdns_unicast_response) {
            cls_raw |= MDNS_UNICAST_RESPONSE_BIT;
        }
        return encoder.emitU16(cls_raw);
    }

    /// Read a Query entry from a `BinDecoder`.
    pub static fn read(decoder: *BinDecoder): ProtoErr!Query {
        const name = Name.read(decoder)?;
        const qtype_raw = (decoder.readU16()?).unverified();
        const qclass_raw = (decoder.readU16()?).unverified();
        const qu_bit = (qclass_raw & MDNS_UNICAST_RESPONSE_BIT) != 0;
        const cls_val = qclass_raw & (~MDNS_UNICAST_RESPONSE_BIT);
        const qclass = DNSClass.fromU16(cls_val)?;
        return Query {
            name: name,
            query_type: RecordType.fromU16(qtype_raw),
            query_class: qclass,
            mdns_unicast_response: qu_bit,
        };
    }

    /// Case-insensitive equality matching DNS semantics (RFC 4343).
    pub fn equals(other: Query): bool {
        return _.name.equals(other.name)
            && _.query_type.equals(other.query_type)
            && _.query_class.equals(other.query_class);
    }

    /// Strict case-sensitive equality including mDNS QU flag.
    pub fn exactEquals(other: Query): bool {
        return _.name.exactEquals(other.name)
            && _.query_type.equals(other.query_type)
            && _.query_class.equals(other.query_class)
            && _.mdns_unicast_response == other.mdns_unicast_response;
    }

    /// Hash combining lowercased name, query type, and query class.
    pub fn hashValue(): u64 {
        let h: u64 = _.name.hashValue();
        h = (h *% 0x100000001B3) ^ (_.query_type.toU16() as u64);
        h = (h *% 0x100000001B3) ^ (_.query_class.toU16() as u64);
        return h;
    }

    /// True if this query asks for a zone transfer (`AXFR` or `IXFR`).
    pub fn isZoneTransfer(): bool {
        return _.query_type.equals(RecordType.AXFR)
            || _.query_type.equals(RecordType.IXFR);
    }

    /// True if this query is an `.local.` mDNS query.
    pub fn isMdnsQuery(): bool {
        const local_name = Name.fromAscii("local.") catch return false;
        return local_name.zoneOf(_.name);
    }

    /// Format query as `<name> <class> <type>` (e.g. `"example.com. IN A"`).
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        if (dst.len < 16) {
            return error.BufferTooSmall;
        }
        let nbuf: [260]u8 = [0; 260];
        const nstr = _.name.formatInto(nbuf[0..260])?;
        let pos: usize = 0;
        pos = fmtStrInto(dst, pos, nstr);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtStrInto(dst, pos, _.query_class.asStr());
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtStrInto(dst, pos, _.query_type.asStr());
        return dst[0..pos];
    }
}

// ============================================================================
// LowerQuery (Case-Folded Canonical Query for Caching & Matching)
// ============================================================================

/// A `Query` with a pre-lowercased `LowerName` for O(1) case-insensitive comparison and hashing.
@[Copy, Clone, Debug]
pub struct LowerQuery {
    name: LowerName = LowerName.fromName(Name.root());
    original: Query = Query.new();

    pub static fn fromQuery(q: Query): LowerQuery {
        return LowerQuery {
            name: LowerName.fromName(q.getName()),
            original: q,
        };
    }

    pub static fn query(q: Query): LowerQuery {
        return LowerQuery.fromQuery(q);
    }

    pub fn getName(): LowerName { return _.name; }
    pub fn getOriginal(): Query { return _.original; }
    pub fn getQueryType(): RecordType { return _.original.getQueryType(); }
    pub fn getQueryClass(): DNSClass { return _.original.getQueryClass(); }

    pub fn equals(other: LowerQuery): bool {
        return _.name.equals(other.name)
            && _.original.getQueryType().equals(other.original.getQueryType())
            && _.original.getQueryClass().equals(other.original.getQueryClass());
    }

    pub fn hashValue(): u64 {
        let h: u64 = _.name.hashValue();
        h = (h *% 0x100000001B3) ^ (_.original.getQueryType().toU16() as u64);
        h = (h *% 0x100000001B3) ^ (_.original.getQueryClass().toU16() as u64);
        return h;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return _.original.emit(encoder);
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!LowerQuery {
        const q = Query.read(decoder)?;
        return LowerQuery.fromQuery(q);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        return _.original.formatInto(dst);
    }
}

// ============================================================================
// EdnsFlags (RFC 6891 §6.1.3 — 16-bit Z flags field in OPT TTL low 16 bits)
// ============================================================================

/// EDNS0 header flags stored in the lower 16 bits of the OPT pseudo-RR TTL field.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EdnsFlags {
    /// DNSSEC OK (DO) bit — bit 15 (`0x8000`).
    dnssec_ok: bool = false;
    /// Compact Answers OK (CO) bit — bit 14 (`0x4000`).
    compact_ok: bool = false;
    /// Reserved lower 14 bits (must be zero on send, preserved on decode if present).
    z_bits: u16 = 0;

    pub static fn empty(): EdnsFlags {
        return EdnsFlags {};
    }

    pub static fn withDnssecOk(do_flag: bool): EdnsFlags {
        return EdnsFlags {
            dnssec_ok: do_flag,
            compact_ok: false,
            z_bits: 0,
        };
    }

    pub static fn fromU16(raw: u16): EdnsFlags {
        return EdnsFlags {
            dnssec_ok: (raw & EDNS_FLAG_DO) != 0,
            compact_ok: (raw & EDNS_FLAG_CO) != 0,
            z_bits: raw & 0x3FFF,
        };
    }

    pub fn toU16(): u16 {
        let v: u16 = _.z_bits & 0x3FFF;
        if (_.dnssec_ok) { v |= EDNS_FLAG_DO; }
        if (_.compact_ok) { v |= EDNS_FLAG_CO; }
        return v;
    }

    pub fn isDnssecOk(): bool { return _.dnssec_ok; }
    pub fn isCompactOk(): bool { return _.compact_ok; }
    pub fn getReservedZ(): u16 { return _.z_bits; }

    pub fn setDnssecOk(*_, val: bool) { _.dnssec_ok = val; }
    pub fn setCompactOk(*_, val: bool) { _.compact_ok = val; }
}

// ============================================================================
// ExtendedDnsError (RFC 8914 EDE EDNS0 Option Payload)
// ============================================================================

/// Parsed RFC 8914 Extended DNS Error (EDE) EDNS0 option (code 15).
pub struct EdnsExtendedError {
    info_code: u16 = 0;
    extra_text: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, info_code: u16, extra_text: []const u8): ProtoErr!EdnsExtendedError {
        let buf: []u8 = "";
        if (extra_text.len > 0) {
            buf = unsafe { alloc.alloc(u8, extra_text.len) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < extra_text.len) {
                buf[i] = extra_text[i];
                i += 1;
            }
        }
        return EdnsExtendedError {
            info_code: info_code,
            extra_text: buf,
            owned: extra_text.len > 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.extra_text.len > 0) {
            unsafe { alloc.free(_.extra_text); }
        }
        _.extra_text = "";
        _.owned = false;
    }

    pub fn getInfoCode(): u16 { return _.info_code; }
    pub fn getKnownCode(): ExtendedDnsErrorCode? { return ExtendedDnsErrorCode.fromU16(_.info_code); }
    pub fn getExtraText(): []const u8 { return _.extra_text; }

    pub fn toEdnsOption(alloc: std.mem.Allocator): ProtoErr!EdnsOption {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        enc.emitU16(_.info_code)?;
        if (_.extra_text.len > 0) {
            enc.emitVec(_.extra_text)?;
        }
        return EdnsOption.init(alloc, EdnsCode.ExtendedDnsError, enc.asSlice());
    }

    pub static fn fromEdnsOption(alloc: std.mem.Allocator, opt: EdnsOption): ProtoErr!EdnsExtendedError {
        if (!opt.getCode().equals(EdnsCode.ExtendedDnsError)) {
            return error.InvalidEdnsOption;
        }
        const raw = opt.asBytes();
        if (raw.len < 2) {
            return error.InvalidEdnsOption;
        }
        const code = readU16BE(raw, 0) orelse return error.InvalidEdnsOption;
        const text = if (raw.len > 2) raw[2..raw.len] else "";
        return EdnsExtendedError.init(alloc, code, text);
    }
}

// ============================================================================
// EdnsCookie (RFC 7873 DNS Cookie EDNS0 Option Payload)
// ============================================================================

/// RFC 7873 DNS Cookie (8-byte client cookie + optional 8..32-byte server cookie).
@[Copy, Clone, Debug]
pub struct EdnsCookie {
    client_cookie: [8]u8 = [0; 8];
    server_cookie: [32]u8 = [0; 32];
    server_cookie_len: u8 = 0;

    pub static fn initClientOnly(client: [8]u8): EdnsCookie {
        return EdnsCookie {
            client_cookie: client,
            server_cookie_len: 0,
        };
    }

    pub static fn initWithServer(client: [8]u8, server: []const u8): ProtoErr!EdnsCookie {
        if (server.len != 0 && (server.len < 8 || server.len > 32)) {
            return error.InvalidEdnsOption;
        }
        let c = EdnsCookie {
            client_cookie: client,
            server_cookie_len: server.len as u8,
        };
        let i: usize = 0;
        while (i < server.len) {
            c.server_cookie[i] = server[i];
            i += 1;
        }
        return c;
    }

    pub fn hasServerCookie(): bool { return _.server_cookie_len >= 8; }
    pub fn clientBytes(): [8]u8 { return _.client_cookie; }
    pub fn serverBytes(*_): []const u8 { return _.server_cookie[0..(_.server_cookie_len as usize)]; }

    pub fn toEdnsOption(alloc: std.mem.Allocator): ProtoErr!EdnsOption {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        enc.emitVec(_.client_cookie[0..8])?;
        if (_.server_cookie_len > 0) {
            enc.emitVec(_.server_cookie[0..(_.server_cookie_len as usize)])?;
        }
        return EdnsOption.init(alloc, EdnsCode.Cookie, enc.asSlice());
    }

    pub static fn fromEdnsOption(opt: EdnsOption): ProtoErr!EdnsCookie {
        if (!opt.getCode().equals(EdnsCode.Cookie)) {
            return error.InvalidEdnsOption;
        }
        const raw = opt.asBytes();
        if (raw.len != 8 && (raw.len < 16 || raw.len > 40)) {
            return error.InvalidEdnsOption;
        }
        let client: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) {
            client[i] = raw[i];
            i += 1;
        }
        const srv = if (raw.len > 8) raw[8..raw.len] else "";
        return EdnsCookie.initWithServer(client, srv);
    }
}

// ============================================================================
// Edns (RFC 6891 Extension Mechanisms for DNS)
// ============================================================================

/// Structured EDNS0 metadata extracted from / converted to an OPT Pseudo-RR in the Additional section.
pub struct Edns {
    /// Upper 8 bits of the 12-bit extended RCODE (RFC 6891 §6.1.3).
    rcode_high: u8 = 0;
    /// EDNS version (0 for EDNS0).
    version: u8 = EDNS_VERSION_ZERO;
    /// 16-bit EDNS flags (DO bit, etc.).
    flags: EdnsFlags = EdnsFlags.empty();
    /// Requestor's UDP payload size (stored in OPT CLASS field; default 1232).
    max_payload: u16 = DEFAULT_EDNS_PAYLOAD_SIZE;
    /// TLV option list stored in OPT RDATA.
    options: OPT = OPT.empty();

    /// Create a default EDNS0 structure (version 0, payload 1232, DO=false, no options).
    pub static fn new(): Edns {
        return Edns {};
    }

    /// Create an EDNS0 structure with explicit payload size and DNSSEC OK flag.
    pub static fn withPayloadAndDnssec(max_payload: u16, dnssec_ok: bool): Edns {
        const clamped: u16 = if (max_payload < MIN_EDNS_PAYLOAD_SIZE) MIN_EDNS_PAYLOAD_SIZE else max_payload;
        return Edns {
            rcode_high: 0,
            version: EDNS_VERSION_ZERO,
            flags: EdnsFlags.withDnssecOk(dnssec_ok),
            max_payload: clamped,
            options: OPT.empty(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.options.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!Edns {
        const cloned_opt = _.options.clone(alloc)?;
        return Edns {
            rcode_high: _.rcode_high,
            version: _.version,
            flags: _.flags,
            max_payload: _.max_payload,
            options: cloned_opt,
        };
    }

    // --- Accessors ---
    pub fn getRcodeHigh(): u8 { return _.rcode_high; }
    pub fn getVersion(): u8 { return _.version; }
    pub fn getFlags(): EdnsFlags { return _.flags; }
    pub fn isDnssecOk(): bool { return _.flags.isDnssecOk(); }
    pub fn getMaxPayload(): u16 { return _.max_payload; }
    pub fn optionCount(): usize { return _.options.len(); }
    pub fn hasOptions(): bool { return !_.options.isEmpty(); }
    pub fn optionsRef(*_): *const OPT { return &_.options; }
    pub fn optionsMut(*_): *OPT { return &_.options; }

    // --- Mutators ---
    pub fn setRcodeHigh(*_, rcode_high: u8) { _.rcode_high = rcode_high; }
    pub fn setVersion(*_, version: u8) { _.version = version; }
    pub fn setFlags(*_, flags: EdnsFlags) { _.flags = flags; }
    pub fn setDnssecOk(*_, do_flag: bool) { _.flags.setDnssecOk(do_flag); }

    pub fn setMaxPayload(*_, max_payload: u16) {
        _.max_payload = if (max_payload < MIN_EDNS_PAYLOAD_SIZE) MIN_EDNS_PAYLOAD_SIZE else max_payload;
    }

    /// Insert or replace an EDNS0 option in the OPT record.
    pub fn setOption(*_, alloc: std.mem.Allocator, option: EdnsOption): ProtoErr!void {
        return _.options.insert(alloc, option);
    }

    /// Retrieve an EDNS0 option by code, if present.
    pub fn getOption(code: EdnsCode): EdnsOption? {
        return _.options.get(code);
    }

    /// Remove an EDNS0 option by code. Returns true if an option was removed.
    pub fn removeOption(*_, alloc: std.mem.Allocator, code: EdnsCode): bool {
        return _.options.remove(alloc, code);
    }

    /// Convenience: attach an RFC 7871 EDNS Client Subnet option.
    pub fn setClientSubnet(*_, alloc: std.mem.Allocator, ecs: ClientSubnet): ProtoErr!void {
        const opt = EdnsOption.fromClientSubnet(alloc, ecs)?;
        return _.options.insert(alloc, opt);
    }

    /// Convenience: extract the RFC 7871 EDNS Client Subnet option, if present.
    pub fn getClientSubnet(): ProtoErr!(ClientSubnet?) {
        if (opt := _.options.get(EdnsCode.Subnet)) {
            return opt.asClientSubnet()?;
        }
        return null;
    }

    /// Convenience: attach an RFC 7873 DNS Cookie option.
    pub fn setCookie(*_, alloc: std.mem.Allocator, cookie: EdnsCookie): ProtoErr!void {
        const opt = cookie.toEdnsOption(alloc)?;
        return _.options.insert(alloc, opt);
    }

    /// Convenience: extract the RFC 7873 DNS Cookie option, if present.
    pub fn getCookie(): ProtoErr!(EdnsCookie?) {
        if (opt := _.options.get(EdnsCode.Cookie)) {
            return EdnsCookie.fromEdnsOption(opt)?;
        }
        return null;
    }

    /// Convenience: attach an RFC 7830 EDNS0 Padding option of `pad_len` zero bytes.
    pub fn setPadding(*_, alloc: std.mem.Allocator, pad_len: usize): ProtoErr!void {
        if (pad_len > 65535) {
            return error.MaxBufferSizeExceeded;
        }
        let zeros: []u8 = "";
        if (pad_len > 0) {
            zeros = unsafe { alloc.alloc(u8, pad_len) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < pad_len) {
                zeros[i] = 0;
                i += 1;
            }
        }
        defer {
            if (zeros.len > 0) {
                unsafe { alloc.free(zeros); }
            }
        }
        const opt = EdnsOption.init(alloc, EdnsCode.Padding, zeros)?;
        return _.options.insert(alloc, opt);
    }

    /// Convenience: attach an RFC 7828 edns-tcp-keepalive option (timeout in 100ms units).
    pub fn setKeepalive(*_, alloc: std.mem.Allocator, timeout_100ms: u16?): ProtoErr!void {
        if (t := timeout_100ms) {
            let buf: [2]u8 = [0; 2];
            * = writeU16BE(buf[0..2], 0, t);
            const opt = EdnsOption.init(alloc, EdnsCode.Keepalive, buf[0..2])?;
            return _.options.insert(alloc, opt);
        }
        const opt = EdnsOption.init(alloc, EdnsCode.Keepalive, "")?;
        return _.options.insert(alloc, opt);
    }

    /// Convenience: extract an RFC 7828 keepalive timeout (in 100ms units), if present.
    pub fn getKeepalive(): ProtoErr!(EdnsKeepalive?) {
        if (opt := _.options.get(EdnsCode.Keepalive)) {
            const raw = opt.asBytes();
            if (raw.len == 0) {
                return EdnsKeepalive.clientProbe();
            }
            if (raw.len == 2) {
                const v = readU16BE(raw, 0) orelse return error.InvalidEdnsOption;
                return EdnsKeepalive.withTimeout(v);
            }
            return error.InvalidEdnsOption;
        }
        return null;
    }

    /// Convenience: attach an RFC 8914 Extended DNS Error (EDE) option.
    pub fn setExtendedError(*_, alloc: std.mem.Allocator, info_code: u16, extra_text: []const u8): ProtoErr!void {
        let ede = EdnsExtendedError.init(alloc, info_code, extra_text)?;
        defer ede.deinit(alloc);
        const opt = ede.toEdnsOption(alloc)?;
        return _.options.insert(alloc, opt);
    }

    /// Convenience: extract an RFC 8914 Extended DNS Error (EDE) option, if present.
    pub fn getExtendedError(alloc: std.mem.Allocator): ProtoErr!(EdnsExtendedError?) {
        if (opt := _.options.get(EdnsCode.ExtendedDnsError)) {
            return EdnsExtendedError.fromEdnsOption(alloc, opt)?;
        }
        return null;
    }

    /// Convenience: attach an RFC 5001 NSID (Name Server Identifier) option.
    pub fn setNsid(*_, alloc: std.mem.Allocator, nsid_bytes: []const u8): ProtoErr!void {
        const opt = EdnsOption.init(alloc, EdnsCode.NSID, nsid_bytes)?;
        return _.options.insert(alloc, opt);
    }

    /// Convenience: retrieve the RFC 5001 NSID option payload, if present.
    pub fn getNsid(): ([]const u8)? {
        if (opt := _.options.get(EdnsCode.NSID)) {
            return opt.asBytes();
        }
        return null;
    }

    /// Pack `(rcode_high, version, flags)` into the 32-bit OPT TTL field (RFC 6891 §6.1.3).
    pub fn packTtl(): u32 {
        const hi: u32 = (_.rcode_high as u32) << 24;
        const ver: u32 = (_.version as u32) << 16;
        const flg: u32 = _.flags.toU16() as u32;
        return hi | ver | flg;
    }

    /// Convert this `Edns` struct into an OPT pseudo-RR `Record` for wire emission.
    pub fn toRecord(alloc: std.mem.Allocator): ProtoErr!Record {
        const opt_clone = _.options.clone(alloc)?;
        let rec = Record.fromRdata(Name.root(), _.packTtl(), RData { OPT: opt_clone });
        rec.setDnsClass(DNSClass { OPT: _.max_payload });
        return rec;
    }

    /// Decode an `Edns` struct from an OPT pseudo-RR `Record` (RFC 6891 §6.1.2).
    pub static fn fromRecord(alloc: std.mem.Allocator, rec: *const Record): ProtoErr!Edns {
        if (!rec.getRecordType().equals(RecordType.OPT)) {
            return error.InvalidEdnsOption;
        }
        if (!rec.getName().isRoot()) {
            return error.EdnsNameNotRoot;
        }
        const ttl = rec.getTtl();
        const rcode_high: u8 = ((ttl >> 24) & 0xFF) as u8;
        const version: u8 = ((ttl >> 16) & 0xFF) as u8;
        const flags = EdnsFlags.fromU16((ttl & 0xFFFF) as u16);
        const max_payload: u16 = rec.getDnsClass().toU16();

        let opts = OPT.empty();
        if (rec.rdata != null) {
            switch (rec.rdata.?) {
                .OPT => |o| {
                    opts = o.clone(alloc)?;
                },
                else => {},
            }
        }
        return Edns {
            rcode_high: rcode_high,
            version: version,
            flags: flags,
            max_payload: if (max_payload < MIN_EDNS_PAYLOAD_SIZE) MIN_EDNS_PAYLOAD_SIZE else max_payload,
            options: opts,
        };
    }

    /// Emit this EDNS0 structure directly as an OPT pseudo-RR into a `BinEncoder`.
    pub fn emit(alloc: std.mem.Allocator, encoder: *BinEncoder): ProtoErr!void {
        let rec = _.toRecord(alloc)?;
        defer rec.deinit(alloc);
        return rec.emit(encoder);
    }

    /// Compute the exact wire size of this EDNS0 OPT pseudo-RR (11B header + options).
    pub fn wireLen(): usize {
        let total: usize = 11; // 1B root name + 2B TYPE + 2B CLASS + 4B TTL + 2B RDLENGTH
        let i: usize = 0;
        while (i < _.options.options.items.len) {
            total += 4 + _.options.options.items[i].asBytes().len;
            i += 1;
        }
        return total;
    }

    /// Calculate RFC 8467 padding length required to pad a DNS message of `current_len` bytes
    /// to the next multiple of `block_size` (typically 128 for queries, 468 for responses).
    pub static fn computePaddingLen(current_len: usize, block_size: usize): usize {
        if (block_size == 0) {
            return 0;
        }
        // Account for 4-byte Padding option TLV header.
        const with_hdr = current_len + 4;
        const rem = with_hdr % block_size;
        if (rem == 0) {
            return 0;
        }
        return block_size - rem;
    }

    pub fn equals(other: Edns): bool {
        return _.rcode_high == other.rcode_high
            && _.version == other.version
            && _.flags.toU16() == other.flags.toU16()
            && _.max_payload == other.max_payload
            && _.options.equals(other.options);
    }

    /// Format summary string (e.g. `"EDNS(ver=0, udp=1232, do=true, opts=1)"`).
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        if (dst.len < 48) {
            return error.BufferTooSmall;
        }
        let pos = fmtStrInto(dst, 0, "EDNS(ver=");
        pos = fmtU64Into(dst, pos, _.version as u64);
        pos = fmtStrInto(dst, pos, ", udp=");
        pos = fmtU64Into(dst, pos, _.max_payload as u64);
        pos = fmtStrInto(dst, pos, ", do=");
        pos = fmtStrInto(dst, pos, if (_.isDnssecOk()) "true" else "false");
        pos = fmtStrInto(dst, pos, ", opts=");
        pos = fmtU64Into(dst, pos, _.optionCount() as u64);
        pos = fmtStrInto(dst, pos, ")");
        return dst[0..pos];
    }
}
