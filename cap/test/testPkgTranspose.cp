// Tests for transpose (crates.io/transpose@0.2.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    transpose,
    transposeChecked,
    transposeInplace,
    transposeInplaceChecked,
    TransposeError,
} from "transpose";

test("transpose: out-of-place small 3x2 and round-trip", () => {
    const input: [6]i32 = [1, 2, 3, 4, 5, 6];
    let output: [6]i32 = [0, 0, 0, 0, 0, 0];
    transpose(i32, &input, &output, 3, 2);

    const expected: [6]i32 = [1, 4, 2, 5, 3, 6];
    expect(std.mem.eql(i32, &output, &expected)).toBe(true);

    let roundtrip: [6]i32 = [0, 0, 0, 0, 0, 0];
    transpose(i32, &output, &roundtrip, 2, 3);
    expect(std.mem.eql(i32, &roundtrip, &input)).toBe(true);
});

test("transpose: out-of-place tiled medium 23x19", () => {
    const alloc = std.testing.allocator;
    const w: usize = 23;
    const h: usize = 19;
    let input = try alloc.alloc(usize, w * h);
    defer alloc.free(input);
    let output = try alloc.alloc(usize, w * h);
    defer alloc.free(output);

    for (i of 0..input.len) {
        input[i] = i;
    }

    try transposeChecked(usize, input, output, w, h);

    for (y of 0..h) {
        for (x of 0..w) {
            expect(output[y + x * h]).toBe(input[x + y * w]);
        }
    }
});

test("transpose: in-place coprime 3x2 and non-coprime 6x4", () => {
    let buf1: [6]i32 = [1, 2, 3, 4, 5, 6];
    let scratch1: [3]i32 = [0, 0, 0];
    transposeInplace(i32, &buf1, &scratch1, 3, 2);
    const exp1: [6]i32 = [1, 4, 2, 5, 3, 6];
    expect(std.mem.eql(i32, &buf1, &exp1)).toBe(true);

    transposeInplace(i32, &buf1, &scratch1, 2, 3);
    const orig1: [6]i32 = [1, 2, 3, 4, 5, 6];
    expect(std.mem.eql(i32, &buf1, &orig1)).toBe(true);

    // Non-coprime dimensions (gcd(6, 4) = 2)
    let buf2: [24]usize = undefined;
    let expected2: [24]usize = undefined;
    for (i of 0..24) {
        buf2[i] = @as(usize, @intCast(i));
    }
    transpose(usize, &buf2, &expected2, 6, 4);

    let scratch2: [6]usize = undefined;
    try transposeInplaceChecked(usize, &buf2, &scratch2, 6, 4);
    expect(std.mem.eql(usize, &buf2, &expected2)).toBe(true);
});

test("transpose: checked error handling on length mismatch", () => {
    const input: [6]i32 = [1, 2, 3, 4, 5, 6];
    let bad_out: [5]i32 = [0, 0, 0, 0, 0];
    const res = transposeChecked(i32, &input, &bad_out, 3, 2);
    expect(res == TransposeError.OutputLengthMismatch).toBe(true);

    let buf: [6]i32 = [1, 2, 3, 4, 5, 6];
    let bad_scratch: [2]i32 = [0, 0];
    const res2 = transposeInplaceChecked(i32, &buf, &bad_scratch, 3, 2);
    expect(res2 == TransposeError.ScratchLengthMismatch).toBe(true);
});
