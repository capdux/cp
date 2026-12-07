// Tests for fake-simd (crates.io/fake-simd@0.1.2)
import { test, expect } from "cap:test";
import { U32x4, u32x4, U64x2, u64x2 } from "fake-simd";

test("fake-simd: u32x4 arithmetic and bitwise ops", () => {
    const a = u32x4.init(1, 2, 0xFFFF_FFFF, 16);
    const b = U32x4.init(10, 5, 1, 8);

    const sum = a.add(b);
    expect(sum.eql(u32x4.init(11, 7, 0, 24))).toBe(true);

    const diff = b.sub(a);
    expect(diff.eql(u32x4.init(9, 3, 2, 0xFFFF_FFF8))).toBe(true);

    const anded = a.bitand(b);
    expect(anded.eql(u32x4.init(0, 0, 1, 0))).toBe(true);

    const ored = a.bitor(b);
    expect(ored.eql(u32x4.init(11, 7, 0xFFFF_FFFF, 24))).toBe(true);

    const xored = a.bitxor(b);
    expect(xored.eql(u32x4.init(11, 7, 0xFFFF_FFFE, 24))).toBe(true);
});

test("fake-simd: u32x4 shifts and u64x2 add", () => {
    const v = u32x4.init(1, 2, 4, 8);
    expect(v.shl(2).eql(u32x4.init(4, 8, 16, 32))).toBe(true);
    expect(v.shlVec(u32x4.init(1, 2, 3, 4)).eql(u32x4.init(2, 8, 32, 128))).toBe(true);

    const w = u32x4.init(64, 32, 16, 8);
    expect(w.shr(2).eql(u32x4.init(16, 8, 4, 2))).toBe(true);
    expect(w.shrVec(u32x4.init(1, 2, 3, 2)).eql(u32x4.init(32, 8, 2, 2))).toBe(true);

    const x = u64x2.init(0xFFFF_FFFF_FFFF_FFFF, 100);
    const y = U64x2.init(1, 200);
    expect(x.add(y).eql(u64x2.init(0, 300))).toBe(true);
});
