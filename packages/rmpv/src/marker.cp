// MessagePack wire-format markers and low-level binary encoding/decoding primitives.
// Reuses CP standard library `cap:bin` for big-endian integer read/write.

const std = @import("std");
import {
    readU16BE,
    readU32BE,
    readU64BE,
    writeU16BE,
    writeU32BE,
    writeU64BE,
} from "cap:bin";

/// MessagePack format marker tags per the official MessagePack specification.
pub enum MarkerTag {
    FixPos,
    FixNeg,
    Null,
    True,
    False,
    U8,
    U16,
    U32,
    U64,
    I8,
    I16,
    I32,
    I64,
    F32,
    F64,
    FixStr,
    Str8,
    Str16,
    Str32,
    Bin8,
    Bin16,
    Bin32,
    FixArray,
    Array16,
    Array32,
    FixMap,
    Map16,
    Map32,
    FixExt1,
    FixExt2,
    FixExt4,
    FixExt8,
    FixExt16,
    Ext8,
    Ext16,
    Ext32,
    Reserved,
}

/// Decoded MessagePack format marker carrying inline payloads for fix* variants.
pub union(MarkerTag) Marker {
    FixPos: u8,
    FixNeg: i8,
    Null: void,
    True: void,
    False: void,
    U8: void,
    U16: void,
    U32: void,
    U64: void,
    I8: void,
    I16: void,
    I32: void,
    I64: void,
    F32: void,
    F64: void,
    FixStr: u8,
    Str8: void,
    Str16: void,
    Str32: void,
    Bin8: void,
    Bin16: void,
    Bin32: void,
    FixArray: u8,
    Array16: void,
    Array32: void,
    FixMap: u8,
    Map16: void,
    Map32: void,
    FixExt1: void,
    FixExt2: void,
    FixExt4: void,
    FixExt8: void,
    FixExt16: void,
    Ext8: void,
    Ext16: void,
    Ext32: void,
    Reserved: void,

    /// Decode a single MessagePack lead byte into a `Marker`.
    pub static fn fromU8(n: u8): Marker {
        if (n <= 0x7F) {
            return Marker{ .FixPos = n };
        }
        if (n >= 0xE0) {
            const signed_val: i8 = @bitCast(n);
            return Marker{ .FixNeg = signed_val };
        }
        if (n >= 0x80 && n <= 0x8F) {
            return Marker{ .FixMap = n & 0x0F };
        }
        if (n >= 0x90 && n <= 0x9F) {
            return Marker{ .FixArray = n & 0x0F };
        }
        if (n >= 0xA0 && n <= 0xBF) {
            return Marker{ .FixStr = n & 0x1F };
        }
        switch (n) {
            0xC0 => return Marker{ .Null = {} },
            0xC1 => return Marker{ .Reserved = {} },
            0xC2 => return Marker{ .False = {} },
            0xC3 => return Marker{ .True = {} },
            0xC4 => return Marker{ .Bin8 = {} },
            0xC5 => return Marker{ .Bin16 = {} },
            0xC6 => return Marker{ .Bin32 = {} },
            0xC7 => return Marker{ .Ext8 = {} },
            0xC8 => return Marker{ .Ext16 = {} },
            0xC9 => return Marker{ .Ext32 = {} },
            0xCA => return Marker{ .F32 = {} },
            0xCB => return Marker{ .F64 = {} },
            0xCC => return Marker{ .U8 = {} },
            0xCD => return Marker{ .U16 = {} },
            0xCE => return Marker{ .U32 = {} },
            0xCF => return Marker{ .U64 = {} },
            0xD0 => return Marker{ .I8 = {} },
            0xD1 => return Marker{ .I16 = {} },
            0xD2 => return Marker{ .I32 = {} },
            0xD3 => return Marker{ .I64 = {} },
            0xD4 => return Marker{ .FixExt1 = {} },
            0xD5 => return Marker{ .FixExt2 = {} },
            0xD6 => return Marker{ .FixExt4 = {} },
            0xD7 => return Marker{ .FixExt8 = {} },
            0xD8 => return Marker{ .FixExt16 = {} },
            0xD9 => return Marker{ .Str8 = {} },
            0xDA => return Marker{ .Str16 = {} },
            0xDB => return Marker{ .Str32 = {} },
            0xDC => return Marker{ .Array16 = {} },
            0xDD => return Marker{ .Array32 = {} },
            0xDE => return Marker{ .Map16 = {} },
            0xDF => return Marker{ .Map32 = {} },
            else => return Marker{ .Reserved = {} },
        }
    }

    /// Encode this `Marker` back into its canonical wire lead byte.
    pub fn toU8(): u8 {
        switch (_) {
            .FixPos => |v| return v & 0x7F,
            .FixNeg => |v| return @bitCast(v),
            .Null => return 0xC0,
            .Reserved => return 0xC1,
            .False => return 0xC2,
            .True => return 0xC3,
            .Bin8 => return 0xC4,
            .Bin16 => return 0xC5,
            .Bin32 => return 0xC6,
            .Ext8 => return 0xC7,
            .Ext16 => return 0xC8,
            .Ext32 => return 0xC9,
            .F32 => return 0xCA,
            .F64 => return 0xCB,
            .U8 => return 0xCC,
            .U16 => return 0xCD,
            .U32 => return 0xCE,
            .U64 => return 0xCF,
            .I8 => return 0xD0,
            .I16 => return 0xD1,
            .I32 => return 0xD2,
            .I64 => return 0xD3,
            .FixExt1 => return 0xD4,
            .FixExt2 => return 0xD5,
            .FixExt4 => return 0xD6,
            .FixExt8 => return 0xD7,
            .FixExt16 => return 0xD8,
            .Str8 => return 0xD9,
            .Str16 => return 0xDA,
            .Str32 => return 0xDB,
            .Array16 => return 0xDC,
            .Array32 => return 0xDD,
            .Map16 => return 0xDE,
            .Map32 => return 0xDF,
            .FixStr => |len| return 0xA0 | (len & 0x1F),
            .FixArray => |len| return 0x90 | (len & 0x0F),
            .FixMap => |len| return 0x80 | (len & 0x0F),
        }
    }

    /// Returns true if this marker represents an integer wire format.
    pub fn isInt(): bool {
        switch (_) {
            .FixPos, .FixNeg, .U8, .U16, .U32, .U64, .I8, .I16, .I32, .I64 => return true,
            else => return false,
        }
    }

    /// Returns true if this marker represents a floating-point wire format.
    pub fn isFloat(): bool {
        switch (_) {
            .F32, .F64 => return true,
            else => return false,
        }
    }

    /// Returns true if this marker represents a string wire format.
    pub fn isStr(): bool {
        switch (_) {
            .FixStr, .Str8, .Str16, .Str32 => return true,
            else => return false,
        }
    }

    /// Returns true if this marker represents a binary byte-array wire format.
    pub fn isBin(): bool {
        switch (_) {
            .Bin8, .Bin16, .Bin32 => return true,
            else => return false,
        }
    }

    /// Returns true if this marker represents an array wire format.
    pub fn isArray(): bool {
        switch (_) {
            .FixArray, .Array16, .Array32 => return true,
            else => return false,
        }
    }

    /// Returns true if this marker represents a map wire format.
    pub fn isMap(): bool {
        switch (_) {
            .FixMap, .Map16, .Map32 => return true,
            else => return false,
        }
    }

    /// Returns true if this marker represents an extension wire format.
    pub fn isExt(): bool {
        switch (_) {
            .FixExt1, .FixExt2, .FixExt4, .FixExt8, .FixExt16, .Ext8, .Ext16, .Ext32 => return true,
            else => return false,
        }
    }

    /// Returns a human-readable static name for this marker.
    pub fn name(): []const u8 {
        switch (_) {
            .FixPos => return "FixPos",
            .FixNeg => return "FixNeg",
            .Null => return "Null",
            .True => return "True",
            .False => return "False",
            .U8 => return "U8",
            .U16 => return "U16",
            .U32 => return "U32",
            .U64 => return "U64",
            .I8 => return "I8",
            .I16 => return "I16",
            .I32 => return "I32",
            .I64 => return "I64",
            .F32 => return "F32",
            .F64 => return "F64",
            .FixStr => return "FixStr",
            .Str8 => return "Str8",
            .Str16 => return "Str16",
            .Str32 => return "Str32",
            .Bin8 => return "Bin8",
            .Bin16 => return "Bin16",
            .Bin32 => return "Bin32",
            .FixArray => return "FixArray",
            .Array16 => return "Array16",
            .Array32 => return "Array32",
            .FixMap => return "FixMap",
            .Map16 => return "Map16",
            .Map32 => return "Map32",
            .FixExt1 => return "FixExt1",
            .FixExt2 => return "FixExt2",
            .FixExt4 => return "FixExt4",
            .FixExt8 => return "FixExt8",
            .FixExt16 => return "FixExt16",
            .Ext8 => return "Ext8",
            .Ext16 => return "Ext16",
            .Ext32 => return "Ext32",
            .Reserved => return "Reserved",
        }
    }

    /// Equality comparison between two `Marker` values.
    pub fn eql(other: Marker): bool {
        return _.toU8() == other.toU8();
    }
}

/// Low-level big-endian signed/float wire helpers backed by `cap:bin`.
pub fn readI8(src: []const u8, off: usize): i8? {
    if (off >= src.len) {
        return null;
    }
    const val: i8 = @bitCast(src[off]);
    return val;
}

pub fn readI16BE(src: []const u8, off: usize): i16? {
    const raw = readU16BE(src, off) ?? return null;
    const val: i16 = @bitCast(raw);
    return val;
}

pub fn readI32BE(src: []const u8, off: usize): i32? {
    const raw = readU32BE(src, off) ?? return null;
    const val: i32 = @bitCast(raw);
    return val;
}

pub fn readI64BE(src: []const u8, off: usize): i64? {
    const raw = readU64BE(src, off) ?? return null;
    const val: i64 = @bitCast(raw);
    return val;
}

pub fn readF32BE(src: []const u8, off: usize): f32? {
    const raw = readU32BE(src, off) ?? return null;
    const val: f32 = @bitCast(raw);
    return val;
}

pub fn readF64BE(src: []const u8, off: usize): f64? {
    const raw = readU64BE(src, off) ?? return null;
    const val: f64 = @bitCast(raw);
    return val;
}

pub fn writeI8(dst: []u8, off: usize, v: i8): bool {
    if (off >= dst.len) {
        return false;
    }
    dst[off] = @bitCast(v);
    return true;
}

pub fn writeI16BE(dst: []u8, off: usize, v: i16): bool {
    const bits: u16 = @bitCast(v);
    return writeU16BE(dst, off, bits);
}

pub fn writeI32BE(dst: []u8, off: usize, v: i32): bool {
    const bits: u32 = @bitCast(v);
    return writeU32BE(dst, off, bits);
}

pub fn writeI64BE(dst: []u8, off: usize, v: i64): bool {
    const bits: u64 = @bitCast(v);
    return writeU64BE(dst, off, bits);
}

pub fn writeF32BE(dst: []u8, off: usize, v: f32): bool {
    const bits: u32 = @bitCast(v);
    return writeU32BE(dst, off, bits);
}

pub fn writeF64BE(dst: []u8, off: usize, v: f64): bool {
    const bits: u64 = @bitCast(v);
    return writeU64BE(dst, off, bits);
}
