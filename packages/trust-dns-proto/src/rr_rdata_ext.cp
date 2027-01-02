// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/rdata/{caa,csync,naptr,sshfp,tlsa,opt,svcb,https,unknown}.rs)
// Extended DNS RDATA types: CAA, CSYNC, NAPTR, SSHFP, TLSA, OPT/EDNS0 (with ECS), SVCB/HTTPS, and UnknownRData.

import { bytesEq, readU16BE, writeU16BE } from "cap:bin";
import { Base64Variant, encodeToSlice } from "cap:base64";
import { ProtoErr, fmtU64Into, fmtStrInto } from "./error.cp";
import {
    BinEncoder,
    BinDecoder,
    compareWireBytes,
    dupeBytes,
    encodeHexUpperInto,
} from "./serialize_binary.cp";
import { Name, toAsciiLower, isAsciiAlnum } from "./rr_domain.cp";
import { TypeBitMap } from "./rr_types.cp";
import {
    formatCharStringInto,
    formatIpv4BytesInto,
    formatIpv6BytesInto,
} from "./rr_rdata_basic.cp";

import { ManagedVec } from "cap:col";
const std = @import("std");

fn eqAsciiLower(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (toAsciiLower(a[i]) != toAsciiLower(b[i])) { return false; }
        i += 1;
    }
    return true;
}

// ============================================================================
// CAA (RFC 6844 / RFC 8659) — Certification Authority Authorization
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CaaProperty: u8 {
    Issue = 0,
    IssueWild = 1,
    Iodef = 2,
    Unknown = 3,
}

pub struct CAA {
    issuer_critical: bool = false;
    tag: []u8 = "";
    value: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, issuer_critical: bool, tag: []const u8, value: []const u8): ProtoErr!CAA {
        if (tag.len == 0 || tag.len > 255) {
            return error.InvalidCaaTag;
        }
        let i: usize = 0;
        while (i < tag.len) {
            if (!isAsciiAlnum(tag[i])) {
                return error.InvalidCaaTag;
            }
            i += 1;
        }
        const t = dupeBytes(alloc, tag)?;
        const v = dupeBytes(alloc, value) catch {
            unsafe { alloc.free(t); }
            return error.OutOfMemory;
        };
        return CAA {
            issuer_critical: issuer_critical,
            tag: t,
            value: v,
            owned: true,
        };
    }

    pub static fn newIssue(alloc: std.mem.Allocator, issuer_critical: bool, value: []const u8): ProtoErr!CAA {
        return CAA.init(alloc, issuer_critical, "issue", value);
    }

    pub static fn newIssueWild(alloc: std.mem.Allocator, issuer_critical: bool, value: []const u8): ProtoErr!CAA {
        return CAA.init(alloc, issuer_critical, "issuewild", value);
    }

    pub static fn newIodef(alloc: std.mem.Allocator, issuer_critical: bool, url: []const u8): ProtoErr!CAA {
        return CAA.init(alloc, issuer_critical, "iodef", url);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.tag.len > 0) { unsafe { alloc.free(_.tag); } }
            if (_.value.len > 0) { unsafe { alloc.free(_.value); } }
        }
        _.tag = "";
        _.value = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!CAA {
        return CAA.init(alloc, _.issuer_critical, _.tag, _.value);
    }

    pub fn isIssuerCritical(): bool { return _.issuer_critical; }
    pub fn getTag(): []const u8 { return _.tag; }
    pub fn getValue(): []const u8 { return _.value; }

    pub fn property(): CaaProperty {
        if (eqAsciiLower(_.tag, "issue")) { return CaaProperty.Issue; }
        if (eqAsciiLower(_.tag, "issuewild")) { return CaaProperty.IssueWild; }
        if (eqAsciiLower(_.tag, "iodef")) { return CaaProperty.Iodef; }
        return CaaProperty.Unknown;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        const flags: u8 = if (_.issuer_critical) 0x80 else 0x00;
        encoder.emit(flags)?;
        encoder.emitCharacterData(_.tag)?;
        return encoder.emitVec(_.value);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!CAA {
        if (rdata_len < 2) {
            return error.IncorrectRDataLengthRead;
        }
        const start = decoder.getIndex();
        const flags = (decoder.pop()?).unverified();
        const issuer_critical = (flags & 0x80) != 0;
        const tag_slice = (decoder.readCharacterData()?).unverified();
        const consumed = decoder.getIndex() - start;
        if (consumed > rdata_len) {
            return error.IncorrectRDataLengthRead;
        }
        const val_len = rdata_len - consumed;
        const val_slice = (decoder.readSlice(val_len)?).unverified();
        return CAA.init(alloc, issuer_critical, tag_slice, val_slice);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        const flag_num: u64 = if (_.issuer_critical) 128 else 0;
        pos = fmtU64Into(dst, pos, flag_num);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtStrInto(dst, pos, _.tag);
        pos = fmtStrInto(dst, pos, " ");
        pos = formatCharStringInto(dst, pos, _.value)?;
        return dst[0..pos];
    }

    pub fn equals(other: CAA): bool {
        return _.issuer_critical == other.issuer_critical
            && eqAsciiLower(_.tag, other.tag)
            && bytesEq(_.value, other.value);
    }

    pub fn cmp(other: CAA): i32 {
        const fa: u8 = if (_.issuer_critical) 128 else 0;
        const fb: u8 = if (other.issuer_critical) 128 else 0;
        if (fa < fb) { return -1; }
        if (fa > fb) { return 1; }
        const tc = compareWireBytes(_.tag, other.tag);
        if (tc != 0) { return tc; }
        return compareWireBytes(_.value, other.value);
    }
}

// ============================================================================
// CSYNC (RFC 7477) — Child-to-Parent Synchronization
// ============================================================================

@[Copy, Clone, Debug]
pub struct CSYNC {
    soa_serial: u32 = 0;
    immediate: bool = false;
    soa_minimum: bool = false;
    type_bit_maps: TypeBitMap = TypeBitMap.empty();

    pub static fn init(soa_serial: u32, immediate: bool, soa_minimum: bool, types: TypeBitMap): CSYNC {
        return CSYNC {
            soa_serial: soa_serial,
            immediate: immediate,
            soa_minimum: soa_minimum,
            type_bit_maps: types,
        };
    }

    pub fn getSoaSerial(): u32 { return _.soa_serial; }
    pub fn isImmediate(): bool { return _.immediate; }
    pub fn isSoaMinimum(): bool { return _.soa_minimum; }
    pub fn getTypeBitMaps(): TypeBitMap { return _.type_bit_maps; }

    pub fn flags(): u16 {
        let f: u16 = 0;
        if (_.immediate) { f = f | 0x0001; }
        if (_.soa_minimum) { f = f | 0x0002; }
        return f;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU32(_.soa_serial)?;
        encoder.emitU16(_.flags())?;
        return _.type_bit_maps.emit(encoder);
    }

    pub static fn read(decoder: *BinDecoder, rdata_len: usize): ProtoErr!CSYNC {
        if (rdata_len < 6) {
            return error.IncorrectRDataLengthRead;
        }
        const soa_serial = (decoder.readU32()?).unverified();
        const flags_raw = (decoder.readU16()?).unverified();
        if ((flags_raw & 0xFFFC) != 0) {
            return error.UnrecognizedCsyncFlags;
        }
        const immediate = (flags_raw & 0x0001) != 0;
        const soa_minimum = (flags_raw & 0x0002) != 0;
        const tbm = TypeBitMap.read(decoder, rdata_len - 6)?;
        return CSYNC.init(soa_serial, immediate, soa_minimum, tbm);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.soa_serial as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.flags() as u64);
        if (!_.type_bit_maps.isEmpty()) {
            pos = fmtStrInto(dst, pos, " ");
            const tbm_str = _.type_bit_maps.formatInto(dst[pos..dst.len])?;
            pos += tbm_str.len;
        }
        return dst[0..pos];
    }

    pub fn equals(other: CSYNC): bool {
        return _.soa_serial == other.soa_serial
            && _.immediate == other.immediate
            && _.soa_minimum == other.soa_minimum
            && _.type_bit_maps.equals(other.type_bit_maps);
    }

    pub fn cmp(other: CSYNC): i32 {
        if (_.soa_serial < other.soa_serial) { return -1; }
        if (_.soa_serial > other.soa_serial) { return 1; }
        if (_.flags() < other.flags()) { return -1; }
        if (_.flags() > other.flags()) { return 1; }
        return 0;
    }
}

// ============================================================================
// NAPTR (RFC 3403) — Naming Authority Pointer
// ============================================================================

pub struct NAPTR {
    order: u16 = 0;
    preference: u16 = 0;
    flags: []u8 = "";
    services: []u8 = "";
    regexp: []u8 = "";
    replacement: Name = Name.root();
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        order: u16,
        preference: u16,
        flags: []const u8,
        services: []const u8,
        regexp: []const u8,
        replacement: Name,
    ): ProtoErr!NAPTR {
        if (flags.len > 255 || services.len > 255 || regexp.len > 255) {
            return error.CharacterDataTooLong;
        }
        const f = dupeBytes(alloc, flags)?;
        const s = dupeBytes(alloc, services) catch {
            unsafe { alloc.free(f); }
            return error.OutOfMemory;
        };
        const r = dupeBytes(alloc, regexp) catch {
            unsafe { alloc.free(f); }
            unsafe { alloc.free(s); }
            return error.OutOfMemory;
        };
        return NAPTR {
            order: order,
            preference: preference,
            flags: f,
            services: s,
            regexp: r,
            replacement: replacement,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.flags.len > 0) { unsafe { alloc.free(_.flags); } }
            if (_.services.len > 0) { unsafe { alloc.free(_.services); } }
            if (_.regexp.len > 0) { unsafe { alloc.free(_.regexp); } }
        }
        _.flags = "";
        _.services = "";
        _.regexp = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!NAPTR {
        return NAPTR.init(alloc, _.order, _.preference, _.flags, _.services, _.regexp, _.replacement);
    }

    pub fn getOrder(): u16 { return _.order; }
    pub fn getPreference(): u16 { return _.preference; }
    pub fn getFlags(): []const u8 { return _.flags; }
    pub fn getServices(): []const u8 { return _.services; }
    pub fn getRegexp(): []const u8 { return _.regexp; }
    pub fn getReplacement(): Name { return _.replacement; }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.order)?;
        encoder.emitU16(_.preference)?;
        encoder.emitCharacterData(_.flags)?;
        encoder.emitCharacterData(_.services)?;
        encoder.emitCharacterData(_.regexp)?;
        // RFC 3403 §4.1: replacement name MUST NOT be compressed.
        return _.replacement.emitAsCanonical(encoder, true);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!NAPTR {
        const start = decoder.getIndex();
        const order = (decoder.readU16()?).unverified();
        const preference = (decoder.readU16()?).unverified();
        const flags = (decoder.readCharacterData()?).unverified();
        const services = (decoder.readCharacterData()?).unverified();
        const regexp = (decoder.readCharacterData()?).unverified();
        const replacement = Name.read(decoder)?;
        decoder.verifyConsumed(start, rdata_len)?;
        return NAPTR.init(alloc, order, preference, flags, services, regexp, replacement);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.order as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.preference as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = formatCharStringInto(dst, pos, _.flags)?;
        pos = fmtStrInto(dst, pos, " ");
        pos = formatCharStringInto(dst, pos, _.services)?;
        pos = fmtStrInto(dst, pos, " ");
        pos = formatCharStringInto(dst, pos, _.regexp)?;
        pos = fmtStrInto(dst, pos, " ");
        const rep_str = _.replacement.formatInto(dst[pos..dst.len])?;
        pos += rep_str.len;
        return dst[0..pos];
    }

    pub fn equals(other: NAPTR): bool {
        return _.order == other.order
            && _.preference == other.preference
            && bytesEq(_.flags, other.flags)
            && bytesEq(_.services, other.services)
            && bytesEq(_.regexp, other.regexp)
            && _.replacement.eqIgnoreCase(other.replacement);
    }

    pub fn cmp(other: NAPTR): i32 {
        if (_.order < other.order) { return -1; }
        if (_.order > other.order) { return 1; }
        if (_.preference < other.preference) { return -1; }
        if (_.preference > other.preference) { return 1; }
        const fc = compareWireBytes(_.flags, other.flags);
        if (fc != 0) { return fc; }
        const sc = compareWireBytes(_.services, other.services);
        if (sc != 0) { return sc; }
        const rc = compareWireBytes(_.regexp, other.regexp);
        if (rc != 0) { return rc; }
        return _.replacement.cmpCanonical(other.replacement);
    }
}

// ============================================================================
// SSHFP (RFC 4255 / RFC 6594 / RFC 7479) — SSH Public Key Fingerprint
// ============================================================================

@[Copy, Clone, Debug]
pub enum SshfpAlgorithm {
    RSA: void,
    DSA: void,
    ECDSA: void,
    Ed25519: void,
    Ed448: void,
    Unassigned: u8,

    pub static fn fromU8(val: u8): SshfpAlgorithm {
        return switch (val) {
            1 => SshfpAlgorithm.RSA,
            2 => SshfpAlgorithm.DSA,
            3 => SshfpAlgorithm.ECDSA,
            4 => SshfpAlgorithm.Ed25519,
            6 => SshfpAlgorithm.Ed448,
            else => SshfpAlgorithm { Unassigned: val },
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .RSA => 1,
            .DSA => 2,
            .ECDSA => 3,
            .Ed25519 => 4,
            .Ed448 => 6,
            .Unassigned => |v| v,
        };
    }
}

@[Copy, Clone, Debug]
pub enum SshfpFingerprintType {
    Sha1: void,
    Sha256: void,
    Unassigned: u8,

    pub static fn fromU8(val: u8): SshfpFingerprintType {
        return switch (val) {
            1 => SshfpFingerprintType.Sha1,
            2 => SshfpFingerprintType.Sha256,
            else => SshfpFingerprintType { Unassigned: val },
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .Sha1 => 1,
            .Sha256 => 2,
            .Unassigned => |v| v,
        };
    }
}

pub struct SSHFP {
    algorithm: SshfpAlgorithm = SshfpAlgorithm.RSA;
    fingerprint_type: SshfpFingerprintType = SshfpFingerprintType.Sha256;
    fingerprint: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        algorithm: SshfpAlgorithm,
        fingerprint_type: SshfpFingerprintType,
        fingerprint: []const u8,
    ): ProtoErr!SSHFP {
        const fp = dupeBytes(alloc, fingerprint)?;
        return SSHFP {
            algorithm: algorithm,
            fingerprint_type: fingerprint_type,
            fingerprint: fp,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.fingerprint.len > 0) {
            unsafe { alloc.free(_.fingerprint); }
        }
        _.fingerprint = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!SSHFP {
        return SSHFP.init(alloc, _.algorithm, _.fingerprint_type, _.fingerprint);
    }

    pub fn getAlgorithm(): SshfpAlgorithm { return _.algorithm; }
    pub fn getFingerprintType(): SshfpFingerprintType { return _.fingerprint_type; }
    pub fn getFingerprint(): []const u8 { return _.fingerprint; }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emit(_.algorithm.toU8())?;
        encoder.emit(_.fingerprint_type.toU8())?;
        return encoder.emitVec(_.fingerprint);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!SSHFP {
        if (rdata_len < 2) {
            return error.IncorrectRDataLengthRead;
        }
        const alg = SshfpAlgorithm.fromU8((decoder.pop()?).unverified());
        const fpt = SshfpFingerprintType.fromU8((decoder.pop()?).unverified());
        const fp = decoder.readVec(alloc, rdata_len - 2)?;
        return SSHFP {
            algorithm: alg,
            fingerprint_type: fpt,
            fingerprint: fp,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.fingerprint_type.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        const hex = encodeHexUpperInto(dst[pos..dst.len], _.fingerprint)?;
        pos += hex.len;
        return dst[0..pos];
    }

    pub fn equals(other: SSHFP): bool {
        return _.algorithm.toU8() == other.algorithm.toU8()
            && _.fingerprint_type.toU8() == other.fingerprint_type.toU8()
            && bytesEq(_.fingerprint, other.fingerprint);
    }

    pub fn cmp(other: SSHFP): i32 {
        if (_.algorithm.toU8() < other.algorithm.toU8()) { return -1; }
        if (_.algorithm.toU8() > other.algorithm.toU8()) { return 1; }
        if (_.fingerprint_type.toU8() < other.fingerprint_type.toU8()) { return -1; }
        if (_.fingerprint_type.toU8() > other.fingerprint_type.toU8()) { return 1; }
        return compareWireBytes(_.fingerprint, other.fingerprint);
    }
}

// ============================================================================
// TLSA (RFC 6698 / RFC 7218) — DANE Certificate Association
// ============================================================================

@[Copy, Clone, Debug]
pub enum CertUsage {
    PKIXTA: void,
    PKIXEE: void,
    DANETA: void,
    DANEEE: void,
    Private: void,
    Unassigned: u8,

    pub static fn fromU8(val: u8): CertUsage {
        return switch (val) {
            0 => CertUsage.PKIXTA,
            1 => CertUsage.PKIXEE,
            2 => CertUsage.DANETA,
            3 => CertUsage.DANEEE,
            255 => CertUsage.Private,
            else => CertUsage { Unassigned: val },
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .PKIXTA => 0,
            .PKIXEE => 1,
            .DANETA => 2,
            .DANEEE => 3,
            .Private => 255,
            .Unassigned => |v| v,
        };
    }
}

@[Copy, Clone, Debug]
pub enum Selector {
    Full: void,
    Spki: void,
    Private: void,
    Unassigned: u8,

    pub static fn fromU8(val: u8): Selector {
        return switch (val) {
            0 => Selector.Full,
            1 => Selector.Spki,
            255 => Selector.Private,
            else => Selector { Unassigned: val },
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .Full => 0,
            .Spki => 1,
            .Private => 255,
            .Unassigned => |v| v,
        };
    }
}

@[Copy, Clone, Debug]
pub enum Matching {
    Raw: void,
    Sha256: void,
    Sha512: void,
    Private: void,
    Unassigned: u8,

    pub static fn fromU8(val: u8): Matching {
        return switch (val) {
            0 => Matching.Raw,
            1 => Matching.Sha256,
            2 => Matching.Sha512,
            255 => Matching.Private,
            else => Matching { Unassigned: val },
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .Raw => 0,
            .Sha256 => 1,
            .Sha512 => 2,
            .Private => 255,
            .Unassigned => |v| v,
        };
    }
}

pub struct TLSA {
    cert_usage: CertUsage = CertUsage.DANEEE;
    selector: Selector = Selector.Spki;
    matching: Matching = Matching.Sha256;
    cert_data: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        cert_usage: CertUsage,
        selector: Selector,
        matching: Matching,
        cert_data: []const u8,
    ): ProtoErr!TLSA {
        const data = dupeBytes(alloc, cert_data)?;
        return TLSA {
            cert_usage: cert_usage,
            selector: selector,
            matching: matching,
            cert_data: data,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.cert_data.len > 0) {
            unsafe { alloc.free(_.cert_data); }
        }
        _.cert_data = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!TLSA {
        return TLSA.init(alloc, _.cert_usage, _.selector, _.matching, _.cert_data);
    }

    pub fn getCertUsage(): CertUsage { return _.cert_usage; }
    pub fn getSelector(): Selector { return _.selector; }
    pub fn getMatching(): Matching { return _.matching; }
    pub fn getCertData(): []const u8 { return _.cert_data; }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emit(_.cert_usage.toU8())?;
        encoder.emit(_.selector.toU8())?;
        encoder.emit(_.matching.toU8())?;
        return encoder.emitVec(_.cert_data);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!TLSA {
        if (rdata_len < 3) {
            return error.IncorrectRDataLengthRead;
        }
        const usage = CertUsage.fromU8((decoder.pop()?).unverified());
        const sel = Selector.fromU8((decoder.pop()?).unverified());
        const mat = Matching.fromU8((decoder.pop()?).unverified());
        const data = decoder.readVec(alloc, rdata_len - 3)?;
        return TLSA {
            cert_usage: usage,
            selector: sel,
            matching: mat,
            cert_data: data,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.cert_usage.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.selector.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.matching.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        const hex = encodeHexUpperInto(dst[pos..dst.len], _.cert_data)?;
        pos += hex.len;
        return dst[0..pos];
    }

    pub fn equals(other: TLSA): bool {
        return _.cert_usage.toU8() == other.cert_usage.toU8()
            && _.selector.toU8() == other.selector.toU8()
            && _.matching.toU8() == other.matching.toU8()
            && bytesEq(_.cert_data, other.cert_data);
    }

    pub fn cmp(other: TLSA): i32 {
        if (_.cert_usage.toU8() < other.cert_usage.toU8()) { return -1; }
        if (_.cert_usage.toU8() > other.cert_usage.toU8()) { return 1; }
        if (_.selector.toU8() < other.selector.toU8()) { return -1; }
        if (_.selector.toU8() > other.selector.toU8()) { return 1; }
        if (_.matching.toU8() < other.matching.toU8()) { return -1; }
        if (_.matching.toU8() > other.matching.toU8()) { return 1; }
        return compareWireBytes(_.cert_data, other.cert_data);
    }
}

// ============================================================================
// OPT / EDNS0 (RFC 6891, RFC 7871 ECS, RFC 7873 Cookie, RFC 8914 EDE)
// ============================================================================

@[Copy, Clone, Debug]
pub enum EdnsCode {
    Zero: void,
    NSID: void,
    DAU: void,
    DHU: void,
    N3U: void,
    Subnet: void,
    Expire: void,
    Cookie: void,
    Keepalive: void,
    Padding: void,
    Chain: void,
    ExtendedDnsError: void,
    Unknown: u16,

    pub static fn fromU16(val: u16): EdnsCode {
        return switch (val) {
            0 => EdnsCode.Zero,
            3 => EdnsCode.NSID,
            5 => EdnsCode.DAU,
            6 => EdnsCode.DHU,
            7 => EdnsCode.N3U,
            8 => EdnsCode.Subnet,
            9 => EdnsCode.Expire,
            10 => EdnsCode.Cookie,
            11 => EdnsCode.Keepalive,
            12 => EdnsCode.Padding,
            13 => EdnsCode.Chain,
            15 => EdnsCode.ExtendedDnsError,
            else => EdnsCode { Unknown: val },
        };
    }

    pub fn toU16(): u16 {
        return switch (_) {
            .Zero => 0,
            .NSID => 3,
            .DAU => 5,
            .DHU => 6,
            .N3U => 7,
            .Subnet => 8,
            .Expire => 9,
            .Cookie => 10,
            .Keepalive => 11,
            .Padding => 12,
            .Chain => 13,
            .ExtendedDnsError => 15,
            .Unknown => |v| v,
        };
    }

    pub fn equals(other: EdnsCode): bool {
        return _.toU16() == other.toU16();
    }
}

/// RFC 7871 EDNS Client Subnet (ECS) option payload.
@[Copy, Clone, Debug]
pub struct ClientSubnet {
    /// IANA Address Family: 1 = IPv4, 2 = IPv6
    family: u16 = 1;
    source_prefix: u8 = 0;
    scope_prefix: u8 = 0;
    addr: [16]u8 = [0; 16];

    pub static fn initV4(ipv4: [4]u8, source_prefix: u8, scope_prefix: u8): ProtoErr!ClientSubnet {
        if (source_prefix > 32 || scope_prefix > 32) {
            return error.InvalidEdnsOption;
        }
        let ecs = ClientSubnet {
            family: 1,
            source_prefix: source_prefix,
            scope_prefix: scope_prefix,
        };
        let i: usize = 0;
        while (i < 4) {
            ecs.addr[i] = ipv4[i];
            i += 1;
        }
        return ecs;
    }

    pub static fn initV6(ipv6: [16]u8, source_prefix: u8, scope_prefix: u8): ProtoErr!ClientSubnet {
        if (source_prefix > 128 || scope_prefix > 128) {
            return error.InvalidEdnsOption;
        }
        return ClientSubnet {
            family: 2,
            source_prefix: source_prefix,
            scope_prefix: scope_prefix,
            addr: ipv6,
        };
    }

    pub fn wireAddrLen(): usize {
        return ((_.source_prefix as usize) + 7) / 8;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.family)?;
        encoder.emit(_.source_prefix)?;
        encoder.emit(_.scope_prefix)?;
        const n = _.wireAddrLen();
        return encoder.emitVec(_.addr[0..n]);
    }

    pub static fn read(decoder: *BinDecoder, len: usize): ProtoErr!ClientSubnet {
        if (len < 4) {
            return error.InvalidEdnsOption;
        }
        const family = (decoder.readU16()?).unverified();
        const source_prefix = (decoder.pop()?).unverified();
        const scope_prefix = (decoder.pop()?).unverified();
        const max_bits: u8 = if (family == 1) 32 else if (family == 2) 128 else return error.InvalidEdnsOption;
        if (source_prefix > max_bits || scope_prefix > max_bits) {
            return error.InvalidEdnsOption;
        }
        const addr_len = ((source_prefix as usize) + 7) / 8;
        if (len != 4 + addr_len) {
            return error.InvalidEdnsOption;
        }
        const slice = (decoder.readSlice(addr_len)?).unverified();
        let ecs = ClientSubnet {
            family: family,
            source_prefix: source_prefix,
            scope_prefix: scope_prefix,
        };
        let i: usize = 0;
        while (i < addr_len) {
            ecs.addr[i] = slice[i];
            i += 1;
        }
        return ecs;
    }
}

/// Single EDNS0 option TLV (`OPTION-CODE (2B) + OPTION-LENGTH (2B) + OPTION-DATA`).
pub struct EdnsOption {
    code: EdnsCode = EdnsCode.Zero;
    data: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, code: EdnsCode, data: []const u8): ProtoErr!EdnsOption {
        const copy = dupeBytes(alloc, data)?;
        return EdnsOption {
            code: code,
            data: copy,
            owned: true,
        };
    }

    pub static fn fromClientSubnet(alloc: std.mem.Allocator, ecs: ClientSubnet): ProtoErr!EdnsOption {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        ecs.emit(*enc)?;
        return EdnsOption.init(alloc, EdnsCode.Subnet, enc.asSlice());
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.data.len > 0) {
            unsafe { alloc.free(_.data); }
        }
        _.data = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!EdnsOption {
        return EdnsOption.init(alloc, _.code, _.data);
    }

    pub fn getCode(): EdnsCode { return _.code; }
    pub fn asBytes(): []const u8 { return _.data; }

    pub fn asClientSubnet(): ProtoErr!ClientSubnet {
        if (!_.code.equals(EdnsCode.Subnet)) {
            return error.InvalidEdnsOption;
        }
        let decoder = BinDecoder.init(_.data);
        return ClientSubnet.read(*decoder, _.data.len);
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        if (_.data.len > 65535) {
            return error.MaxBufferSizeExceeded;
        }
        encoder.emitU16(_.code.toU16())?;
        encoder.emitU16(_.data.len as u16)?;
        return encoder.emitVec(_.data);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder): ProtoErr!EdnsOption {
        const code = EdnsCode.fromU16((decoder.readU16()?).unverified());
        const opt_len = (decoder.readU16()?).unverified() as usize;
        const data = decoder.readVec(alloc, opt_len)?;
        return EdnsOption {
            code: code,
            data: data,
            owned: true,
        };
    }

    pub fn equals(other: EdnsOption): bool {
        return _.code.equals(other.code) && bytesEq(_.data, other.data);
    }
}

/// EDNS0 OPT Pseudo-RR RDATA (RFC 6891).
pub struct OPT {
    options: ManagedVec<EdnsOption>? = null;

    pub static fn empty(): OPT {
        return OPT {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.options != null) {
            let i: usize = 0;
            while (i < _.options.?.items.len) {
                _.options.?.items[i].deinit(alloc);
                i += 1;
            }
            _.options.?.deinit();
            _.options = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!OPT {
        let copy = OPT.empty();
        errdefer copy.deinit(alloc);
        if (_.options != null) {
            let i: usize = 0;
            while (i < _.options.?.items.len) {
                const opt = _.options.?.items[i].clone(alloc)?;
                if (copy.options == null) {
                    copy.options = ManagedVec<EdnsOption>.init(alloc);
                }
                copy.options.?.push(opt) catch {
                    let tmp = opt;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                i += 1;
            }
        }
        return copy;
    }

    pub fn len(): usize {
        if (_.options == null) { return 0; }
        return _.options.?.items.len;
    }
    pub fn isEmpty(): bool { return _.len() == 0; }

    /// Insert or replace an EDNS option by its `EdnsCode`.
    pub fn insert(*_, alloc: std.mem.Allocator, opt: EdnsOption): ProtoErr!void {
        if (_.options == null) {
            _.options = ManagedVec<EdnsOption>.init(alloc);
        }
        let i: usize = 0;
        while (i < _.options.?.items.len) {
            if (_.options.?.items[i].code.equals(opt.code)) {
                _.options.?.items[i].deinit(alloc);
                _.options.?.items[i] = opt;
                return;
            }
            i += 1;
        }
        _.options.?.push(opt) catch return error.OutOfMemory;
    }

    pub fn get(code: EdnsCode): EdnsOption? {
        if (_.options == null) { return null; }
        let i: usize = 0;
        while (i < _.options.?.items.len) {
            if (_.options.?.items[i].code.equals(code)) {
                return _.options.?.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn remove(*_, alloc: std.mem.Allocator, code: EdnsCode): bool {
        if (_.options == null) { return false; }
        let i: usize = 0;
        while (i < _.options.?.items.len) {
            if (_.options.?.items[i].code.equals(code)) {
                _.options.?.items[i].deinit(alloc);
                * = _.options.?.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        if (_.options == null) { return; }
        let i: usize = 0;
        while (i < _.options.?.items.len) {
            _.options.?.items[i].emit(encoder)?;
            i += 1;
        }
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!OPT {
        let opt = OPT.empty();
        errdefer opt.deinit(alloc);
        const start = decoder.getIndex();
        const end = start + rdata_len;
        if (end > decoder.len()) {
            return error.NotEnoughBytes;
        }
        while (decoder.getIndex() < end) {
            if (end - decoder.getIndex() < 4) {
                return error.IncorrectRDataLengthRead;
            }
            const item = EdnsOption.read(alloc, decoder)?;
            if (decoder.getIndex() > end) {
                let tmp = item;
                tmp.deinit(alloc);
                return error.IncorrectRDataLengthRead;
            }
            if (opt.options == null) {
                opt.options = ManagedVec<EdnsOption>.init(alloc);
            }
            opt.options.?.push(item) catch {
                let tmp = item;
                tmp.deinit(alloc);
                return error.OutOfMemory;
            };
        }
        return opt;
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtStrInto(dst, 0, "OPT(options=");
        pos = fmtU64Into(dst, pos, _.len() as u64);
        pos = fmtStrInto(dst, pos, ")");
        return dst[0..pos];
    }

    pub fn equals(other: OPT): bool {
        const n = _.len();
        if (n != other.len()) { return false; }
        let i: usize = 0;
        while (i < n) {
            if (!_.options.?.items[i].equals(other.options.?.items[i])) { return false; }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// SVCB / HTTPS (RFC 9460) — Service Binding & HTTPS Parameter Records
// ============================================================================

@[Copy, Clone, Debug]
pub enum SvcParamKey {
    Mandatory: void,
    Alpn: void,
    NoDefaultAlpn: void,
    Port: void,
    Ipv4Hint: void,
    EchConfigList: void,
    Ipv6Hint: void,
    DohPath: void,
    Unknown: u16,

    pub static fn fromU16(val: u16): SvcParamKey {
        return switch (val) {
            0 => SvcParamKey.Mandatory,
            1 => SvcParamKey.Alpn,
            2 => SvcParamKey.NoDefaultAlpn,
            3 => SvcParamKey.Port,
            4 => SvcParamKey.Ipv4Hint,
            5 => SvcParamKey.EchConfigList,
            6 => SvcParamKey.Ipv6Hint,
            7 => SvcParamKey.DohPath,
            else => SvcParamKey { Unknown: val },
        };
    }

    pub fn toU16(): u16 {
        return switch (_) {
            .Mandatory => 0,
            .Alpn => 1,
            .NoDefaultAlpn => 2,
            .Port => 3,
            .Ipv4Hint => 4,
            .EchConfigList => 5,
            .Ipv6Hint => 6,
            .DohPath => 7,
            .Unknown => |v| v,
        };
    }

    pub static fn fromStr(s: []const u8): ProtoErr!SvcParamKey {
        if (eqAsciiLower(s, "mandatory")) { return SvcParamKey.Mandatory; }
        if (eqAsciiLower(s, "alpn")) { return SvcParamKey.Alpn; }
        if (eqAsciiLower(s, "no-default-alpn")) { return SvcParamKey.NoDefaultAlpn; }
        if (eqAsciiLower(s, "port")) { return SvcParamKey.Port; }
        if (eqAsciiLower(s, "ipv4hint")) { return SvcParamKey.Ipv4Hint; }
        if (eqAsciiLower(s, "ech")) { return SvcParamKey.EchConfigList; }
        if (eqAsciiLower(s, "ipv6hint")) { return SvcParamKey.Ipv6Hint; }
        if (eqAsciiLower(s, "dohpath")) { return SvcParamKey.DohPath; }
        if (s.len > 3 && eqAsciiLower(s[0..3], "key")) {
            let acc: u32 = 0;
            let i: usize = 3;
            while (i < s.len) {
                if (s[i] < '0' || s[i] > '9') { return error.InvalidSvcParam; }
                acc = acc * 10 + ((s[i] - '0') as u32);
                if (acc > 65535) { return error.InvalidSvcParam; }
                i += 1;
            }
            return SvcParamKey.fromU16(acc as u16);
        }
        return error.InvalidSvcParam;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Mandatory => "mandatory",
            .Alpn => "alpn",
            .NoDefaultAlpn => "no-default-alpn",
            .Port => "port",
            .Ipv4Hint => "ipv4hint",
            .EchConfigList => "ech",
            .Ipv6Hint => "ipv6hint",
            .DohPath => "dohpath",
            .Unknown => "key",
        };
    }
}

/// Single SVCB/HTTPS SvcParam entry storing its canonical wire value bytes.
pub struct SvcParam {
    key: SvcParamKey = SvcParamKey { Unknown: 0 };
    value: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, key: SvcParamKey, value: []const u8): ProtoErr!SvcParam {
        const copy = dupeBytes(alloc, value)?;
        return SvcParam {
            key: key,
            value: copy,
            owned: true,
        };
    }

    pub static fn port(alloc: std.mem.Allocator, p: u16): ProtoErr!SvcParam {
        let buf: [2]u8 = [0; 2];
        * = writeU16BE(buf[0..2], 0, p);
        return SvcParam.init(alloc, SvcParamKey.Port, buf[0..2]);
    }

    pub static fn noDefaultAlpn(): SvcParam {
        return SvcParam {
            key: SvcParamKey.NoDefaultAlpn,
            value: "",
            owned: false,
        };
    }

    /// Construct an `alpn` SvcParam from a list of protocol IDs (e.g. `["h2", "h3"]`).
    pub static fn alpn(alloc: std.mem.Allocator, protos: []const []const u8): ProtoErr!SvcParam {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        let i: usize = 0;
        while (i < protos.len) {
            if (protos[i].len == 0 || protos[i].len > 255) {
                return error.InvalidSvcParam;
            }
            enc.emitCharacterData(protos[i])?;
            i += 1;
        }
        return SvcParam.init(alloc, SvcParamKey.Alpn, enc.asSlice());
    }

    /// Construct an `ipv4hint` SvcParam from a list of IPv4 addresses.
    pub static fn ipv4Hint(alloc: std.mem.Allocator, addrs: []const [4]u8): ProtoErr!SvcParam {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        let i: usize = 0;
        while (i < addrs.len) {
            enc.emitVec(addrs[i][0..4])?;
            i += 1;
        }
        return SvcParam.init(alloc, SvcParamKey.Ipv4Hint, enc.asSlice());
    }

    /// Construct an `ipv6hint` SvcParam from a list of IPv6 addresses.
    pub static fn ipv6Hint(alloc: std.mem.Allocator, addrs: []const [16]u8): ProtoErr!SvcParam {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        let i: usize = 0;
        while (i < addrs.len) {
            enc.emitVec(addrs[i][0..16])?;
            i += 1;
        }
        return SvcParam.init(alloc, SvcParamKey.Ipv6Hint, enc.asSlice());
    }

    pub static fn echConfig(alloc: std.mem.Allocator, ech_bytes: []const u8): ProtoErr!SvcParam {
        return SvcParam.init(alloc, SvcParamKey.EchConfigList, ech_bytes);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.value.len > 0) {
            unsafe { alloc.free(_.value); }
        }
        _.value = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!SvcParam {
        return SvcParam.init(alloc, _.key, _.value);
    }

    pub fn getKey(): SvcParamKey { return _.key; }
    pub fn asBytes(): []const u8 { return _.value; }

    pub fn asPort(): u16? {
        if (_.key.toU16() != 3 || _.value.len != 2) {
            return null;
        }
        return readU16BE(_.value, 0);
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        if (_.value.len > 65535) {
            return error.MaxBufferSizeExceeded;
        }
        encoder.emitU16(_.key.toU16())?;
        encoder.emitU16(_.value.len as u16)?;
        return encoder.emitVec(_.value);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        switch (_.key) {
            .Unknown => |v| {
                pos = fmtStrInto(dst, pos, "key");
                pos = fmtU64Into(dst, pos, v as u64);
            },
            else => {
                pos = fmtStrInto(dst, pos, _.key.asStr());
            },
        }
        if (_.key.toU16() == 2) {
            return dst[0..pos];
        }
        pos = fmtStrInto(dst, pos, "=");
        switch (_.key) {
            .Port => {
                if (p := _.asPort()) {
                    pos = fmtU64Into(dst, pos, p as u64);
                }
            },
            .Alpn => {
                pos = fmtStrInto(dst, pos, "\"");
                let idx: usize = 0;
                let first = true;
                while (idx < _.value.len) {
                    const seg_len = _.value[idx] as usize;
                    idx += 1;
                    if (idx + seg_len > _.value.len) { break; }
                    if (!first) { pos = fmtStrInto(dst, pos, ","); }
                    pos = fmtStrInto(dst, pos, _.value[idx..(idx + seg_len)]);
                    idx += seg_len;
                    first = false;
                }
                pos = fmtStrInto(dst, pos, "\"");
            },
            .Ipv4Hint => {
                let idx: usize = 0;
                while (idx + 4 <= _.value.len) {
                    if (idx > 0) { pos = fmtStrInto(dst, pos, ","); }
                    const ip_str = formatIpv4BytesInto(dst[pos..dst.len], [
                        _.value[idx], _.value[idx + 1], _.value[idx + 2], _.value[idx + 3],
                    ])?;
                    pos += ip_str.len;
                    idx += 4;
                }
            },
            .Ipv6Hint => {
                let idx: usize = 0;
                while (idx + 16 <= _.value.len) {
                    if (idx > 0) { pos = fmtStrInto(dst, pos, ","); }
                    let ip6: [16]u8 = [0; 16];
                    let k: usize = 0;
                    while (k < 16) { ip6[k] = _.value[idx + k]; k += 1; }
                    const ip_str = formatIpv6BytesInto(dst[pos..dst.len], ip6)?;
                    pos += ip_str.len;
                    idx += 16;
                }
            },
            .EchConfigList => {
                const b64 = encodeToSlice(dst[pos..dst.len], _.value, Base64Variant.Standard) catch return error.BufferTooSmall;
                pos += b64.len;
            },
            else => {
                pos = formatCharStringInto(dst, pos, _.value)?;
            },
        }
        return dst[0..pos];
    }

    pub fn equals(other: SvcParam): bool {
        return _.key.toU16() == other.key.toU16() && bytesEq(_.value, other.value);
    }
}

/// RFC 9460 SVCB Resource Record RDATA.
pub struct SVCB {
    svc_priority: u16 = 0;
    target_name: Name = Name.root();
    svc_params: ManagedVec<SvcParam>? = null;

    pub static fn init(svc_priority: u16, target_name: Name): SVCB {
        return SVCB {
            svc_priority: svc_priority,
            target_name: target_name,
        };
    }

    pub static fn aliasMode(target_name: Name): SVCB {
        return SVCB.init(0, target_name);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.svc_params != null) {
            let i: usize = 0;
            while (i < _.svc_params.?.items.len) {
                _.svc_params.?.items[i].deinit(alloc);
                i += 1;
            }
            _.svc_params.?.deinit();
            _.svc_params = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!SVCB {
        let copy = SVCB.init(_.svc_priority, _.target_name);
        errdefer copy.deinit(alloc);
        if (_.svc_params != null) {
            let i: usize = 0;
            while (i < _.svc_params.?.items.len) {
                const p = _.svc_params.?.items[i].clone(alloc)?;
                copy.addParam(alloc, p)?;
                i += 1;
            }
        }
        return copy;
    }

    pub fn getSvcPriority(): u16 { return _.svc_priority; }
    pub fn getTargetName(): Name { return _.target_name; }
    pub fn isAliasMode(): bool { return _.svc_priority == 0; }
    pub fn isServiceMode(): bool { return _.svc_priority > 0; }
    pub fn paramCount(): usize {
        if (_.svc_params == null) { return 0; }
        return _.svc_params.?.items.len;
    }

    /// Insert a `SvcParam` maintaining strict ascending key order (RFC 9460 §2.2).
    pub fn addParam(*_, alloc: std.mem.Allocator, param: SvcParam): ProtoErr!void {
        if (_.svc_params == null) {
            _.svc_params = ManagedVec<SvcParam>.init(alloc);
        }
        const key_num = param.key.toU16();
        let pos: usize = 0;
        while (pos < _.svc_params.?.items.len) {
            const cur = _.svc_params.?.items[pos].key.toU16();
            if (cur == key_num) {
                _.svc_params.?.items[pos].deinit(alloc);
                _.svc_params.?.items[pos] = param;
                return;
            }
            if (cur > key_num) {
                break;
            }
            pos += 1;
        }
        _.svc_params.?.insert(pos, param) catch return error.OutOfMemory;
    }

    pub fn getParam(key: SvcParamKey): SvcParam? {
        if (_.svc_params == null) { return null; }
        const target = key.toU16();
        let i: usize = 0;
        while (i < _.svc_params.?.items.len) {
            if (_.svc_params.?.items[i].key.toU16() == target) {
                return _.svc_params.?.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.svc_priority)?;
        // RFC 9460 §2.2: TargetName MUST NOT be compressed.
        _.target_name.emitAsCanonical(encoder, true)?;
        if (_.svc_params != null) {
            let i: usize = 0;
            while (i < _.svc_params.?.items.len) {
                _.svc_params.?.items[i].emit(encoder)?;
                i += 1;
            }
        }
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!SVCB {
        const start = decoder.getIndex();
        const end = start + rdata_len;
        if (end > decoder.len()) {
            return error.NotEnoughBytes;
        }
        const priority = (decoder.readU16()?).unverified();
        const target = Name.read(decoder)?;
        if (decoder.getIndex() > end) {
            return error.IncorrectRDataLengthRead;
        }
        let svcb = SVCB.init(priority, target);
        errdefer svcb.deinit(alloc);

        // RFC 9460 §2.4.2: AliasMode MUST have empty SvcParams.
        if (priority == 0 && decoder.getIndex() < end) {
            return error.InvalidSvcParam;
        }

        let last_key: i32 = -1;
        while (decoder.getIndex() < end) {
            if (end - decoder.getIndex() < 4) {
                return error.IncorrectRDataLengthRead;
            }
            const key_num = (decoder.readU16()?).unverified();
            const val_len = (decoder.readU16()?).unverified() as usize;
            if ((key_num as i32) <= last_key) {
                return error.InvalidSvcParam;
            }
            last_key = key_num as i32;
            if (decoder.getIndex() + val_len > end) {
                return error.IncorrectRDataLengthRead;
            }
            const val = decoder.readVec(alloc, val_len)?;
            const param = SvcParam {
                key: SvcParamKey.fromU16(key_num),
                value: val,
                owned: true,
            };
            if (svcb.svc_params == null) {
                svcb.svc_params = ManagedVec<SvcParam>.init(alloc);
            }
            svcb.svc_params.?.push(param) catch {
                let tmp = param;
                tmp.deinit(alloc);
                return error.OutOfMemory;
            };
        }
        return svcb;
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.svc_priority as u64);
        pos = fmtStrInto(dst, pos, " ");
        const t_str = _.target_name.formatInto(dst[pos..dst.len])?;
        pos += t_str.len;
        if (_.svc_params != null) {
            let i: usize = 0;
            while (i < _.svc_params.?.items.len) {
                pos = fmtStrInto(dst, pos, " ");
                const p_str = _.svc_params.?.items[i].formatInto(dst[pos..dst.len])?;
                pos += p_str.len;
                i += 1;
            }
        }
        return dst[0..pos];
    }

    pub fn equals(other: SVCB): bool {
        if (_.svc_priority != other.svc_priority || !_.target_name.eqIgnoreCase(other.target_name)) {
            return false;
        }
        const n = _.paramCount();
        if (n != other.paramCount()) {
            return false;
        }
        let i: usize = 0;
        while (i < n) {
            if (!_.svc_params.?.items[i].equals(other.svc_params.?.items[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// RFC 9460 HTTPS Resource Record RDATA (wire-identical to SVCB).
pub struct HTTPS {
    inner: SVCB = SVCB.init(0, Name.root());

    pub static fn init(svcb: SVCB): HTTPS {
        return HTTPS { inner: svcb };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!HTTPS {
        const cloned = _.inner.clone(alloc)?;
        return HTTPS { inner: cloned };
    }

    pub fn asSvcb(): SVCB { return _.inner; }
    pub fn emit(encoder: *BinEncoder): ProtoErr!void { return _.inner.emit(encoder); }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!HTTPS {
        const svcb = SVCB.read(alloc, decoder, rdata_len)?;
        return HTTPS { inner: svcb };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 { return _.inner.formatInto(dst); }
    pub fn equals(other: HTTPS): bool { return _.inner.equals(other.inner); }
}

// ============================================================================
// UnknownRData (RFC 3597) — Generic Unknown Resource Record Data
// ============================================================================

pub struct UnknownRData {
    code: u16 = 0;
    rdata: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, code: u16, data: []const u8): ProtoErr!UnknownRData {
        const copy = dupeBytes(alloc, data)?;
        return UnknownRData {
            code: code,
            rdata: copy,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.rdata.len > 0) {
            unsafe { alloc.free(_.rdata); }
        }
        _.rdata = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!UnknownRData {
        return UnknownRData.init(alloc, _.code, _.rdata);
    }

    pub fn getCode(): u16 { return _.code; }
    pub fn asBytes(): []const u8 { return _.rdata; }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emitVec(_.rdata);
    }

    pub static fn read(alloc: std.mem.Allocator, code: u16, decoder: *BinDecoder, rdata_len: usize): ProtoErr!UnknownRData {
        const bytes = decoder.readVec(alloc, rdata_len)?;
        return UnknownRData {
            code: code,
            rdata: bytes,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtStrInto(dst, 0, "\\# ");
        pos = fmtU64Into(dst, pos, _.rdata.len as u64);
        if (_.rdata.len > 0) {
            pos = fmtStrInto(dst, pos, " ");
            const hex = encodeHexUpperInto(dst[pos..dst.len], _.rdata)?;
            pos += hex.len;
        }
        return dst[0..pos];
    }

    pub fn equals(other: UnknownRData): bool {
        return _.code == other.code && bytesEq(_.rdata, other.rdata);
    }

    pub fn cmp(other: UnknownRData): i32 {
        if (_.code < other.code) { return -1; }
        if (_.code > other.code) { return 1; }
        return compareWireBytes(_.rdata, other.rdata);
    }
}

// ============================================================================
// RFC 8914 Extended DNS Error (EDE) — EDNS Option Code 15
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EdeCode: u16 {
    Other = 0,
    UnsupportedDnskeyAlgorithm = 1,
    UnsupportedDsDigestType = 2,
    StaleAnswer = 3,
    ForgedAnswer = 4,
    DnssecIndeterminate = 5,
    DnssecBogus = 6,
    SignatureExpired = 7,
    SignatureNotYetValid = 8,
    DnskeyMissing = 9,
    RrsigsMissing = 10,
    NoZoneKeyBitSet = 11,
    NsecMissing = 12,
    CachedError = 13,
    NotReady = 14,
    Blocked = 15,
    Censored = 16,
    Filtered = 17,
    Prohibited = 18,
    StaleNxdomainAnswer = 19,
    NotAuthoritative = 20,
    NotSupported = 21,
    NoReachableAuthority = 22,
    NetworkError = 23,
    InvalidData = 24,
    SignatureExpiredBeforeValid = 25,
    TooEarly = 26,
    UnsupportedNsec3IterationsValue = 27,
    UnableToConformToPolicy = 28,
    Synthesized = 29,

    pub static fn fromU16(code: u16): EdeCode {
        return switch (code) {
            1 => EdeCode.UnsupportedDnskeyAlgorithm,
            2 => EdeCode.UnsupportedDsDigestType,
            3 => EdeCode.StaleAnswer,
            4 => EdeCode.ForgedAnswer,
            5 => EdeCode.DnssecIndeterminate,
            6 => EdeCode.DnssecBogus,
            7 => EdeCode.SignatureExpired,
            8 => EdeCode.SignatureNotYetValid,
            9 => EdeCode.DnskeyMissing,
            10 => EdeCode.RrsigsMissing,
            11 => EdeCode.NoZoneKeyBitSet,
            12 => EdeCode.NsecMissing,
            13 => EdeCode.CachedError,
            14 => EdeCode.NotReady,
            15 => EdeCode.Blocked,
            16 => EdeCode.Censored,
            17 => EdeCode.Filtered,
            18 => EdeCode.Prohibited,
            19 => EdeCode.StaleNxdomainAnswer,
            20 => EdeCode.NotAuthoritative,
            21 => EdeCode.NotSupported,
            22 => EdeCode.NoReachableAuthority,
            23 => EdeCode.NetworkError,
            24 => EdeCode.InvalidData,
            25 => EdeCode.SignatureExpiredBeforeValid,
            26 => EdeCode.TooEarly,
            27 => EdeCode.UnsupportedNsec3IterationsValue,
            28 => EdeCode.UnableToConformToPolicy,
            29 => EdeCode.Synthesized,
            else => EdeCode.Other,
        };
    }

    pub fn description(): []const u8 {
        return switch (_) {
            .Other => "Other Error",
            .UnsupportedDnskeyAlgorithm => "Unsupported DNSKEY Algorithm",
            .UnsupportedDsDigestType => "Unsupported DS Digest Type",
            .StaleAnswer => "Stale Answer",
            .ForgedAnswer => "Forged Answer",
            .DnssecIndeterminate => "DNSSEC Indeterminate",
            .DnssecBogus => "DNSSEC Bogus",
            .SignatureExpired => "Signature Expired",
            .SignatureNotYetValid => "Signature Not Yet Valid",
            .DnskeyMissing => "DNSKEY Missing",
            .RrsigsMissing => "RRSIGs Missing",
            .NoZoneKeyBitSet => "No Zone Key Bit Set",
            .NsecMissing => "NSEC Missing",
            .CachedError => "Cached Error",
            .NotReady => "Not Ready",
            .Blocked => "Blocked",
            .Censored => "Censored",
            .Filtered => "Filtered",
            .Prohibited => "Prohibited",
            .StaleNxdomainAnswer => "Stale NXDOMAIN Answer",
            .NotAuthoritative => "Not Authoritative",
            .NotSupported => "Not Supported",
            .NoReachableAuthority => "No Reachable Authority",
            .NetworkError => "Network Error",
            .InvalidData => "Invalid Data",
            .SignatureExpiredBeforeValid => "Signature Expired before Valid",
            .TooEarly => "Too Early",
            .UnsupportedNsec3IterationsValue => "Unsupported NSEC3 Iterations Value",
            .UnableToConformToPolicy => "Unable to conform to policy",
            .Synthesized => "Synthesized",
        };
    }
}

/// RFC 8914 Extended DNS Error EDNS0 option payload (`INFO-CODE (2B) + EXTRA-TEXT (UTF-8)`).
pub struct ExtendedDnsError {
    info_code: u16 = 0;
    extra_text: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, code: EdeCode, extra_text: []const u8): ProtoErr!ExtendedDnsError {
        const copy = dupeBytes(alloc, extra_text)?;
        return ExtendedDnsError {
            info_code: @intFromEnum(code),
            extra_text: copy,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.extra_text.len > 0) {
            unsafe { alloc.free(_.extra_text); }
        }
        _.extra_text = "";
        _.owned = false;
    }

    pub fn getCode(): EdeCode { return EdeCode.fromU16(_.info_code); }
    pub fn getExtraText(): []const u8 { return _.extra_text; }

    pub fn toEdnsOption(alloc: std.mem.Allocator): ProtoErr!EdnsOption {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        enc.emitU16(_.info_code)?;
        enc.emitVec(_.extra_text)?;
        return EdnsOption.init(alloc, EdnsCode.ExtendedDnsError, enc.asSlice());
    }

    pub static fn fromEdnsOption(alloc: std.mem.Allocator, opt: EdnsOption): ProtoErr!ExtendedDnsError {
        if (!opt.code.equals(EdnsCode.ExtendedDnsError) || opt.data.len < 2) {
            return error.InvalidEdnsOption;
        }
        const code = readU16BE(opt.data, 0) ?? return error.InvalidEdnsOption;
        const extra = dupeBytes(alloc, opt.data[2..opt.data.len])?;
        return ExtendedDnsError {
            info_code: code,
            extra_text: extra,
            owned: true,
        };
    }
}

// ============================================================================
// RFC 7873 DNS Cookie & RFC 7828 TCP Keepalive EDNS0 Options
// ============================================================================

/// RFC 7873 DNS Cookie (`8B Client Cookie` + optional `8..32B Server Cookie`).
@[Copy, Clone, Debug]
pub struct DnsCookie {
    client: [8]u8 = [0; 8];
    server: [32]u8 = [0; 32];
    server_len: u8 = 0;

    pub static fn initClientOnly(client: [8]u8): DnsCookie {
        return DnsCookie { client: client, server_len: 0 };
    }

    pub static fn initWithServer(client: [8]u8, server: []const u8): ProtoErr!DnsCookie {
        if (server.len < 8 || server.len > 32) {
            return error.InvalidEdnsOption;
        }
        let c = DnsCookie { client: client, server_len: server.len as u8 };
        let i: usize = 0;
        while (i < server.len) { c.server[i] = server[i]; i += 1; }
        return c;
    }

    pub fn clientSlice(): []const u8 { return _.client[0..8]; }
    pub fn serverSlice(): []const u8 { return _.server[0..(_.server_len as usize)]; }
    pub fn hasServerCookie(): bool { return _.server_len >= 8; }

    pub fn toEdnsOption(alloc: std.mem.Allocator): ProtoErr!EdnsOption {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        enc.emitVec(_.client[0..8])?;
        if (_.server_len > 0) {
            enc.emitVec(_.server[0..(_.server_len as usize)])?;
        }
        return EdnsOption.init(alloc, EdnsCode.Cookie, enc.asSlice());
    }

    pub static fn fromEdnsOption(opt: EdnsOption): ProtoErr!DnsCookie {
        if (!opt.code.equals(EdnsCode.Cookie)) {
            return error.InvalidEdnsOption;
        }
        if (opt.data.len != 8 && (opt.data.len < 16 || opt.data.len > 40)) {
            return error.InvalidEdnsOption;
        }
        let client: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) { client[i] = opt.data[i]; i += 1; }
        if (opt.data.len == 8) {
            return DnsCookie.initClientOnly(client);
        }
        return DnsCookie.initWithServer(client, opt.data[8..opt.data.len]);
    }
}

/// RFC 7828 EDNS0 TCP Keepalive timeout option (in units of 100ms).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EdnsKeepalive {
    timeout_100ms: u16? = null;

    pub static fn request(): EdnsKeepalive { return EdnsKeepalive { timeout_100ms: null }; }
    pub static fn withTimeout(timeout_100ms: u16): EdnsKeepalive { return EdnsKeepalive { timeout_100ms: timeout_100ms }; }

    pub fn toEdnsOption(alloc: std.mem.Allocator): ProtoErr!EdnsOption {
        if (t := _.timeout_100ms) {
            let buf: [2]u8 = [0; 2];
            * = writeU16BE(buf[0..2], 0, t);
            return EdnsOption.init(alloc, EdnsCode.Keepalive, buf[0..2]);
        }
        return EdnsOption.init(alloc, EdnsCode.Keepalive, "");
    }

    pub static fn fromEdnsOption(opt: EdnsOption): ProtoErr!EdnsKeepalive {
        if (!opt.code.equals(EdnsCode.Keepalive)) {
            return error.InvalidEdnsOption;
        }
        if (opt.data.len == 0) {
            return EdnsKeepalive.request();
        }
        if (opt.data.len == 2) {
            const t = readU16BE(opt.data, 0) ?? return error.InvalidEdnsOption;
            return EdnsKeepalive.withTimeout(t);
        }
        return error.InvalidEdnsOption;
    }
}

// ============================================================================
// RFC 8659 §3 CAA Policy Evaluator
// ============================================================================

/// Outcome of evaluating a CAA RRset against a requesting Certificate Authority.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum CaaDecision: u8 {
    Allowed = 0,
    Denied = 1,
    DeniedUnknownCritical = 2,
}

/// Extract the issuer domain name from a CAA `issue`/`issuewild` value (stripping `;param=val` suffixes and spaces).
pub fn extractCaaIssuerDomain(value: []const u8): []const u8 {
    let end = value.len;
    let i: usize = 0;
    while (i < value.len) {
        if (value[i] == ';') {
            end = i;
            break;
        }
        i += 1;
    }
    let start: usize = 0;
    while (start < end && (value[start] == ' ' || value[start] == '\t')) {
        start += 1;
    }
    while (end > start && (value[end - 1] == ' ' || value[end - 1] == '\t')) {
        end -= 1;
    }
    return value[start..end];
}

/// Evaluate a CAA RRset per RFC 8659 §3 for `ca_domain` (and whether a wildcard cert is requested).
pub fn evaluateCaaPolicy(records: []const CAA, ca_domain: []const u8, is_wildcard: bool): CaaDecision {
    if (records.len == 0) {
        return CaaDecision.Allowed;
    }
    // Check for unrecognized critical properties first (RFC 8659 §3)
    let has_issue = false;
    let has_issuewild = false;
    let i: usize = 0;
    while (i < records.len) {
        const prop = records[i].property();
        if (prop == CaaProperty.Unknown && records[i].isIssuerCritical()) {
            return CaaDecision.DeniedUnknownCritical;
        }
        if (prop == CaaProperty.Issue) { has_issue = true; }
        if (prop == CaaProperty.IssueWild) { has_issuewild = true; }
        i += 1;
    }

    const target_prop = if (is_wildcard && has_issuewild) CaaProperty.IssueWild else CaaProperty.Issue;
    if (target_prop == CaaProperty.Issue && !has_issue) {
        return CaaDecision.Allowed;
    }

    i = 0;
    while (i < records.len) {
        if (records[i].property() == target_prop) {
            const issuer = extractCaaIssuerDomain(records[i].getValue());
            if (issuer.len > 0 && eqAsciiLower(issuer, ca_domain)) {
                return CaaDecision.Allowed;
            }
        }
        i += 1;
    }
    return CaaDecision.Denied;
}
