// cap/test/testPkgCraneliftBitset.cp — Comprehensive tests for cranelift-bitset package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ScalarBitSetU8,
    ScalarBitSetU16,
    ScalarBitSetU32,
    ScalarBitSetU64,
    ScalarBitSetU128,
    ScalarBitSetUsize,
    CompoundBitSet,
    CompoundBitSetU32,
} from "cranelift-bitset";

test("cranelift-bitset: ScalarBitSet basic operations & fromRange", () => {
    expect(ScalarBitSetU8.capacity()).toBe(8);
    expect(ScalarBitSetU16.capacity()).toBe(16);
    expect(ScalarBitSetU32.capacity()).toBe(32);
    expect(ScalarBitSetU64.capacity()).toBe(64);
    expect(ScalarBitSetU128.capacity()).toBe(128);

    let bs = ScalarBitSetU32.new();
    expect(bs.isEmpty()).toBe(true);
    expect(bs.len()).toBe(0);
    expect(bs.insert(4)).toBe(true);
    expect(bs.insert(5)).toBe(true);
    expect(bs.insert(6)).toBe(true);
    expect(bs.insert(6)).toBe(false);
    expect(bs.len()).toBe(3);
    expect(bs.contains(4)).toBe(true);
    expect(bs.contains(5)).toBe(true);
    expect(bs.contains(6)).toBe(true);
    expect(bs.remove(6)).toBe(true);
    expect(bs.remove(6)).toBe(false);
    expect(bs.len()).toBe(2);

    let it = bs.iter();
    expect(it.len()).toBe(2);
    expect(it.next().?).toBe(4);
    expect(it.next().?).toBe(5);
    expect(it.next() == null).toBe(true);

    // fromRange
    const r = ScalarBitSetU64.fromRange(3, 6);
    expect(r.len()).toBe(3);
    expect(r.contains(2)).toBe(false);
    expect(r.contains(3)).toBe(true);
    expect(r.contains(4)).toBe(true);
    expect(r.contains(5)).toBe(true);
    expect(r.contains(6)).toBe(false);

    const full8 = ScalarBitSetU8.fromRange(0, 8);
    expect(full8.len()).toBe(8);
    expect(full8.bits).toBe(0xFF);
    const empty8 = ScalarBitSetU8.fromRange(8, 8);
    expect(empty8.isEmpty()).toBe(true);
});

test("cranelift-bitset: ScalarBitSet min/max/popMin/popMax & DoubleEndedIterator", () => {
    let bs = ScalarBitSetU64.new();
    expect(bs.min() == null).toBe(true);
    expect(bs.max() == null).toBe(true);
    * = bs.insert(0);
    * = bs.insert(24);
    * = bs.insert(13);
    * = bs.insert(63);
    expect(bs.min().?).toBe(0);
    expect(bs.max().?).toBe(63);

    let it = bs.iter();
    expect(it.next().?).toBe(0);
    expect(it.nextBack().?).toBe(63);
    expect(it.next().?).toBe(13);
    expect(it.nextBack().?).toBe(24);
    expect(it.next() == null).toBe(true);

    expect(bs.popMin().?).toBe(0);
    expect(bs.popMax().?).toBe(63);
    expect(bs.popMin().?).toBe(13);
    expect(bs.popMax().?).toBe(24);
    expect(bs.isEmpty()).toBe(true);

    let bs128 = ScalarBitSetU128.new();
    expect(bs128.insert(100)).toBe(true);
    expect(bs128.insert(127)).toBe(true);
    expect(bs128.max().?).toBe(127);
    expect(bs128.remove(100)).toBe(true);
    expect(bs128.len()).toBe(1);
});

test("cranelift-bitset: CompoundBitSet operations, iter, iterScalars, zero capacity", () => {
    const alloc = std.heap.page_allocator;

    // Zero capacity allocates nothing
    let z = try CompoundBitSetU32.tryWithCapacity(alloc, 0);
    defer z.deinit();
    expect(z.capacity()).toBe(0);

    let bs = CompoundBitSet.new(alloc);
    defer bs.deinit();
    expect(bs.isEmpty()).toBe(true);
    expect(bs.capacity()).toBe(0);

    expect(try bs.insert(0)).toBe(true);
    expect(try bs.insert(4096)).toBe(true);
    expect(try bs.insert(123)).toBe(true);
    expect(try bs.insert(456)).toBe(true);
    expect(try bs.insert(789)).toBe(true);
    expect(try bs.insert(456)).toBe(false);

    expect(bs.len()).toBe(5);
    expect(bs.max().?).toBe(4096);
    expect(bs.contains(789)).toBe(true);
    expect(bs.contains(790)).toBe(false);

    let it = bs.iter();
    expect(it.next().?).toBe(0);
    expect(it.next().?).toBe(123);
    expect(it.next().?).toBe(456);
    expect(it.next().?).toBe(789);
    expect(it.next().?).toBe(4096);
    expect(it.next() == null).toBe(true);

    // Pop in descending order
    expect(bs.pop().?).toBe(4096);
    expect(bs.max().?).toBe(789);
    expect(bs.remove(789)).toBe(true);
    expect(bs.max().?).toBe(456);

    // Clone & equality
    let cloned = try bs.clone();
    defer cloned.deinit();
    expect(bs.eql(cloned)).toBe(true);
    bs.clear();
    expect(bs.isEmpty()).toBe(true);
    expect(bs.max() == null).toBe(true);

    // CompoundBitSetU32 iterScalars
    let bs32 = CompoundBitSetU32.new(alloc);
    defer bs32.deinit();
    * = try bs32.insert(0);
    * = try bs32.insert(1);
    * = try bs32.insert(32);
    let sit = bs32.iterScalars();
    expect(sit.next().?.bits).toBe(0x3);
    expect(sit.next().?.bits).toBe(0x1);
    expect(sit.next() == null).toBe(true);
});
