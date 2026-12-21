// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/dnssec/rdata/{dnskey,cdnskey,ds,cds,key,rrsig,sig}.rs)
// DNSSEC RDATA Part 1: DNSKEY, CDNSKEY, DS, CDS, KEY, RRSIG, SIG with RFC 4034 Appendix B key tags,
// RFC 4034 §5.1.4 DS digest computation (via cap:crypto), and RFC 4034 §3.2 YYYYMMDDHHMMSS timestamps.

import { bytesEq, ctEqual } from "cap:bin";
import { Base64Variant, encodeToSlice } from "cap:base64";
import { ProtoErr, fmtU64Into, fmtStrInto } from "./error.cp";
import {
    BinEncoder,
    BinDecoder,
    EncodeMode,
    compareWireBytes,
    dupeBytes,
    encodeHexUpperInto,
} from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";
import { RecordType } from "./rr_types.cp";
import {
    Algorithm,
    DigestType,
    DNSKEY_FLAG_ZONE,
    DNSKEY_FLAG_REVOKE,
    DNSKEY_FLAG_SEP,
    DNSKEY_PROTOCOL_DNSSEC,
    calculateKeyTag as calcKeyTagFn,
} from "./rr_dnssec_types.cp";

const std = @import("std");

// ============================================================================
// RFC 4034 §3.2 DNSSEC Timestamp Helpers (YYYYMMDDHHMMSS <-> Unix seconds u32)
// ============================================================================

fn isLeapYear(year: u32): bool {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

fn daysInMonth(year: u32, month: u32): u32 {
    return switch (month) {
        1, 3, 5, 7, 8, 10, 12 => 31,
        4, 6, 9, 11 => 30,
        2 => if (isLeapYear(year)) 29 else 28,
        else => 30,
    };
}

fn writeTwoDigits(dst: []u8, pos: usize, val: u32): usize {
    if (pos + 2 > dst.len) { return pos; }
    dst[pos] = ('0' as u8) + (((val / 10) % 10) as u8);
    dst[pos + 1] = ('0' as u8) + ((val % 10) as u8);
    return pos + 2;
}

/// Format a 32-bit Unix timestamp as RFC 4034 §3.2 `YYYYMMDDHHMMSS` (14 ASCII digits).
pub fn formatDnssecTimestampInto(dst: []u8, unix_secs: u32): ProtoErr![]const u8 {
    if (dst.len < 14) {
        return error.BufferTooSmall;
    }
    let days: u32 = unix_secs / 86400;
    let rem: u32 = unix_secs % 86400;
    const hour: u32 = rem / 3600;
    rem = rem % 3600;
    const min: u32 = rem / 60;
    const sec: u32 = rem % 60;

    let year: u32 = 1970;
    while (true) {
        const ydays: u32 = if (isLeapYear(year)) 366 else 365;
        if (days < ydays) { break; }
        days -= ydays;
        year += 1;
    }
    let month: u32 = 1;
    while (month <= 12) {
        const mdays = daysInMonth(year, month);
        if (days < mdays) { break; }
        days -= mdays;
        month += 1;
    }
    const day: u32 = days + 1;

    dst[0] = ('0' as u8) + (((year / 1000) % 10) as u8);
    dst[1] = ('0' as u8) + (((year / 100) % 10) as u8);
    dst[2] = ('0' as u8) + (((year / 10) % 10) as u8);
    dst[3] = ('0' as u8) + ((year % 10) as u8);
    let pos: usize = 4;
    pos = writeTwoDigits(dst, pos, month);
    pos = writeTwoDigits(dst, pos, day);
    pos = writeTwoDigits(dst, pos, hour);
    pos = writeTwoDigits(dst, pos, min);
    pos = writeTwoDigits(dst, pos, sec);
    return dst[0..14];
}

fn parseDigitsRange(s: []const u8): ProtoErr!u32 {
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] < '0' || s[i] > '9') {
            return error.ParseInt;
        }
        acc = acc * 10 + ((s[i] - '0') as u32);
        i += 1;
    }
    return acc;
}

/// Parse either a 14-digit `YYYYMMDDHHMMSS` DNSSEC timestamp or a raw decimal Unix timestamp.
pub fn parseDnssecTimestamp(s: []const u8): ProtoErr!u32 {
    if (s.len == 14) {
        const year = parseDigitsRange(s[0..4])?;
        const month = parseDigitsRange(s[4..6])?;
        const day = parseDigitsRange(s[6..8])?;
        const hour = parseDigitsRange(s[8..10])?;
        const min = parseDigitsRange(s[10..12])?;
        const sec = parseDigitsRange(s[12..14])?;
        if (year < 1970 || month < 1 || month > 12 || day < 1 || day > daysInMonth(year, month)) {
            return error.ParseInt;
        }
        if (hour > 23 || min > 59 || sec > 59) {
            return error.ParseInt;
        }
        let total_days: u64 = 0;
        let y: u32 = 1970;
        while (y < year) {
            total_days += if (isLeapYear(y)) 366 else 365;
            y += 1;
        }
        let m: u32 = 1;
        while (m < month) {
            total_days += daysInMonth(year, m) as u64;
            m += 1;
        }
        total_days += (day - 1) as u64;
        const total_secs: u64 = total_days * 86400 + (hour as u64) * 3600 + (min as u64) * 60 + (sec as u64);
        if (total_secs > 0xFFFFFFFF) {
            return error.Overflow;
        }
        return total_secs as u32;
    }
    if (s.len == 0 || s.len > 10) {
        return error.ParseInt;
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] < '0' || s[i] > '9') { return error.ParseInt; }
        acc = acc * 10 + ((s[i] - '0') as u64);
        if (acc > 0xFFFFFFFF) { return error.Overflow; }
        i += 1;
    }
    return acc as u32;
}

// ============================================================================
// DNSKEY (RFC 4034 §2) — DNS Public Key Record
// ============================================================================

pub struct DNSKEY {
    zone_key: bool = true;
    secure_entry_point: bool = false;
    revoke: bool = false;
    protocol: u8 = DNSKEY_PROTOCOL_DNSSEC;
    algorithm: Algorithm = Algorithm.ED25519;
    public_key: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        zone_key: bool,
        secure_entry_point: bool,
        revoke: bool,
        algorithm: Algorithm,
        public_key: []const u8,
    ): ProtoErr!DNSKEY {
        const pk = dupeBytes(alloc, public_key)?;
        return DNSKEY {
            zone_key: zone_key,
            secure_entry_point: secure_entry_point,
            revoke: revoke,
            protocol: DNSKEY_PROTOCOL_DNSSEC,
            algorithm: algorithm,
            public_key: pk,
            owned: true,
        };
    }

    pub static fn withFlags(
        alloc: std.mem.Allocator,
        key_flags: u16,
        protocol: u8,
        algorithm: Algorithm,
        public_key: []const u8,
    ): ProtoErr!DNSKEY {
        if (protocol != DNSKEY_PROTOCOL_DNSSEC) {
            return error.DnsKeyProtocolNot3;
        }
        const pk = dupeBytes(alloc, public_key)?;
        return DNSKEY {
            zone_key: (key_flags & DNSKEY_FLAG_ZONE) != 0,
            secure_entry_point: (key_flags & DNSKEY_FLAG_SEP) != 0,
            revoke: (key_flags & DNSKEY_FLAG_REVOKE) != 0,
            protocol: protocol,
            algorithm: algorithm,
            public_key: pk,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.public_key.len > 0) {
            unsafe { alloc.free(_.public_key); }
        }
        _.public_key = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!DNSKEY {
        return DNSKEY.init(alloc, _.zone_key, _.secure_entry_point, _.revoke, _.algorithm, _.public_key);
    }

    pub fn flags(): u16 {
        let f: u16 = 0;
        if (_.zone_key) { f = f | DNSKEY_FLAG_ZONE; }
        if (_.revoke) { f = f | DNSKEY_FLAG_REVOKE; }
        if (_.secure_entry_point) { f = f | DNSKEY_FLAG_SEP; }
        return f;
    }

    pub fn isZoneKey(): bool { return _.zone_key; }
    pub fn isSecureEntryPoint(): bool { return _.secure_entry_point; }
    pub fn isRevoked(): bool { return _.revoke; }
    pub fn getProtocol(): u8 { return _.protocol; }
    pub fn getAlgorithm(): Algorithm { return _.algorithm; }
    pub fn publicKey(): []const u8 { return _.public_key; }

    /// RFC 4034 Appendix B Key Tag.
    pub fn calculateKeyTag(): u16 {
        return calcKeyTagFn(_.flags(), _.protocol, _.algorithm, _.public_key);
    }

    /// Compute RFC 4034 §5.1.4 DS digest over `canonical_wire(owner_name) || DNSKEY_RDATA`.
    pub fn toDigestAlloc(alloc: std.mem.Allocator, owner_name: Name, digest_type: DigestType): ProtoErr![]u8 {
        const dlen = digest_type.digestLen();
        if (dlen == 0) {
            return error.UnsupportedAlgorithm;
        }
        let enc = BinEncoder.withMode(alloc, EncodeMode.Signing);
        defer enc.deinit();
        owner_name.emitAsCanonical(*enc, true)?;
        _.emit(*enc)?;
        let out = unsafe { alloc.alloc(u8, dlen) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(out); } }
        * = digest_type.hashInto(enc.asSlice(), out)?;
        return out;
    }

    /// Construct a `DS` record pointing to this `DNSKEY` for `owner_name`.
    pub fn toDs(alloc: std.mem.Allocator, owner_name: Name, digest_type: DigestType): ProtoErr!DS {
        const digest = _.toDigestAlloc(alloc, owner_name, digest_type)?;
        return DS {
            key_tag: _.calculateKeyTag(),
            algorithm: _.algorithm,
            digest_type: digest_type,
            digest: digest,
            owned: true,
        };
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.flags())?;
        encoder.emit(_.protocol)?;
        _.algorithm.emit(encoder)?;
        return encoder.emitVec(_.public_key);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!DNSKEY {
        if (rdata_len < 4) {
            return error.IncorrectRDataLengthRead;
        }
        const flags_raw = (decoder.readU16()?).unverified();
        const protocol = (decoder.pop()?).unverified();
        if (protocol != DNSKEY_PROTOCOL_DNSSEC) {
            return error.DnsKeyProtocolNot3;
        }
        const alg = Algorithm.read(decoder)?;
        const pk = decoder.readVec(alloc, rdata_len - 4)?;
        return DNSKEY {
            zone_key: (flags_raw & DNSKEY_FLAG_ZONE) != 0,
            secure_entry_point: (flags_raw & DNSKEY_FLAG_SEP) != 0,
            revoke: (flags_raw & DNSKEY_FLAG_REVOKE) != 0,
            protocol: protocol,
            algorithm: alg,
            public_key: pk,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.flags() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.protocol as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        const b64 = encodeToSlice(dst[pos..dst.len], _.public_key, Base64Variant.Standard) catch return error.BufferTooSmall;
        pos += b64.len;
        return dst[0..pos];
    }

    pub fn equals(other: DNSKEY): bool {
        return _.flags() == other.flags()
            && _.protocol == other.protocol
            && _.algorithm.equals(other.algorithm)
            && bytesEq(_.public_key, other.public_key);
    }

    pub fn cmp(other: DNSKEY): i32 {
        if (_.flags() < other.flags()) { return -1; }
        if (_.flags() > other.flags()) { return 1; }
        if (_.protocol < other.protocol) { return -1; }
        if (_.protocol > other.protocol) { return 1; }
        if (_.algorithm.toU8() < other.algorithm.toU8()) { return -1; }
        if (_.algorithm.toU8() > other.algorithm.toU8()) { return 1; }
        return compareWireBytes(_.public_key, other.public_key);
    }
}

// ============================================================================
// CDNSKEY (RFC 7344 §3.2) — Child DNSKEY
// ============================================================================

pub struct CDNSKEY {
    flags: u16 = 0;
    protocol: u8 = DNSKEY_PROTOCOL_DNSSEC;
    algorithm: Algorithm = Algorithm { Unassigned: 0 };
    public_key: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        flags: u16,
        protocol: u8,
        algorithm: Algorithm,
        public_key: []const u8,
    ): ProtoErr!CDNSKEY {
        const pk = dupeBytes(alloc, public_key)?;
        return CDNSKEY {
            flags: flags,
            protocol: protocol,
            algorithm: algorithm,
            public_key: pk,
            owned: true,
        };
    }

    /// RFC 8078 §4 Delete CDNSKEY (`0 3 0 AA==`).
    pub static fn delete(alloc: std.mem.Allocator): ProtoErr!CDNSKEY {
        const zero: [1]u8 = [0];
        return CDNSKEY.init(alloc, 0, 3, Algorithm { Unassigned: 0 }, zero[0..1]);
    }

    pub fn isDelete(): bool {
        return _.flags == 0 && _.algorithm.toU8() == 0 && _.public_key.len == 1 && _.public_key[0] == 0;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.public_key.len > 0) {
            unsafe { alloc.free(_.public_key); }
        }
        _.public_key = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!CDNSKEY {
        return CDNSKEY.init(alloc, _.flags, _.protocol, _.algorithm, _.public_key);
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.flags)?;
        encoder.emit(_.protocol)?;
        _.algorithm.emit(encoder)?;
        return encoder.emitVec(_.public_key);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!CDNSKEY {
        if (rdata_len < 4) {
            return error.IncorrectRDataLengthRead;
        }
        const flags = (decoder.readU16()?).unverified();
        const protocol = (decoder.pop()?).unverified();
        const alg = Algorithm.read(decoder)?;
        const pk = decoder.readVec(alloc, rdata_len - 4)?;
        return CDNSKEY {
            flags: flags,
            protocol: protocol,
            algorithm: alg,
            public_key: pk,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.flags as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.protocol as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        const b64 = encodeToSlice(dst[pos..dst.len], _.public_key, Base64Variant.Standard) catch return error.BufferTooSmall;
        pos += b64.len;
        return dst[0..pos];
    }

    pub fn equals(other: CDNSKEY): bool {
        return _.flags == other.flags
            && _.protocol == other.protocol
            && _.algorithm.equals(other.algorithm)
            && bytesEq(_.public_key, other.public_key);
    }
}

// ============================================================================
// DS (RFC 4034 §5) — Delegation Signer Record
// ============================================================================

pub struct DS {
    key_tag: u16 = 0;
    algorithm: Algorithm = Algorithm.ED25519;
    digest_type: DigestType = DigestType.SHA256;
    digest: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        key_tag: u16,
        algorithm: Algorithm,
        digest_type: DigestType,
        digest: []const u8,
    ): ProtoErr!DS {
        const d = dupeBytes(alloc, digest)?;
        return DS {
            key_tag: key_tag,
            algorithm: algorithm,
            digest_type: digest_type,
            digest: d,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.digest.len > 0) {
            unsafe { alloc.free(_.digest); }
        }
        _.digest = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!DS {
        return DS.init(alloc, _.key_tag, _.algorithm, _.digest_type, _.digest);
    }

    pub fn getKeyTag(): u16 { return _.key_tag; }
    pub fn getAlgorithm(): Algorithm { return _.algorithm; }
    pub fn getDigestType(): DigestType { return _.digest_type; }
    pub fn getDigest(): []const u8 { return _.digest; }

    /// Check whether this DS record cryptographically matches `dnskey` for `owner_name`.
    pub fn coversDnskey(alloc: std.mem.Allocator, owner_name: Name, dnskey: DNSKEY): ProtoErr!bool {
        if (_.key_tag != dnskey.calculateKeyTag()) {
            return false;
        }
        if (!_.algorithm.equals(dnskey.getAlgorithm())) {
            return false;
        }
        const computed = dnskey.toDigestAlloc(alloc, owner_name, _.digest_type)?;
        defer { unsafe { alloc.free(computed); } }
        return ctEqual(_.digest, computed);
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.key_tag)?;
        _.algorithm.emit(encoder)?;
        _.digest_type.emit(encoder)?;
        return encoder.emitVec(_.digest);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!DS {
        if (rdata_len < 4) {
            return error.IncorrectRDataLengthRead;
        }
        const key_tag = (decoder.readU16()?).unverified();
        const alg = Algorithm.read(decoder)?;
        const dt = DigestType.read(decoder)?;
        const digest = decoder.readVec(alloc, rdata_len - 4)?;
        return DS {
            key_tag: key_tag,
            algorithm: alg,
            digest_type: dt,
            digest: digest,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.key_tag as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.digest_type.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        const hex = encodeHexUpperInto(dst[pos..dst.len], _.digest)?;
        pos += hex.len;
        return dst[0..pos];
    }

    pub fn equals(other: DS): bool {
        return _.key_tag == other.key_tag
            && _.algorithm.equals(other.algorithm)
            && _.digest_type.equals(other.digest_type)
            && bytesEq(_.digest, other.digest);
    }

    pub fn cmp(other: DS): i32 {
        if (_.key_tag < other.key_tag) { return -1; }
        if (_.key_tag > other.key_tag) { return 1; }
        if (_.algorithm.toU8() < other.algorithm.toU8()) { return -1; }
        if (_.algorithm.toU8() > other.algorithm.toU8()) { return 1; }
        if (_.digest_type.toU8() < other.digest_type.toU8()) { return -1; }
        if (_.digest_type.toU8() > other.digest_type.toU8()) { return 1; }
        return compareWireBytes(_.digest, other.digest);
    }
}

// ============================================================================
// CDS (RFC 7344 §3.1) — Child DS
// ============================================================================

pub struct CDS {
    key_tag: u16 = 0;
    algorithm: Algorithm = Algorithm { Unassigned: 0 };
    digest_type: DigestType = DigestType { Unassigned: 0 };
    digest: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        key_tag: u16,
        algorithm: Algorithm,
        digest_type: DigestType,
        digest: []const u8,
    ): ProtoErr!CDS {
        const d = dupeBytes(alloc, digest)?;
        return CDS {
            key_tag: key_tag,
            algorithm: algorithm,
            digest_type: digest_type,
            digest: d,
            owned: true,
        };
    }

    /// RFC 8078 §4 Delete CDS (`0 0 0 00`).
    pub static fn delete(alloc: std.mem.Allocator): ProtoErr!CDS {
        const zero: [1]u8 = [0];
        return CDS.init(alloc, 0, Algorithm { Unassigned: 0 }, DigestType { Unassigned: 0 }, zero[0..1]);
    }

    pub fn isDelete(): bool {
        return _.key_tag == 0 && _.algorithm.toU8() == 0 && _.digest_type.toU8() == 0;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.digest.len > 0) {
            unsafe { alloc.free(_.digest); }
        }
        _.digest = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!CDS {
        return CDS.init(alloc, _.key_tag, _.algorithm, _.digest_type, _.digest);
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.key_tag)?;
        _.algorithm.emit(encoder)?;
        _.digest_type.emit(encoder)?;
        return encoder.emitVec(_.digest);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!CDS {
        if (rdata_len < 4) {
            return error.IncorrectRDataLengthRead;
        }
        const key_tag = (decoder.readU16()?).unverified();
        const alg = Algorithm.read(decoder)?;
        const dt = DigestType.read(decoder)?;
        const digest = decoder.readVec(alloc, rdata_len - 4)?;
        return CDS {
            key_tag: key_tag,
            algorithm: alg,
            digest_type: dt,
            digest: digest,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.key_tag as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.digest_type.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        const hex = encodeHexUpperInto(dst[pos..dst.len], _.digest)?;
        pos += hex.len;
        return dst[0..pos];
    }

    pub fn equals(other: CDS): bool {
        return _.key_tag == other.key_tag
            && _.algorithm.equals(other.algorithm)
            && _.digest_type.equals(other.digest_type)
            && bytesEq(_.digest, other.digest);
    }
}

// ============================================================================
// KEY (RFC 2535 / RFC 2930) — SIG(0) Public Key Record
// ============================================================================

pub struct KEY {
    flags: u16 = 0;
    protocol: u8 = 3;
    algorithm: Algorithm = Algorithm.ED25519;
    public_key: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        flags: u16,
        protocol: u8,
        algorithm: Algorithm,
        public_key: []const u8,
    ): ProtoErr!KEY {
        const pk = dupeBytes(alloc, public_key)?;
        return KEY {
            flags: flags,
            protocol: protocol,
            algorithm: algorithm,
            public_key: pk,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.public_key.len > 0) {
            unsafe { alloc.free(_.public_key); }
        }
        _.public_key = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!KEY {
        return KEY.init(alloc, _.flags, _.protocol, _.algorithm, _.public_key);
    }

    pub fn getFlags(): u16 { return _.flags; }
    pub fn getProtocol(): u8 { return _.protocol; }
    pub fn getAlgorithm(): Algorithm { return _.algorithm; }
    pub fn publicKey(): []const u8 { return _.public_key; }

    pub fn calculateKeyTag(): u16 {
        return calcKeyTagFn(_.flags, _.protocol, _.algorithm, _.public_key);
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.flags)?;
        encoder.emit(_.protocol)?;
        _.algorithm.emit(encoder)?;
        return encoder.emitVec(_.public_key);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!KEY {
        if (rdata_len < 4) {
            return error.IncorrectRDataLengthRead;
        }
        const flags = (decoder.readU16()?).unverified();
        const protocol = (decoder.pop()?).unverified();
        const alg = Algorithm.read(decoder)?;
        const pk = decoder.readVec(alloc, rdata_len - 4)?;
        return KEY {
            flags: flags,
            protocol: protocol,
            algorithm: alg,
            public_key: pk,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.flags as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.protocol as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        const b64 = encodeToSlice(dst[pos..dst.len], _.public_key, Base64Variant.Standard) catch return error.BufferTooSmall;
        pos += b64.len;
        return dst[0..pos];
    }

    pub fn equals(other: KEY): bool {
        return _.flags == other.flags
            && _.protocol == other.protocol
            && _.algorithm.equals(other.algorithm)
            && bytesEq(_.public_key, other.public_key);
    }
}

// ============================================================================
// RRSIG (RFC 4034 §3) & SIG (RFC 2535 / RFC 2931) — Resource Record Signature
// ============================================================================

pub struct RRSIG {
    type_covered: RecordType = RecordType.ZERO;
    algorithm: Algorithm = Algorithm.ED25519;
    num_labels: u8 = 0;
    original_ttl: u32 = 0;
    sig_expiration: u32 = 0;
    sig_inception: u32 = 0;
    key_tag: u16 = 0;
    signer_name: Name = Name.root();
    sig: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        type_covered: RecordType,
        algorithm: Algorithm,
        num_labels: u8,
        original_ttl: u32,
        sig_expiration: u32,
        sig_inception: u32,
        key_tag: u16,
        signer_name: Name,
        sig: []const u8,
    ): ProtoErr!RRSIG {
        const s = dupeBytes(alloc, sig)?;
        return RRSIG {
            type_covered: type_covered,
            algorithm: algorithm,
            num_labels: num_labels,
            original_ttl: original_ttl,
            sig_expiration: sig_expiration,
            sig_inception: sig_inception,
            key_tag: key_tag,
            signer_name: signer_name,
            sig: s,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.sig.len > 0) {
            unsafe { alloc.free(_.sig); }
        }
        _.sig = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!RRSIG {
        return RRSIG.init(
            alloc,
            _.type_covered,
            _.algorithm,
            _.num_labels,
            _.original_ttl,
            _.sig_expiration,
            _.sig_inception,
            _.key_tag,
            _.signer_name,
            _.sig,
        );
    }

    pub fn getTypeCovered(): RecordType { return _.type_covered; }
    pub fn getAlgorithm(): Algorithm { return _.algorithm; }
    pub fn getNumLabels(): u8 { return _.num_labels; }
    pub fn getOriginalTtl(): u32 { return _.original_ttl; }
    pub fn getSigExpiration(): u32 { return _.sig_expiration; }
    pub fn getSigInception(): u32 { return _.sig_inception; }
    pub fn getKeyTag(): u16 { return _.key_tag; }
    pub fn getSignerName(): Name { return _.signer_name; }
    pub fn getSig(): []const u8 { return _.sig; }

    /// Emit the RRSIG RDATA fields excluding the signature (RFC 4034 §3.1.8.1 TBS prefix).
    pub fn emitPreSig(encoder: *BinEncoder): ProtoErr!void {
        _.type_covered.emit(encoder)?;
        _.algorithm.emit(encoder)?;
        encoder.emit(_.num_labels)?;
        encoder.emitU32(_.original_ttl)?;
        encoder.emitU32(_.sig_expiration)?;
        encoder.emitU32(_.sig_inception)?;
        encoder.emitU16(_.key_tag)?;
        // RFC 4034 §3.1.7: Signer's Name MUST NOT be compressed, and in canonical form is lowercased.
        return _.signer_name.emitAsCanonical(encoder, true);
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        _.emitPreSig(encoder)?;
        return encoder.emitVec(_.sig);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!RRSIG {
        if (rdata_len < 19) {
            return error.IncorrectRDataLengthRead;
        }
        const start = decoder.getIndex();
        const type_covered = RecordType.read(decoder)?;
        const alg = Algorithm.read(decoder)?;
        const num_labels = (decoder.pop()?).unverified();
        const original_ttl = (decoder.readU32()?).unverified();
        const sig_expiration = (decoder.readU32()?).unverified();
        const sig_inception = (decoder.readU32()?).unverified();
        const key_tag = (decoder.readU16()?).unverified();
        const signer_name = Name.read(decoder)?;
        const consumed = decoder.getIndex() - start;
        if (consumed > rdata_len) {
            return error.IncorrectRDataLengthRead;
        }
        const sig = decoder.readVec(alloc, rdata_len - consumed)?;
        return RRSIG {
            type_covered: type_covered,
            algorithm: alg,
            num_labels: num_labels,
            original_ttl: original_ttl,
            sig_expiration: sig_expiration,
            sig_inception: sig_inception,
            key_tag: key_tag,
            signer_name: signer_name,
            sig: sig,
            owned: true,
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        const tc = _.type_covered.formatInto(dst[pos..dst.len])?;
        pos += tc.len;
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.num_labels as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.original_ttl as u64);
        pos = fmtStrInto(dst, pos, " ");
        const exp_s = formatDnssecTimestampInto(dst[pos..dst.len], _.sig_expiration)?;
        pos += exp_s.len;
        pos = fmtStrInto(dst, pos, " ");
        const inc_s = formatDnssecTimestampInto(dst[pos..dst.len], _.sig_inception)?;
        pos += inc_s.len;
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.key_tag as u64);
        pos = fmtStrInto(dst, pos, " ");
        const sn = _.signer_name.formatInto(dst[pos..dst.len])?;
        pos += sn.len;
        pos = fmtStrInto(dst, pos, " ");
        const b64 = encodeToSlice(dst[pos..dst.len], _.sig, Base64Variant.Standard) catch return error.BufferTooSmall;
        pos += b64.len;
        return dst[0..pos];
    }

    pub fn equals(other: RRSIG): bool {
        return _.type_covered.equals(other.type_covered)
            && _.algorithm.equals(other.algorithm)
            && _.num_labels == other.num_labels
            && _.original_ttl == other.original_ttl
            && _.sig_expiration == other.sig_expiration
            && _.sig_inception == other.sig_inception
            && _.key_tag == other.key_tag
            && _.signer_name.eqIgnoreCase(other.signer_name)
            && bytesEq(_.sig, other.sig);
    }

    pub fn cmp(other: RRSIG): i32 {
        const tc = _.type_covered.cmp(other.type_covered);
        if (tc != 0) { return tc; }
        if (_.algorithm.toU8() < other.algorithm.toU8()) { return -1; }
        if (_.algorithm.toU8() > other.algorithm.toU8()) { return 1; }
        if (_.key_tag < other.key_tag) { return -1; }
        if (_.key_tag > other.key_tag) { return 1; }
        const sc = _.signer_name.cmpCanonical(other.signer_name);
        if (sc != 0) { return sc; }
        return compareWireBytes(_.sig, other.sig);
    }
}

/// RFC 2535 / RFC 2931 SIG / SIG(0) record (identical wire layout to RRSIG).
pub type SIG = RRSIG;

// ============================================================================
// DNSKEY Role Classification, RRSIG Validity Window & DS Selection Helpers
// ============================================================================

/// Operational role of a DNSKEY in a signed DNS zone (RFC 6781).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DnskeyRole: u8 {
    /// Non-zone key (ZONE bit not set).
    NonZone = 0,
    /// Revoked key (RFC 5011 REVOKE bit set).
    Revoked = 1,
    /// Key Signing Key (ZONE=1, SEP=1).
    Ksk = 2,
    /// Zone Signing Key (ZONE=1, SEP=0).
    Zsk = 3,
}

/// Classify a `DNSKEY` into its RFC 6781 / RFC 5011 operational role.
pub fn classifyDnskeyRole(key: *const DNSKEY): DnskeyRole {
    if (!key.isZoneKey()) { return DnskeyRole.NonZone; }
    if (key.isRevoked()) { return DnskeyRole.Revoked; }
    if (key.isSecureEntryPoint()) { return DnskeyRole.Ksk; }
    return DnskeyRole.Zsk;
}

/// Status of an `RRSIG` validity window relative to a wall-clock Unix timestamp.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RrsigWindowStatus: u8 {
    Valid = 0,
    NotYetValid = 1,
    Expired = 2,
    ExpiringSoon = 3,
}

/// Evaluate an `RRSIG`'s `[sig_inception, sig_expiration]` window at `now_unix` with a renewal `margin_secs`.
pub fn evaluateRrsigWindow(rrsig: *const RRSIG, now_unix: u32, margin_secs: u32): RrsigWindowStatus {
    // RFC 1982 serial comparison
    const before_inc: bool = (rrsig.sig_inception -% now_unix) < 0x80000000 && rrsig.sig_inception != now_unix;
    if (before_inc) {
        return RrsigWindowStatus.NotYetValid;
    }
    const after_exp: bool = (now_unix -% rrsig.sig_expiration) < 0x80000000 && now_unix != rrsig.sig_expiration;
    if (after_exp) {
        return RrsigWindowStatus.Expired;
    }
    const rem: u32 = rrsig.sig_expiration -% now_unix;
    if (rem <= margin_secs) {
        return RrsigWindowStatus.ExpiringSoon;
    }
    return RrsigWindowStatus.Valid;
}

/// Return the number of seconds remaining until an `RRSIG` expires (0 if already expired).
pub fn rrsigRemainingSecs(rrsig: *const RRSIG, now_unix: u32): u32 {
    const diff: u32 = rrsig.sig_expiration -% now_unix;
    if (diff >= 0x80000000) { return 0; }
    return diff;
}

/// Select the strongest cryptographic `DigestType` present in a `DS` RRset (RFC 4509 / RFC 6605: SHA-384 > SHA-256 > SHA-1).
pub fn strongestDsDigestType(ds_list: []const DS): DigestType? {
    let best: DigestType? = null;
    let best_rank: u8 = 0;
    let i: usize = 0;
    while (i < ds_list.len) {
        const dt = ds_list[i].getDigestType();
        const rank: u8 = switch (dt) {
            .SHA512 => 4,
            .SHA384 => 3,
            .SHA256 => 2,
            .SHA1 => 1,
            .Unassigned => 0,
        };
        if (rank > best_rank) {
            best_rank = rank;
            best = dt;
        }
        i += 1;
    }
    return best;
}

/// Returns true if a `SIG` record is a SIG(0) transaction signature (RFC 2931: `type_covered == ZERO`).
pub fn isSig0Record(sig: *const SIG): bool {
    return sig.getTypeCovered().isZero();
}
