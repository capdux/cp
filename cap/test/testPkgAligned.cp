// Tests for aligned (crates.io/aligned@0.4.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    A1,
    A2,
    A4,
    A8,
    A16,
    A32,
    A64,
    Aligned,
    AlignedSlice,
    AlignedSliceMut,
    AlignedError,
    aligned,
    isAlignmentMarker,
    alignmentOf,
    effectiveAlignment,
    isAddrAligned,
} from "aligned";

test("aligned: static alignment guarantees for A1..A64", () => {
    expect(isAlignmentMarker(A1)).toBe(true);
    expect(isAlignmentMarker(A64)).toBe(true);
    expect(isAlignmentMarker(u32)).toBe(false);
    expect(alignmentOf(A1) == 1).toBe(true);
    expect(alignmentOf(A2) == 2).toBe(true);
    expect(alignmentOf(A4) == 4).toBe(true);
    expect(alignmentOf(A8) == 8).toBe(true);
    expect(alignmentOf(A16) == 16).toBe(true);
    expect(alignmentOf(A32) == 32).toBe(true);
    expect(alignmentOf(A64) == 64).toBe(true);

    const v3: [3]u8 = [0, 1, 2];
    const a1 = aligned(A1, [3]u8, v3);
    const a2 = aligned(A2, [3]u8, v3);
    const a4 = aligned(A4, [3]u8, v3);
    const a8 = aligned(A8, [3]u8, v3);
    const a16 = aligned(A16, [3]u8, v3);
    const a32 = aligned(A32, [3]u8, v3);
    const a64 = aligned(A64, [3]u8, v3);

    expect(@alignOf(@TypeOf(a1)) == 1).toBe(true);
    expect(@alignOf(@TypeOf(a2)) == 2).toBe(true);
    expect(@alignOf(@TypeOf(a4)) == 4).toBe(true);
    expect(@alignOf(@TypeOf(a8)) == 8).toBe(true);
    expect(@alignOf(@TypeOf(a16)) == 16).toBe(true);
    expect(@alignOf(@TypeOf(a32)) == 32).toBe(true);
    expect(@alignOf(@TypeOf(a64)) == 64).toBe(true);

    expect(unsafe { isAddrAligned(A1, @intFromPtr(a1.deref())) }).toBe(true);
    expect(unsafe { isAddrAligned(A2, @intFromPtr(a2.deref())) }).toBe(true);
    expect(unsafe { isAddrAligned(A4, @intFromPtr(a4.deref())) }).toBe(true);
    expect(unsafe { isAddrAligned(A8, @intFromPtr(a8.deref())) }).toBe(true);
    expect(unsafe { isAddrAligned(A16, @intFromPtr(a16.deref())) }).toBe(true);
    expect(unsafe { isAddrAligned(A32, @intFromPtr(a32.deref())) }).toBe(true);
    expect(unsafe { isAddrAligned(A64, @intFromPtr(a64.deref())) }).toBe(true);

    // Effective alignment never under-aligns T
    expect(effectiveAlignment(A2, u64) >= @alignOf(u64)).toBe(true);
});

test("aligned: range slicing preserves alignment and rejects unaligned starts", () => {
    const v8: [8]u8 = [0, 1, 2, 3, 4, 5, 6, 7];
    let buf = Aligned(A4, [8]u8).init(v8);
    const s = buf.asAlignedSlice();
    expect(s.len() == 8).toBe(true);

    const full = s.rangeFull();
    expect(full.len() == 8).toBe(true);

    const exp012: [3]u8 = [0, 1, 2];
    const exp4567: [4]u8 = [4, 5, 6, 7];
    const exp45: [2]u8 = [4, 5];
    const exp456: [3]u8 = [4, 5, 6];

    const to3 = try s.rangeTo(3);
    expect(std.mem.eql(u8, to3.asSlice(), &exp012)).toBe(true);

    const to_inc2 = try s.rangeToInclusive(2);
    expect(std.mem.eql(u8, to_inc2.asSlice(), &exp012)).toBe(true);

    const from4 = try s.rangeFrom(4);
    expect(std.mem.eql(u8, from4.asSlice(), &exp4567)).toBe(true);
    expect(unsafe { isAddrAligned(A4, @intFromPtr(from4.asPtr())) }).toBe(true);

    const rng = try s.range(4, 6);
    expect(std.mem.eql(u8, rng.asSlice(), &exp45)).toBe(true);

    const rng_inc = try s.rangeInclusive(4, 6);
    expect(std.mem.eql(u8, rng_inc.asSlice(), &exp456)).toBe(true);

    // Unaligned start index must fail with UnalignedStartIndex
    const bad_from = s.rangeFrom(2);
    expect(bad_from == AlignedError.UnalignedStartIndex).toBe(true);
    const bad_range = s.range(1, 3);
    expect(bad_range == AlignedError.UnalignedStartIndex).toBe(true);
    // Out of bounds must fail with OutOfBounds
    const bad_oob = s.rangeFrom(12);
    expect(bad_oob == AlignedError.OutOfBounds).toBe(true);
});

test("aligned: mutable aligned slice, derefMut, zeroed, eql, hash", () => {
    let m = Aligned(A8, [8]u8).zeroed();
    let ms = m.asAlignedSliceMut();
    let tail = try ms.rangeFrom(0);
    let raw = tail.asMutSlice();
    raw[0] = 42;
    raw[7] = 99;

    expect(m.asSlice()[0] == 42).toBe(true);
    expect(m.asSlice()[7] == 99).toBe(true);

    const copy_m = m.clone();
    expect(m.eql(copy_m)).toBe(true);
    expect(m.cmp(copy_m) == .eq).toBe(true);

    let hasher = std.hash.Wyhash.init(0);
    m.hash(&hasher);
    const h1 = hasher.final();
    let hasher2 = std.hash.Wyhash.init(0);
    copy_m.hash(&hasher2);
    expect(h1 == hasher2.final()).toBe(true);
});
