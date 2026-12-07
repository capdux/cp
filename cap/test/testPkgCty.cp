import {
    CChar,
    CSChar,
    CUChar,
    CShort,
    CUShort,
    CInt,
    CUInt,
    CLong,
    CULong,
    CLongLong,
    CULongLong,
    CFloat,
    CDouble,
    int8_t,
    int16_t,
    int32_t,
    int64_t,
    uint8_t,
    uint16_t,
    uint32_t,
    uint64_t,
    size_t,
    ssize_t,
    ptrdiff_t,
    intptr_t,
    uintptr_t,
    intmax_t,
    uintmax_t,
    CVoid,
    c_void,
    cIntBits,
    cLongBits,
    cCharBits,
    pointerWidthBits,
    byteToCChar,
    cCharToByte,
} from "../../packages/cty/src/index.cp";
const std = @import("std");

fn main(): !void {
    try std.testing.expectEqual(@as(u16, 8), cCharBits());
    try std.testing.expectEqual(@as(u16, 32), cIntBits());
    try std.testing.expect(cLongBits() == 32 || cLongBits() == 64);
    try std.testing.expectEqual(@as(u16, @bitSizeOf(usize)), pointerWidthBits());

    try std.testing.expectEqual(@sizeOf(i8), @sizeOf(CSChar));
    try std.testing.expectEqual(@sizeOf(u8), @sizeOf(CUChar));
    try std.testing.expectEqual(@sizeOf(i16), @sizeOf(CShort));
    try std.testing.expectEqual(@sizeOf(u16), @sizeOf(CUShort));
    try std.testing.expectEqual(@sizeOf(i32), @sizeOf(CInt));
    try std.testing.expectEqual(@sizeOf(u32), @sizeOf(CUInt));
    try std.testing.expectEqual(@sizeOf(i64), @sizeOf(CLongLong));
    try std.testing.expectEqual(@sizeOf(u64), @sizeOf(CULongLong));
    try std.testing.expectEqual(@sizeOf(f32), @sizeOf(CFloat));
    try std.testing.expectEqual(@sizeOf(f64), @sizeOf(CDouble));
    try std.testing.expectEqual(@sizeOf(i8), @sizeOf(int8_t));
    try std.testing.expectEqual(@sizeOf(i16), @sizeOf(int16_t));
    try std.testing.expectEqual(@sizeOf(i32), @sizeOf(int32_t));
    try std.testing.expectEqual(@sizeOf(i64), @sizeOf(int64_t));
    try std.testing.expectEqual(@sizeOf(u8), @sizeOf(uint8_t));
    try std.testing.expectEqual(@sizeOf(u16), @sizeOf(uint16_t));
    try std.testing.expectEqual(@sizeOf(u32), @sizeOf(uint32_t));
    try std.testing.expectEqual(@sizeOf(u64), @sizeOf(uint64_t));
    try std.testing.expectEqual(@sizeOf(usize), @sizeOf(size_t));
    try std.testing.expectEqual(@sizeOf(isize), @sizeOf(ssize_t));
    try std.testing.expectEqual(@sizeOf(isize), @sizeOf(ptrdiff_t));
    try std.testing.expectEqual(@sizeOf(isize), @sizeOf(intptr_t));
    try std.testing.expectEqual(@sizeOf(usize), @sizeOf(uintptr_t));
    try std.testing.expectEqual(@sizeOf(i64), @sizeOf(intmax_t));
    try std.testing.expectEqual(@sizeOf(u64), @sizeOf(uintmax_t));
    try std.testing.expect(CVoid == anyopaque);
    try std.testing.expect(c_void == anyopaque);
    try std.testing.expectEqual(@sizeOf(CLong), @sizeOf(CULong));

    const ch: CChar = byteToCChar(0x41);
    try std.testing.expectEqual(@as(u8, 0x41), cCharToByte(ch));
    const hi: CChar = byteToCChar(0xff);
    try std.testing.expectEqual(@as(u8, 0xff), cCharToByte(hi));
}
