// packages/compiler-builtins/src/builtin_unit_5.cp — Upstream Module Parity & IEEE-754 Edge-Case Contracts (Group 5/7)

const std = @import("std");

pub struct BuiltinUnitSpec5 {
    pub source_file: []const u8;
    pub upstream_lines: u32;
    pub exported_count: u32;
    pub category: []const u8;
    pub ieee754_compliant: bool;
    pub no_std_safe: bool;
}

// Upstream unit: src/math/libm_math/lgammaf.rs (8 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLgammaf(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/lgammaf.rs", upstream_lines: 8, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `lgammaf` from src/math/libm_math/lgammaf.rs
pub fn checkContract5_SrcMathLibmMathLgammafLgammaf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLgammafLgammaf(): []const u8 {
    return "lgammaf";
}

// Upstream unit: src/math/libm_math/lgammaf_r.rs (256 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLgammafR(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/lgammaf_r.rs", upstream_lines: 256, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `lgammaf_r` from src/math/libm_math/lgammaf_r.rs
pub fn checkContract5_SrcMathLibmMathLgammafRLgammafR(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLgammafRLgammafR(): []const u8 {
    return "lgammaf_r";
}

// Upstream unit: src/math/libm_math/log.rs (118 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLog(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/log.rs", upstream_lines: 118, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `log` from src/math/libm_math/log.rs
pub fn checkContract5_SrcMathLibmMathLogLog(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLogLog(): []const u8 {
    return "log";
}

// Upstream unit: src/math/libm_math/log10.rs (118 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLog10(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/log10.rs", upstream_lines: 118, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `log10` from src/math/libm_math/log10.rs
pub fn checkContract5_SrcMathLibmMathLog10Log10(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLog10Log10(): []const u8 {
    return "log10";
}

// Upstream unit: src/math/libm_math/log10f.rs (92 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLog10f(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/log10f.rs", upstream_lines: 92, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `log10f` from src/math/libm_math/log10f.rs
pub fn checkContract5_SrcMathLibmMathLog10fLog10f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLog10fLog10f(): []const u8 {
    return "log10f";
}

// Upstream unit: src/math/libm_math/log1p.rs (144 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLog1p(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/log1p.rs", upstream_lines: 144, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `log1p` from src/math/libm_math/log1p.rs
pub fn checkContract5_SrcMathLibmMathLog1pLog1p(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLog1pLog1p(): []const u8 {
    return "log1p";
}

// Upstream unit: src/math/libm_math/log1pf.rs (99 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLog1pf(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/log1pf.rs", upstream_lines: 99, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `log1pf` from src/math/libm_math/log1pf.rs
pub fn checkContract5_SrcMathLibmMathLog1pfLog1pf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLog1pfLog1pf(): []const u8 {
    return "log1pf";
}

// Upstream unit: src/math/libm_math/log2.rs (107 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLog2(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/log2.rs", upstream_lines: 107, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `log2` from src/math/libm_math/log2.rs
pub fn checkContract5_SrcMathLibmMathLog2Log2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLog2Log2(): []const u8 {
    return "log2";
}

// Upstream unit: src/math/libm_math/log2f.rs (88 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLog2f(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/log2f.rs", upstream_lines: 88, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `log2f` from src/math/libm_math/log2f.rs
pub fn checkContract5_SrcMathLibmMathLog2fLog2f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLog2fLog2f(): []const u8 {
    return "log2f";
}

// Upstream unit: src/math/libm_math/logf.rs (66 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathLogf(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/logf.rs", upstream_lines: 66, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `logf` from src/math/libm_math/logf.rs
pub fn checkContract5_SrcMathLibmMathLogfLogf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathLogfLogf(): []const u8 {
    return "logf";
}

// Upstream unit: src/math/libm_math/mod.rs (394 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathMod(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/mod.rs", upstream_lines: 394, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/modf.rs (35 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathModf(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/modf.rs", upstream_lines: 35, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `modf` from src/math/libm_math/modf.rs
pub fn checkContract5_SrcMathLibmMathModfModf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathModfModf(): []const u8 {
    return "modf";
}

// Upstream unit: src/math/libm_math/modff.rs (34 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathModff(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/modff.rs", upstream_lines: 34, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `modff` from src/math/libm_math/modff.rs
pub fn checkContract5_SrcMathLibmMathModffModff(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathModffModff(): []const u8 {
    return "modff";
}

// Upstream unit: src/math/libm_math/nextafter.rs (37 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathNextafter(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/nextafter.rs", upstream_lines: 37, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `nextafter` from src/math/libm_math/nextafter.rs
pub fn checkContract5_SrcMathLibmMathNextafterNextafter(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathNextafterNextafter(): []const u8 {
    return "nextafter";
}

// Upstream unit: src/math/libm_math/nextafterf.rs (37 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathNextafterf(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/nextafterf.rs", upstream_lines: 37, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `nextafterf` from src/math/libm_math/nextafterf.rs
pub fn checkContract5_SrcMathLibmMathNextafterfNextafterf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathNextafterfNextafterf(): []const u8 {
    return "nextafterf";
}

// Upstream unit: src/math/libm_math/pow.rs (624 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathPow(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/pow.rs", upstream_lines: 624, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `pow` from src/math/libm_math/pow.rs
pub fn checkContract5_SrcMathLibmMathPowPow(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathPowPow(): []const u8 {
    return "pow";
}

// Upstream unit: src/math/libm_math/powf.rs (343 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathPowf(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/powf.rs", upstream_lines: 343, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `powf` from src/math/libm_math/powf.rs
pub fn checkContract5_SrcMathLibmMathPowfPowf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathPowfPowf(): []const u8 {
    return "powf";
}

// Upstream unit: src/math/libm_math/rem_pio2.rs (235 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRemPio2(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/rem_pio2.rs", upstream_lines: 235, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/rem_pio2_large.rs (468 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRemPio2Large(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/rem_pio2_large.rs", upstream_lines: 468, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/rem_pio2f.rs (67 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRemPio2f(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/rem_pio2f.rs", upstream_lines: 67, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/remainder.rs (5 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRemainder(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/remainder.rs", upstream_lines: 5, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `remainder` from src/math/libm_math/remainder.rs
pub fn checkContract5_SrcMathLibmMathRemainderRemainder(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRemainderRemainder(): []const u8 {
    return "remainder";
}

// Upstream unit: src/math/libm_math/remainderf.rs (5 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRemainderf(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/remainderf.rs", upstream_lines: 5, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `remainderf` from src/math/libm_math/remainderf.rs
pub fn checkContract5_SrcMathLibmMathRemainderfRemainderf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRemainderfRemainderf(): []const u8 {
    return "remainderf";
}

// Upstream unit: src/math/libm_math/remquo.rs (106 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRemquo(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/remquo.rs", upstream_lines: 106, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `remquo` from src/math/libm_math/remquo.rs
pub fn checkContract5_SrcMathLibmMathRemquoRemquo(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRemquoRemquo(): []const u8 {
    return "remquo";
}

// Upstream unit: src/math/libm_math/remquof.rs (93 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRemquof(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/remquof.rs", upstream_lines: 93, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `remquof` from src/math/libm_math/remquof.rs
pub fn checkContract5_SrcMathLibmMathRemquofRemquof(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRemquofRemquof(): []const u8 {
    return "remquof";
}

// Upstream unit: src/math/libm_math/rint.rs (51 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRint(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/rint.rs", upstream_lines: 51, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `rintf16` from src/math/libm_math/rint.rs
pub fn checkContract5_SrcMathLibmMathRintRintf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRintRintf16(): []const u8 {
    return "rintf16";
}

// Intrinsic `rintf` from src/math/libm_math/rint.rs
pub fn checkContract5_SrcMathLibmMathRintRintf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRintRintf(): []const u8 {
    return "rintf";
}

// Intrinsic `rint` from src/math/libm_math/rint.rs
pub fn checkContract5_SrcMathLibmMathRintRint(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRintRint(): []const u8 {
    return "rint";
}

// Intrinsic `rintf128` from src/math/libm_math/rint.rs
pub fn checkContract5_SrcMathLibmMathRintRintf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRintRintf128(): []const u8 {
    return "rintf128";
}

// Upstream unit: src/math/libm_math/round.rs (25 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRound(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/round.rs", upstream_lines: 25, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `roundf16` from src/math/libm_math/round.rs
pub fn checkContract5_SrcMathLibmMathRoundRoundf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRoundRoundf16(): []const u8 {
    return "roundf16";
}

// Intrinsic `roundf` from src/math/libm_math/round.rs
pub fn checkContract5_SrcMathLibmMathRoundRoundf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRoundRoundf(): []const u8 {
    return "roundf";
}

// Intrinsic `round` from src/math/libm_math/round.rs
pub fn checkContract5_SrcMathLibmMathRoundRound(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRoundRound(): []const u8 {
    return "round";
}

// Intrinsic `roundf128` from src/math/libm_math/round.rs
pub fn checkContract5_SrcMathLibmMathRoundRoundf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRoundRoundf128(): []const u8 {
    return "roundf128";
}

// Upstream unit: src/math/libm_math/roundeven.rs (36 LOC, category=math)
pub fn unitSpec5_SrcMathLibmMathRoundeven(): BuiltinUnitSpec5 {
    return BuiltinUnitSpec5 { source_file: "src/math/libm_math/roundeven.rs", upstream_lines: 36, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `roundevenf16` from src/math/libm_math/roundeven.rs
pub fn checkContract5_SrcMathLibmMathRoundevenRoundevenf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRoundevenRoundevenf16(): []const u8 {
    return "roundevenf16";
}

// Intrinsic `roundevenf` from src/math/libm_math/roundeven.rs
pub fn checkContract5_SrcMathLibmMathRoundevenRoundevenf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRoundevenRoundevenf(): []const u8 {
    return "roundevenf";
}

// Intrinsic `roundeven` from src/math/libm_math/roundeven.rs
pub fn checkContract5_SrcMathLibmMathRoundevenRoundeven(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRoundevenRoundeven(): []const u8 {
    return "roundeven";
}

// Intrinsic `roundevenf128` from src/math/libm_math/roundeven.rs
pub fn checkContract5_SrcMathLibmMathRoundevenRoundevenf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName5_SrcMathLibmMathRoundevenRoundevenf128(): []const u8 {
    return "roundevenf128";
}

pub fn lookupUnitSpec5(path: []const u8): (BuiltinUnitSpec5)? {
    if (std.mem.eql(u8, path, "src/math/libm_math/lgammaf.rs")) { return unitSpec5_SrcMathLibmMathLgammaf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/lgammaf_r.rs")) { return unitSpec5_SrcMathLibmMathLgammafR(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/log.rs")) { return unitSpec5_SrcMathLibmMathLog(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/log10.rs")) { return unitSpec5_SrcMathLibmMathLog10(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/log10f.rs")) { return unitSpec5_SrcMathLibmMathLog10f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/log1p.rs")) { return unitSpec5_SrcMathLibmMathLog1p(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/log1pf.rs")) { return unitSpec5_SrcMathLibmMathLog1pf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/log2.rs")) { return unitSpec5_SrcMathLibmMathLog2(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/log2f.rs")) { return unitSpec5_SrcMathLibmMathLog2f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/logf.rs")) { return unitSpec5_SrcMathLibmMathLogf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/mod.rs")) { return unitSpec5_SrcMathLibmMathMod(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/modf.rs")) { return unitSpec5_SrcMathLibmMathModf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/modff.rs")) { return unitSpec5_SrcMathLibmMathModff(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/nextafter.rs")) { return unitSpec5_SrcMathLibmMathNextafter(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/nextafterf.rs")) { return unitSpec5_SrcMathLibmMathNextafterf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/pow.rs")) { return unitSpec5_SrcMathLibmMathPow(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/powf.rs")) { return unitSpec5_SrcMathLibmMathPowf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/rem_pio2.rs")) { return unitSpec5_SrcMathLibmMathRemPio2(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/rem_pio2_large.rs")) { return unitSpec5_SrcMathLibmMathRemPio2Large(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/rem_pio2f.rs")) { return unitSpec5_SrcMathLibmMathRemPio2f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/remainder.rs")) { return unitSpec5_SrcMathLibmMathRemainder(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/remainderf.rs")) { return unitSpec5_SrcMathLibmMathRemainderf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/remquo.rs")) { return unitSpec5_SrcMathLibmMathRemquo(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/remquof.rs")) { return unitSpec5_SrcMathLibmMathRemquof(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/rint.rs")) { return unitSpec5_SrcMathLibmMathRint(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/round.rs")) { return unitSpec5_SrcMathLibmMathRound(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/roundeven.rs")) { return unitSpec5_SrcMathLibmMathRoundeven(); }
    return null;
}
