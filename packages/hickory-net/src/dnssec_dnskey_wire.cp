// RFC 4034 / 4509 DNSKEY & DS wire-format codecs and real SHA-256 / SHA-384 / SHA-1 DS digest computation.

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import { encodeDnsName, writeU16Be, readU16Be } from "./wire_dns.cp";
import { DnssecAlgorithm, DigestType, DnskeyRecord, DsRecord } from "./dnssec_types.cp";

/// Compute the RFC 4034 Section 5.1.4 DS digest over `canonical_owner_wire || dnskey_rdata`.
pub fn computeDsDigest(alloc: std.mem.Allocator, owner_name: []const u8, key: *const DnskeyRecord, digest_type: DigestType): ([]u8)! {
    let lower_owner = unsafe { alloc.alloc(u8, owner_name.len) }?;
    defer { unsafe { alloc.free(lower_owner); } }
    for (i of 0..owner_name.len) lower_owner[i] = std.ascii.toLower(owner_name[i]);

    let owner_wire: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer owner_wire.deinit(alloc);
    encodeDnsName(&owner_wire, alloc, lower_owner)?;

    const key_rdata = key.encodeRdata(alloc)?;
    defer { unsafe { alloc.free(key_rdata); } }

    switch (digest_type) {
        .Sha1 => {
            let out: [20]u8 = std.mem.zeroes([20]u8);
            let h = std.crypto.hash.Sha1.init(.{});
            h.update(owner_wire.items);
            h.update(key_rdata);
            h.final(&out);
            return unsafe { alloc.dupe(u8, &out) };
        },
        .Sha256 => {
            let out: [32]u8 = std.mem.zeroes([32]u8);
            let h = std.crypto.hash.sha2.Sha256.init(.{});
            h.update(owner_wire.items);
            h.update(key_rdata);
            h.final(&out);
            return unsafe { alloc.dupe(u8, &out) };
        },
        .Sha384 => {
            let out: [48]u8 = std.mem.zeroes([48]u8);
            let h = std.crypto.hash.sha2.Sha384.init(.{});
            h.update(owner_wire.items);
            h.update(key_rdata);
            h.final(&out);
            return unsafe { alloc.dupe(u8, &out) };
        },
    }
}

/// Build a `DsRecord` directly from an owner zone name and `DnskeyRecord`.
pub fn buildDsFromDnskey(alloc: std.mem.Allocator, owner_name: []const u8, key: *const DnskeyRecord, digest_type: DigestType): DsRecord! {
    const dig = computeDsDigest(alloc, owner_name, key, digest_type)?;
    defer { unsafe { alloc.free(dig); } }
    return DsRecord.init(alloc, key.calculateKeyTag(), key.algorithm, digest_type, dig);
}

/// Verify that `ds` cryptographically matches `key` for `owner_name`.
pub fn verifyDsMatchesDnskey(alloc: std.mem.Allocator, owner_name: []const u8, ds: *const DsRecord, key: *const DnskeyRecord): bool! {
    if (!ds.matchesKey(key)) return false;
    const expected = computeDsDigest(alloc, owner_name, key, ds.digest_type)?;
    defer { unsafe { alloc.free(expected); } }
    return std.mem.eql(u8, expected, ds.digest);
}

/// Decode a DNSKEY RDATA wire slice into `DnskeyRecord`.
pub fn decodeDnskeyRdata(alloc: std.mem.Allocator, rdata: []const u8): DnskeyRecord! {
    if (rdata.len < 4) return DnsNetErr.MessageTooShort;
    const flags = readU16Be(rdata, 0);
    const proto = rdata[2];
    const alg = DnssecAlgorithm.fromU8(rdata[3]);
    let rec = DnskeyRecord.init(alloc, flags, alg, rdata[4..])?;
    rec.protocol = proto;
    return rec;
}

/// Encode a `DsRecord` into RFC 4034 Section 5.1 wire RDATA.
pub fn encodeDsRdata(alloc: std.mem.Allocator, ds: *const DsRecord): ([]u8)! {
    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    writeU16Be(&out, alloc, ds.key_tag)?;
    out.append(alloc, @intFromEnum(ds.algorithm))?;
    out.append(alloc, @intFromEnum(ds.digest_type))?;
    out.appendSlice(alloc, ds.digest)?;
    return out.toOwnedSlice(alloc);
}

/// Decode a DS RDATA wire slice into `DsRecord`.
pub fn decodeDsRdata(alloc: std.mem.Allocator, rdata: []const u8): DsRecord! {
    if (rdata.len < 5) return DnsNetErr.MessageTooShort;
    const ktag = readU16Be(rdata, 0);
    const alg = DnssecAlgorithm.fromU8(rdata[2]);
    const dt = DigestType.fromU8(rdata[3]) orelse return DnsNetErr.InvalidResponse;
    return DsRecord.init(alloc, ktag, alg, dt, rdata[4..]);
}
