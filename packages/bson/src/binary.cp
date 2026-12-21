// BSON Binary, UUID (subtype 4), and BinaryVector (subtype 9) implementations.
// Mirrors upstream `src/binary.ts`.
const std = @import("std");
import { BSONError } from "./error.cp";
import {
    BSON_BINARY_SUBTYPE_DEFAULT,
    BSON_BINARY_SUBTYPE_UUID,
    BSON_BINARY_SUBTYPE_VECTOR,
    BSON_VECTOR_TYPE_INT8,
    BSON_VECTOR_TYPE_FLOAT32,
    BSON_VECTOR_TYPE_PACKED_BIT,
} from "./constants.cp";
import {
    toHex,
    fromHex,
    toBase64,
    fromBase64,
    randomBytes,
    hexNibble,
    getFloat32LE,
    setFloat32LE,
} from "./byte_utils.cp";

/// BSON Binary data container with subtype byte and dynamic byte buffer.
pub struct Binary {
    pub sub_type: u8 = BSON_BINARY_SUBTYPE_DEFAULT,
    pub buffer: []const u8 = &.{},
    pub position: usize = 0,

    pub static fn init(buffer: []const u8, sub_type: u8): Binary {
        return Binary {
            sub_type: sub_type,
            buffer: buffer,
            position: buffer.len,
        };
    }

    pub static fn createFromHexString(alloc: std.mem.Allocator, hex: []const u8, sub_type: u8): !Binary {
        const bytes = try fromHex(alloc, hex);
        return Binary.init(bytes, sub_type);
    }

    pub static fn createFromBase64(alloc: std.mem.Allocator, b64: []const u8, sub_type: u8): !Binary {
        const bytes = try fromBase64(alloc, b64);
        return Binary.init(bytes, sub_type);
    }

    pub fn length(): usize {
        return _.position;
    }

    pub fn value(): []const u8 {
        return _.buffer[0.._.position];
    }

    pub fn read(position: usize, len: usize): ![]const u8 {
        if (position > _.position or position + len > _.position) return BSONError.OffsetOutOfBounds;
        return _.buffer[position..(position + len)];
    }

    pub fn toHexString(alloc: std.mem.Allocator): ![]u8 {
        return try toHex(alloc, _.value());
    }

    pub fn toBase64String(alloc: std.mem.Allocator): ![]u8 {
        return try toBase64(alloc, _.value());
    }

    pub fn equals(other: Binary): bool {
        return _.sub_type == other.sub_type and std.mem.eql(u8, _.value(), other.value());
    }

    /// Convert subtype-4 16-byte Binary into a `UUID`.
    pub fn toUUID(): !UUID {
        if (_.sub_type != BSON_BINARY_SUBTYPE_UUID or _.position != 16) {
            return BSONError.InvalidUUID;
        }
        return try UUID.fromBytes(_.value());
    }

    /// Encode a float32 slice as a BSON Binary Vector (subtype 9, type 0x27).
    pub static fn fromFloat32Array(alloc: std.mem.Allocator, floats: []const f32): !Binary {
        let buf = try unsafe { alloc.alloc(u8, 2 + floats.len * 4) };
        buf[0] = BSON_VECTOR_TYPE_FLOAT32;
        buf[1] = 0; // padding = 0
        for (i of 0..floats.len) {
            try setFloat32LE(buf, 2 + i * 4, floats[i]);
        }
        return Binary.init(buf, BSON_BINARY_SUBTYPE_VECTOR);
    }

    /// Decode a BSON Binary Vector (subtype 9, type 0x27) to a float32 slice.
    pub fn toFloat32Array(alloc: std.mem.Allocator): ![]f32 {
        const data = _.value();
        if (_.sub_type != BSON_BINARY_SUBTYPE_VECTOR or data.len < 2) return BSONError.InvalidVector;
        if (data[0] != BSON_VECTOR_TYPE_FLOAT32 or data[1] != 0) return BSONError.InvalidVector;
        if ((data.len - 2) % 4 != 0) return BSONError.InvalidVector;
        const count = (data.len - 2) / 4;
        let out = try unsafe { alloc.alloc(f32, count) };
        for (i of 0..count) {
            out[i] = try getFloat32LE(data, 2 + i * 4);
        }
        return out;
    }

    /// Encode an int8 slice as a BSON Binary Vector (subtype 9, type 0x03).
    pub static fn fromInt8Array(alloc: std.mem.Allocator, vals: []const i8): !Binary {
        let buf = try unsafe { alloc.alloc(u8, 2 + vals.len) };
        buf[0] = BSON_VECTOR_TYPE_INT8;
        buf[1] = 0;
        for (i of 0..vals.len) {
            buf[2 + i] = @bitCast(vals[i]);
        }
        return Binary.init(buf, BSON_BINARY_SUBTYPE_VECTOR);
    }

    /// Decode a BSON Binary Vector (subtype 9, type 0x03) to an int8 slice.
    pub fn toInt8Array(alloc: std.mem.Allocator): ![]i8 {
        const data = _.value();
        if (_.sub_type != BSON_BINARY_SUBTYPE_VECTOR or data.len < 2) return BSONError.InvalidVector;
        if (data[0] != BSON_VECTOR_TYPE_INT8 or data[1] != 0) return BSONError.InvalidVector;
        const count = data.len - 2;
        let out = try unsafe { alloc.alloc(i8, count) };
        for (i of 0..count) {
            out[i] = @bitCast(data[2 + i]);
        }
        return out;
    }

    /// Encode packed bits as a BSON Binary Vector (subtype 9, type 0x10) with trailing `padding` bits (0..7).
    pub static fn fromPackedBits(alloc: std.mem.Allocator, packed_bytes: []const u8, padding: u8): !Binary {
        if (padding > 7) return BSONError.InvalidVector;
        if (packed_bytes.len == 0 and padding != 0) return BSONError.InvalidVector;
        if (packed_bytes.len > 0 and padding > 0) {
            const mask: u8 = (@as(u8, 1) << @as(u3, @intCast(padding))) - 1;
            if ((packed_bytes[packed_bytes.len - 1] & mask) != 0) return BSONError.InvalidVector;
        }
        let buf = try unsafe { alloc.alloc(u8, 2 + packed_bytes.len) };
        buf[0] = BSON_VECTOR_TYPE_PACKED_BIT;
        buf[1] = padding;
        @memcpy(buf[2..], packed_bytes);
        return Binary.init(buf, BSON_BINARY_SUBTYPE_VECTOR);
    }

    /// Format as Extended JSON `{"$binary":{"base64":"...","subType":"xx"}}`.
    pub fn toExtendedJSON(alloc: std.mem.Allocator): ![]u8 {
        const b64 = try _.toBase64String(alloc);
        defer { unsafe { alloc.free(b64); } }
        return try std.fmt.allocPrint(alloc, "{{\"$binary\":{{\"base64\":\"{s}\",\"subType\":\"{x:0>2}\"}}}}", .{ b64, _.sub_type });
    }
}

/// Mutable growable Binary builder for incremental `put` / `write` operations.
pub struct BinaryBuilder {
    pub sub_type: u8 = BSON_BINARY_SUBTYPE_DEFAULT,
    buf: std.ArrayListUnmanaged(u8) = .empty,

    pub static fn init(sub_type: u8): BinaryBuilder {
        return BinaryBuilder { sub_type: sub_type };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn put(*_, alloc: std.mem.Allocator, byte: u8): !void {
        try _.buf.append(alloc, byte);
    }

    pub fn write(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        try _.buf.appendSlice(alloc, data);
    }

    pub fn toBinary(): Binary {
        return Binary.init(_.buf.items, _.sub_type);
    }
}

/// BSON UUID (Binary subtype 4, 16 bytes) mirroring `UUID` in `src/binary.ts`.
pub struct UUID {
    pub bytes: [16]u8,

    /// Generate a random RFC 4122 Version 4 UUID.
    pub static fn generate(): UUID {
        let b: [16]u8 = undefined;
        randomBytes(&b);
        b[6] = (b[6] & 0x0F) | 0x40; // version 4
        b[8] = (b[8] & 0x3F) | 0x80; // variant 10xx
        return UUID { bytes: b };
    }

    pub static fn fromBytes(raw: []const u8): !UUID {
        if (raw.len != 16) return BSONError.InvalidUUID;
        let out: [16]u8 = undefined;
        @memcpy(&out, raw);
        return UUID { bytes: out };
    }

    /// Parse a UUID from a 32-char hex string or 36-char dashed string (`xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`).
    pub static fn fromHexString(input: []const u8): !UUID {
        let hex32: [32]u8 = undefined;
        if (input.len == 32) {
            @memcpy(&hex32, input);
        } else if (input.len == 36) {
            if (input[8] != '-' or input[13] != '-' or input[18] != '-' or input[23] != '-') {
                return BSONError.InvalidUUID;
            }
            @memcpy(hex32[0..8], input[0..8]);
            @memcpy(hex32[8..12], input[9..13]);
            @memcpy(hex32[12..16], input[14..18]);
            @memcpy(hex32[16..20], input[19..23]);
            @memcpy(hex32[20..32], input[24..36]);
        } else {
            return BSONError.InvalidUUID;
        }
        let out: [16]u8 = undefined;
        for (i of 0..16) {
            const hi = hexNibble(hex32[i * 2]) orelse return BSONError.InvalidUUID;
            const lo = hexNibble(hex32[i * 2 + 1]) orelse return BSONError.InvalidUUID;
            out[i] = (hi << 4) | lo;
        }
        return UUID { bytes: out };
    }

    pub static fn isValid(input: []const u8): bool {
        * = UUID.fromHexString(input) catch return false;
        return true;
    }

    /// Format as 36-char hyphenated lowercase string (`xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`)
    /// or 32-char undashed string when `include_dashes == false`.
    pub fn toHexString(alloc: std.mem.Allocator, include_dashes: bool): ![]u8 {
        const raw_hex = try toHex(alloc, &_.bytes);
        if (!include_dashes) return raw_hex;
        defer { unsafe { alloc.free(raw_hex); } }
        return try std.fmt.allocPrint(
            alloc,
            "{s}-{s}-{s}-{s}-{s}",
            .{ raw_hex[0..8], raw_hex[8..12], raw_hex[12..16], raw_hex[16..20], raw_hex[20..32] },
        );
    }

    pub fn toBinary(*_): Binary {
        return Binary.init(&_.bytes, BSON_BINARY_SUBTYPE_UUID);
    }

    pub fn equals(other: UUID): bool {
        const a = _.bytes;
        const b = other.bytes;
        return std.mem.eql(u8, &a, &b);
    }
}
