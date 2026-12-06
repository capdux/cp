// cap/test/testPkgBitmaps.cp — Comprehensive tests for bitmaps package
import { test, expect } from "cap:test";
import {
    Bitmap,
    Bitmap1,
    Bitmap8,
    Bitmap64,
    Bitmap128,
    Bitmap256,
    Bitmap1024,
    BitsImpl,
    StoreKind,
} from "bitmaps";

test("bitmaps: basic Bitmap<10> operations and double-ended iterator", () => {
    let bm = Bitmap.new(10);
    expect(bm.isEmpty()).toBe(true);
    expect(bm.set(5, true)).toBe(false);
    expect(bm.set(5, true)).toBe(true);
    expect(bm.get(5)).toBe(true);
    expect(bm.get(6)).toBe(false);
    expect(bm.len() == 1).toBe(true);

    expect(bm.set(3, true)).toBe(false);
    expect(bm.set(8, true)).toBe(false);
    expect(bm.len() == 3).toBe(true);
    expect(bm.firstIndex().? == 3).toBe(true);
    expect(bm.lastIndex().? == 8).toBe(true);
    expect(bm.nextIndex(3).? == 5).toBe(true);
    expect(bm.prevIndex(8).? == 5).toBe(true);

    let it = bm.iter();
    expect(it.next().? == 3).toBe(true);
    expect(it.nextBack().? == 8).toBe(true);
    expect(it.next().? == 5).toBe(true);
    expect(it.next() == null).toBe(true);
    expect(it.nextBack() == null).toBe(true);
});

test("bitmaps: mask, invert, false index queries, and bitwise ops", () => {
    let m = Bitmap.mask(10, 10);
    expect(m.isFull()).toBe(true);
    expect(m.firstFalseIndex() == null).toBe(true);
    expect(m.lastFalseIndex() == null).toBe(true);

    * = m.set(4, false);
    expect(m.isFull()).toBe(false);
    expect(m.firstFalseIndex().? == 4).toBe(true);
    expect(m.lastFalseIndex().? == 4).toBe(true);

    let a = Bitmap.mask(16, 8);
    let b = Bitmap.mask(16, 4);
    const c = a.bitXor(b);
    expect(c.len() == 4).toBe(true);
    expect(c.firstIndex().? == 4).toBe(true);
    expect(c.lastIndex().? == 7).toBe(true);

    const meta = BitsImpl.forSize(10);
    expect(meta.store_kind == StoreKind.U16).toBe(true);
    expect(meta.store_bytes == 2).toBe(true);
});

test("bitmaps: fixed-size Bitmap1..Bitmap1024 and SIMD loads", () => {
    let b1 = Bitmap1.new();
    expect(b1.set(0, true)).toBe(false);
    expect(b1.isFull()).toBe(true);

    let b8 = Bitmap8.mask(3);
    expect(b8.len() == 3).toBe(true);

    let b64 = Bitmap64.new();
    * = b64.set(63, true);
    expect(b64.lastIndex().? == 63).toBe(true);

    let b128 = Bitmap128.new();
    * = b128.set(100, true);
    const v128 = b128.loadM128i();
    expect(Bitmap128.fromM128i(v128).eql(b128)).toBe(true);

    let b256 = Bitmap256.mask(200);
    expect(b256.len() == 200).toBe(true);
    const v256 = b256.loadM256i();
    expect(Bitmap256.fromM256i(v256).eql(b256)).toBe(true);

    let b1024 = Bitmap1024.new();
    * = b1024.set(1023, true);
    expect(b1024.firstIndex().? == 1023).toBe(true);
    expect(b1024.lastIndex().? == 1023).toBe(true);
});
