// Tests for typedarray-to-buffer (npm/typedarray-to-buffer@4.0.0)
import { test, expect } from "cap:test";
import { TypedArrayView, typedarrayToBuffer, sliceToBuffer, constSliceToBuffer } from "typedarray-to-buffer";

test("typedarray-to-buffer: zero-copy view respects byte_offset and byte_length", () => {
    let raw: [6]u8 = [10, 20, 30, 40, 50, 60];
    const view = TypedArrayView{
        buffer: raw[0..],
        byte_offset: 2,
        byte_length: 3,
    };
    let buf = typedarrayToBuffer(view);
    expect(buf.len).toBe(3);
    expect(buf[0]).toBe(30);
    expect(buf[1]).toBe(40);
    expect(buf[2]).toBe(50);
    // Zero-copy: mutating returned buffer mutates underlying backing array
    buf[1] = 99;
    expect(raw[3]).toBe(99);
});

test("typedarray-to-buffer: sliceToBuffer converts u16 slice without copy", () => {
    let arr: [2]u16 = [0x0102, 0x0304];
    let bytes = sliceToBuffer(u16, arr[0..]);
    expect(bytes.len).toBe(4);
    bytes[0] = 0xAA;
    expect(arr[0] & 0xFF).toBe(0xAA);
});

test("typedarray-to-buffer: constSliceToBuffer converts u32 const slice", () => {
    const arr: [2]u32 = [1, 2];
    const bytes = constSliceToBuffer(u32, arr[0..]);
    expect(bytes.len).toBe(8);
});

test("typedarray-to-buffer: clamps out-of-bounds offset and length safely", () => {
    let raw: [4]u8 = [1, 2, 3, 4];
    const buf = typedarrayToBuffer(TypedArrayView{
        buffer: raw[0..],
        byte_offset: 2,
        byte_length: 100,
    });
    expect(buf.len).toBe(2);
    expect(buf[0]).toBe(3);
    expect(buf[1]).toBe(4);
});
