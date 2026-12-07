// Tests for num-modular (crates.io/num-modular@0.7.0)
import { test, expect } from "cap:test";
import {
    udouble,
    addmU8, submU8, mulmU8, invmU8, powmU8,
    addmU64, mulmU64, invmU64, powmU64,
    addmU128, mulmU128, invmU128, powmU128,
    checkedLegendreU64, checkedJacobiU64, kroneckerU64, kroneckerI64,
    absmI64,
    PreModInvU32, PreModInvU64,
    PreMulInv1by1U32, PreMulInv2by1U32, PreMulInv2by1U64, PreMulInv3by2U128,
    MontgomeryU8, MontgomeryU32, MontgomeryU64, MontgomeryU128,
    FixedMontgomery32, FixedMontgomery64,
    FixedMersenne32, FixedMersenne64, FixedMersenne,
    FixedProth32, FixedProth64, FixedProth,
    FixedTrinomialSolinas32, FixedTrinomialSolinas64, FixedTrinomialSolinas,
    ReducedInt,
    MontgomeryIntU8,
} from "num-modular";

test("num-modular: primitive modular ops, inverse, pow, and symbols", () => {
    expect(mulmU8(12, 13, 5) == 1).toBe(true);
    expect(addmU8(200, 100, 17) == 11).toBe(true);
    expect(submU8(3, 10, 17) == 10).toBe(true);
    expect(invmU8(3, 11).? == 4).toBe(true);
    expect(invmU8(6, 9) == null).toBe(true);
    expect(powmU8(3, 4, 17) == 13).toBe(true);

    expect(powmU64(2, 10, 1000) == 24).toBe(true);
    expect(invmU64(7, 1000000007) != null).toBe(true);
    expect(absmI64(-5, 13) == 8).toBe(true);

    // Legendre / Jacobi / Kronecker symbols
    expect(checkedLegendreU64(2, 7).? == 1).toBe(true);
    expect(checkedLegendreU64(3, 7).? == -1).toBe(true);
    expect(checkedJacobiU64(5, 9).? == 1).toBe(true);
    expect(checkedJacobiU64(2, 4) == null).toBe(true);
    expect(kroneckerU64(5, 2) == -1).toBe(true);
    expect(kroneckerI64(-1, -1) == -1).toBe(true);
});

test("num-modular: udouble 256-bit arithmetic and PreModInv / Barrett", () => {
    const a = udouble.wideningMul(0xFFFF_FFFF_FFFF_FFFF, 0xFFFF_FFFF_FFFF_FFFF);
    expect(a.hi == 0 && a.lo > 0).toBe(true);
    expect(a.remWord(97) == ((0xFFFF_FFFF_FFFF_FFFF % 97) * (0xFFFF_FFFF_FFFF_FFFF % 97)) % 97).toBe(true);

    const pre = PreModInvU32.from(17);
    expect(pre.divExact(170).? == 10).toBe(true);
    expect(pre.divExact(171) == null).toBe(true);

    const b1 = PreMulInv1by1U32.new(13);
    const qr = b1.divRem(100, 13);
    expect(qr.q == 7 && qr.r == 9).toBe(true);

    const b2 = PreMulInv2by1U64.new(97);
    const x = b2.transform(10);
    const y = b2.transform(20);
    expect(b2.residue(b2.mul(x, y)) == 200 % 97).toBe(true);
});

test("num-modular: Montgomery, Mersenne, Proth, Solinas, and ReducedInt", () => {
    const mx = MontgomeryIntU8.new(12, 5);
    const my = mx.convert(13);
    expect(mx.mul(my).residue() == 1).toBe(true);

    const fm32 = FixedMontgomery32.new(17);
    expect(fm32.residue(fm32.mul(fm32.transform(3), fm32.transform(5))) == 15).toBe(true);

    const mer32 = FixedMersenne32.new(13, 1); // 8191
    expect(mer32.residue(mer32.mul(mer32.transform(100), mer32.transform(200))) == 20000 % 8191).toBe(true);

    const pro32 = FixedProth32.new(4, 1); // 17
    expect(pro32.residue(pro32.mul(pro32.transform(3), pro32.transform(5))) == 15).toBe(true);

    const sol64 = FixedTrinomialSolinas64.new(6, 2, 1); // 61
    expect(sol64.residue(sol64.mul(sol64.transform(10), sol64.transform(20))) == 200 % 61).toBe(true);
});
