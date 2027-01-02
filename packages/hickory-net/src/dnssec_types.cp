// DNSSEC record types, RFC 4034 key tag calculation, and NSEC type bitmap codec (src/dnssec/mod.rs).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { DnsNetErr } from "./error.cp";
import { RecordType } from "./wire_dns.cp";

/// DNSSEC cryptographic algorithm numbers (IANA / RFC 8624).
pub enum DnssecAlgorithm: u8 {
    RsaSha1 = 5,
    RsaSha1Nsec3Sha1 = 7,
    RsaSha256 = 8,
    RsaSha512 = 10,
    EcdsaP256Sha256 = 13,
    EcdsaP384Sha384 = 14,
    Ed25519 = 15,
    Ed448 = 16,
    Unknown = 255,

    pub static fn fromU8(v: u8): DnssecAlgorithm {
        return switch (v) {
            5 => .RsaSha1,
            7 => .RsaSha1Nsec3Sha1,
            8 => .RsaSha256,
            10 => .RsaSha512,
            13 => .EcdsaP256Sha256,
            14 => .EcdsaP384Sha384,
            15 => .Ed25519,
            16 => .Ed448,
            else => .Unknown,
        };
    }

    pub fn isSupported(): bool {
        return _ == .RsaSha256 || _ == .RsaSha512 || _ == .EcdsaP256Sha256 ||
            _ == .EcdsaP384Sha384 || _ == .Ed25519;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .RsaSha1 => "RSASHA1",
            .RsaSha1Nsec3Sha1 => "RSASHA1-NSEC3-SHA1",
            .RsaSha256 => "RSASHA256",
            .RsaSha512 => "RSASHA512",
            .EcdsaP256Sha256 => "ECDSAP256SHA256",
            .EcdsaP384Sha384 => "ECDSAP384SHA384",
            .Ed25519 => "ED25519",
            .Ed448 => "ED448",
            .Unknown => "UNKNOWN",
        };
    }
}

/// DNSSEC DS digest type (RFC 4509 / RFC 6605).
pub enum DigestType: u8 {
    Sha1 = 1,
    Sha256 = 2,
    Sha384 = 4,

    pub static fn fromU8(v: u8): DigestType? {
        return switch (v) {
            1 => .Sha1,
            2 => .Sha256,
            4 => .Sha384,
            else => null,
        };
    }

    pub fn digestLen(): usize {
        return switch (_) {
            .Sha1 => 20,
            .Sha256 => 32,
            .Sha384 => 48,
        };
    }
}

/// RFC 4034 Section 2 DNSKEY RDATA with RFC 4034 Appendix B key tag calculation.
pub struct DnskeyRecord {
    flags: u16 = 256, // 256 = ZSK, 257 = KSK (SEP)
    protocol: u8 = 3,
    algorithm: DnssecAlgorithm = .EcdsaP256Sha256,
    public_key: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, flags: u16, alg: DnssecAlgorithm, pub_key: []const u8): DnskeyRecord! {
        return DnskeyRecord{
            flags: flags,
            protocol: 3,
            algorithm: alg,
            public_key: unsafe { alloc.dupe(u8, pub_key) }?,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): DnskeyRecord! {
        return DnskeyRecord{
            flags: _.flags,
            protocol: _.protocol,
            algorithm: _.algorithm,
            public_key: unsafe { alloc.dupe(u8, _.public_key) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.public_key.len > 0) { unsafe { alloc.free(_.public_key); } _.public_key = []; }
    }

    pub fn isZoneKey(): bool { return (_.flags & 0x0100) != 0; }
    pub fn isSecureEntryPoint(): bool { return (_.flags & 0x0001) != 0; }
    pub fn isRevoked(): bool { return (_.flags & 0x0080) != 0; }

    /// Compute the 16-bit RFC 4034 Appendix B Key Tag over the DNSKEY RDATA.
    pub fn calculateKeyTag(): u16 {
        let ac: u32 = 0;
        const b0: u8 = @truncate(_.flags >> 8);
        const b1: u8 = @truncate(_.flags & 0xff);
        const b2: u8 = _.protocol;
        const b3: u8 = @intFromEnum(_.algorithm);
        ac += (@as(u32, b0) << 8) + @as(u32, b1);
        ac += (@as(u32, b2) << 8) + @as(u32, b3);

        for (i of 0.._.public_key.len) {
            if ((i & 1) == 0) {
                ac += @as(u32, _.public_key[i]) << 8;
            } else {
                ac += @as(u32, _.public_key[i]);
            }
        }
        ac += (ac >> 16) & 0xffff;
        return @truncate(ac & 0xffff);
    }

    pub fn encodeRdata(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        out.appendByte(@truncate(_.flags >> 8))?;
        out.appendByte(@truncate(_.flags & 0xff))?;
        out.appendByte(_.protocol)?;
        out.appendByte(@intFromEnum(_.algorithm))?;
        out.appendSlice(_.public_key)?;
        return out.toOwnedSlice();
    }
}

/// RFC 4034 Section 5 DS (Delegation Signer) RDATA.
pub struct DsRecord {
    key_tag: u16 = 0,
    algorithm: DnssecAlgorithm = .EcdsaP256Sha256,
    digest_type: DigestType = .Sha256,
    digest: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, key_tag: u16, alg: DnssecAlgorithm, dt: DigestType, digest: []const u8): DsRecord! {
        return DsRecord{
            key_tag: key_tag,
            algorithm: alg,
            digest_type: dt,
            digest: unsafe { alloc.dupe(u8, digest) }?,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): DsRecord! {
        return DsRecord.init(alloc, _.key_tag, _.algorithm, _.digest_type, _.digest);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.digest.len > 0) { unsafe { alloc.free(_.digest); } _.digest = []; }
    }

    pub fn matchesKey(key: *const DnskeyRecord): bool {
        return _.key_tag == key.calculateKeyTag() && _.algorithm == key.algorithm;
    }
}

/// RFC 4034 Section 3 RRSIG RDATA.
pub struct RrsigRecord {
    type_covered: RecordType = .A,
    algorithm: DnssecAlgorithm = .EcdsaP256Sha256,
    labels: u8 = 0,
    original_ttl: u32 = 300,
    sig_expiration: u32 = 0,
    sig_inception: u32 = 0,
    key_tag: u16 = 0,
    signer_name: []u8 = [],
    signature: []u8 = [],

    pub static fn init(
        alloc: std.mem.Allocator,
        type_covered: RecordType,
        alg: DnssecAlgorithm,
        labels: u8,
        orig_ttl: u32,
        inception: u32,
        expiration: u32,
        key_tag: u16,
        signer_name: []const u8,
        sig: []const u8,
    ): RrsigRecord! {
        const sn = unsafe { alloc.dupe(u8, signer_name) }?;
        errdefer { unsafe { alloc.free(sn); } }
        return RrsigRecord{
            type_covered: type_covered,
            algorithm: alg,
            labels: labels,
            original_ttl: orig_ttl,
            sig_expiration: expiration,
            sig_inception: inception,
            key_tag: key_tag,
            signer_name: sn,
            signature: unsafe { alloc.dupe(u8, sig) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.signer_name.len > 0) unsafe { alloc.free(_.signer_name); }
        if (_.signature.len > 0) unsafe { alloc.free(_.signature); }
    }

    /// Check RFC 1982 serial-number time validity (`inception <= now <= expiration`).
    pub fn isValidAt(now_secs: u32): bool {
        return now_secs >= _.sig_inception && now_secs <= _.sig_expiration;
    }
}

/// RFC 4034 Section 4.1.2 Type Bit Maps used in NSEC and NSEC3 records.
pub struct TypeBitMap {
    types: ManagedVec<RecordType> = ManagedVec<RecordType>.init(std.heap.page_allocator),

    pub static fn init(): TypeBitMap { return TypeBitMap{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.types.deinit();
    }

    pub fn add(*_, alloc: std.mem.Allocator, rt: RecordType): !void {
        if (_.contains(rt)) return;
        if (_.types.capacity() == 0) {
            _.types.alloc = alloc;
        }
        _.types.push(rt)?;
    }

    pub fn contains(rt: RecordType): bool {
        for (t of _.types.items) {
            if (t == rt) return true;
        }
        return false;
    }

    pub fn count(): usize { return _.types.items.len; }

    /// Encode window 0 (RR types 0..255) into RFC 4034 Section 4.1.2 wire bitmap format.
    pub fn encodeWindow0(alloc: std.mem.Allocator): ([]u8)! {
        let map: [32]u8 = std.mem.zeroes([32]u8);
        let max_byte: usize = 0;
        let has_any = false;
        for (t of _.types.items) {
            const v = @intFromEnum(t);
            if (v < 256) {
                const byte_idx: usize = v / 8;
                const bit_shift: u3 = @intCast(7 - (v % 8));
                map[byte_idx] |= @as(u8, 1) << bit_shift;
                if (byte_idx > max_byte) max_byte = byte_idx;
                has_any = true;
            }
        }
        if (!has_any) return unsafe { alloc.dupe(u8, "") };
        const bitmap_len = max_byte + 1;
        let out = OwnedBytes.init(alloc);
        out.appendByte(0)?; // window block 0
        out.appendByte(@intCast(bitmap_len))?;
        out.appendSlice(map[0..bitmap_len])?;
        return out.toOwnedSlice();
    }

    /// Decode RFC 4034 Type Bit Maps wire bytes into a `TypeBitMap`.
    pub static fn decode(alloc: std.mem.Allocator, wire: []const u8): TypeBitMap! {
        let out = TypeBitMap.init();
        errdefer out.deinit(alloc);
        let pos: usize = 0;
        while (pos + 2 <= wire.len) {
            const window: u16 = wire[pos];
            const len: usize = wire[pos + 1];
            pos += 2;
            if (pos + len > wire.len) return DnsNetErr.MessageTooShort;
            for (bi of 0..len) {
                const byte = wire[pos + bi];
                if (byte == 0) continue;
                for (bit of 0..8) {
                    const sh: u3 = @intCast(7 - bit);
                    if ((byte & (@as(u8, 1) << sh)) != 0) {
                        const rr_num: u16 = (window << 8) | @as(u16, @intCast(bi * 8 + bit));
                        out.add(alloc, RecordType.fromU16(rr_num))?;
                    }
                }
            }
            pos += len;
        }
        return out;
    }
}
