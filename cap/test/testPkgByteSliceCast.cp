// cap/test/testPkgByteSliceCast.cp — Comprehensive tests for byte-slice-cast package
import { test, expect } from "cap:test";
import {
    CastErrorKind,
    CastError,
    asSliceOfU16,
    asByteSliceU16,
    asMutByteSliceU32,
    asMutSliceOfU16,
    asSliceOfU32,
    asByteSliceF32,
    asSliceOfF32,
    unitToByteSlice,
} from "byte-slice-cast";

test("byte-slice-cast: u16 slice <-> byte slice roundtrip", () => {
    const nums: [3]u16 = [0x0102, 0x0304, 0x0506];
    const bytes = asByteSliceU16(nums[0..3]);
    expect(bytes.len == 6).toBe(true);

    const back = asSliceOfU16(bytes);
    expect(back.isOk()).toBe(true);
    expect(back.slice.len == 3).toBe(true);
    expect(back.slice[0] == 0x0102).toBe(true);
    expect(back.slice[1] == 0x0304).toBe(true);
    expect(back.slice[2] == 0x0506).toBe(true);
});

test("byte-slice-cast: mutable u32 -> bytes -> mutable u16 mutation", () => {
    let words: [1]u32 = [0];
    let raw = asMutByteSliceU32(words[0..1]);
    expect(raw.len == 4).toBe(true);
    raw[0] = 0x12;
    raw[1] = 0x34;
    raw[2] = 0x56;
    raw[3] = 0x78;

    let half_res = asMutSliceOfU16(raw);
    expect(half_res.isOk()).toBe(true);
    expect(half_res.slice.len == 2).toBe(true);
    half_res.slice[0] = 0xFFFF;
    expect(words[0] != 0).toBe(true);
});

test("byte-slice-cast: length mismatch and empty slice handling", () => {
    const u16s: [3]u16 = [1, 2, 3];
    const bytes = asByteSliceU16(u16s[0..3]);
    const err_res = asSliceOfU32(bytes[0..5]);
    expect(err_res.isErr()).toBe(true);
    expect(err_res.err.kind == CastErrorKind.LengthMismatch || err_res.err.kind == CastErrorKind.AlignmentMismatch).toBe(true);

    const empty_res = asSliceOfU32(bytes[0..0]);
    expect(empty_res.isOk()).toBe(true);
    expect(empty_res.slice.len == 0).toBe(true);

    const fvals: [2]f32 = [1.5, -2.25];
    const fbytes = asByteSliceF32(fvals[0..2]);
    const fback = asSliceOfF32(fbytes);
    expect(fback.isOk()).toBe(true);
    expect(fback.slice.len == 2).toBe(true);
    expect(fback.slice[0] == 1.5).toBe(true);
    expect(fback.slice[1] == -2.25).toBe(true);

    expect(unitToByteSlice(5).len == 0).toBe(true);
});
