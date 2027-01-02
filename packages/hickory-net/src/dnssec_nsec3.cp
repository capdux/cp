// RFC 5155 NSEC3 hashing (SHA-1 iterative), base32hex encoding, and denial-of-existence proofs (src/dnssec/nsec3.rs).

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { OwnedBytes } from "cap:col";
import { DnsNetErr, Proof } from "./error.cp";
import { RecordType, MAX_DNS_LABEL_LEN } from "./wire_dns.cp";
import { TypeBitMap } from "./dnssec_types.cp";

fn appendDnsNameBytes(buf: *OwnedBytes, name: []const u8): !void {
    if (name.len == 0 || strEq(name, ".")) {
        buf.appendByte(0)?;
        return;
    }
    let pos: usize = 0;
    while (pos < name.len) {
        let end = pos;
        while (end < name.len && name[end] != '.') : (end += 1) {}
        const label = name[pos..end];
        if (label.len > MAX_DNS_LABEL_LEN) return DnsNetErr.InvalidLabel;
        if (label.len > 0) {
            buf.appendByte(@intCast(label.len))?;
            buf.appendSlice(label)?;
        }
        pos = if (end < name.len) end + 1 else name.len;
    }
    buf.appendByte(0)?;
}

pub const NSEC3_HASH_SHA1: u8 = 1;
pub const DEFAULT_SOFT_ITERATION_LIMIT: u16 = 50;
pub const DEFAULT_HARD_ITERATION_LIMIT: u16 = 150;

/// RFC 9276 NSEC3 iteration count protection limits (src/dnssec/mod.rs `nsec3_iteration_limits`).
pub struct Nsec3IterationLimits {
    soft_limit: u16 = DEFAULT_SOFT_ITERATION_LIMIT,
    hard_limit: u16 = DEFAULT_HARD_ITERATION_LIMIT,

    pub static fn defaultLimits(): Nsec3IterationLimits { return Nsec3IterationLimits{}; }

    pub fn evaluate(iterations: u16): Proof {
        if (iterations > _.hard_limit) return .Bogus;
        if (iterations > _.soft_limit) return .Insecure;
        return .Secure;
    }
}

/// RFC 5155 Section 3 NSEC3 Resource Record.
pub struct Nsec3Record {
    owner_hash_b32: []u8 = [],
    zone_name: []u8 = [],
    hash_algorithm: u8 = NSEC3_HASH_SHA1,
    flags: u8 = 0, // bit 0 = Opt-Out
    iterations: u16 = 0,
    salt: []u8 = [],
    next_hashed_owner: []u8 = [],
    types: TypeBitMap = TypeBitMap.init(),

    pub static fn init(
        alloc: std.mem.Allocator,
        owner_hash_b32: []const u8,
        zone_name: []const u8,
        flags: u8,
        iterations: u16,
        salt: []const u8,
        next_hash_raw: []const u8,
    ): Nsec3Record! {
        let r = Nsec3Record{
            hash_algorithm: NSEC3_HASH_SHA1,
            flags: flags,
            iterations: iterations,
        };
        errdefer r.deinit(alloc);
        r.owner_hash_b32 = unsafe { alloc.dupe(u8, owner_hash_b32) }?;
        r.zone_name = unsafe { alloc.dupe(u8, zone_name) }?;
        r.salt = unsafe { alloc.dupe(u8, salt) }?;
        r.next_hashed_owner = unsafe { alloc.dupe(u8, next_hash_raw) }?;
        return r;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owner_hash_b32.len > 0) unsafe { alloc.free(_.owner_hash_b32); }
        if (_.zone_name.len > 0) unsafe { alloc.free(_.zone_name); }
        if (_.salt.len > 0) unsafe { alloc.free(_.salt); }
        if (_.next_hashed_owner.len > 0) unsafe { alloc.free(_.next_hashed_owner); }
        _.types.deinit(alloc);
    }

    pub fn isOptOut(): bool { return (_.flags & 0x01) != 0; }

    /// Check whether this NSEC3 record covers `target_b32` in the circular hash ring
    /// `(owner_hash < target < next_hash)` with wrap-around at the end of the zone.
    pub fn coversHash(alloc: std.mem.Allocator, target_b32: []const u8): bool! {
        const next_b32 = encodeBase32Hex(alloc, _.next_hashed_owner)?;
        defer { unsafe { alloc.free(next_b32); } }

        const cmp_owner_next = compareCaseInsensitive(_.owner_hash_b32, next_b32);
        const cmp_owner_tgt = compareCaseInsensitive(_.owner_hash_b32, target_b32);
        const cmp_tgt_next = compareCaseInsensitive(target_b32, next_b32);

        if (cmp_owner_next < 0) {
            return cmp_owner_tgt < 0 && cmp_tgt_next < 0;
        }
        // Wrap-around interval (last NSEC3 in zone pointing back to first)
        return cmp_owner_tgt < 0 || cmp_tgt_next < 0;
    }

    pub fn matchesHash(target_b32: []const u8): bool {
        return eqIgnoreCase(_.owner_hash_b32, target_b32);
    }
}

/// Compute the RFC 5155 Section 5 NSEC3 SHA-1 hash of a canonical lowercase DNS name:
/// `IH(salt, x, 0) = H(x || salt)`, `IH(salt, x, k) = H(IH(salt, x, k-1) || salt)`.
pub fn computeNsec3HashSha1(alloc: std.mem.Allocator, name: []const u8, salt: []const u8, iterations: u16): [20]u8! {
    let lower_name = unsafe { alloc.alloc(u8, name.len) }?;
    defer { unsafe { alloc.free(lower_name); } }
    for (i of 0..name.len) {
        lower_name[i] = std.ascii.toLower(name[i]);
    }
    let wire_name = OwnedBytes.init(alloc);
    appendDnsNameBytes(&wire_name, lower_name)?;

    let digest: [20]u8 = std.mem.zeroes([20]u8);
    let h0 = std.crypto.hash.Sha1.init(.{});
    h0.update(wire_name.items);
    h0.update(salt);
    h0.final(&digest);

    let iter: u16 = 0;
    while (iter < iterations) : (iter += 1) {
        let hk = std.crypto.hash.Sha1.init(.{});
        hk.update(&digest);
        hk.update(salt);
        hk.final(&digest);
    }
    return digest;
}

/// RFC 4648 Section 7 Base32hex (extended hex alphabet `0-9A-V`) encoder used by NSEC3 owner names.
pub fn encodeBase32Hex(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    const alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
    let out = OwnedBytes.init(alloc);

    let bit_buf: u32 = 0;
    let bit_count: u5 = 0;
    for (b of data) {
        bit_buf = (bit_buf << 8) | @as(u32, b);
        bit_count += 8;
        while (bit_count >= 5) {
            bit_count -= 5;
            const idx: usize = @intCast((bit_buf >> bit_count) & 0x1f);
            out.appendByte(alphabet[idx])?;
        }
    }
    if (bit_count > 0) {
        const sh: u5 = @intCast(5 - bit_count);
        const idx: usize = @intCast((bit_buf << sh) & 0x1f);
        out.appendByte(alphabet[idx])?;
    }
    return out.toOwnedSlice();
}

/// Verify an NSEC3 NODATA denial-of-existence proof:
/// finds an NSEC3 record matching `qname`'s hash where `qtype` (and CNAME) are absent.
pub fn verifyNsec3NoData(
    alloc: std.mem.Allocator,
    qname: []const u8,
    qtype: RecordType,
    records: []const Nsec3Record,
    limits: Nsec3IterationLimits,
): Proof! {
    for (rec of records) {
        const lim_proof = limits.evaluate(rec.iterations);
        if (lim_proof != .Secure) return lim_proof;

        const hash = computeNsec3HashSha1(alloc, qname, rec.salt, rec.iterations)?;
        const hash_b32 = encodeBase32Hex(alloc, &hash)?;
        defer { unsafe { alloc.free(hash_b32); } }

        if (rec.matchesHash(hash_b32)) {
            if (!rec.types.contains(qtype) && !rec.types.contains(.CNAME)) {
                return .Secure;
            }
            return .Bogus;
        }
    }
    return .Bogus;
}

/// Verify an NSEC3 NXDOMAIN proof (closest encloser match + next closer name coverage).
pub fn verifyNsec3NxDomain(
    alloc: std.mem.Allocator,
    qname: []const u8,
    closest_encloser: []const u8,
    next_closer: []const u8,
    records: []const Nsec3Record,
    limits: Nsec3IterationLimits,
): Proof! {
    let ce_matched = false;
    let nc_covered = false;
    let opt_out_seen = false;

    for (rec of records) {
        const lim_proof = limits.evaluate(rec.iterations);
        if (lim_proof != .Secure) return lim_proof;

        const ce_h = computeNsec3HashSha1(alloc, closest_encloser, rec.salt, rec.iterations)?;
        const ce_b32 = encodeBase32Hex(alloc, &ce_h)?;
        defer { unsafe { alloc.free(ce_b32); } }
        if (rec.matchesHash(ce_b32)) ce_matched = true;

        const nc_h = computeNsec3HashSha1(alloc, next_closer, rec.salt, rec.iterations)?;
        const nc_b32 = encodeBase32Hex(alloc, &nc_h)?;
        defer { unsafe { alloc.free(nc_b32); } }
        if (rec.coversHash(alloc, nc_b32)?) {
            nc_covered = true;
            if (rec.isOptOut()) opt_out_seen = true;
        }
    }
    * = qname;
    if (ce_matched && nc_covered) {
        return if (opt_out_seen) .Insecure else .Secure;
    }
    return .Bogus;
}

fn compareCaseInsensitive(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    for (i of 0..min_len) {
        const ca = std.ascii.toLower(a[i]);
        const cb = std.ascii.toLower(b[i]);
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
