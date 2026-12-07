// Tests for to-buffer (npm/to-buffer@1.2.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { toBuffer, Encoding, BufferInput, BufferView, ToBufferError } from "to-buffer";

test("to-buffer: string encodings, views, and numeric arrays", () => {
    const alloc = std.testing.allocator;

    const b_utf8 = try toBuffer(alloc, BufferInput { string_val: "hello" }, Encoding.Utf8);
    defer alloc.free(b_utf8);
    expect(std.mem.eql(u8, b_utf8, "hello")).toBe(true);

    const b_hex = try toBuffer(alloc, BufferInput { string_val: "6869" }, Encoding.Hex);
    defer alloc.free(b_hex);
    expect(std.mem.eql(u8, b_hex, "hi")).toBe(true);

    const b_b64 = try toBuffer(alloc, BufferInput { string_val: "aGk=" }, Encoding.Base64);
    defer alloc.free(b_b64);
    expect(std.mem.eql(u8, b_b64, "hi")).toBe(true);

    const b_view = try toBuffer(alloc, BufferInput { view: BufferView { buffer: "abcdef", byte_offset: 2, byte_length: 3 } }, Encoding.Utf8);
    defer alloc.free(b_view);
    expect(std.mem.eql(u8, b_view, "cde")).toBe(true);

    const nums: [3]f64 = [65.0, 66.0, 67.0];
    const b_arr = try toBuffer(alloc, BufferInput { number_array: &nums }, Encoding.Utf8);
    defer alloc.free(b_arr);
    expect(std.mem.eql(u8, b_arr, "ABC")).toBe(true);

    const bad_nums: [2]f64 = [1.0, 256.0];
    const err_range = toBuffer(alloc, BufferInput { number_array: &bad_nums }, Encoding.Utf8);
    expect(err_range == ToBufferError.ByteOutOfRange).toBe(true);

    const err_type = toBuffer(alloc, BufferInput { invalid: {} }, Encoding.Utf8);
    expect(err_type == ToBufferError.InvalidType).toBe(true);
});
