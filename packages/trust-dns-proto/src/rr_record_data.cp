// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/record_data.rs)
// Unified RData tagged union wrapping all basic, extended, and DNSSEC RDATA types
// with full wire encode/decode dispatch, typed accessors, formatting, and RFC 4034 §6.3 canonical ordering.

import { ProtoErr } from "./error.cp";
import { BinEncoder, BinDecoder, EncodeMode, compareWireBytes } from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";
import { RecordType } from "./rr_types.cp";
import {
    A,
    AAAA,
    ANAME,
    CNAME,
    NS,
    PTR,
    MX,
    SOA,
    SRV,
    TXT,
    NULL,
    HINFO,
    OPENPGPKEY,
} from "./rr_rdata_basic.cp";
import {
    CAA,
    CSYNC,
    NAPTR,
    SSHFP,
    TLSA,
    OPT,
    SVCB,
    HTTPS,
    UnknownRData,
} from "./rr_rdata_ext.cp";
import {
    DNSKEY,
    CDNSKEY,
    DS,
    CDS,
    KEY,
    RRSIG,
    SIG,
} from "./rr_dnssec_rdata_1.cp";
import {
    NSEC,
    NSEC3,
    NSEC3PARAM,
    TSIG,
} from "./rr_dnssec_rdata_2.cp";

const std = @import("std");

/// Unified DNS Resource Record Data (`RData`) covering all RFC 1035, extended, and DNSSEC record types.
pub enum RData {
    A: A,
    AAAA: AAAA,
    ANAME: ANAME,
    CAA: CAA,
    CDNSKEY: CDNSKEY,
    CDS: CDS,
    CNAME: CNAME,
    CSYNC: CSYNC,
    DNSKEY: DNSKEY,
    DS: DS,
    HINFO: HINFO,
    HTTPS: HTTPS,
    KEY: KEY,
    MX: MX,
    NAPTR: NAPTR,
    NS: NS,
    NSEC: NSEC,
    NSEC3: NSEC3,
    NSEC3PARAM: NSEC3PARAM,
    NULL: NULL,
    OPENPGPKEY: OPENPGPKEY,
    OPT: OPT,
    PTR: PTR,
    RRSIG: RRSIG,
    SIG: SIG,
    SOA: SOA,
    SRV: SRV,
    SSHFP: SSHFP,
    SVCB: SVCB,
    TLSA: TLSA,
    TSIG: TSIG,
    TXT: TXT,
    Unknown: UnknownRData,
    ZERO: void,

    pub static fn zero(): RData {
        return RData.ZERO;
    }

    pub fn recordType(): RecordType {
        return switch (_) {
            .A => RecordType.A,
            .AAAA => RecordType.AAAA,
            .ANAME => RecordType.ANAME,
            .CAA => RecordType.CAA,
            .CDNSKEY => RecordType.CDNSKEY,
            .CDS => RecordType.CDS,
            .CNAME => RecordType.CNAME,
            .CSYNC => RecordType.CSYNC,
            .DNSKEY => RecordType.DNSKEY,
            .DS => RecordType.DS,
            .HINFO => RecordType.HINFO,
            .HTTPS => RecordType.HTTPS,
            .KEY => RecordType.KEY,
            .MX => RecordType.MX,
            .NAPTR => RecordType.NAPTR,
            .NS => RecordType.NS,
            .NSEC => RecordType.NSEC,
            .NSEC3 => RecordType.NSEC3,
            .NSEC3PARAM => RecordType.NSEC3PARAM,
            .NULL => RecordType.NULL,
            .OPENPGPKEY => RecordType.OPENPGPKEY,
            .OPT => RecordType.OPT,
            .PTR => RecordType.PTR,
            .RRSIG => RecordType.RRSIG,
            .SIG => RecordType.SIG,
            .SOA => RecordType.SOA,
            .SRV => RecordType.SRV,
            .SSHFP => RecordType.SSHFP,
            .SVCB => RecordType.SVCB,
            .TLSA => RecordType.TLSA,
            .TSIG => RecordType.TSIG,
            .TXT => RecordType.TXT,
            .Unknown => |u| RecordType.fromU16(u.getCode()),
            .ZERO => RecordType.ZERO,
        };
    }

    pub fn isZero(): bool {
        return switch (_) {
            .ZERO => true,
            else => false,
        };
    }

    pub fn isDnssec(): bool {
        return _.recordType().isDnssec();
    }

    pub fn isIpAddr(): bool {
        return _.recordType().isIpAddr();
    }

    // --- Typed accessors ---
    pub fn asA(): A? { return switch (_) { .A => |v| v, else => null }; }
    pub fn asAAAA(): AAAA? { return switch (_) { .AAAA => |v| v, else => null }; }
    pub fn asAname(): ANAME? { return switch (_) { .ANAME => |v| v, else => null }; }
    pub fn asCname(): CNAME? { return switch (_) { .CNAME => |v| v, else => null }; }
    pub fn asCsync(): CSYNC? { return switch (_) { .CSYNC => |v| v, else => null }; }
    pub fn asMx(): MX? { return switch (_) { .MX => |v| v, else => null }; }
    pub fn asNs(): NS? { return switch (_) { .NS => |v| v, else => null }; }
    pub fn asNsec(): NSEC? { return switch (_) { .NSEC => |v| v, else => null }; }
    pub fn asPtr(): PTR? { return switch (_) { .PTR => |v| v, else => null }; }
    pub fn asSoa(): SOA? { return switch (_) { .SOA => |v| v, else => null }; }
    pub fn asSrv(): SRV? { return switch (_) { .SRV => |v| v, else => null }; }

    pub fn asCaa(): (*const CAA)? { return switch (_) { .CAA => |*v| v, else => null }; }
    pub fn asCdnskey(): (*const CDNSKEY)? { return switch (_) { .CDNSKEY => |*v| v, else => null }; }
    pub fn asCds(): (*const CDS)? { return switch (_) { .CDS => |*v| v, else => null }; }
    pub fn asDnskey(): (*const DNSKEY)? { return switch (_) { .DNSKEY => |*v| v, else => null }; }
    pub fn asDs(): (*const DS)? { return switch (_) { .DS => |*v| v, else => null }; }
    pub fn asHinfo(): (*const HINFO)? { return switch (_) { .HINFO => |*v| v, else => null }; }
    pub fn asHttps(): (*const HTTPS)? { return switch (_) { .HTTPS => |*v| v, else => null }; }
    pub fn asKey(): (*const KEY)? { return switch (_) { .KEY => |*v| v, else => null }; }
    pub fn asNaptr(): (*const NAPTR)? { return switch (_) { .NAPTR => |*v| v, else => null }; }
    pub fn asNsec3(): (*const NSEC3)? { return switch (_) { .NSEC3 => |*v| v, else => null }; }
    pub fn asNsec3Param(): (*const NSEC3PARAM)? { return switch (_) { .NSEC3PARAM => |*v| v, else => null }; }
    pub fn asNull(): (*const NULL)? { return switch (_) { .NULL => |*v| v, else => null }; }
    pub fn asOpenpgpkey(): (*const OPENPGPKEY)? { return switch (_) { .OPENPGPKEY => |*v| v, else => null }; }
    pub fn asOpt(): (*const OPT)? { return switch (_) { .OPT => |*v| v, else => null }; }
    pub fn asRrsig(): (*const RRSIG)? { return switch (_) { .RRSIG => |*v| v, else => null }; }
    pub fn asSig(): (*const SIG)? { return switch (_) { .SIG => |*v| v, else => null }; }
    pub fn asSshfp(): (*const SSHFP)? { return switch (_) { .SSHFP => |*v| v, else => null }; }
    pub fn asSvcb(): (*const SVCB)? { return switch (_) { .SVCB => |*v| v, else => null }; }
    pub fn asTlsa(): (*const TLSA)? { return switch (_) { .TLSA => |*v| v, else => null }; }
    pub fn asTsig(): (*const TSIG)? { return switch (_) { .TSIG => |*v| v, else => null }; }
    pub fn asTxt(): (*const TXT)? { return switch (_) { .TXT => |*v| v, else => null }; }
    pub fn asUnknown(): (*const UnknownRData)? { return switch (_) { .Unknown => |*v| v, else => null }; }

    /// Free any heap allocations owned by this RData variant.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .CAA => |*v| v.deinit(alloc),
            .CDNSKEY => |*v| v.deinit(alloc),
            .CDS => |*v| v.deinit(alloc),
            .DNSKEY => |*v| v.deinit(alloc),
            .DS => |*v| v.deinit(alloc),
            .HINFO => |*v| v.deinit(alloc),
            .HTTPS => |*v| v.deinit(alloc),
            .KEY => |*v| v.deinit(alloc),
            .NAPTR => |*v| v.deinit(alloc),
            .NSEC3 => |*v| v.deinit(alloc),
            .NSEC3PARAM => |*v| v.deinit(alloc),
            .NULL => |*v| v.deinit(alloc),
            .OPENPGPKEY => |*v| v.deinit(alloc),
            .OPT => |*v| v.deinit(alloc),
            .RRSIG => |*v| v.deinit(alloc),
            .SIG => |*v| v.deinit(alloc),
            .SSHFP => |*v| v.deinit(alloc),
            .SVCB => |*v| v.deinit(alloc),
            .TLSA => |*v| v.deinit(alloc),
            .TSIG => |*v| v.deinit(alloc),
            .TXT => |*v| v.deinit(alloc),
            .Unknown => |*v| v.deinit(alloc),
            else => {},
        }
    }

    /// Deep-clone this RData using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): ProtoErr!RData {
        return switch (_) {
            .A => |v| RData { A: v },
            .AAAA => |v| RData { AAAA: v },
            .ANAME => |v| RData { ANAME: v },
            .CAA => |v| RData { CAA: v.clone(alloc)? },
            .CDNSKEY => |v| RData { CDNSKEY: v.clone(alloc)? },
            .CDS => |v| RData { CDS: v.clone(alloc)? },
            .CNAME => |v| RData { CNAME: v },
            .CSYNC => |v| RData { CSYNC: v },
            .DNSKEY => |v| RData { DNSKEY: v.clone(alloc)? },
            .DS => |v| RData { DS: v.clone(alloc)? },
            .HINFO => |v| RData { HINFO: v.clone(alloc)? },
            .HTTPS => |v| RData { HTTPS: v.clone(alloc)? },
            .KEY => |v| RData { KEY: v.clone(alloc)? },
            .MX => |v| RData { MX: v },
            .NAPTR => |v| RData { NAPTR: v.clone(alloc)? },
            .NS => |v| RData { NS: v },
            .NSEC => |v| RData { NSEC: v },
            .NSEC3 => |v| RData { NSEC3: v.clone(alloc)? },
            .NSEC3PARAM => |v| RData { NSEC3PARAM: v.clone(alloc)? },
            .NULL => |v| RData { NULL: v.clone(alloc)? },
            .OPENPGPKEY => |v| RData { OPENPGPKEY: v.clone(alloc)? },
            .OPT => |v| RData { OPT: v.clone(alloc)? },
            .PTR => |v| RData { PTR: v },
            .RRSIG => |v| RData { RRSIG: v.clone(alloc)? },
            .SIG => |v| RData { SIG: v.clone(alloc)? },
            .SOA => |v| RData { SOA: v },
            .SRV => |v| RData { SRV: v },
            .SSHFP => |v| RData { SSHFP: v.clone(alloc)? },
            .SVCB => |v| RData { SVCB: v.clone(alloc)? },
            .TLSA => |v| RData { TLSA: v.clone(alloc)? },
            .TSIG => |v| RData { TSIG: v.clone(alloc)? },
            .TXT => |v| RData { TXT: v.clone(alloc)? },
            .Unknown => |v| RData { Unknown: v.clone(alloc)? },
            .ZERO => RData.ZERO,
        };
    }

    /// Emit RDATA payload bytes (without RDLENGTH prefix) to `encoder`.
    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return switch (_) {
            .A => |v| v.emit(encoder),
            .AAAA => |v| v.emit(encoder),
            .ANAME => |v| v.emit(encoder),
            .CAA => |v| v.emit(encoder),
            .CDNSKEY => |v| v.emit(encoder),
            .CDS => |v| v.emit(encoder),
            .CNAME => |v| v.emit(encoder),
            .CSYNC => |v| v.emit(encoder),
            .DNSKEY => |v| v.emit(encoder),
            .DS => |v| v.emit(encoder),
            .HINFO => |v| v.emit(encoder),
            .HTTPS => |v| v.emit(encoder),
            .KEY => |v| v.emit(encoder),
            .MX => |v| v.emit(encoder),
            .NAPTR => |v| v.emit(encoder),
            .NS => |v| v.emit(encoder),
            .NSEC => |v| v.emit(encoder),
            .NSEC3 => |v| v.emit(encoder),
            .NSEC3PARAM => |v| v.emit(encoder),
            .NULL => |v| v.emit(encoder),
            .OPENPGPKEY => |v| v.emit(encoder),
            .OPT => |v| v.emit(encoder),
            .PTR => |v| v.emit(encoder),
            .RRSIG => |v| v.emit(encoder),
            .SIG => |v| v.emit(encoder),
            .SOA => |v| v.emit(encoder),
            .SRV => |v| v.emit(encoder),
            .SSHFP => |v| v.emit(encoder),
            .SVCB => |v| v.emit(encoder),
            .TLSA => |v| v.emit(encoder),
            .TSIG => |v| v.emit(encoder),
            .TXT => |v| v.emit(encoder),
            .Unknown => |v| v.emit(encoder),
            .ZERO => {},
        };
    }

    /// Decode RDATA of `record_type` and exact byte length `rdata_len` from `decoder`.
    pub static fn read(
        alloc: std.mem.Allocator,
        record_type: RecordType,
        decoder: *BinDecoder,
        rdata_len: usize,
    ): ProtoErr!RData {
        const start = decoder.getIndex();
        if (rdata_len == 0) {
            return switch (record_type) {
                .OPT => RData { OPT: OPT.empty() },
                .NULL => RData { NULL: NULL.empty() },
                .ZERO => RData.ZERO,
                .Unknown => |code| RData { Unknown: UnknownRData.init(alloc, code, "")? },
                else => RData.ZERO,
            };
        }

        const result: RData = switch (record_type) {
            .A => blk: {
                if (rdata_len != 4) { return error.IncorrectRDataLengthRead; }
                break :blk RData { A: A.read(decoder)? };
            },
            .AAAA => blk: {
                if (rdata_len != 16) { return error.IncorrectRDataLengthRead; }
                break :blk RData { AAAA: AAAA.read(decoder)? };
            },
            .ANAME => RData { ANAME: ANAME.read(decoder)? },
            .CAA => RData { CAA: CAA.read(alloc, decoder, rdata_len)? },
            .CDNSKEY => RData { CDNSKEY: CDNSKEY.read(alloc, decoder, rdata_len)? },
            .CDS => RData { CDS: CDS.read(alloc, decoder, rdata_len)? },
            .CNAME => RData { CNAME: CNAME.read(decoder)? },
            .CSYNC => RData { CSYNC: CSYNC.read(decoder, rdata_len)? },
            .DNSKEY => RData { DNSKEY: DNSKEY.read(alloc, decoder, rdata_len)? },
            .DS => RData { DS: DS.read(alloc, decoder, rdata_len)? },
            .HINFO => RData { HINFO: HINFO.read(alloc, decoder, rdata_len)? },
            .HTTPS => RData { HTTPS: HTTPS.read(alloc, decoder, rdata_len)? },
            .KEY => RData { KEY: KEY.read(alloc, decoder, rdata_len)? },
            .MX => RData { MX: MX.read(decoder)? },
            .NAPTR => RData { NAPTR: NAPTR.read(alloc, decoder, rdata_len)? },
            .NS => RData { NS: NS.read(decoder)? },
            .NSEC => RData { NSEC: NSEC.read(decoder, rdata_len)? },
            .NSEC3 => RData { NSEC3: NSEC3.read(alloc, decoder, rdata_len)? },
            .NSEC3PARAM => RData { NSEC3PARAM: NSEC3PARAM.read(alloc, decoder, rdata_len)? },
            .NULL => RData { NULL: NULL.read(alloc, decoder, rdata_len)? },
            .OPENPGPKEY => RData { OPENPGPKEY: OPENPGPKEY.read(alloc, decoder, rdata_len)? },
            .OPT => RData { OPT: OPT.read(alloc, decoder, rdata_len)? },
            .PTR => RData { PTR: PTR.read(decoder)? },
            .RRSIG => RData { RRSIG: RRSIG.read(alloc, decoder, rdata_len)? },
            .SIG => RData { SIG: SIG.read(alloc, decoder, rdata_len)? },
            .SOA => RData { SOA: SOA.read(decoder)? },
            .SRV => RData { SRV: SRV.read(decoder)? },
            .SSHFP => RData { SSHFP: SSHFP.read(alloc, decoder, rdata_len)? },
            .SVCB => RData { SVCB: SVCB.read(alloc, decoder, rdata_len)? },
            .TLSA => RData { TLSA: TLSA.read(alloc, decoder, rdata_len)? },
            .TSIG => RData { TSIG: TSIG.read(alloc, decoder, rdata_len)? },
            .TXT => RData { TXT: TXT.read(alloc, decoder, rdata_len)? },
            .Unknown => |code| RData { Unknown: UnknownRData.read(alloc, code, decoder, rdata_len)? },
            else => RData { Unknown: UnknownRData.read(alloc, record_type.toU16(), decoder, rdata_len)? },
        };

        decoder.verifyConsumed(start, rdata_len) catch {
            let tmp = result;
            tmp.deinit(alloc);
            return error.IncorrectRDataLengthRead;
        };
        return result;
    }

    /// Format this RData in DNS presentation format into `dst`.
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        return switch (_) {
            .A => |v| v.formatInto(dst),
            .AAAA => |v| v.formatInto(dst),
            .ANAME => |v| v.formatInto(dst),
            .CAA => |v| v.formatInto(dst),
            .CDNSKEY => |v| v.formatInto(dst),
            .CDS => |v| v.formatInto(dst),
            .CNAME => |v| v.formatInto(dst),
            .CSYNC => |v| v.formatInto(dst),
            .DNSKEY => |v| v.formatInto(dst),
            .DS => |v| v.formatInto(dst),
            .HINFO => |v| v.formatInto(dst),
            .HTTPS => |v| v.formatInto(dst),
            .KEY => |v| v.formatInto(dst),
            .MX => |v| v.formatInto(dst),
            .NAPTR => |v| v.formatInto(dst),
            .NS => |v| v.formatInto(dst),
            .NSEC => |v| v.formatInto(dst),
            .NSEC3 => |v| v.formatInto(dst),
            .NSEC3PARAM => |v| v.formatInto(dst),
            .NULL => |v| v.formatInto(dst),
            .OPENPGPKEY => |v| v.formatInto(dst),
            .OPT => |v| v.formatInto(dst),
            .PTR => |v| v.formatInto(dst),
            .RRSIG => |v| v.formatInto(dst),
            .SIG => |v| v.formatInto(dst),
            .SOA => |v| v.formatInto(dst),
            .SRV => |v| v.formatInto(dst),
            .SSHFP => |v| v.formatInto(dst),
            .SVCB => |v| v.formatInto(dst),
            .TLSA => |v| v.formatInto(dst),
            .TSIG => |v| v.formatInto(dst),
            .TXT => |v| v.formatInto(dst),
            .Unknown => |v| v.formatInto(dst),
            .ZERO => dst[0..0],
        };
    }

    /// Encode this RData in RFC 4034 §6.2 canonical wire form into an allocated slice.
    pub fn toCanonicalWireAlloc(alloc: std.mem.Allocator): ProtoErr![]u8 {
        let enc = BinEncoder.withMode(alloc, EncodeMode.Signing);
        defer enc.deinit();
        _.emit(*enc)?;
        return enc.intoOwnedSlice();
    }

    /// RFC 4034 §6.3 Canonical RR Ordering: compare canonical wire RDATA bytes lexicographically.
    pub fn cmpCanonical(alloc: std.mem.Allocator, other: RData): ProtoErr!i32 {
        const a_rt = _.recordType().toU16();
        const b_rt = other.recordType().toU16();
        if (a_rt < b_rt) { return -1; }
        if (a_rt > b_rt) { return 1; }
        const a_wire = _.toCanonicalWireAlloc(alloc)?;
        defer { unsafe { alloc.free(a_wire); } }
        const b_wire = other.toCanonicalWireAlloc(alloc)?;
        defer { unsafe { alloc.free(b_wire); } }
        return compareWireBytes(a_wire, b_wire);
    }

    /// Semantic equality check between two `RData` values.
    pub fn equals(other: RData): bool {
        if (!_.recordType().equals(other.recordType())) {
            return false;
        }
        return switch (_) {
            .A => |a| if (b := other.asA()) a.equals(b) else false,
            .AAAA => |a| if (b := other.asAAAA()) a.equals(b) else false,
            .ANAME => |a| if (b := other.asAname()) a.equals(b) else false,
            .CAA => |a| if (b := other.asCaa()) a.equals(b.*) else false,
            .CDNSKEY => |a| if (b := other.asCdnskey()) a.equals(b.*) else false,
            .CDS => |a| if (b := other.asCds()) a.equals(b.*) else false,
            .CNAME => |a| if (b := other.asCname()) a.equals(b) else false,
            .CSYNC => |a| if (b := other.asCsync()) a.equals(b) else false,
            .DNSKEY => |a| if (b := other.asDnskey()) a.equals(b.*) else false,
            .DS => |a| if (b := other.asDs()) a.equals(b.*) else false,
            .HINFO => |a| if (b := other.asHinfo()) a.equals(b.*) else false,
            .HTTPS => |a| if (b := other.asHttps()) a.equals(b.*) else false,
            .KEY => |a| if (b := other.asKey()) a.equals(b.*) else false,
            .MX => |a| if (b := other.asMx()) a.equals(b) else false,
            .NAPTR => |a| if (b := other.asNaptr()) a.equals(b.*) else false,
            .NS => |a| if (b := other.asNs()) a.equals(b) else false,
            .NSEC => |a| if (b := other.asNsec()) a.equals(b) else false,
            .NSEC3 => |a| if (b := other.asNsec3()) a.equals(b.*) else false,
            .NSEC3PARAM => |a| if (b := other.asNsec3Param()) a.equals(b.*) else false,
            .NULL => |a| if (b := other.asNull()) a.equals(b.*) else false,
            .OPENPGPKEY => |a| if (b := other.asOpenpgpkey()) a.equals(b.*) else false,
            .OPT => |a| if (b := other.asOpt()) a.equals(b.*) else false,
            .PTR => |a| if (b := other.asPtr()) a.equals(b) else false,
            .RRSIG => |a| if (b := other.asRrsig()) a.equals(b.*) else false,
            .SIG => |a| if (b := other.asSig()) a.equals(b.*) else false,
            .SOA => |a| if (b := other.asSoa()) a.equals(b) else false,
            .SRV => |a| if (b := other.asSrv()) a.equals(b) else false,
            .SSHFP => |a| if (b := other.asSshfp()) a.equals(b.*) else false,
            .SVCB => |a| if (b := other.asSvcb()) a.equals(b.*) else false,
            .TLSA => |a| if (b := other.asTlsa()) a.equals(b.*) else false,
            .TSIG => |a| if (b := other.asTsig()) a.equals(b.*) else false,
            .TXT => |a| if (b := other.asTxt()) a.equals(b.*) else false,
            .Unknown => |a| if (b := other.asUnknown()) a.equals(b.*) else false,
            .ZERO => other.isZero(),
        };
    }
}

// ============================================================================
// RData Factory Helpers, Target Name Extraction, Wire Size & Roundtrip Helpers
// ============================================================================

pub fn rdataA(a: u8, b: u8, c: u8, d: u8): RData {
    return RData { A: A.init(a, b, c, d) };
}

pub fn rdataAAAA(octets: [16]u8): RData {
    return RData { AAAA: AAAA.fromOctets(octets) };
}

pub fn rdataCname(target: Name): RData {
    return RData { CNAME: CNAME.init(target) };
}

pub fn rdataNs(target: Name): RData {
    return RData { NS: NS.init(target) };
}

pub fn rdataPtr(target: Name): RData {
    return RData { PTR: PTR.init(target) };
}

pub fn rdataAname(target: Name): RData {
    return RData { ANAME: ANAME.init(target) };
}

pub fn rdataMx(preference: u16, exchange: Name): RData {
    return RData { MX: MX.init(preference, exchange) };
}

pub fn rdataSoa(mname: Name, rname: Name, serial: u32, refresh: i32, retry: i32, expire: i32, minimum: u32): RData {
    return RData { SOA: SOA.init(mname, rname, serial, refresh, retry, expire, minimum) };
}

pub fn rdataSrv(priority: u16, weight: u16, port: u16, target: Name): RData {
    return RData { SRV: SRV.init(priority, weight, port, target) };
}

pub fn rdataTxt(alloc: std.mem.Allocator, text: []const u8): ProtoErr!RData {
    return RData { TXT: TXT.fromBytes(alloc, text)? };
}

/// Extract the primary target domain name from RDATA types that reference another host/domain
/// (used for additional-section glue lookup and CNAME chasing).
pub fn extractTargetName(rd: *const RData): Name? {
    return switch (rd.*) {
        .CNAME => |v| v.getName(),
        .ANAME => |v| v.getName(),
        .NS => |v| v.getName(),
        .PTR => |v| v.getName(),
        .MX => |v| v.getExchange(),
        .SRV => |v| v.getTarget(),
        .SOA => |v| v.getMname(),
        .NAPTR => |v| v.getReplacement(),
        .SVCB => |v| v.getTargetName(),
        .HTTPS => |v| v.asSvcb().getTargetName(),
        .NSEC => |v| v.getNextDomainName(),
        .RRSIG => |v| v.getSignerName(),
        .SIG => |v| v.getSignerName(),
        else => null,
    };
}

/// Estimate the uncompressed wire length of an `RData` payload (for UDP 512 / EDNS0 sizing).
pub fn estimateRDataWireSize(rd: *const RData): usize {
    return switch (rd.*) {
        .A => 4,
        .AAAA => 16,
        .ANAME => |v| v.getName().wireLen(),
        .CNAME => |v| v.getName().wireLen(),
        .NS => |v| v.getName().wireLen(),
        .PTR => |v| v.getName().wireLen(),
        .MX => |v| 2 + v.getExchange().wireLen(),
        .SOA => |v| v.getMname().wireLen() + v.getRname().wireLen() + 20,
        .SRV => |v| 6 + v.getTarget().wireLen(),
        .CAA => |v| 2 + v.getTag().len + v.getValue().len,
        .CSYNC => 10,
        .HINFO => |v| 2 + v.getCpu().len + v.getOs().len,
        .NAPTR => |v| 7 + v.getFlags().len + v.getServices().len + v.getRegexp().len + v.getReplacement().wireLen(),
        .NULL => |v| v.asBytes().len,
        .OPENPGPKEY => |v| v.asBytes().len,
        .SSHFP => |v| 2 + v.getFingerprint().len,
        .TLSA => |v| 3 + v.getCertData().len,
        .DNSKEY => |v| 4 + v.publicKey().len,
        .CDNSKEY => |v| 4 + v.public_key.len,
        .DS => |v| 4 + v.getDigest().len,
        .CDS => |v| 4 + v.digest.len,
        .KEY => |v| 4 + v.publicKey().len,
        .RRSIG => |v| 18 + v.getSignerName().wireLen() + v.getSig().len,
        .SIG => |v| 18 + v.getSignerName().wireLen() + v.getSig().len,
        .NSEC => |v| v.getNextDomainName().wireLen() + 8,
        .NSEC3 => |v| 6 + v.getSalt().len + v.getNextHashedOwnerName().len + 8,
        .NSEC3PARAM => |v| 5 + v.getSalt().len,
        .TSIG => |v| v.getAlgorithm().toName().wireLen() + 16 + v.getMac().len + v.getOther().len,
        .Unknown => |v| v.asBytes().len,
        .ZERO => 0,
        else => 32,
    };
}

/// Encode an `RData` value directly into an owned wire byte slice.
pub fn rdataToWireAlloc(alloc: std.mem.Allocator, rd: *const RData): ProtoErr![]u8 {
    let enc = BinEncoder.init(alloc);
    defer enc.deinit();
    rd.emit(*enc)?;
    return enc.intoOwnedSlice();
}

/// Decode an `RData` value directly from an exact wire byte slice.
pub fn rdataFromWire(alloc: std.mem.Allocator, rt: RecordType, wire: []const u8): ProtoErr!RData {
    let decoder = BinDecoder.init(wire);
    return RData.read(alloc, rt, *decoder, wire.len);
}

// ============================================================================
// Extended & DNSSEC RData Factories, Content Hashing & Classification Helpers
// ============================================================================

pub fn rdataCaa(caa: CAA): RData { return RData { CAA: caa }; }
pub fn rdataCsync(csync: CSYNC): RData { return RData { CSYNC: csync }; }
pub fn rdataNaptr(naptr: NAPTR): RData { return RData { NAPTR: naptr }; }
pub fn rdataSshfp(sshfp: SSHFP): RData { return RData { SSHFP: sshfp }; }
pub fn rdataTlsa(tlsa: TLSA): RData { return RData { TLSA: tlsa }; }
pub fn rdataOpt(opt: OPT): RData { return RData { OPT: opt }; }
pub fn rdataSvcb(svcb: SVCB): RData { return RData { SVCB: svcb }; }
pub fn rdataHttps(https: HTTPS): RData { return RData { HTTPS: https }; }
pub fn rdataDnskey(dk: DNSKEY): RData { return RData { DNSKEY: dk }; }
pub fn rdataDs(ds: DS): RData { return RData { DS: ds }; }
pub fn rdataRrsig(rrsig: RRSIG): RData { return RData { RRSIG: rrsig }; }
pub fn rdataNsec(nsec: NSEC): RData { return RData { NSEC: nsec }; }
pub fn rdataNsec3(nsec3: NSEC3): RData { return RData { NSEC3: nsec3 }; }
pub fn rdataNsec3Param(p: NSEC3PARAM): RData { return RData { NSEC3PARAM: p }; }
pub fn rdataTsig(tsig: TSIG): RData { return RData { TSIG: tsig }; }
pub fn rdataUnknown(u: UnknownRData): RData { return RData { Unknown: u }; }

/// Returns true if this RData is a zone delegation indicator (`NS` or `DS`).
pub fn isDelegationRData(rd: *const RData): bool {
    return switch (rd.*) {
        .NS, .DS => true,
        else => false,
    };
}

/// Returns true if this RData is a singleton-per-owner RR type (`SOA` or `CNAME`).
pub fn isSingletonRData(rd: *const RData): bool {
    return switch (rd.*) {
        .SOA, .CNAME => true,
        else => false,
    };
}

/// Compute a fast FNV-1a 64-bit content hash over an `RData`'s canonical wire encoding.
pub fn rdataCanonicalHash(alloc: std.mem.Allocator, rd: *const RData): ProtoErr!u64 {
    const wire = rd.toCanonicalWireAlloc(alloc)?;
    defer { unsafe { alloc.free(wire); } }
    let h: u64 = 0xcbf29ce484222325;
    h = h ^ (rd.recordType().toU16() as u64);
    h = h *% 0x100000001b3;
    let i: usize = 0;
    while (i < wire.len) {
        h = h ^ (wire[i] as u64);
        h = h *% 0x100000001b3;
        i += 1;
    }
    return h;
}
