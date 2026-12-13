// cap/test/testPkgCompilerBuiltins.cp — Comprehensive test suite for packages/compiler-builtins (crates.io/compiler_builtins@0.1.160)

const std = @import("std");
import {
    COMPILER_BUILTINS_VERSION,
    cbMemcpy,
    cbMemmove,
    cbMemset,
    cbMemcmp,
    cbStrlen,
    cbMemchr,
    ashlti3,
    lshrti3,
    multi3,
    muloti4,
    udivmoddi4,
    divmoddi4,
    udivmodti4,
    divmodti4,
    clzti2,
    ctzti2,
    popcountti2,
    bswapdi2,
    addsf3,
    muldf3,
    eqdf2,
    ltdf2,
    powisf2,
    powidf2,
    sin,
    cos,
    exp,
    log,
    sqrt,
    erf,
    tgamma,
    j0,
    j1,
    modf,
    frexp,
    sincos,
    SoftF16,
    SoftF128,
    nextafterF64,
    ulpDistanceF64,
    U256,
    wideningMulU128,
    muldc3,
    divdc3,
    aarch64Cas8,
    aarch64Ldadd8,
    ProbeStackState,
    lookupLibmSpecF64,
    lookupLibmSpecF32,
    lookupX86_64Intrinsic,
    lookupAArch64Intrinsic,
    lookupArmAeabiIntrinsic,
    lookupRiscvWasmIntrinsic,
    verifyAllF32Kernels,
    verifyAllF64Kernels,
    gcdU64,
    gcdU128,
    verifyDivIdentityU128,
    verifySampleDivVectors,
    verifySampleFloatVectors,
} from "../../packages/compiler-builtins/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main() {
    assertTrue(std.mem.eql(u8, COMPILER_BUILTINS_VERSION, "0.1.160"), "version");

    // 1. Memory intrinsics
    let buf = std.mem.zeroes([32]u8);
    * = cbMemcpy(buf[0..32], "hello world", 11);
    assertTrue(cbMemcmp(buf[0..11], "hello world", 11) == 0, "memcpy/memcmp");
    * = cbMemmove(buf[0..32], 2, 0, 5);
    assertTrue(cbMemcmp(buf[2..7], "hello", 5) == 0, "memmove overlap");
    * = cbMemset(buf[0..8], 'A', 4);
    assertTrue(buf[0] == 'A' && buf[3] == 'A', "memset");
    assertTrue(cbStrlen("abc\x00def") == 3, "strlen");
    assertTrue(cbMemchr("abcdef", 'd') != null, "memchr");

    // 2. Integer 64-bit & 128-bit intrinsics
    assertTrue(ashlti3(1, 70) == (@as(u128, 1) << 70), "ashlti3");
    assertTrue(lshrti3(@as(u128, 1) << 70, 70) == 1, "lshrti3");
    assertTrue(multi3(1000000000000, 1000000000000) == 1000000000000000000000000, "multi3");
    assertTrue(!muloti4(12345, 67890).overflow, "muloti4 no overflow");

    let dr64 = udivmoddi4(1000000007, 97);
    assertTrue(dr64.quot * 97 + dr64.rem == 1000000007 && dr64.rem < 97, "udivmoddi4");
    let sdr64 = divmoddi4(-100, 7);
    assertTrue(sdr64.quot == -14 && sdr64.rem == -2, "divmoddi4");

    let big_n: u128 = (@as(u128, 1) << 80) + 123456789;
    let dr128 = udivmodti4(big_n, 999983);
    assertTrue(dr128.quot * 999983 + dr128.rem == big_n && dr128.rem < 999983, "udivmodti4");
    assertTrue(verifyDivIdentityU128(big_n, 65537), "verifyDivIdentityU128");
    let sdr128 = divmodti4(-1000, 30);
    assertTrue(sdr128.quot == -33 && sdr128.rem == -10, "divmodti4");
    assertTrue(clzti2(1) == 127 && ctzti2(8) == 3 && popcountti2(0xFF) == 8, "bit ops");
    assertTrue(bswapdi2(0x0102030405060708) == 0x0807060504030201, "bswapdi2");
    assertTrue(gcdU64(48, 18) == 6 && gcdU128(1071, 462) == 21, "gcd");
    assertTrue(verifySampleDivVectors(), "verifySampleDivVectors");

    // 3. Soft-float & IEEE-754 f16/f32/f64/f128
    assertTrue(@abs(addsf3(1.5, 2.25) - 3.75) < 1.0e-6, "addsf3");
    assertTrue(@abs(muldf3(3.0, 4.5) - 13.5) < 1.0e-12, "muldf3");
    assertTrue(eqdf2(2.0, 2.0) == 0 && ltdf2(1.0, 2.0) == -1, "cmp df2");
    assertTrue(@abs(powisf2(2.0, 10) - 1024.0) < 1.0e-5, "powisf2");
    assertTrue(@abs(powidf2(2.0, -3) - 0.125) < 1.0e-12, "powidf2");

    let h16 = SoftF16.fromF32(1.5);
    assertTrue(@abs(h16.toF32() - 1.5) < 1.0e-3, "SoftF16 roundtrip");
    let q128 = SoftF128.fromF64(3.141592653589793);
    assertTrue(@abs(q128.toF64() - 3.141592653589793) < 1.0e-12, "SoftF128 roundtrip");
    let nxt = nextafterF64(1.0, 2.0);
    assertTrue(ulpDistanceF64(1.0, nxt) == 1, "nextafterF64 1 ULP");
    assertTrue(verifySampleFloatVectors(), "verifySampleFloatVectors");

    // 4. U256 & Complex & Atomics & Probestack
    let w = wideningMulU128(1000000, 2000000);
    assertTrue(w.hi == 0 && w.lo == 2000000000000, "wideningMulU128");
    let usum = U256.fromU128(10).add(U256.fromU128(25));
    assertTrue(usum.lo == 35 && usum.hi == 0, "U256 add");
    let cprod = muldc3(1.0, 2.0, 3.0, 4.0);
    assertTrue(@abs(cprod.re - (-5.0)) < 1.0e-12 && @abs(cprod.im - 10.0) < 1.0e-12, "muldc3");
    let cquot = divdc3(-5.0, 10.0, 3.0, 4.0);
    assertTrue(@abs(cquot.re - 1.0) < 1.0e-12 && @abs(cquot.im - 2.0) < 1.0e-12, "divdc3");

    let atomic_val: u64 = 10;
    let old = aarch64Cas8(&atomic_val, 10, 42);
    assertTrue(old == 10 && atomic_val == 42, "aarch64Cas8");
    let old2 = aarch64Ldadd8(&atomic_val, 8);
    assertTrue(old2 == 42 && atomic_val == 50, "aarch64Ldadd8");
    let ps = ProbeStackState.init(4096);
    assertTrue(ps.probe(10000) == 3, "probestack 3 pages");

    // 5. libm Kernels & Registries
    assertTrue(verifyAllF32Kernels(), "verifyAllF32Kernels");
    assertTrue(verifyAllF64Kernels(), "verifyAllF64Kernels");
    let sc = sincos(0.0);
    assertTrue(@abs(sc.sin_val) < 1.0e-12 && @abs(sc.cos_val - 1.0) < 1.0e-12, "sincos(0)");
    let mf = modf(3.75);
    assertTrue(@abs(mf.int_part - 3.0) < 1.0e-12 && @abs(mf.frac - 0.75) < 1.0e-12, "modf");
    let fx = frexp(8.0);
    assertTrue(@abs(fx.significand - 0.5) < 1.0e-12 && fx.exponent == 4, "frexp");
    assertTrue(@abs(tgamma(5.0) - 24.0) < 1.0e-5, "tgamma(5)==24");
    assertTrue(@abs(erf(0.0)) < 1.0e-6 && @abs(j0(0.0) - 1.0) < 1.0e-6 && @abs(j1(0.0)) < 1.0e-6, "erf/j0/j1");

    assertTrue(lookupLibmSpecF64("sin") != null, "spec f64 sin");
    assertTrue(lookupLibmSpecF32("cosf") != null, "spec f32 cosf");
    assertTrue(lookupX86_64Intrinsic("__udivti3") != null, "x86_64 __udivti3");
    assertTrue(lookupAArch64Intrinsic("__aarch64_cas8_acq_rel") != null, "aarch64 cas8");
    assertTrue(lookupArmAeabiIntrinsic("__aeabi_uldivmod") != null, "arm aeabi uldivmod");
    assertTrue(lookupRiscvWasmIntrinsic("__mulsi3") != null, "riscv __mulsi3");

    std.debug.print("PASS testPkgCompilerBuiltins (all assertions succeeded)\n", .{});
}
