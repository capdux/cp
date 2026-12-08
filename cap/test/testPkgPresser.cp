// cap/test/testPkgPresser.cp — Comprehensive unit tests for presser package
import { test, expect } from "cap:test";
import {
    Layout,
    CopyError,
    CopyRecord,
    Slab,
    RawAllocation,
    SlabCursor,
    isPowerOfTwo,
    checkedNextPowerOfTwo,
    alignOffsetUpTo,
    computeOffsets,
    copyToOffset,
    copyToOffsetWithAlign,
    copyFromSliceToOffset,
    copyFromSliceToOffsetWithAlign,
    copyBytesToOffset,
    copyFromIterToOffsetWithAlign,
    copyFromIterToOffsetWithAlignPacked,
    copyIntoMaybeUninitSlice,
    cloneIntoMaybeUninitSlice,
    maybeUninitSliceFromVec,
    readBackValue,
    readBackSlice,
} from "presser";

const std = @import("std");

struct GpuVertex {
    x: f32,
    y: f32,
    color: u32,
}

fn doubleU32(v: u32): u32 {
    return v * 2;
}

test("presser: Layout and alignment utilities", () => {
    expect(isPowerOfTwo(1)).toBe(true);
    expect(isPowerOfTwo(16)).toBe(true);
    expect(isPowerOfTwo(0)).toBe(false);
    expect(isPowerOfTwo(6)).toBe(false);

    expect(checkedNextPowerOfTwo(0) == 1).toBe(true);
    expect(checkedNextPowerOfTwo(1) == 1).toBe(true);
    expect(checkedNextPowerOfTwo(5) == 8).toBe(true);
    expect(checkedNextPowerOfTwo(16) == 16).toBe(true);

    const lay = Layout.fromSizeAlign(5, 4) orelse unreachable;
    expect(lay.size == 5).toBe(true);
    expect(lay.alignment == 4).toBe(true);
    expect(lay.paddingNeededFor(4) == 3).toBe(true);
    const padded = lay.padToAlign();
    expect(padded.size == 8).toBe(true);
    expect(padded.alignment == 4).toBe(true);

    const aligned = lay.alignmentTo(16) orelse unreachable;
    expect(aligned.alignment == 16).toBe(true);
    expect(Layout.fromSizeAlign(10, 3) == null).toBe(true);

    const ext = lay.extend(Layout.fromSizeAlign(8, 8) orelse unreachable) orelse unreachable;
    expect(ext.offset == 8).toBe(true);
    expect(ext.layout.size == 16).toBe(true);
    expect(ext.layout.alignment == 8).toBe(true);

    const rep = lay.repeat(3) orelse unreachable;
    expect(rep.stride == 8).toBe(true);
    expect(rep.layout.size == 24).toBe(true);

    expect(alignOffsetUpTo(100, 1, 16) == 12).toBe(true);
    expect(alignOffsetUpTo(128, 0, 16) == 0).toBe(true);
});

test("presser: RawAllocation -> BorrowedRawAllocation -> Slab & copyToOffset", () => {
    const rawBuf = std.heap.page_allocator.alloc(u8, 256) catch unreachable;
    defer std.heap.page_allocator.free(rawBuf);
    @memset(rawBuf, 0);
    let rawAlloc = RawAllocation.fromSlice(rawBuf);
    let borrowed = rawAlloc.borrowAsSlab();
    let slab = borrowed.asSlab();

    expect(slab.size() == 256).toBe(true);
    expect(slab.isEmpty()).toBe(false);

    const val: u32 = 0xDEADBEEF;
    const out1 = copyToOffset(u32, &val, &slab, 1);
    expect(out1.isOk()).toBe(true);
    // base is 16-byte aligned, so offset 1 aligns up to 4 for u32
    expect(out1.record.copyStartOffset == 4).toBe(true);
    expect(out1.record.copyEndOffset == 8).toBe(true);
    expect(out1.record.copyEndOffsetPadded == 8).toBe(true);

    const read1 = readBackValue(u32, slab, out1.record.copyStartOffset) orelse 0;
    expect(read1 == 0xDEADBEEF).toBe(true);

    // With minAlignment = 16
    const vtx = GpuVertex { x: 1.5, y: -2.25, color: 0xFF00AA55 };
    const out2 = copyToOffsetWithAlign(GpuVertex, &vtx, &slab, 8, 16);
    expect(out2.isOk()).toBe(true);
    expect(out2.record.copyStartOffset == 16).toBe(true);
    expect(out2.record.copyEndOffset == 28).toBe(true);
    expect(out2.record.copyEndOffsetPadded == 32).toBe(true);
    expect(out2.record.copiedBytes() == 12).toBe(true);
    expect(out2.record.trailingPadding() == 4).toBe(true);

    const readVtx = readBackValue(GpuVertex, slab, 16) orelse unreachable;
    expect(readVtx.x == 1.5).toBe(true);
    expect(readVtx.y == -2.25).toBe(true);
    expect(readVtx.color == 0xFF00AA55).toBe(true);
});

test("presser: copyFromSliceToOffset, iterators (aligned vs packed), and error cases", () => {
    const buf = std.heap.page_allocator.alloc(u8, 128) catch unreachable;
    defer std.heap.page_allocator.free(buf);
    @memset(buf, 0);
    let slab = Slab.fromSlice(buf);

    const nums: [4]u32 = [10, 20, 30, 40];
    const sliceOut = copyFromSliceToOffsetWithAlign(u32, nums[0..], &slab, 1, 8);
    expect(sliceOut.isOk()).toBe(true);
    expect(sliceOut.record.copyStartOffset == 8).toBe(true);
    expect(sliceOut.record.copyEndOffset == 24).toBe(true);

    let readNums: [4]u32 = std.mem.zeroes([4]u32);
    expect(readBackSlice(u32, slab, 8, readNums[0..])).toBe(true);
    expect(readNums[0] == 10 and readNums[3] == 40).toBe(true);

    // Iter with per-item minAlignment = 16
    let iterOut = copyFromIterToOffsetWithAlign(u32, nums[0..3], &slab, 32, 16, std.heap.page_allocator);
    defer iterOut.deinit();
    expect(iterOut.isOk()).toBe(true);
    expect(iterOut.records.len == 3).toBe(true);
    expect(iterOut.records[0].copyStartOffset == 32).toBe(true);
    expect(iterOut.records[1].copyStartOffset == 48).toBe(true);
    expect(iterOut.records[2].copyStartOffset == 64).toBe(true);

    // Packed iter: first aligned to 16, subsequent packed at alignOf(u32)=4
    const packedOut = copyFromIterToOffsetWithAlignPacked(u32, nums[0..3], &slab, 81, 16);
    expect(packedOut.isOk()).toBe(true);
    const pr = packedOut.record orelse unreachable;
    expect(pr.copyStartOffset == 96).toBe(true);
    expect(pr.copyEndOffset == 108).toBe(true);

    // Empty packed iter -> ok(null)
    const emptyPacked = copyFromIterToOffsetWithAlignPacked(u32, nums[0..0], &slab, 0, 16);
    expect(emptyPacked.isOk()).toBe(true);
    expect(emptyPacked.record == null).toBe(true);

    // OutOfMemory & OffsetOutOfBounds
    const oom = copyFromSliceToOffset(u32, nums[0..], &slab, 120);
    expect(oom.isErr()).toBe(true);
    expect(oom.err.? == .OutOfMemory).toBe(true);
    expect(oom.err.?.message().len > 0).toBe(true);

    const oob = copyToOffset(u32, &nums[0], &slab, 200);
    expect(oob.isErr()).toBe(true);
    expect(oob.err.? == .OffsetOutOfBounds).toBe(true);
});

test("presser: maybeUninit helpers & SlabCursor", () => {
    const src: [3]u32 = [1, 2, 3];
    let dst: [3]u32 = undefined;
    const copied = copyIntoMaybeUninitSlice(u32, src[0..], dst[0..]) orelse unreachable;
    expect(copied[0] == 1 and copied[2] == 3).toBe(true);

    let clonedDst: [3]u32 = undefined;
    const cloned = cloneIntoMaybeUninitSlice(u32, src[0..], clonedDst[0..], doubleU32) orelse unreachable;
    expect(cloned[0] == 2 and cloned[1] == 4 and cloned[2] == 6).toBe(true);

    const buf = std.heap.page_allocator.alloc(u8, 64) catch unreachable;
    defer std.heap.page_allocator.free(buf);
    @memset(buf, 0);
    let slab = Slab.fromSlice(buf);
    let cur = SlabCursor.init(slab);
    const tag: u8 = 0xAB;
    const r1 = cur.pushValue(u8, &tag);
    expect(r1.isOk()).toBe(true);
    const val: u64 = 0x1122334455667788;
    const r2 = cur.pushValueWithAlign(u64, &val, 8);
    expect(r2.isOk()).toBe(true);
    expect(r2.record.copyStartOffset == 8).toBe(true);
    expect(cur.offset() == 16).toBe(true);
    expect(cur.remaining() == 48).toBe(true);
    expect((readBackValue(u64, slab, 8) orelse 0) == 0x1122334455667788).toBe(true);

    const bRes = copyBytesToOffset("hello", &slab, 16);
    expect(bRes.isOk()).toBe(true);
    const bytes = slab.assumeRecordInitializedAsBytes(bRes.record) orelse unreachable;
    expect(std.mem.eql(u8, bytes, "hello")).toBe(true);
});
