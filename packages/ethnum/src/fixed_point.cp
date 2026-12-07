// Ethereum / DeFi 256-bit fixed-point arithmetic (`Wad` 1e18, `Ray` 1e27, basis points,
// half-up rounding multiplication/division, and exponentiation) built on `U256` and `U512`.

import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";
import { U512, mulDivFloor, mulDivCeil } from "./uint512.cp";

/// 1 WAD = 10^18 (standard ERC-20 / Ethereum 18-decimal fixed-point unit).
pub const WAD: U256 = U256.new(1_000_000_000_000_000_000);

/// 0.5 WAD = 5 * 10^17 (used for half-up rounding).
pub const HALF_WAD: U256 = U256.new(500_000_000_000_000_000);

/// 1 RAY = 10^27 (MakerDAO / Aave 27-decimal high-precision fixed-point unit).
pub const RAY: U256 = U256.new(1_000_000_000_000_000_000_000_000_000);

/// 0.5 RAY = 5 * 10^26.
pub const HALF_RAY: U256 = U256.new(500_000_000_000_000_000_000_000_000);

/// Conversion ratio between RAY and WAD (`10^9`).
pub const WAD_RAY_RATIO: U256 = U256.new(1_000_000_000);

/// Half of `WAD_RAY_RATIO` (`5 * 10^8`).
pub const HALF_WAD_RAY_RATIO: U256 = U256.new(500_000_000);

/// Basis points denominator (`10_000` = 100.00%).
pub const BPS_DENOM: U256 = U256.new(10_000);

/// Percentage denominator (`100` = 100%).
pub const PERCENT_DENOM: U256 = U256.new(100);

// ============================================================================
// WAD (10^18) fixed-point arithmetic
// ============================================================================

/// Exact WAD multiplication rounded down: `floor(a * b / 10^18)`.
pub fn wadMulDown(a: U256, b: U256): U256? {
    return mulDivFloor(a, b, WAD);
}

/// Exact WAD multiplication rounded up: `ceil(a * b / 10^18)`.
pub fn wadMulUp(a: U256, b: U256): U256? {
    return mulDivCeil(a, b, WAD);
}

/// Exact WAD multiplication with half-up rounding: `floor((a * b + WAD/2) / WAD)`.
pub fn wadMul(a: U256, b: U256): U256? {
    if (a.isZero() || b.isZero()) {
        return U256.ZERO;
    }
    const prod = U512.mulU256(a, b);
    const rounded = prod.checkedAdd(U512.fromU256(HALF_WAD)) ?? return null;
    return rounded.checkedDivByU256(WAD);
}

/// Exact WAD division rounded down: `floor(a * 10^18 / b)`.
pub fn wadDivDown(a: U256, b: U256): U256? {
    return mulDivFloor(a, WAD, b);
}

/// Exact WAD division rounded up: `ceil(a * 10^18 / b)`.
pub fn wadDivUp(a: U256, b: U256): U256? {
    return mulDivCeil(a, WAD, b);
}

/// Exact WAD division with half-up rounding: `floor((a * WAD + b/2) / b)`.
pub fn wadDiv(a: U256, b: U256): U256? {
    if (b.isZero()) {
        return null;
    }
    const num = U512.mulU256(a, WAD);
    const half_b = b.wrappingShr(1);
    const rounded = num.checkedAdd(U512.fromU256(half_b)) ?? return null;
    return rounded.checkedDivByU256(b);
}

/// Integer exponentiation of a WAD fixed-point number `base^exp` with half-up rounding.
pub fn wadPow(base: U256, exp: u64): U256? {
    let result = WAD;
    let b = base;
    let e = exp;
    while (e > 0) {
        if ((e & 1) == 1) {
            result = wadMul(result, b) ?? return null;
        }
        e >>= 1;
        if (e > 0) {
            b = wadMul(b, b) ?? return null;
        }
    }
    return result;
}

// ============================================================================
// RAY (10^27) fixed-point arithmetic
// ============================================================================

/// Exact RAY multiplication rounded down: `floor(a * b / 10^27)`.
pub fn rayMulDown(a: U256, b: U256): U256? {
    return mulDivFloor(a, b, RAY);
}

/// Exact RAY multiplication rounded up: `ceil(a * b / 10^27)`.
pub fn rayMulUp(a: U256, b: U256): U256? {
    return mulDivCeil(a, b, RAY);
}

/// Exact RAY multiplication with half-up rounding: `floor((a * b + RAY/2) / RAY)`.
pub fn rayMul(a: U256, b: U256): U256? {
    if (a.isZero() || b.isZero()) {
        return U256.ZERO;
    }
    const prod = U512.mulU256(a, b);
    const rounded = prod.checkedAdd(U512.fromU256(HALF_RAY)) ?? return null;
    return rounded.checkedDivByU256(RAY);
}

/// Exact RAY division rounded down: `floor(a * 10^27 / b)`.
pub fn rayDivDown(a: U256, b: U256): U256? {
    return mulDivFloor(a, RAY, b);
}

/// Exact RAY division rounded up: `ceil(a * 10^27 / b)`.
pub fn rayDivUp(a: U256, b: U256): U256? {
    return mulDivCeil(a, RAY, b);
}

/// Exact RAY division with half-up rounding: `floor((a * RAY + b/2) / b)`.
pub fn rayDiv(a: U256, b: U256): U256? {
    if (b.isZero()) {
        return null;
    }
    const num = U512.mulU256(a, RAY);
    const half_b = b.wrappingShr(1);
    const rounded = num.checkedAdd(U512.fromU256(half_b)) ?? return null;
    return rounded.checkedDivByU256(b);
}

/// Integer exponentiation of a RAY fixed-point number `base^exp` with half-up rounding.
pub fn rayPow(base: U256, exp: u64): U256? {
    let result = RAY;
    let b = base;
    let e = exp;
    while (e > 0) {
        if ((e & 1) == 1) {
            result = rayMul(result, b) ?? return null;
        }
        e >>= 1;
        if (e > 0) {
            b = rayMul(b, b) ?? return null;
        }
    }
    return result;
}

/// Convert a WAD (10^18) value to a RAY (10^27) value (`wad * 10^9`).
pub fn wadToRay(wad: U256): U256? {
    return wad.checkedMul(WAD_RAY_RATIO);
}

/// Convert a RAY (10^27) value to a WAD (10^18) value with half-up rounding.
pub fn rayToWad(ray: U256): U256 {
    const rounded = ray.saturatingAdd(HALF_WAD_RAY_RATIO);
    return rounded.wrappingDiv(WAD_RAY_RATIO);
}

// ============================================================================
// Basis points (bps) & percentage calculations
// ============================================================================

/// Compute `floor(amount * bps / 10_000)` without intermediate overflow.
pub fn bpsOfDown(amount: U256, bps: U256): U256? {
    return mulDivFloor(amount, bps, BPS_DENOM);
}

/// Compute `ceil(amount * bps / 10_000)` without intermediate overflow.
pub fn bpsOfUp(amount: U256, bps: U256): U256? {
    return mulDivCeil(amount, bps, BPS_DENOM);
}

/// Compute `floor(amount * pct / 100)` without intermediate overflow.
pub fn percentOfDown(amount: U256, pct: U256): U256? {
    return mulDivFloor(amount, pct, PERCENT_DENOM);
}

/// Compute `ceil(amount * pct / 100)` without intermediate overflow.
pub fn percentOfUp(amount: U256, pct: U256): U256? {
    return mulDivCeil(amount, pct, PERCENT_DENOM);
}

// ============================================================================
// Signed WAD fixed-point arithmetic (`SD59x18`-style on `I256`)
// ============================================================================

/// Signed WAD multiplication rounded toward zero: `trunc(a * b / 10^18)`.
pub fn signedWadMul(a: I256, b: I256): I256? {
    const neg = a.isNegative() != b.isNegative();
    const mag = mulDivFloor(a.unsignedAbs(), b.unsignedAbs(), WAD) ?? return null;
    if (neg) {
        if (mag.eql(I256.MIN.asU256())) {
            return I256.MIN;
        }
        const pos = I256.tryFromU256(mag) catch return null;
        return pos.checkedNeg();
    }
    return I256.tryFromU256(mag) catch return null;
}

/// Signed WAD division rounded toward zero: `trunc(a * 10^18 / b)`.
pub fn signedWadDiv(a: I256, b: I256): I256? {
    if (b.isZero()) {
        return null;
    }
    const neg = a.isNegative() != b.isNegative();
    const mag = mulDivFloor(a.unsignedAbs(), WAD, b.unsignedAbs()) ?? return null;
    if (neg) {
        if (mag.eql(I256.MIN.asU256())) {
            return I256.MIN;
        }
        const pos = I256.tryFromU256(mag) catch return null;
        return pos.checkedNeg();
    }
    return I256.tryFromU256(mag) catch return null;
}
