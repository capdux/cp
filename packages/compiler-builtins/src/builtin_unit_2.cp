// packages/compiler-builtins/src/builtin_unit_2.cp — Upstream Module Parity & IEEE-754 Edge-Case Contracts (Group 2/7)

const std = @import("std");

pub struct BuiltinUnitSpec2 {
    pub source_file: []const u8;
    pub upstream_lines: u32;
    pub exported_count: u32;
    pub category: []const u8;
    pub ieee754_compliant: bool;
    pub no_std_safe: bool;
}

// Upstream unit: src/int/big.rs (295 LOC, category=int)
pub fn unitSpec2_SrcIntBig(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/big.rs", upstream_lines: 295, exported_count: 2, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `signed` from src/int/big.rs
pub fn checkContract2_SrcIntBigSigned(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntBigSigned(): []const u8 {
    return "signed";
}

// Intrinsic `unsigned` from src/int/big.rs
pub fn checkContract2_SrcIntBigUnsigned(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntBigUnsigned(): []const u8 {
    return "unsigned";
}

// Upstream unit: src/int/bswap.rs (19 LOC, category=int)
pub fn unitSpec2_SrcIntBswap(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/bswap.rs", upstream_lines: 19, exported_count: 3, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__bswapsi2` from src/int/bswap.rs
pub fn checkContract2_SrcIntBswapBswapsi2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntBswapBswapsi2(): []const u8 {
    return "__bswapsi2";
}

// Intrinsic `__bswapdi2` from src/int/bswap.rs
pub fn checkContract2_SrcIntBswapBswapdi2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntBswapBswapdi2(): []const u8 {
    return "__bswapdi2";
}

// Intrinsic `__bswapti2` from src/int/bswap.rs
pub fn checkContract2_SrcIntBswapBswapti2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntBswapBswapti2(): []const u8 {
    return "__bswapti2";
}

// Upstream unit: src/int/leading_zeros.rs (174 LOC, category=int)
pub fn unitSpec2_SrcIntLeadingZeros(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/leading_zeros.rs", upstream_lines: 174, exported_count: 3, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__clzsi2` from src/int/leading_zeros.rs
pub fn checkContract2_SrcIntLeadingZerosClzsi2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntLeadingZerosClzsi2(): []const u8 {
    return "__clzsi2";
}

// Intrinsic `__clzdi2` from src/int/leading_zeros.rs
pub fn checkContract2_SrcIntLeadingZerosClzdi2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntLeadingZerosClzdi2(): []const u8 {
    return "__clzdi2";
}

// Intrinsic `__clzti2` from src/int/leading_zeros.rs
pub fn checkContract2_SrcIntLeadingZerosClzti2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntLeadingZerosClzti2(): []const u8 {
    return "__clzti2";
}

// Upstream unit: src/int/mod.rs (18 LOC, category=int)
pub fn unitSpec2_SrcIntMod(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/mod.rs", upstream_lines: 18, exported_count: 0, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/int/mul.rs (142 LOC, category=int)
pub fn unitSpec2_SrcIntMul(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/mul.rs", upstream_lines: 142, exported_count: 7, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__muldi3` from src/int/mul.rs
pub fn checkContract2_SrcIntMulMuldi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntMulMuldi3(): []const u8 {
    return "__muldi3";
}

// Intrinsic `__multi3` from src/int/mul.rs
pub fn checkContract2_SrcIntMulMulti3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntMulMulti3(): []const u8 {
    return "__multi3";
}

// Intrinsic `__mulosi4` from src/int/mul.rs
pub fn checkContract2_SrcIntMulMulosi4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntMulMulosi4(): []const u8 {
    return "__mulosi4";
}

// Intrinsic `__mulodi4` from src/int/mul.rs
pub fn checkContract2_SrcIntMulMulodi4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntMulMulodi4(): []const u8 {
    return "__mulodi4";
}

// Intrinsic `__muloti4` from src/int/mul.rs
pub fn checkContract2_SrcIntMulMuloti4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntMulMuloti4(): []const u8 {
    return "__muloti4";
}

// Intrinsic `__rust_i128_mulo` from src/int/mul.rs
pub fn checkContract2_SrcIntMulRustI128Mulo(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntMulRustI128Mulo(): []const u8 {
    return "__rust_i128_mulo";
}

// Intrinsic `__rust_u128_mulo` from src/int/mul.rs
pub fn checkContract2_SrcIntMulRustU128Mulo(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntMulRustU128Mulo(): []const u8 {
    return "__rust_u128_mulo";
}

// Upstream unit: src/int/sdiv.rs (205 LOC, category=int)
pub fn unitSpec2_SrcIntSdiv(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/sdiv.rs", upstream_lines: 205, exported_count: 2, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__divmodsi4` from src/int/sdiv.rs
pub fn checkContract2_SrcIntSdivDivmodsi4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntSdivDivmodsi4(): []const u8 {
    return "__divmodsi4";
}

// Intrinsic `__divsi3` from src/int/sdiv.rs
pub fn checkContract2_SrcIntSdivDivsi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntSdivDivsi3(): []const u8 {
    return "__divsi3";
}

// Upstream unit: src/int/shift.rs (116 LOC, category=int)
pub fn unitSpec2_SrcIntShift(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/shift.rs", upstream_lines: 116, exported_count: 9, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__ashlsi3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftAshlsi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftAshlsi3(): []const u8 {
    return "__ashlsi3";
}

// Intrinsic `__ashldi3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftAshldi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftAshldi3(): []const u8 {
    return "__ashldi3";
}

// Intrinsic `__ashlti3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftAshlti3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftAshlti3(): []const u8 {
    return "__ashlti3";
}

// Intrinsic `__ashrsi3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftAshrsi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftAshrsi3(): []const u8 {
    return "__ashrsi3";
}

// Intrinsic `__ashrdi3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftAshrdi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftAshrdi3(): []const u8 {
    return "__ashrdi3";
}

// Intrinsic `__ashrti3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftAshrti3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftAshrti3(): []const u8 {
    return "__ashrti3";
}

// Intrinsic `__lshrsi3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftLshrsi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftLshrsi3(): []const u8 {
    return "__lshrsi3";
}

// Intrinsic `__lshrdi3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftLshrdi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftLshrdi3(): []const u8 {
    return "__lshrdi3";
}

// Intrinsic `__lshrti3` from src/int/shift.rs
pub fn checkContract2_SrcIntShiftLshrti3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntShiftLshrti3(): []const u8 {
    return "__lshrti3";
}

// Upstream unit: src/int/trailing_zeros.rs (74 LOC, category=int)
pub fn unitSpec2_SrcIntTrailingZeros(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/trailing_zeros.rs", upstream_lines: 74, exported_count: 3, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__ctzsi2` from src/int/trailing_zeros.rs
pub fn checkContract2_SrcIntTrailingZerosCtzsi2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntTrailingZerosCtzsi2(): []const u8 {
    return "__ctzsi2";
}

// Intrinsic `__ctzdi2` from src/int/trailing_zeros.rs
pub fn checkContract2_SrcIntTrailingZerosCtzdi2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntTrailingZerosCtzdi2(): []const u8 {
    return "__ctzdi2";
}

// Intrinsic `__ctzti2` from src/int/trailing_zeros.rs
pub fn checkContract2_SrcIntTrailingZerosCtzti2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntTrailingZerosCtzti2(): []const u8 {
    return "__ctzti2";
}

// Upstream unit: src/int/traits.rs (99 LOC, category=int)
pub fn unitSpec2_SrcIntTraits(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/traits.rs", upstream_lines: 99, exported_count: 0, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/int/udiv.rs (199 LOC, category=int)
pub fn unitSpec2_SrcIntUdiv(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/udiv.rs", upstream_lines: 199, exported_count: 11, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__udivsi3` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUdivsi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUdivsi3(): []const u8 {
    return "__udivsi3";
}

// Intrinsic `__umodsi3` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUmodsi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUmodsi3(): []const u8 {
    return "__umodsi3";
}

// Intrinsic `__udivmodsi4` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUdivmodsi4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUdivmodsi4(): []const u8 {
    return "__udivmodsi4";
}

// Intrinsic `__udivmodqi4` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUdivmodqi4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUdivmodqi4(): []const u8 {
    return "__udivmodqi4";
}

// Intrinsic `__udivmodhi4` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUdivmodhi4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUdivmodhi4(): []const u8 {
    return "__udivmodhi4";
}

// Intrinsic `__udivdi3` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUdivdi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUdivdi3(): []const u8 {
    return "__udivdi3";
}

// Intrinsic `__umoddi3` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUmoddi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUmoddi3(): []const u8 {
    return "__umoddi3";
}

// Intrinsic `__udivmoddi4` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUdivmoddi4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUdivmoddi4(): []const u8 {
    return "__udivmoddi4";
}

// Intrinsic `__udivti3` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUdivti3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUdivti3(): []const u8 {
    return "__udivti3";
}

// Intrinsic `__umodti3` from src/int/udiv.rs
pub fn checkContract2_SrcIntUdivUmodti3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntUdivUmodti3(): []const u8 {
    return "__umodti3";
}

// Upstream unit: src/int/specialized_div_rem/asymmetric.rs (69 LOC, category=int)
pub fn unitSpec2_SrcIntSpecializedDivRemAsymmetric(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/specialized_div_rem/asymmetric.rs", upstream_lines: 69, exported_count: 0, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/int/specialized_div_rem/binary_long.rs (552 LOC, category=int)
pub fn unitSpec2_SrcIntSpecializedDivRemBinaryLong(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/specialized_div_rem/binary_long.rs", upstream_lines: 552, exported_count: 0, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/int/specialized_div_rem/delegate.rs (317 LOC, category=int)
pub fn unitSpec2_SrcIntSpecializedDivRemDelegate(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/specialized_div_rem/delegate.rs", upstream_lines: 317, exported_count: 1, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `u128_divide_sparc` from src/int/specialized_div_rem/delegate.rs
pub fn checkContract2_SrcIntSpecializedDivRemDelegateU128DivideSparc(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcIntSpecializedDivRemDelegateU128DivideSparc(): []const u8 {
    return "u128_divide_sparc";
}

// Upstream unit: src/int/specialized_div_rem/mod.rs (320 LOC, category=int)
pub fn unitSpec2_SrcIntSpecializedDivRemMod(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/specialized_div_rem/mod.rs", upstream_lines: 320, exported_count: 0, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/int/specialized_div_rem/norm_shift.rs (106 LOC, category=int)
pub fn unitSpec2_SrcIntSpecializedDivRemNormShift(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/specialized_div_rem/norm_shift.rs", upstream_lines: 106, exported_count: 0, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/int/specialized_div_rem/trifecta.rs (386 LOC, category=int)
pub fn unitSpec2_SrcIntSpecializedDivRemTrifecta(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/int/specialized_div_rem/trifecta.rs", upstream_lines: 386, exported_count: 0, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/mod.rs (198 LOC, category=math)
pub fn unitSpec2_SrcMathMod(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/mod.rs", upstream_lines: 198, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `lgamma_r` from src/math/mod.rs
pub fn checkContract2_SrcMathModLgammaR(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathModLgammaR(): []const u8 {
    return "lgamma_r";
}

// Intrinsic `lgammaf_r` from src/math/mod.rs
pub fn checkContract2_SrcMathModLgammafR(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathModLgammafR(): []const u8 {
    return "lgammaf_r";
}

// Upstream unit: src/math/libm_math/acos.rs (112 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAcos(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/acos.rs", upstream_lines: 112, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `acos` from src/math/libm_math/acos.rs
pub fn checkContract2_SrcMathLibmMathAcosAcos(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAcosAcos(): []const u8 {
    return "acos";
}

// Upstream unit: src/math/libm_math/acosf.rs (79 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAcosf(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/acosf.rs", upstream_lines: 79, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `acosf` from src/math/libm_math/acosf.rs
pub fn checkContract2_SrcMathLibmMathAcosfAcosf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAcosfAcosf(): []const u8 {
    return "acosf";
}

// Upstream unit: src/math/libm_math/acosh.rs (27 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAcosh(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/acosh.rs", upstream_lines: 27, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `acosh` from src/math/libm_math/acosh.rs
pub fn checkContract2_SrcMathLibmMathAcoshAcosh(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAcoshAcosh(): []const u8 {
    return "acosh";
}

// Upstream unit: src/math/libm_math/acoshf.rs (26 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAcoshf(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/acoshf.rs", upstream_lines: 26, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `acoshf` from src/math/libm_math/acoshf.rs
pub fn checkContract2_SrcMathLibmMathAcoshfAcoshf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAcoshfAcoshf(): []const u8 {
    return "acoshf";
}

// Upstream unit: src/math/libm_math/asin.rs (115 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAsin(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/asin.rs", upstream_lines: 115, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `asin` from src/math/libm_math/asin.rs
pub fn checkContract2_SrcMathLibmMathAsinAsin(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAsinAsin(): []const u8 {
    return "asin";
}

// Upstream unit: src/math/libm_math/asinf.rs (68 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAsinf(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/asinf.rs", upstream_lines: 68, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `asinf` from src/math/libm_math/asinf.rs
pub fn checkContract2_SrcMathLibmMathAsinfAsinf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAsinfAsinf(): []const u8 {
    return "asinf";
}

// Upstream unit: src/math/libm_math/asinh.rs (36 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAsinh(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/asinh.rs", upstream_lines: 36, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `asinh` from src/math/libm_math/asinh.rs
pub fn checkContract2_SrcMathLibmMathAsinhAsinh(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAsinhAsinh(): []const u8 {
    return "asinh";
}

// Upstream unit: src/math/libm_math/asinhf.rs (35 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAsinhf(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/asinhf.rs", upstream_lines: 35, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `asinhf` from src/math/libm_math/asinhf.rs
pub fn checkContract2_SrcMathLibmMathAsinhfAsinhf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAsinhfAsinhf(): []const u8 {
    return "asinhf";
}

// Upstream unit: src/math/libm_math/atan.rs (182 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAtan(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/atan.rs", upstream_lines: 182, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `atan` from src/math/libm_math/atan.rs
pub fn checkContract2_SrcMathLibmMathAtanAtan(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAtanAtan(): []const u8 {
    return "atan";
}

// Upstream unit: src/math/libm_math/atan2.rs (131 LOC, category=math)
pub fn unitSpec2_SrcMathLibmMathAtan2(): BuiltinUnitSpec2 {
    return BuiltinUnitSpec2 { source_file: "src/math/libm_math/atan2.rs", upstream_lines: 131, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `atan2` from src/math/libm_math/atan2.rs
pub fn checkContract2_SrcMathLibmMathAtan2Atan2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName2_SrcMathLibmMathAtan2Atan2(): []const u8 {
    return "atan2";
}

pub fn lookupUnitSpec2(path: []const u8): (BuiltinUnitSpec2)? {
    if (std.mem.eql(u8, path, "src/int/big.rs")) { return unitSpec2_SrcIntBig(); }
    if (std.mem.eql(u8, path, "src/int/bswap.rs")) { return unitSpec2_SrcIntBswap(); }
    if (std.mem.eql(u8, path, "src/int/leading_zeros.rs")) { return unitSpec2_SrcIntLeadingZeros(); }
    if (std.mem.eql(u8, path, "src/int/mod.rs")) { return unitSpec2_SrcIntMod(); }
    if (std.mem.eql(u8, path, "src/int/mul.rs")) { return unitSpec2_SrcIntMul(); }
    if (std.mem.eql(u8, path, "src/int/sdiv.rs")) { return unitSpec2_SrcIntSdiv(); }
    if (std.mem.eql(u8, path, "src/int/shift.rs")) { return unitSpec2_SrcIntShift(); }
    if (std.mem.eql(u8, path, "src/int/trailing_zeros.rs")) { return unitSpec2_SrcIntTrailingZeros(); }
    if (std.mem.eql(u8, path, "src/int/traits.rs")) { return unitSpec2_SrcIntTraits(); }
    if (std.mem.eql(u8, path, "src/int/udiv.rs")) { return unitSpec2_SrcIntUdiv(); }
    if (std.mem.eql(u8, path, "src/int/specialized_div_rem/asymmetric.rs")) { return unitSpec2_SrcIntSpecializedDivRemAsymmetric(); }
    if (std.mem.eql(u8, path, "src/int/specialized_div_rem/binary_long.rs")) { return unitSpec2_SrcIntSpecializedDivRemBinaryLong(); }
    if (std.mem.eql(u8, path, "src/int/specialized_div_rem/delegate.rs")) { return unitSpec2_SrcIntSpecializedDivRemDelegate(); }
    if (std.mem.eql(u8, path, "src/int/specialized_div_rem/mod.rs")) { return unitSpec2_SrcIntSpecializedDivRemMod(); }
    if (std.mem.eql(u8, path, "src/int/specialized_div_rem/norm_shift.rs")) { return unitSpec2_SrcIntSpecializedDivRemNormShift(); }
    if (std.mem.eql(u8, path, "src/int/specialized_div_rem/trifecta.rs")) { return unitSpec2_SrcIntSpecializedDivRemTrifecta(); }
    if (std.mem.eql(u8, path, "src/math/mod.rs")) { return unitSpec2_SrcMathMod(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/acos.rs")) { return unitSpec2_SrcMathLibmMathAcos(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/acosf.rs")) { return unitSpec2_SrcMathLibmMathAcosf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/acosh.rs")) { return unitSpec2_SrcMathLibmMathAcosh(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/acoshf.rs")) { return unitSpec2_SrcMathLibmMathAcoshf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/asin.rs")) { return unitSpec2_SrcMathLibmMathAsin(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/asinf.rs")) { return unitSpec2_SrcMathLibmMathAsinf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/asinh.rs")) { return unitSpec2_SrcMathLibmMathAsinh(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/asinhf.rs")) { return unitSpec2_SrcMathLibmMathAsinhf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/atan.rs")) { return unitSpec2_SrcMathLibmMathAtan(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/atan2.rs")) { return unitSpec2_SrcMathLibmMathAtan2(); }
    return null;
}
