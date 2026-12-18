//! Logic for handling `.xz` container format headers, footers, flags, and checksums.
//!
//! Format specification: https://tukaani.org/xz/xz-file-format.txt

const std = @import("std");
import { Crc32Hasher, hashBytes } from "crc32fast";
import { crc64Xz } from "crc64fast";
import { Error } from "./error.cp";
import { ByteCursor, ByteSink, crc32Range } from "./util.cp";

/// File format magic header signature, see spec sect. 2.1.1.1.
pub const XZ_MAGIC: [6]u8 = [0xFD, 0x37, 0x7A, 0x58, 0x5A, 0x00];

/// File format magic footer signature, see spec sect. 2.1.2.4.
pub const XZ_MAGIC_FOOTER: [2]u8 = [0x59, 0x5A];

/// Computes the IEEE CRC-32 checksum used by XZ headers, footers, indices, and CRC32 blocks.
pub fn crc32Checksum(data: []const u8) -> u32 {
    return hashBytes(data);
}

/// Computes the CRC-64/XZ checksum used by XZ CRC64 blocks.
pub fn crc64Checksum(data: []const u8) -> u64 {
    return crc64Xz(data);
}

/// Computes the SHA-256 digest used by XZ SHA-256 blocks.
pub fn sha256Checksum(data: []const u8) -> [32]u8 {
    let out: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data, &out, .{});
    return out;
}

/// Stream check type, see spec sect. 2.1.1.2.
pub enum CheckMethod {
    None,
    Crc32,
    Crc64,
    Sha256,

    /// Parse Check ID (second byte in Stream Flags).
    pub static fn tryFrom(id: u8) -> anyerror!CheckMethod {
        return switch (id) {
            0x00 => CheckMethod.None,
            0x01 => CheckMethod.Crc32,
            0x04 => CheckMethod.Crc64,
            0x0A => CheckMethod.Sha256,
            else => error.XzError,
        };
    }

    /// Encode Check ID byte.
    pub fn toU8() -> u8 {
        return switch (_) {
            .None => 0x00,
            .Crc32 => 0x01,
            .Crc64 => 0x04,
            .Sha256 => 0x0A,
        };
    }

    /// Size of the check field in bytes (0, 4, 8, or 32).
    pub fn checkSize() -> usize {
        return switch (_) {
            .None => 0,
            .Crc32 => 4,
            .Crc64 => 8,
            .Sha256 => 32,
        };
    }
}

/// Stream flags, see spec sect. 2.1.1.2.
pub struct StreamFlags {
    pub check_method: CheckMethod,

    /// Parse Stream Flags from a 16-bit big-endian value.
    pub static fn parse(input: u16) -> anyerror!StreamFlags {
        const hi: u8 = @truncate(input >> 8);
        const lo: u8 = @truncate(input);
        if (hi != 0x00) {
            return error.XzError;
        }
        const method = try CheckMethod.tryFrom(lo);
        return StreamFlags {
            check_method: method,
        };
    }

    /// Serialize Stream Flags (2 bytes: `0x00`, check_method) into `sink`.
    pub fn serialize(sink: *ByteSink) -> anyerror!void {
        try sink.writeU8(0x00);
        try sink.writeU8(_.check_method.toU8());
    }

    pub fn eql(other: StreamFlags) -> bool {
        return _.check_method == other.check_method;
    }
}

/// Stream Header, see spec sect. 2.1.1.
pub struct StreamHeader {
    pub stream_flags: StreamFlags,

    /// Parse and CRC32-verify an XZ Stream Header from `cursor`.
    pub static fn parse(cursor: *ByteCursor) -> anyerror!StreamHeader {
        const ok_magic = try cursor.readTag(&XZ_MAGIC);
        if (!ok_magic) {
            return error.XzError;
        }

        const flags_start = cursor.pos;
        const flags_raw = try cursor.readU16Be();
        const digested = crc32Range(cursor, flags_start);

        const crc32 = try cursor.readU32Le();
        if (crc32 != digested) {
            return error.XzError;
        }

        const stream_flags = try StreamFlags.parse(flags_raw);
        return StreamHeader {
            stream_flags: stream_flags,
        };
    }
}
