// Binary integer, string, MAC, and IP address parsers & emitters.
// Mirrors crates.io/netlink-packet-core@0.9.0 src/parsers.rs, reusing cap:bin.

const std = @import("std");
const builtin = @import("builtin");
import {
    readU16LE,
    readU16BE,
    readU32LE,
    readU32BE,
    readU64LE,
    readU64BE,
    writeU16LE,
    writeU16BE,
    writeU32LE,
    writeU32BE,
    writeU64LE,
    writeU64BE,
} from "cap:bin";

pub error NetlinkDecodeErr {
    InvalidBufferLength,
    InvalidMacAddress,
    InvalidIpAddress,
    InvalidNumber,
    InvalidUtf8,
    NlaBufferTooSmall,
    NlaLengthMismatch,
    NlaInvalidLength,
    BufferTooSmall,
    InvalidHeaderLength,
    UnsupportedMessageType,
    OutOfMemory,
}

pub enum IpAddrKind: u8 {
    V4 = 4,
    V6 = 6,
}

/// IPv4 or IPv6 address decoded from a Netlink attribute payload.
pub struct IpAddr {
    kind: IpAddrKind;
    v4: [4]u8 = .{ 0, 0, 0, 0 };
    v6: [16]u8 = .{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

    pub static fn fromV4(bytes: [4]u8): IpAddr {
        return .{ .kind = IpAddrKind.V4, .v4 = bytes };
    }

    pub static fn fromV6(bytes: [16]u8): IpAddr {
        return .{ .kind = IpAddrKind.V6, .v6 = bytes };
    }

    pub fn isV4(): bool {
        return _.kind == IpAddrKind.V4;
    }

    pub fn isV6(): bool {
        return _.kind == IpAddrKind.V6;
    }

    pub fn eql(other: IpAddr): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == IpAddrKind.V4) {
            for (i of 0..4) {
                if (_.v4[i] != other.v4[i]) return false;
            }
            return true;
        }
        for (i of 0..16) {
            if (_.v6[i] != other.v6[i]) return false;
        }
        return true;
    }

    pub fn byteLen(): usize {
        return if (_.kind == IpAddrKind.V4) 4 else 16;
    }

    pub fn emit(buf: []u8): void! {
        const needed = _.byteLen();
        if (buf.len < needed) return NetlinkDecodeErr.BufferTooSmall;
        if (_.kind == IpAddrKind.V4) {
            @memcpy(buf[0..4], &_.v4);
        } else {
            @memcpy(buf[0..16], &_.v6);
        }
    }
}

pub fn parseMac(payload: []const u8): [6]u8! {
    if (payload.len != 6) return NetlinkDecodeErr.InvalidMacAddress;
    let addr: [6]u8 = undefined;
    for (i of 0..6) {
        addr[i] = payload[i];
    }
    return addr;
}

pub fn parse_mac(payload: []const u8): [6]u8! {
    return parseMac(payload);
}

pub fn parseIpv4(payload: []const u8): [4]u8! {
    if (payload.len != 4) return NetlinkDecodeErr.InvalidIpAddress;
    let addr: [4]u8 = undefined;
    for (i of 0..4) {
        addr[i] = payload[i];
    }
    return addr;
}

pub fn parseIpv6(payload: []const u8): [16]u8! {
    if (payload.len != 16) return NetlinkDecodeErr.InvalidIpAddress;
    let addr: [16]u8 = undefined;
    for (i of 0..16) {
        addr[i] = payload[i];
    }
    return addr;
}

pub fn parse_ipv6(payload: []const u8): [16]u8! {
    return parseIpv6(payload);
}

pub fn parseIp(payload: []const u8): IpAddr! {
    if (payload.len == 4) {
        return IpAddr.fromV4(try parseIpv4(payload));
    }
    if (payload.len == 16) {
        return IpAddr.fromV6(try parseIpv6(payload));
    }
    return NetlinkDecodeErr.InvalidIpAddress;
}

pub fn parse_ip(payload: []const u8): IpAddr! {
    return parseIp(payload);
}

/// Parses a UTF-8 string from a Netlink attribute payload, stripping a single trailing NUL byte if present.
pub fn parseString(allocator: std.mem.Allocator, payload: []const u8): ([]u8)! {
    if (payload.len == 0) {
        return unsafe { allocator.alloc(u8, 0) };
    }
    const slice = if (payload[payload.len - 1] == 0) payload[0..(payload.len - 1)] else payload;
    if (!std.unicode.utf8ValidateSlice(slice)) {
        return NetlinkDecodeErr.InvalidUtf8;
    }
    return unsafe { allocator.dupe(u8, slice) };
}

pub fn parse_string(allocator: std.mem.Allocator, payload: []const u8): ([]u8)! {
    return parseString(allocator, payload);
}

/// Zero-copy UTF-8 string slice view stripping a single trailing NUL byte if present.
pub fn parseStringSlice(payload: []const u8): ([]const u8)! {
    if (payload.len == 0) return "";
    const slice = if (payload[payload.len - 1] == 0) payload[0..(payload.len - 1)] else payload;
    if (!std.unicode.utf8ValidateSlice(slice)) {
        return NetlinkDecodeErr.InvalidUtf8;
    }
    return slice;
}

pub fn parseU8(payload: []const u8): u8! {
    if (payload.len != 1) return NetlinkDecodeErr.InvalidNumber;
    return payload[0];
}

pub fn parse_u8(payload: []const u8): u8! {
    return parseU8(payload);
}

pub fn parseI8(payload: []const u8): i8! {
    if (payload.len != 1) return NetlinkDecodeErr.InvalidNumber;
    return @bitCast(payload[0]);
}

pub fn parse_i8(payload: []const u8): i8! {
    return parseI8(payload);
}

// --- u16 ---
pub fn parseU16Le(payload: []const u8): u16! {
    if (payload.len != 2) return NetlinkDecodeErr.InvalidNumber;
    return readU16LE(payload, 0) orelse return NetlinkDecodeErr.InvalidNumber;
}

pub fn parseU16Be(payload: []const u8): u16! {
    if (payload.len != 2) return NetlinkDecodeErr.InvalidNumber;
    return readU16BE(payload, 0) orelse return NetlinkDecodeErr.InvalidNumber;
}

pub fn parseU16(payload: []const u8): u16! {
    if (builtin.cpu.arch.endian() == .big) return parseU16Be(payload);
    return parseU16Le(payload);
}

pub fn emitU16Le(buf: []u8, value: u16): void! {
    if (!writeU16LE(buf, 0, value)) return NetlinkDecodeErr.BufferTooSmall;
}

pub fn emitU16Be(buf: []u8, value: u16): void! {
    if (!writeU16BE(buf, 0, value)) return NetlinkDecodeErr.BufferTooSmall;
}

pub fn emitU16(buf: []u8, value: u16): void! {
    if (builtin.cpu.arch.endian() == .big) return emitU16Be(buf, value);
    return emitU16Le(buf, value);
}

// --- u32 ---
pub fn parseU32Le(payload: []const u8): u32! {
    if (payload.len != 4) return NetlinkDecodeErr.InvalidNumber;
    return readU32LE(payload, 0) orelse return NetlinkDecodeErr.InvalidNumber;
}

pub fn parseU32Be(payload: []const u8): u32! {
    if (payload.len != 4) return NetlinkDecodeErr.InvalidNumber;
    return readU32BE(payload, 0) orelse return NetlinkDecodeErr.InvalidNumber;
}

pub fn parseU32(payload: []const u8): u32! {
    if (builtin.cpu.arch.endian() == .big) return parseU32Be(payload);
    return parseU32Le(payload);
}

pub fn emitU32Le(buf: []u8, value: u32): void! {
    if (!writeU32LE(buf, 0, value)) return NetlinkDecodeErr.BufferTooSmall;
}

pub fn emitU32Be(buf: []u8, value: u32): void! {
    if (!writeU32BE(buf, 0, value)) return NetlinkDecodeErr.BufferTooSmall;
}

pub fn emitU32(buf: []u8, value: u32): void! {
    if (builtin.cpu.arch.endian() == .big) return emitU32Be(buf, value);
    return emitU32Le(buf, value);
}

// --- u64 ---
pub fn parseU64Le(payload: []const u8): u64! {
    if (payload.len != 8) return NetlinkDecodeErr.InvalidNumber;
    return readU64LE(payload, 0) orelse return NetlinkDecodeErr.InvalidNumber;
}

pub fn parseU64Be(payload: []const u8): u64! {
    if (payload.len != 8) return NetlinkDecodeErr.InvalidNumber;
    return readU64BE(payload, 0) orelse return NetlinkDecodeErr.InvalidNumber;
}

pub fn parseU64(payload: []const u8): u64! {
    if (builtin.cpu.arch.endian() == .big) return parseU64Be(payload);
    return parseU64Le(payload);
}

pub fn emitU64Le(buf: []u8, value: u64): void! {
    if (!writeU64LE(buf, 0, value)) return NetlinkDecodeErr.BufferTooSmall;
}

pub fn emitU64Be(buf: []u8, value: u64): void! {
    if (!writeU64BE(buf, 0, value)) return NetlinkDecodeErr.BufferTooSmall;
}

pub fn emitU64(buf: []u8, value: u64): void! {
    if (builtin.cpu.arch.endian() == .big) return emitU64Be(buf, value);
    return emitU64Le(buf, value);
}

// --- u128 ---
pub fn parseU128Le(payload: []const u8): u128! {
    if (payload.len != 16) return NetlinkDecodeErr.InvalidNumber;
    const lo: u128 = try parseU64Le(payload[0..8]);
    const hi: u128 = try parseU64Le(payload[8..16]);
    return lo | (hi << 64);
}

pub fn parseU128Be(payload: []const u8): u128! {
    if (payload.len != 16) return NetlinkDecodeErr.InvalidNumber;
    const hi: u128 = try parseU64Be(payload[0..8]);
    const lo: u128 = try parseU64Be(payload[8..16]);
    return (hi << 64) | lo;
}

pub fn parseU128(payload: []const u8): u128! {
    if (builtin.cpu.arch.endian() == .big) return parseU128Be(payload);
    return parseU128Le(payload);
}

pub fn emitU128Le(buf: []u8, value: u128): void! {
    if (buf.len < 16) return NetlinkDecodeErr.BufferTooSmall;
    try emitU64Le(buf[0..8], @truncate(value));
    try emitU64Le(buf[8..16], @truncate(value >> 64));
}

pub fn emitU128Be(buf: []u8, value: u128): void! {
    if (buf.len < 16) return NetlinkDecodeErr.BufferTooSmall;
    try emitU64Be(buf[0..8], @truncate(value >> 64));
    try emitU64Be(buf[8..16], @truncate(value));
}

pub fn emitU128(buf: []u8, value: u128): void! {
    if (builtin.cpu.arch.endian() == .big) return emitU128Be(buf, value);
    return emitU128Le(buf, value);
}

// --- i16, i32, i64, i128 ---
pub fn parseI16Le(payload: []const u8): i16! {
    return @bitCast(try parseU16Le(payload));
}

pub fn parseI16Be(payload: []const u8): i16! {
    return @bitCast(try parseU16Be(payload));
}

pub fn parseI16(payload: []const u8): i16! {
    return @bitCast(try parseU16(payload));
}

pub fn emitI16Le(buf: []u8, value: i16): void! {
    return emitU16Le(buf, @bitCast(value));
}

pub fn emitI16Be(buf: []u8, value: i16): void! {
    return emitU16Be(buf, @bitCast(value));
}

pub fn emitI16(buf: []u8, value: i16): void! {
    return emitU16(buf, @bitCast(value));
}

pub fn parseI32Le(payload: []const u8): i32! {
    return @bitCast(try parseU32Le(payload));
}

pub fn parseI32Be(payload: []const u8): i32! {
    return @bitCast(try parseU32Be(payload));
}

pub fn parseI32(payload: []const u8): i32! {
    return @bitCast(try parseU32(payload));
}

pub fn emitI32Le(buf: []u8, value: i32): void! {
    return emitU32Le(buf, @bitCast(value));
}

pub fn emitI32Be(buf: []u8, value: i32): void! {
    return emitU32Be(buf, @bitCast(value));
}

pub fn emitI32(buf: []u8, value: i32): void! {
    return emitU32(buf, @bitCast(value));
}

pub fn parseI64Le(payload: []const u8): i64! {
    return @bitCast(try parseU64Le(payload));
}

pub fn parseI64Be(payload: []const u8): i64! {
    return @bitCast(try parseU64Be(payload));
}

pub fn parseI64(payload: []const u8): i64! {
    return @bitCast(try parseU64(payload));
}

pub fn emitI64Le(buf: []u8, value: i64): void! {
    return emitU64Le(buf, @bitCast(value));
}

pub fn emitI64Be(buf: []u8, value: i64): void! {
    return emitU64Be(buf, @bitCast(value));
}

pub fn emitI64(buf: []u8, value: i64): void! {
    return emitU64(buf, @bitCast(value));
}

pub fn parseI128Le(payload: []const u8): i128! {
    return @bitCast(try parseU128Le(payload));
}

pub fn parseI128Be(payload: []const u8): i128! {
    return @bitCast(try parseU128Be(payload));
}

pub fn parseI128(payload: []const u8): i128! {
    return @bitCast(try parseU128(payload));
}

pub fn emitI128Le(buf: []u8, value: i128): void! {
    return emitU128Le(buf, @bitCast(value));
}

pub fn emitI128Be(buf: []u8, value: i128): void! {
    return emitU128Be(buf, @bitCast(value));
}

pub fn emitI128(buf: []u8, value: i128): void! {
    return emitU128(buf, @bitCast(value));
}

// Snake-case aliases matching Rust netlink-packet-core API
pub const parse_u16 = parseU16;
pub const parse_u16_le = parseU16Le;
pub const parse_u16_be = parseU16Be;
pub const emit_u16 = emitU16;
pub const emit_u16_le = emitU16Le;
pub const emit_u16_be = emitU16Be;
pub const parse_u32 = parseU32;
pub const parse_u32_le = parseU32Le;
pub const parse_u32_be = parseU32Be;
pub const emit_u32 = emitU32;
pub const emit_u32_le = emitU32Le;
pub const emit_u32_be = emitU32Be;
pub const parse_u64 = parseU64;
pub const parse_u64_le = parseU64Le;
pub const parse_u64_be = parseU64Be;
pub const emit_u64 = emitU64;
pub const emit_u64_le = emitU64Le;
pub const emit_u64_be = emitU64Be;
pub const parse_u128 = parseU128;
pub const parse_u128_le = parseU128Le;
pub const parse_u128_be = parseU128Be;
pub const emit_u128 = emitU128;
pub const emit_u128_le = emitU128Le;
pub const emit_u128_be = emitU128Be;
pub const parse_i16 = parseI16;
pub const parse_i16_le = parseI16Le;
pub const parse_i16_be = parseI16Be;
pub const emit_i16 = emitI16;
pub const emit_i16_le = emitI16Le;
pub const emit_i16_be = emitI16Be;
pub const parse_i32 = parseI32;
pub const parse_i32_le = parseI32Le;
pub const parse_i32_be = parseI32Be;
pub const emit_i32 = emitI32;
pub const emit_i32_le = emitI32Le;
pub const emit_i32_be = emitI32Be;
pub const parse_i64 = parseI64;
pub const parse_i64_le = parseI64Le;
pub const parse_i64_be = parseI64Be;
pub const emit_i64 = emitI64;
pub const emit_i64_le = emitI64Le;
pub const emit_i64_be = emitI64Be;
pub const parse_i128 = parseI128;
pub const parse_i128_le = parseI128Le;
pub const parse_i128_be = parseI128Be;
pub const emit_i128 = emitI128;
pub const emit_i128_le = emitI128Le;
pub const emit_i128_be = emitI128Be;
