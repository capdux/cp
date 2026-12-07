// cap/test/testPkgByteTools.cp — Tests for byte-tools package
import { test, expect } from "cap:test";
import { copy, zero, set, copyChecked } from "byte-tools";

test("byte-tools: copy transfers bytes from src to dst", () => {
    let dst: [6]u8 = [0; 6];
    const src: [4]u8 = [10, 20, 30, 40];
    copy(src[0..4], dst[0..6]);
    expect(dst[0] == 10).toBe(true);
    expect(dst[1] == 20).toBe(true);
    expect(dst[2] == 30).toBe(true);
    expect(dst[3] == 40).toBe(true);
    expect(dst[4] == 0).toBe(true);
    expect(dst[5] == 0).toBe(true);
});

test("byte-tools: set and zero fill destination buffer", () => {
    let buf: [5]u8 = [0; 5];
    set(buf[0..5], 0xAB);
    let i: usize = 0;
    while (i < 5) {
        expect(buf[i] == 0xAB).toBe(true);
        i += 1;
    }
    zero(buf[0..5]);
    i = 0;
    while (i < 5) {
        expect(buf[i] == 0).toBe(true);
        i += 1;
    }
});

test("byte-tools: copyChecked rejects undersized dst", () => {
    let small: [2]u8 = [0; 2];
    const src: [4]u8 = [1, 2, 3, 4];
    expect(copyChecked(src[0..4], small[0..2])).toBe(false);
    let big: [4]u8 = [0; 4];
    expect(copyChecked(src[0..4], big[0..4])).toBe(true);
    expect(big[3] == 4).toBe(true);
});
