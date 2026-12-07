// Tor Onion v3 address and RFC 4648 Base32 helpers for multiaddr (crates.io/multiaddr@0.19.1)
// Mirrors upstream `src/onion_addr.rs`.

const std = @import("std");
import { toLowerByte } from "cap:ascii";
import { MultiaddrError } from "./errors.cp";
import { parseU16Dec, appendU64Dec } from "./ip.cp";

const BASE32_LOWER: []const u8 = "abcdefghijklmnopqrstuvwxyz234567";

/// Decodes a single RFC 4648 base32 character (case-insensitive).
fn base32Val(ch: u8): u8? {
    const c = toLowerByte(ch);
    if (c >= 'a' && c <= 'z') return c - 'a';
    if (c >= '2' && c <= '7') return (c - '2') + 26;
    return null;
}

/// Decodes an unpadded RFC 4648 Base32 string into `out`.
pub fn decodeBase32(input: []const u8, out: []u8): MultiaddrError!usize {
    let bit_buf: u32 = 0;
    let bits: u5 = 0;
    let out_pos: usize = 0;

    for (i of 0..input.len) {
        const v = base32Val(input[i]) ?? return MultiaddrError.InvalidBase32;
        bit_buf = (bit_buf << 5) | @as(u32, v);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            if (out_pos >= out.len) return MultiaddrError.BufferTooSmall;
            out[out_pos] = @intCast((bit_buf >> bits) & 0xFF);
            out_pos += 1;
        }
    }
    return out_pos;
}

/// Encodes `input` bytes as lowercase unpadded RFC 4648 Base32 into `out`.
pub fn encodeBase32Lower(input: []const u8, out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
    let bit_buf: u32 = 0;
    let bits: u5 = 0;

    for (i of 0..input.len) {
        bit_buf = (bit_buf << 8) | @as(u32, input[i]);
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            const idx: usize = @intCast((bit_buf >> bits) & 0x1F);
            try out.append(alloc, BASE32_LOWER[idx]);
        }
    }
    if (bits > 0) {
        const shift: u5 = 5 - bits;
        const idx: usize = @intCast((bit_buf << shift) & 0x1F);
        try out.append(alloc, BASE32_LOWER[idx]);
    }
}

/// Represents a Tor Onion v3 address: 35-byte pubkey+checksum+version hash and port.
pub struct Onion3Addr {
    pub hash_bytes: [35]u8,
    pub port_num: u16,

    /// Creates an `Onion3Addr` from its 35-byte hash and port.
    pub static fn fromParts(hash_in: [35]u8, port_in: u16): Onion3Addr {
        return Onion3Addr{
            hash_bytes: hash_in,
            port_num: port_in,
        };
    }

    /// Returns the 35-byte onion v3 hash slice.
    pub fn hash(): [35]u8 {
        return _.hash_bytes;
    }

    /// Returns the port number.
    pub fn port(): u16 {
        return _.port_num;
    }

    /// Parses `<56-char base32>:<port>` into an `Onion3Addr`.
    pub static fn parse(s: []const u8): MultiaddrError!Onion3Addr {
        let colon_pos: usize? = null;
        for (i of 0..s.len) {
            if (s[i] == ':') {
                colon_pos = i;
                break;
            }
        }
        const cpos = colon_pos ?? return MultiaddrError.InvalidOnionAddress;
        const addr_part = s[0..cpos];
        const port_part = s[cpos + 1 ..];

        if (addr_part.len != 56) {
            return MultiaddrError.InvalidOnionAddress;
        }
        let decoded: [35]u8 = undefined;
        const n = try decodeBase32(addr_part, &decoded);
        if (n != 35) return MultiaddrError.InvalidOnionAddress;

        const p = try parseU16Dec(port_part);
        if (p == 0) return MultiaddrError.InvalidPort;

        return Onion3Addr{
            hash_bytes: decoded,
            port_num: p,
        };
    }

    /// Formats `<56-char lowercase base32>:<port>` into `out`.
    pub fn formatInto(out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        try encodeBase32Lower(&_.hash_bytes, out, alloc);
        try out.append(alloc, ':');
        try appendU64Dec(out, alloc, @as(u64, _.port_num));
    }

    pub fn eql(other: Onion3Addr): bool {
        if (_.port_num != other.port_num) return false;
        for (i of 0..35) {
            if (_.hash_bytes[i] != other.hash_bytes[i]) return false;
        }
        return true;
    }
}
