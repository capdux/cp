// goblin/src/pe/clr_tables.cp — ECMA-335 CLI Element Types, Flags, and Compressed Integer Decoders

import { GoblinError } from "../error.cp";
import { greadU8 } from "../container.cp";

// ECMA-335 II.23.1.16 Element Types (ELEMENT_TYPE_*)
pub const ELEMENT_TYPE_END: u8 = 0x00;
pub const ELEMENT_TYPE_VOID: u8 = 0x01;
pub const ELEMENT_TYPE_BOOLEAN: u8 = 0x02;
pub const ELEMENT_TYPE_CHAR: u8 = 0x03;
pub const ELEMENT_TYPE_I1: u8 = 0x04;
pub const ELEMENT_TYPE_U1: u8 = 0x05;
pub const ELEMENT_TYPE_I2: u8 = 0x06;
pub const ELEMENT_TYPE_U2: u8 = 0x07;
pub const ELEMENT_TYPE_I4: u8 = 0x08;
pub const ELEMENT_TYPE_U4: u8 = 0x09;
pub const ELEMENT_TYPE_I8: u8 = 0x0a;
pub const ELEMENT_TYPE_U8: u8 = 0x0b;
pub const ELEMENT_TYPE_R4: u8 = 0x0c;
pub const ELEMENT_TYPE_R8: u8 = 0x0d;
pub const ELEMENT_TYPE_STRING: u8 = 0x0e;
pub const ELEMENT_TYPE_PTR: u8 = 0x0f;
pub const ELEMENT_TYPE_BYREF: u8 = 0x10;
pub const ELEMENT_TYPE_VALUETYPE: u8 = 0x11;
pub const ELEMENT_TYPE_CLASS: u8 = 0x12;
pub const ELEMENT_TYPE_VAR: u8 = 0x13;
pub const ELEMENT_TYPE_ARRAY: u8 = 0x14;
pub const ELEMENT_TYPE_GENERICINST: u8 = 0x15;
pub const ELEMENT_TYPE_TYPEDBYREF: u8 = 0x16;
pub const ELEMENT_TYPE_I: u8 = 0x18;
pub const ELEMENT_TYPE_U: u8 = 0x19;
pub const ELEMENT_TYPE_FNPTR: u8 = 0x1b;
pub const ELEMENT_TYPE_OBJECT: u8 = 0x1c;
pub const ELEMENT_TYPE_SZARRAY: u8 = 0x1d;
pub const ELEMENT_TYPE_MVAR: u8 = 0x1e;
pub const ELEMENT_TYPE_CMOD_REQD: u8 = 0x1f;
pub const ELEMENT_TYPE_CMOD_OPT: u8 = 0x20;
pub const ELEMENT_TYPE_INTERNAL: u8 = 0x21;
pub const ELEMENT_TYPE_MODIFIER: u8 = 0x40;
pub const ELEMENT_TYPE_SENTINEL: u8 = 0x41;
pub const ELEMENT_TYPE_PINNED: u8 = 0x45;

// TypeAttributes flags
pub const TD_VISIBILITY_MASK: u32 = 0x0000_0007;
pub const TD_NOT_PUBLIC: u32 = 0x0000_0000;
pub const TD_PUBLIC: u32 = 0x0000_0001;
pub const TD_NESTED_PUBLIC: u32 = 0x0000_0002;
pub const TD_NESTED_PRIVATE: u32 = 0x0000_0003;
pub const TD_INTERFACE: u32 = 0x0000_0020;
pub const TD_ABSTRACT: u32 = 0x0000_0080;
pub const TD_SEALED: u32 = 0x0000_0100;
pub const TD_SPECIAL_NAME: u32 = 0x0000_0400;
pub const TD_SERIALIZABLE: u32 = 0x0000_2000;

// MethodAttributes flags
pub const MD_MEMBER_ACCESS_MASK: u16 = 0x0007;
pub const MD_PRIVATE: u16 = 0x0001;
pub const MD_PUBLIC: u16 = 0x0006;
pub const MD_STATIC: u16 = 0x0010;
pub const MD_FINAL: u16 = 0x0020;
pub const MD_VIRTUAL: u16 = 0x0040;
pub const MD_ABSTRACT: u16 = 0x0400;
pub const MD_SPECIAL_NAME: u16 = 0x0800;
pub const MD_PINVOKE_IMPL: u16 = 0x2000;

pub fn elementTypeToStr(et: u8): []const u8 {
    switch (et) {
        ELEMENT_TYPE_END => return "END",
        ELEMENT_TYPE_VOID => return "VOID",
        ELEMENT_TYPE_BOOLEAN => return "BOOLEAN",
        ELEMENT_TYPE_CHAR => return "CHAR",
        ELEMENT_TYPE_I1 => return "I1",
        ELEMENT_TYPE_U1 => return "U1",
        ELEMENT_TYPE_I2 => return "I2",
        ELEMENT_TYPE_U2 => return "U2",
        ELEMENT_TYPE_I4 => return "I4",
        ELEMENT_TYPE_U4 => return "U4",
        ELEMENT_TYPE_I8 => return "I8",
        ELEMENT_TYPE_U8 => return "U8",
        ELEMENT_TYPE_R4 => return "R4",
        ELEMENT_TYPE_R8 => return "R8",
        ELEMENT_TYPE_STRING => return "STRING",
        ELEMENT_TYPE_PTR => return "PTR",
        ELEMENT_TYPE_BYREF => return "BYREF",
        ELEMENT_TYPE_VALUETYPE => return "VALUETYPE",
        ELEMENT_TYPE_CLASS => return "CLASS",
        ELEMENT_TYPE_VAR => return "VAR",
        ELEMENT_TYPE_ARRAY => return "ARRAY",
        ELEMENT_TYPE_GENERICINST => return "GENERICINST",
        ELEMENT_TYPE_TYPEDBYREF => return "TYPEDBYREF",
        ELEMENT_TYPE_I => return "INTPTR",
        ELEMENT_TYPE_U => return "UINTPTR",
        ELEMENT_TYPE_FNPTR => return "FNPTR",
        ELEMENT_TYPE_OBJECT => return "OBJECT",
        ELEMENT_TYPE_SZARRAY => return "SZARRAY",
        ELEMENT_TYPE_MVAR => return "MVAR",
        ELEMENT_TYPE_CMOD_REQD => return "CMOD_REQD",
        ELEMENT_TYPE_CMOD_OPT => return "CMOD_OPT",
        ELEMENT_TYPE_PINNED => return "PINNED",
        else => return "UNKNOWN_ELEMENT_TYPE",
    }
}

/// Decodes an ECMA-335 II.23.2 compressed unsigned integer (1, 2, or 4 bytes, big-endian prefix).
pub fn greadCliCompressedUint(bytes: []const u8, offset: *usize): !u32 {
    const b0 = try greadU8(bytes, offset);
    if ((b0 & 0x80) == 0) {
        return @as(u32, b0);
    }
    if ((b0 & 0xc0) == 0x80) {
        const b1 = try greadU8(bytes, offset);
        return (@as(u32, b0 & 0x3f) << 8) | @as(u32, b1);
    }
    if ((b0 & 0xe0) == 0xc0) {
        const b1 = try greadU8(bytes, offset);
        const b2 = try greadU8(bytes, offset);
        const b3 = try greadU8(bytes, offset);
        return (@as(u32, b0 & 0x1f) << 24) |
            (@as(u32, b1) << 16) |
            (@as(u32, b2) << 8) |
            @as(u32, b3);
    }
    return GoblinError.Malformed;
}

/// Decodes an ECMA-335 II.23.2 compressed signed integer.
pub fn greadCliCompressedInt(bytes: []const u8, offset: *usize): !i32 {
    const start = offset.*;
    const raw = try greadCliCompressedUint(bytes, offset);
    const consumed = offset.* - start;
    const is_neg = (raw & 1) != 0;
    const mag = raw >> 1;
    if (!is_neg) {
        return @intCast(mag);
    }
    if (consumed == 1) {
        return @as(i32, @intCast(mag)) - 64;
    }
    if (consumed == 2) {
        return @as(i32, @intCast(mag)) - 8192;
    }
    return @as(i32, @intCast(mag)) - 268435456;
}
