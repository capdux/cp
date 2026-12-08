import {
    ArrayBuffer,
    Int8Array,
    Uint8Array,
    Uint8ClampedArray,
    Int16Array,
    Uint16Array,
    Int32Array,
    Uint32Array,
    Float32Array,
    Float64Array,
    DataView,
    TypedArrayError,
    clampUint8,
    packI16,
    unpackI16,
    packF64,
    unpackF64,
} from "../../packages/typedarray/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Uint8Array basic init, get/set, subarray
    let u8arr = try Uint8Array.init(alloc, 5);
    defer u8arr.deinit();
    u8arr.setAt(0, 11);
    u8arr.setAt(1, 22);
    u8arr.setAt(2, 33);
    u8arr.setAt(3, 44);
    u8arr.setAt(4, 55);
    try std.testing.expectEqual(@as(u8?, 11), u8arr.get(0));
    try std.testing.expectEqual(@as(u8?, 55), u8arr.get(4));
    try std.testing.expectEqual(@as(u8?, null), u8arr.get(5));

    const sub = u8arr.subarray(1, -1);
    try std.testing.expectEqual(@as(usize, 3), sub.length);
    try std.testing.expectEqual(@as(u8?, 22), sub.get(0));
    try std.testing.expectEqual(@as(u8?, 44), sub.get(2));

    // Overlapping set within same buffer
    try u8arr.set(&sub, 2);
    try std.testing.expectEqual(@as(u8?, 22), u8arr.get(2));
    try std.testing.expectEqual(@as(u8?, 33), u8arr.get(3));
    try std.testing.expectEqual(@as(u8?, 44), u8arr.get(4));

    // 2. Uint8ClampedArray banker's rounding & clamping
    try std.testing.expectEqual(@as(u8, 0), clampUint8(-10.5));
    try std.testing.expectEqual(@as(u8, 255), clampUint8(300.0));
    try std.testing.expectEqual(@as(u8, 0), clampUint8(std.math.nan(f64)));
    try std.testing.expectEqual(@as(u8, 2), clampUint8(2.5));
    try std.testing.expectEqual(@as(u8, 4), clampUint8(3.5));

    let clamped = try Uint8ClampedArray.fromFloatSliceClamped(alloc, &.{ -5.0, 2.5, 3.5, 260.0 });
    defer clamped.deinit();
    try std.testing.expectEqual(@as(u8?, 0), clamped.get(0));
    try std.testing.expectEqual(@as(u8?, 2), clamped.get(1));
    try std.testing.expectEqual(@as(u8?, 4), clamped.get(2));
    try std.testing.expectEqual(@as(u8?, 255), clamped.get(3));

    // 3. Int8 / Int16 / Uint16 / Int32 / Uint32 / Float32 / Float64 views on shared ArrayBuffer
    let buf = try ArrayBuffer.init(alloc, 16);
    defer buf.deinit();

    let i32v = try Int32Array.fromBuffer(&buf, 0, 4);
    try i32v.setSlice(&.{ -123456, 0, 42, 2147483647 }, 0);
    try std.testing.expectEqual(@as(i32?, -123456), i32v.get(0));
    try std.testing.expectEqual(@as(i32?, 2147483647), i32v.get(3));

    // Alignment and bounds errors
    try std.testing.expectError(TypedArrayError.UnalignedByteOffset, Int32Array.fromBuffer(&buf, 2, 1));
    try std.testing.expectError(TypedArrayError.OutOfBounds, Int32Array.fromBuffer(&buf, 12, 2));

    let f64v = try Float64Array.fromBuffer(&buf, 0, 2);
    f64v.setAt(0, 3.141592653589793);
    f64v.setAt(1, -2.5);
    try std.testing.expectEqual(@as(f64?, 3.141592653589793), f64v.get(0));
    try std.testing.expectEqual(@as(f64?, -2.5), f64v.get(1));

    // 4. DataView big-endian and little-endian roundtrips
    let dv = try DataView.init(&buf, 0, 16);
    try dv.setInt8(0, -42);
    try std.testing.expectEqual(@as(i8, -42), try dv.getInt8(0));
    try dv.setUint16(2, 0x1234, false);
    try std.testing.expectEqual(@as(u16, 0x1234), try dv.getUint16(2, false));
    try std.testing.expectEqual(@as(u16, 0x3412), try dv.getUint16(2, true));
    try dv.setInt32(4, -987654321, true);
    try std.testing.expectEqual(@as(i32, -987654321), try dv.getInt32(4, true));
    try dv.setFloat32(8, 1.5, false);
    try std.testing.expectEqual(@as(f32, 1.5), try dv.getFloat32(8, false));
    try dv.setFloat64(8, -123.456, true);
    try std.testing.expectEqual(@as(f64, -123.456), try dv.getFloat64(8, true));
    try std.testing.expectError(TypedArrayError.OutOfBounds, dv.getUint32(14, false));

    // 5. Pack/unpack & ArrayBuffer.slice
    const p16 = packI16(-1000);
    try std.testing.expectEqual(@as(i16, -1000), unpackI16(&p16));
    const p64 = packF64(42.125);
    try std.testing.expectEqual(@as(f64, 42.125), unpackF64(&p64));
    let sliced = try buf.slice(alloc, 2, 4);
    defer sliced.deinit();
    try std.testing.expectEqual(@as(usize, 2), sliced.byteLength);
    try std.testing.expectEqual(@as(u8, 0x12), sliced.bytes[0]);
    try std.testing.expectEqual(@as(u8, 0x34), sliced.bytes[1]);

    // 6. Int8, Int16, Uint16, Uint32, Float32 sanity
    let i8a = try Int8Array.fromSlice(alloc, &.{ -128, 0, 127 });
    defer i8a.deinit();
    try std.testing.expectEqual(@as(i8?, -128), i8a.get(0));
    let i16a = try Int16Array.fromSlice(alloc, &.{ -32768, 32767 });
    defer i16a.deinit();
    try std.testing.expectEqual(@as(i16?, -32768), i16a.get(0));
    let u16a = try Uint16Array.fromSlice(alloc, &.{ 0, 65535 });
    defer u16a.deinit();
    try std.testing.expectEqual(@as(u16?, 65535), u16a.get(1));
    let u32a = try Uint32Array.fromSlice(alloc, &.{ 0, 4294967295 });
    defer u32a.deinit();
    try std.testing.expectEqual(@as(u32?, 4294967295), u32a.get(1));
    let f32a = try Float32Array.fromSlice(alloc, &.{ 0.25, -0.5 });
    defer f32a.deinit();
    try std.testing.expectEqual(@as(f32?, -0.5), f32a.get(1));
}
