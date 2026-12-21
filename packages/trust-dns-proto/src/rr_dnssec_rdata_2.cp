// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/dnssec/rdata/{nsec,nsec3,nsec3param,tsig,mod}.rs)
// DNSSEC RDATA Part 2: NSEC, NSEC3, NSEC3PARAM, TSIG, DnssecRData, RFC 4648 Base32hex,
// and RFC 5155 NSEC3 salted iterative SHA-1 hashing via cap:crypto.

import { bytesEq } from "cap:bin";
import { sha1Raw } from "cap:crypto";
import { ProtoErr, fmtU64Into, fmtStrInto } from "./error.cp";
import {
    BinEncoder,
    BinDecoder,
    compareWireBytes,
    dupeBytes,
    encodeHexUpperInto,
} from "./serialize_binary.cp";
import { Name, MAX_NAME_LEN } from "./rr_domain.cp";
import { RecordType, TypeBitMap } from "./rr_types.cp";
import { Nsec3HashAlgorithm } from "./rr_dnssec_types.cp";
import { DNSKEY, CDNSKEY, DS, CDS, KEY, RRSIG, SIG } from "./rr_dnssec_rdata_1.cp";

const std = @import("std");

// ============================================================================
// RFC 4648 §7 Base32hex (Extended Hex Alphabet: 0-9, A-V, no padding for NSEC3)
// ============================================================================

const BASE32HEX_ALPHABET = "0123456789ABCDEFGHIJKLMNOPQRSTUV";

fn base32HexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') { return ch - '0'; }
    if (ch >= 'A' && ch <= 'V') { return ch - 'A' + 10; }
    if (ch >= 'a' && ch <= 'v') { return ch - 'a' + 10; }
    return null;
}

/// Encode bytes using RFC 4648 §7 Base32hex without padding (NSEC3 standard format).
pub fn encodeBase32HexInto(dst: []u8, src: []const u8): ProtoErr![]const u8 {
    const out_len = (src.len * 8 + 4) / 5;
    if (dst.len < out_len) {
        return error.BufferTooSmall;
    }
    let out_pos: usize = 0;
    let buf: u32 = 0;
    let bits: u32 = 0;
    let i: usize = 0;
    while (i < src.len) {
        buf = (buf << 8) | (src[i] as u32);
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            const idx = ((buf >> (bits as u5)) & 0x1F) as usize;
            dst[out_pos] = BASE32HEX_ALPHABET[idx];
            out_pos += 1;
        }
        i += 1;
    }
    if (bits > 0) {
        const shift: u5 = (5 - bits) as u5;
        const idx = ((buf << shift) & 0x1F) as usize;
        dst[out_pos] = BASE32HEX_ALPHABET[idx];
        out_pos += 1;
    }
    return dst[0..out_pos];
}

/// Decode an RFC 4648 §7 Base32hex string (case-insensitive, optional `=` padding) into `dst`.
pub fn decodeBase32HexInto(dst: []u8, src: []const u8): ProtoErr![]u8 {
    let out_pos: usize = 0;
    let buf: u32 = 0;
    let bits: u32 = 0;
    let i: usize = 0;
    while (i < src.len) {
        const ch = src[i];
        if (ch == '=') {
            i += 1;
            continue;
        }
        const v = base32HexVal(ch) ?? return error.InvalidBase32;
        buf = (buf << 5) | (v as u32);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            if (out_pos >= dst.len) {
                return error.BufferTooSmall;
            }
            dst[out_pos] = ((buf >> (bits as u5)) & 0xFF) as u8;
            out_pos += 1;
        }
        i += 1;
    }
    return dst[0..out_pos];
}

/// Decode an RFC 4648 §7 Base32hex string into an allocated byte buffer.
pub fn decodeBase32HexAlloc(alloc: std.mem.Allocator, src: []const u8): ProtoErr![]u8 {
    const max_len = (src.len * 5) / 8 + 1;
    let tmp = unsafe { alloc.alloc(u8, max_len) } catch return error.OutOfMemory;
    errdefer { unsafe { alloc.free(tmp); } }
    const decoded = decodeBase32HexInto(tmp, src)?;
    const exact = dupeBytes(alloc, decoded)?;
    unsafe { alloc.free(tmp); }
    return exact;
}

// ============================================================================
// RFC 5155 §5 NSEC3 Salted Iterative Hash Computation
// ============================================================================

/// Maximum safe NSEC3 iterations allowed by default (RFC 9276 recommends <= 100; 2500 is RFC 5155 hard cap).
pub const MAX_SAFE_NSEC3_ITERATIONS: u16 = 2500;

/// Compute the RFC 5155 §5 NSEC3 hash digest for `name`:
/// `IH(salt, wire_canonical(name), iterations)` using `cap:crypto` `sha1Raw`.
pub fn nsec3Hash(
    algorithm: Nsec3HashAlgorithm,
    salt: []const u8,
    iterations: u16,
    name: Name,
    out_digest: *[20]u8,
): ProtoErr!void {
    if (algorithm.toU8() != 1) {
        return error.UnsupportedAlgorithm;
    }
    if (salt.len > 255) {
        return error.InvalidNsecProof;
    }
    // Initial step: H(canonical_wire(name) || salt)
    let init_buf: [MAX_NAME_LEN + 255]u8 = [0; MAX_NAME_LEN + 255];
    const wire = name.toWireBuf(init_buf[0..MAX_NAME_LEN], true)?;
    let j: usize = 0;
    while (j < salt.len) {
        init_buf[wire.len + j] = salt[j];
        j += 1;
    }
    sha1Raw(out_digest, init_buf[0..(wire.len + salt.len)]);

    // Additional `iterations` rounds: H(digest || salt)
    let iter_buf: [20 + 255]u8 = [0; 20 + 255];
    j = 0;
    while (j < salt.len) {
        iter_buf[20 + j] = salt[j];
        j += 1;
    }
    let round: u16 = 0;
    while (round < iterations) {
        let k: usize = 0;
        while (k < 20) {
            iter_buf[k] = out_digest.*[k];
            k += 1;
        }
        sha1Raw(out_digest, iter_buf[0..(20 + salt.len)]);
        round += 1;
    }
}

// ============================================================================
// NSEC (RFC 4034 §4) — Next-Secure Authenticated Denial of Existence
// ============================================================================

@[Copy, Clone, Debug]
pub struct NSEC {
    next_domain_name: Name = Name.root();
    type_bit_maps: TypeBitMap = TypeBitMap.empty();

    pub static fn init(next_domain_name: Name, type_bit_maps: TypeBitMap): NSEC {
        return NSEC {
            next_domain_name: next_domain_name,
            type_bit_maps: type_bit_maps,
        };
    }

    pub fn getNextDomainName(): Name { return _.next_domain_name; }
    pub fn getTypeBitMaps(): TypeBitMap { return _.type_bit_maps; }

    pub fn containsType(rt: RecordType): bool {
        return _.type_bit_maps.contains(rt);
    }

    /// Check if this NSEC record (with `owner_name`) proves that `target_name` does not exist
    /// in canonical DNS order (RFC 4034 §6.1 / RFC 4035 §5.4), including wrap-around at zone apex.
    pub fn coversName(owner_name: Name, target_name: Name): bool {
        const owner_vs_next = owner_name.cmpCanonical(_.next_domain_name);
        const owner_vs_target = owner_name.cmpCanonical(target_name);
        const target_vs_next = target_name.cmpCanonical(_.next_domain_name);
        if (owner_vs_next < 0) {
            // Normal interval: owner < target < next
            return owner_vs_target < 0 && target_vs_next < 0;
        } else if (owner_vs_next > 0) {
            // Wrap-around last NSEC in zone: target > owner OR target < next
            return owner_vs_target < 0 || target_vs_next < 0;
        } else {
            // Single-name zone (owner == next): covers everything except owner itself
            return owner_vs_target != 0;
        }
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        // RFC 4034 §4.1.1: Next Domain Name MUST NOT be compressed.
        _.next_domain_name.emitAsCanonical(encoder, true)?;
        return _.type_bit_maps.emit(encoder);
    }

    pub static fn read(decoder: *BinDecoder, rdata_len: usize): ProtoErr!NSEC {
        const start = decoder.getIndex();
        const next_name = Name.read(decoder)?;
        const consumed = decoder.getIndex() - start;
        if (consumed > rdata_len) {
            return error.IncorrectRDataLengthRead;
        }
        const tbm = TypeBitMap.read(decoder, rdata_len - consumed)?;
        return NSEC.init(next_name, tbm);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        const n_str = _.next_domain_name.formatInto(dst[pos..dst.len])?;
        pos += n_str.len;
        if (!_.type_bit_maps.isEmpty()) {
            pos = fmtStrInto(dst, pos, " ");
            const tbm_str = _.type_bit_maps.formatInto(dst[pos..dst.len])?;
            pos += tbm_str.len;
        }
        return dst[0..pos];
    }

    pub fn equals(other: NSEC): bool {
        return _.next_domain_name.eqIgnoreCase(other.next_domain_name)
            && _.type_bit_maps.equals(other.type_bit_maps);
    }

    pub fn cmp(other: NSEC): i32 {
        return _.next_domain_name.cmpCanonical(other.next_domain_name);
    }
}

// ============================================================================
// NSEC3 (RFC 5155 §3) — Hashed Authenticated Denial of Existence
// ============================================================================

pub struct NSEC3 {
    hash_algorithm: Nsec3HashAlgorithm = Nsec3HashAlgorithm.SHA1;
    opt_out: bool = false;
    iterations: u16 = 0;
    salt: []u8 = "";
    next_hashed_owner_name: []u8 = "";
    type_bit_maps: TypeBitMap = TypeBitMap.empty();
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        hash_algorithm: Nsec3HashAlgorithm,
        opt_out: bool,
        iterations: u16,
        salt: []const u8,
        next_hashed_owner_name: []const u8,
        type_bit_maps: TypeBitMap,
    ): ProtoErr!NSEC3 {
        if (salt.len > 255 || next_hashed_owner_name.len > 255) {
            return error.CharacterDataTooLong;
        }
        const s = dupeBytes(alloc, salt)?;
        const nh = dupeBytes(alloc, next_hashed_owner_name) catch {
            unsafe { alloc.free(s); }
            return error.OutOfMemory;
        };
        return NSEC3 {
            hash_algorithm: hash_algorithm,
            opt_out: opt_out,
            iterations: iterations,
            salt: s,
            next_hashed_owner_name: nh,
            type_bit_maps: type_bit_maps,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.salt.len > 0) { unsafe { alloc.free(_.salt); } }
            if (_.next_hashed_owner_name.len > 0) { unsafe { alloc.free(_.next_hashed_owner_name); } }
        }
        _.salt = "";
        _.next_hashed_owner_name = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!NSEC3 {
        return NSEC3.init(
            alloc,
            _.hash_algorithm,
            _.opt_out,
            _.iterations,
            _.salt,
            _.next_hashed_owner_name,
            _.type_bit_maps,
        );
    }

    pub fn getHashAlgorithm(): Nsec3HashAlgorithm { return _.hash_algorithm; }
    pub fn isOptOut(): bool { return _.opt_out; }
    pub fn flags(): u8 { return if (_.opt_out) 1 else 0; }
    pub fn getIterations(): u16 { return _.iterations; }
    pub fn getSalt(): []const u8 { return _.salt; }
    pub fn getNextHashedOwnerName(): []const u8 { return _.next_hashed_owner_name; }
    pub fn getTypeBitMaps(): TypeBitMap { return _.type_bit_maps; }

    /// Compute this NSEC3's salted iterative hash for `name`.
    pub fn hashName(name: Name, out_digest: *[20]u8): ProtoErr!void {
        return nsec3Hash(_.hash_algorithm, _.salt, _.iterations, name, out_digest);
    }

    /// Check if this NSEC3 (with decoded `owner_hash`) strictly covers `target_hash` in circular order.
    pub fn coversHash(owner_hash: []const u8, target_hash: []const u8): bool {
        const owner_vs_next = compareWireBytes(owner_hash, _.next_hashed_owner_name);
        const owner_vs_target = compareWireBytes(owner_hash, target_hash);
        const target_vs_next = compareWireBytes(target_hash, _.next_hashed_owner_name);
        if (owner_vs_next < 0) {
            return owner_vs_target < 0 && target_vs_next < 0;
        } else if (owner_vs_next > 0) {
            return owner_vs_target < 0 || target_vs_next < 0;
        } else {
            return owner_vs_target != 0;
        }
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        _.hash_algorithm.emit(encoder)?;
        encoder.emit(_.flags())?;
        encoder.emitU16(_.iterations)?;
        encoder.emitCharacterData(_.salt)?;
        encoder.emitCharacterData(_.next_hashed_owner_name)?;
        return _.type_bit_maps.emit(encoder);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!NSEC3 {
        if (rdata_len < 6) {
            return error.IncorrectRDataLengthRead;
        }
        const start = decoder.getIndex();
        const alg = Nsec3HashAlgorithm.read(decoder)?;
        const flags_raw = (decoder.pop()?).unverified();
        if ((flags_raw & 0xFE) != 0) {
            return error.UnrecognizedNsec3Flags;
        }
        const opt_out = (flags_raw & 0x01) != 0;
        const iterations = (decoder.readU16()?).unverified();
        const salt = (decoder.readCharacterData()?).unverified();
        const next_hash = (decoder.readCharacterData()?).unverified();
        const consumed = decoder.getIndex() - start;
        if (consumed > rdata_len) {
            return error.IncorrectRDataLengthRead;
        }
        const tbm = TypeBitMap.read(decoder, rdata_len - consumed)?;
        return NSEC3.init(alloc, alg, opt_out, iterations, salt, next_hash, tbm);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.hash_algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.flags() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.iterations as u64);
        pos = fmtStrInto(dst, pos, " ");
        if (_.salt.len == 0) {
            pos = fmtStrInto(dst, pos, "-");
        } else {
            const hex = encodeHexUpperInto(dst[pos..dst.len], _.salt)?;
            pos += hex.len;
        }
        pos = fmtStrInto(dst, pos, " ");
        const b32 = encodeBase32HexInto(dst[pos..dst.len], _.next_hashed_owner_name)?;
        pos += b32.len;
        if (!_.type_bit_maps.isEmpty()) {
            pos = fmtStrInto(dst, pos, " ");
            const tbm_str = _.type_bit_maps.formatInto(dst[pos..dst.len])?;
            pos += tbm_str.len;
        }
        return dst[0..pos];
    }

    pub fn equals(other: NSEC3): bool {
        return _.hash_algorithm.equals(other.hash_algorithm)
            && _.opt_out == other.opt_out
            && _.iterations == other.iterations
            && bytesEq(_.salt, other.salt)
            && bytesEq(_.next_hashed_owner_name, other.next_hashed_owner_name)
            && _.type_bit_maps.equals(other.type_bit_maps);
    }
}

// ============================================================================
// NSEC3PARAM (RFC 5155 §4)
// ============================================================================

pub struct NSEC3PARAM {
    hash_algorithm: Nsec3HashAlgorithm = Nsec3HashAlgorithm.SHA1;
    opt_out: bool = false;
    iterations: u16 = 0;
    salt: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        hash_algorithm: Nsec3HashAlgorithm,
        opt_out: bool,
        iterations: u16,
        salt: []const u8,
    ): ProtoErr!NSEC3PARAM {
        if (salt.len > 255) {
            return error.CharacterDataTooLong;
        }
        const s = dupeBytes(alloc, salt)?;
        return NSEC3PARAM {
            hash_algorithm: hash_algorithm,
            opt_out: opt_out,
            iterations: iterations,
            salt: s,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.salt.len > 0) {
            unsafe { alloc.free(_.salt); }
        }
        _.salt = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!NSEC3PARAM {
        return NSEC3PARAM.init(alloc, _.hash_algorithm, _.opt_out, _.iterations, _.salt);
    }

    pub fn getHashAlgorithm(): Nsec3HashAlgorithm { return _.hash_algorithm; }
    pub fn isOptOut(): bool { return _.opt_out; }
    pub fn flags(): u8 { return if (_.opt_out) 1 else 0; }
    pub fn getIterations(): u16 { return _.iterations; }
    pub fn getSalt(): []const u8 { return _.salt; }

    pub fn hashName(name: Name, out_digest: *[20]u8): ProtoErr!void {
        return nsec3Hash(_.hash_algorithm, _.salt, _.iterations, name, out_digest);
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        _.hash_algorithm.emit(encoder)?;
        encoder.emit(_.flags())?;
        encoder.emitU16(_.iterations)?;
        return encoder.emitCharacterData(_.salt);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!NSEC3PARAM {
        if (rdata_len < 5) {
            return error.IncorrectRDataLengthRead;
        }
        const start = decoder.getIndex();
        const alg = Nsec3HashAlgorithm.read(decoder)?;
        const flags_raw = (decoder.pop()?).unverified();
        const opt_out = (flags_raw & 0x01) != 0;
        const iterations = (decoder.readU16()?).unverified();
        const salt = (decoder.readCharacterData()?).unverified();
        decoder.verifyConsumed(start, rdata_len)?;
        return NSEC3PARAM.init(alloc, alg, opt_out, iterations, salt);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.hash_algorithm.toU8() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.flags() as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.iterations as u64);
        pos = fmtStrInto(dst, pos, " ");
        if (_.salt.len == 0) {
            pos = fmtStrInto(dst, pos, "-");
        } else {
            const hex = encodeHexUpperInto(dst[pos..dst.len], _.salt)?;
            pos += hex.len;
        }
        return dst[0..pos];
    }

    pub fn equals(other: NSEC3PARAM): bool {
        return _.hash_algorithm.equals(other.hash_algorithm)
            && _.opt_out == other.opt_out
            && _.iterations == other.iterations
            && bytesEq(_.salt, other.salt);
    }
}

// ============================================================================
// TSIG (RFC 8945) — Secret Key Transaction Authentication
// ============================================================================

@[Copy, Clone, Debug]
pub enum TsigAlgorithm {
    HmacMd5: void,
    Gss: void,
    HmacSha1: void,
    HmacSha224: void,
    HmacSha256: void,
    HmacSha256_128: void,
    HmacSha384: void,
    HmacSha384_192: void,
    HmacSha512: void,
    HmacSha512_256: void,
    Unknown: Name,

    pub fn toName(): Name {
        return switch (_) {
            .HmacMd5 => Name.fromAscii("hmac-md5.sig-alg.reg.int.") catch Name.root(),
            .Gss => Name.fromAscii("gss-tsig.") catch Name.root(),
            .HmacSha1 => Name.fromAscii("hmac-sha1.") catch Name.root(),
            .HmacSha224 => Name.fromAscii("hmac-sha224.") catch Name.root(),
            .HmacSha256 => Name.fromAscii("hmac-sha256.") catch Name.root(),
            .HmacSha256_128 => Name.fromAscii("hmac-sha256-128.") catch Name.root(),
            .HmacSha384 => Name.fromAscii("hmac-sha384.") catch Name.root(),
            .HmacSha384_192 => Name.fromAscii("hmac-sha384-192.") catch Name.root(),
            .HmacSha512 => Name.fromAscii("hmac-sha512.") catch Name.root(),
            .HmacSha512_256 => Name.fromAscii("hmac-sha512-256.") catch Name.root(),
            .Unknown => |n| n,
        };
    }

    pub static fn fromName(alg_name: Name): TsigAlgorithm {
        const lower = alg_name.toLowercase();
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-md5.sig-alg.reg.int.") catch Name.root())) {
            return TsigAlgorithm.HmacMd5;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("gss-tsig.") catch Name.root())) {
            return TsigAlgorithm.Gss;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-sha1.") catch Name.root())) {
            return TsigAlgorithm.HmacSha1;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-sha224.") catch Name.root())) {
            return TsigAlgorithm.HmacSha224;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-sha256.") catch Name.root())) {
            return TsigAlgorithm.HmacSha256;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-sha256-128.") catch Name.root())) {
            return TsigAlgorithm.HmacSha256_128;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-sha384.") catch Name.root())) {
            return TsigAlgorithm.HmacSha384;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-sha384-192.") catch Name.root())) {
            return TsigAlgorithm.HmacSha384_192;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-sha512.") catch Name.root())) {
            return TsigAlgorithm.HmacSha512;
        }
        if (lower.eqIgnoreCase(Name.fromAscii("hmac-sha512-256.") catch Name.root())) {
            return TsigAlgorithm.HmacSha512_256;
        }
        return TsigAlgorithm { Unknown: lower };
    }

    pub fn outputLen(): usize {
        return switch (_) {
            .HmacMd5 => 16,
            .HmacSha1 => 20,
            .HmacSha224 => 28,
            .HmacSha256 => 32,
            .HmacSha256_128 => 16,
            .HmacSha384 => 48,
            .HmacSha384_192 => 24,
            .HmacSha512 => 64,
            .HmacSha512_256 => 32,
            else => 0,
        };
    }

    pub fn isSupported(): bool {
        return switch (_) {
            .HmacSha256, .HmacSha256_128, .HmacSha384, .HmacSha384_192, .HmacSha512, .HmacSha512_256 => true,
            else => false,
        };
    }

    pub fn equals(other: TsigAlgorithm): bool {
        return _.toName().eqIgnoreCase(other.toName());
    }
}

/// RFC 8945 TSIG Resource Record RDATA.
pub struct TSIG {
    algorithm: TsigAlgorithm = TsigAlgorithm.HmacSha256;
    /// 48-bit Unix timestamp (seconds since 1970-01-01T00:00:00Z).
    time: u64 = 0;
    fudge: u16 = 300;
    mac: []u8 = "";
    oid: u16 = 0;
    error_code: u16 = 0;
    other: []u8 = "";
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        algorithm: TsigAlgorithm,
        time: u64,
        fudge: u16,
        mac: []const u8,
        oid: u16,
        error_code: u16,
        other: []const u8,
    ): ProtoErr!TSIG {
        const m = dupeBytes(alloc, mac)?;
        const o = dupeBytes(alloc, other) catch {
            unsafe { alloc.free(m); }
            return error.OutOfMemory;
        };
        return TSIG {
            algorithm: algorithm,
            time: time & 0xFFFFFFFFFFFF,
            fudge: fudge,
            mac: m,
            oid: oid,
            error_code: error_code,
            other: o,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.mac.len > 0) { unsafe { alloc.free(_.mac); } }
            if (_.other.len > 0) { unsafe { alloc.free(_.other); } }
        }
        _.mac = "";
        _.other = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!TSIG {
        return TSIG.init(alloc, _.algorithm, _.time, _.fudge, _.mac, _.oid, _.error_code, _.other);
    }

    pub fn getAlgorithm(): TsigAlgorithm { return _.algorithm; }
    pub fn getTime(): u64 { return _.time; }
    pub fn getFudge(): u16 { return _.fudge; }
    pub fn getMac(): []const u8 { return _.mac; }
    pub fn getOid(): u16 { return _.oid; }
    pub fn getErrorCode(): u16 { return _.error_code; }
    pub fn getOther(): []const u8 { return _.other; }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        // RFC 8945 §4.2: Algorithm Name MUST NOT be compressed.
        _.algorithm.toName().emitAsCanonical(encoder, true)?;
        encoder.emitU48(_.time)?;
        encoder.emitU16(_.fudge)?;
        encoder.emitU16(_.mac.len as u16)?;
        encoder.emitVec(_.mac)?;
        encoder.emitU16(_.oid)?;
        encoder.emitU16(_.error_code)?;
        encoder.emitU16(_.other.len as u16)?;
        return encoder.emitVec(_.other);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!TSIG {
        const start = decoder.getIndex();
        const alg_name = Name.read(decoder)?;
        const alg = TsigAlgorithm.fromName(alg_name);
        const time = decoder.readU48()?;
        const fudge = (decoder.readU16()?).unverified();
        const mac_len = (decoder.readU16()?).unverified() as usize;
        const mac = (decoder.readSlice(mac_len)?).unverified();
        const oid = (decoder.readU16()?).unverified();
        const error_code = (decoder.readU16()?).unverified();
        const other_len = (decoder.readU16()?).unverified() as usize;
        const other = (decoder.readSlice(other_len)?).unverified();
        decoder.verifyConsumed(start, rdata_len)?;
        return TSIG.init(alloc, alg, time, fudge, mac, oid, error_code, other);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        const an = _.algorithm.toName().formatInto(dst[pos..dst.len])?;
        pos += an.len;
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.time);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.fudge as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.oid as u64);
        pos = fmtStrInto(dst, pos, " ");
        pos = fmtU64Into(dst, pos, _.error_code as u64);
        return dst[0..pos];
    }

    pub fn equals(other: TSIG): bool {
        return _.algorithm.equals(other.algorithm)
            && _.time == other.time
            && _.fudge == other.fudge
            && _.oid == other.oid
            && _.error_code == other.error_code
            && bytesEq(_.mac, other.mac)
            && bytesEq(_.other, other.other);
    }
}

/// Unified tagged union of all DNSSEC RDATA variants.
pub enum DnssecRData {
    DNSKEY: DNSKEY,
    CDNSKEY: CDNSKEY,
    DS: DS,
    CDS: CDS,
    KEY: KEY,
    NSEC: NSEC,
    NSEC3: NSEC3,
    NSEC3PARAM: NSEC3PARAM,
    RRSIG: RRSIG,
    SIG: SIG,
    TSIG: TSIG,

    pub fn recordType(): RecordType {
        return switch (_) {
            .DNSKEY => RecordType.DNSKEY,
            .CDNSKEY => RecordType.CDNSKEY,
            .DS => RecordType.DS,
            .CDS => RecordType.CDS,
            .KEY => RecordType.KEY,
            .NSEC => RecordType.NSEC,
            .NSEC3 => RecordType.NSEC3,
            .NSEC3PARAM => RecordType.NSEC3PARAM,
            .RRSIG => RecordType.RRSIG,
            .SIG => RecordType.SIG,
            .TSIG => RecordType.TSIG,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .DNSKEY => |*v| v.deinit(alloc),
            .CDNSKEY => |*v| v.deinit(alloc),
            .DS => |*v| v.deinit(alloc),
            .CDS => |*v| v.deinit(alloc),
            .KEY => |*v| v.deinit(alloc),
            .NSEC => {},
            .NSEC3 => |*v| v.deinit(alloc),
            .NSEC3PARAM => |*v| v.deinit(alloc),
            .RRSIG => |*v| v.deinit(alloc),
            .SIG => |*v| v.deinit(alloc),
            .TSIG => |*v| v.deinit(alloc),
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!DnssecRData {
        return switch (_) {
            .DNSKEY => |v| DnssecRData { DNSKEY: v.clone(alloc)? },
            .CDNSKEY => |v| DnssecRData { CDNSKEY: v.clone(alloc)? },
            .DS => |v| DnssecRData { DS: v.clone(alloc)? },
            .CDS => |v| DnssecRData { CDS: v.clone(alloc)? },
            .KEY => |v| DnssecRData { KEY: v.clone(alloc)? },
            .NSEC => |v| DnssecRData { NSEC: v },
            .NSEC3 => |v| DnssecRData { NSEC3: v.clone(alloc)? },
            .NSEC3PARAM => |v| DnssecRData { NSEC3PARAM: v.clone(alloc)? },
            .RRSIG => |v| DnssecRData { RRSIG: v.clone(alloc)? },
            .SIG => |v| DnssecRData { SIG: v.clone(alloc)? },
            .TSIG => |v| DnssecRData { TSIG: v.clone(alloc)? },
        };
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return switch (_) {
            .DNSKEY => |v| v.emit(encoder),
            .CDNSKEY => |v| v.emit(encoder),
            .DS => |v| v.emit(encoder),
            .CDS => |v| v.emit(encoder),
            .KEY => |v| v.emit(encoder),
            .NSEC => |v| v.emit(encoder),
            .NSEC3 => |v| v.emit(encoder),
            .NSEC3PARAM => |v| v.emit(encoder),
            .RRSIG => |v| v.emit(encoder),
            .SIG => |v| v.emit(encoder),
            .TSIG => |v| v.emit(encoder),
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        return switch (_) {
            .DNSKEY => |v| v.formatInto(dst),
            .CDNSKEY => |v| v.formatInto(dst),
            .DS => |v| v.formatInto(dst),
            .CDS => |v| v.formatInto(dst),
            .KEY => |v| v.formatInto(dst),
            .NSEC => |v| v.formatInto(dst),
            .NSEC3 => |v| v.formatInto(dst),
            .NSEC3PARAM => |v| v.formatInto(dst),
            .RRSIG => |v| v.formatInto(dst),
            .SIG => |v| v.formatInto(dst),
            .TSIG => |v| v.formatInto(dst),
        };
    }
}

// ============================================================================
// NSEC3 Owner Name Parsing, RFC 9276 Compliance & TSIG Error Helpers
// ============================================================================

/// RFC 9276 §3.1 recommends NSEC3 iterations == 0 (and at most 100 for interoperability).
pub const RFC9276_RECOMMENDED_ITERATIONS: u16 = 0;
pub const RFC9276_MAX_INTEROP_ITERATIONS: u16 = 100;

/// Returns true if an `NSEC3` record conforms to RFC 9276 modern guidance (SHA-1, iterations <= 100).
pub fn nsec3IsRfc9276Compliant(n3: *const NSEC3): bool {
    return n3.getHashAlgorithm().toU8() == 1 && n3.getIterations() <= RFC9276_MAX_INTEROP_ITERATIONS;
}

/// Parse an NSEC3 owner name `<base32hex-hash>.<zone>` into its raw 20-byte hash and parent zone `Name`.
pub fn parseNsec3OwnerName(owner: Name, out_hash: *[20]u8): ProtoErr!Name {
    if (owner.numLabels() < 2) {
        return error.InvalidNsecProof;
    }
    const first_lbl = owner.labelBytesAt(0) ?? return error.InvalidNsecProof;
    let tmp: [32]u8 = [0; 32];
    const decoded = decodeBase32HexInto(tmp[0..32], first_lbl)?;
    if (decoded.len != 20) {
        return error.InvalidNsecProof;
    }
    let i: usize = 0;
    while (i < 20) { out_hash.*[i] = decoded[i]; i += 1; }
    return owner.baseName();
}

/// Build an NSEC3 owner name `<base32hex(hash)>.<zone_origin>`.
pub fn buildNsec3OwnerName(hash_bytes: []const u8, zone_origin: Name): ProtoErr!Name {
    let b32_buf: [64]u8 = [0; 64];
    const b32_lbl = encodeBase32HexInto(b32_buf[0..64], hash_bytes)?;
    let owner = Name.new();
    owner.appendLabelBytes(b32_lbl)?;
    owner.appendName(zone_origin)?;
    return owner;
}

/// Human-readable name for RFC 8945 TSIG extended error codes.
pub fn tsigErrorName(error_code: u16): []const u8 {
    return switch (error_code) {
        0 => "NOERROR",
        16 => "BADSIG",
        17 => "BADKEY",
        18 => "BADTIME",
        22 => "BADTRUNC",
        else => "UNKNOWN",
    };
}

/// Extract the 48-bit server timestamp from a `BADTIME` TSIG's `other` field (RFC 8945 §5.2.3).
pub fn tsigExtractServerTime(tsig: *const TSIG): u64? {
    const other = tsig.getOther();
    if (tsig.getErrorCode() != 18 || other.len != 6) {
        return null;
    }
    return ((other[0] as u64) << 40)
        | ((other[1] as u64) << 32)
        | ((other[2] as u64) << 24)
        | ((other[3] as u64) << 16)
        | ((other[4] as u64) << 8)
        | (other[5] as u64);
}
