// Strength-reduced unsigned integer division and modulo structs.
// Ported 1:1 from Rust `strength_reduce` 0.2.4 (`src/lib.rs`).
import { divide128MaxBy64, divide256MaxBy128 } from "./long_division.cp";
import { multiply256By128Upperbits } from "./long_multiplication.cp";

const U16_MAX: u16 = 0xFFFF;
const U32_MAX: u32 = 0xFFFFFFFF;
const U64_MAX: u64 = 0xFFFFFFFFFFFFFFFF;

/// Quotient and remainder pair for `u8`.
pub struct DivRemU8 {
    pub quotient: u8,
    pub remainder: u8,
}

/// Quotient and remainder pair for `u16`.
pub struct DivRemU16 {
    pub quotient: u16,
    pub remainder: u16,
}

/// Quotient and remainder pair for `u32`.
pub struct DivRemU32 {
    pub quotient: u32,
    pub remainder: u32,
}

/// Quotient and remainder pair for `u64`.
pub struct DivRemU64 {
    pub quotient: u64,
    pub remainder: u64,
}

/// Quotient and remainder pair for `usize`.
pub struct DivRemUsize {
    pub quotient: usize,
    pub remainder: usize,
}

/// Quotient and remainder pair for `u128`.
pub struct DivRemU128 {
    pub quotient: u128,
    pub remainder: u128,
}

/// Implements unsigned `u8` division and modulo via multiplication and shifts.
///
/// Creating an instance of this struct is more expensive than a single division, but if the division
/// is repeated, this version will be several times faster than naive division.
pub struct StrengthReducedU8 {
    pub multiplier: u16,
    pub divisor: u8,

    /// Creates a new divisor instance. Panics if `divisor` is 0.
    pub static fn new(divisor: u8): StrengthReducedU8 {
        if (divisor == 0) {
            @panic("divisor must be greater than 0");
        }
        if ((divisor & (divisor - 1)) == 0) {
            return StrengthReducedU8 { multiplier: 0, divisor: divisor };
        }
        const divided: u16 = U16_MAX / @as(u16, divisor);
        return StrengthReducedU8 { multiplier: divided + 1, divisor: divisor };
    }

    /// Compute `numerator / denom` using strength reduction.
    pub fn div(numerator: u8): u8 {
        if (_.multiplier == 0) {
            return @as(u8, @truncate(@as(u16, numerator) >> @as(u4, @intCast(@ctz(_.divisor)))));
        }
        const num16: u16 = @as(u16, numerator);
        const multiplied_hi: u16 = num16 * (_.multiplier >> 8);
        const multiplied_lo: u16 = (num16 * @as(u16, @as(u8, @truncate(_.multiplier)))) >> 8;
        return @as(u8, @truncate((multiplied_hi + multiplied_lo) >> 8));
    }

    /// Compute `numerator % denom` using strength reduction.
    pub fn rem(numerator: u8): u8 {
        if (_.multiplier == 0) {
            return numerator & (_.divisor - 1);
        }
        const product: u32 = @as(u32, _.multiplier *% @as(u16, numerator));
        const div32: u32 = @as(u32, _.divisor);
        const shifted: u32 = (product * div32) >> 16;
        return @as(u8, @truncate(shifted));
    }

    /// Simultaneous truncated integer division and modulus. Returns `{ quotient, remainder }`.
    pub static fn divRem(numerator: u8, denom: StrengthReducedU8): DivRemU8 {
        const quotient = denom.div(numerator);
        const remainder = denom.rem(numerator);
        return DivRemU8 { quotient: quotient, remainder: remainder };
    }

    /// Retrieve the value used to create this struct.
    pub fn get(): u8 {
        return _.divisor;
    }
}

/// Implements unsigned `u16` division and modulo via multiplication and shifts.
pub struct StrengthReducedU16 {
    pub multiplier: u32,
    pub divisor: u16,

    /// Creates a new divisor instance. Panics if `divisor` is 0.
    pub static fn new(divisor: u16): StrengthReducedU16 {
        if (divisor == 0) {
            @panic("divisor must be greater than 0");
        }
        if ((divisor & (divisor - 1)) == 0) {
            return StrengthReducedU16 { multiplier: 0, divisor: divisor };
        }
        const divided: u32 = U32_MAX / @as(u32, divisor);
        return StrengthReducedU16 { multiplier: divided + 1, divisor: divisor };
    }

    /// Compute `numerator / denom` using strength reduction.
    pub fn div(numerator: u16): u16 {
        if (_.multiplier == 0) {
            return numerator >> @as(u4, @intCast(@ctz(_.divisor)));
        }
        const num32: u32 = @as(u32, numerator);
        const multiplied_hi: u32 = num32 * (_.multiplier >> 16);
        const multiplied_lo: u32 = (num32 * @as(u32, @as(u16, @truncate(_.multiplier)))) >> 16;
        return @as(u16, @truncate((multiplied_hi + multiplied_lo) >> 16));
    }

    /// Compute `numerator % denom` using strength reduction.
    pub fn rem(numerator: u16): u16 {
        if (_.multiplier == 0) {
            return numerator & (_.divisor - 1);
        }
        const quotient = _.div(numerator);
        return numerator - quotient * _.divisor;
    }

    /// Simultaneous truncated integer division and modulus. Returns `{ quotient, remainder }`.
    pub static fn divRem(numerator: u16, denom: StrengthReducedU16): DivRemU16 {
        const quotient = denom.div(numerator);
        const remainder = numerator - quotient * denom.divisor;
        return DivRemU16 { quotient: quotient, remainder: remainder };
    }

    /// Retrieve the value used to create this struct.
    pub fn get(): u16 {
        return _.divisor;
    }
}

/// Implements unsigned `u32` division and modulo via multiplication and shifts.
pub struct StrengthReducedU32 {
    pub multiplier: u64,
    pub divisor: u32,

    /// Creates a new divisor instance. Panics if `divisor` is 0.
    pub static fn new(divisor: u32): StrengthReducedU32 {
        if (divisor == 0) {
            @panic("divisor must be greater than 0");
        }
        if ((divisor & (divisor - 1)) == 0) {
            return StrengthReducedU32 { multiplier: 0, divisor: divisor };
        }
        const divided: u64 = U64_MAX / @as(u64, divisor);
        return StrengthReducedU32 { multiplier: divided + 1, divisor: divisor };
    }

    /// Compute `numerator / denom` using strength reduction.
    pub fn div(numerator: u32): u32 {
        if (_.multiplier == 0) {
            return numerator >> @as(u5, @intCast(@ctz(_.divisor)));
        }
        const num64: u64 = @as(u64, numerator);
        const multiplied_hi: u64 = num64 * (_.multiplier >> 32);
        const multiplied_lo: u64 = (num64 * @as(u64, @as(u32, @truncate(_.multiplier)))) >> 32;
        return @as(u32, @truncate((multiplied_hi + multiplied_lo) >> 32));
    }

    /// Compute `numerator % denom` using strength reduction.
    pub fn rem(numerator: u32): u32 {
        if (_.multiplier == 0) {
            return numerator & (_.divisor - 1);
        }
        const product: u128 = @as(u128, _.multiplier *% @as(u64, numerator));
        const div128: u128 = @as(u128, _.divisor);
        const shifted: u128 = (product * div128) >> 64;
        return @as(u32, @truncate(shifted));
    }

    /// Simultaneous truncated integer division and modulus. Returns `{ quotient, remainder }`.
    pub static fn divRem(numerator: u32, denom: StrengthReducedU32): DivRemU32 {
        if (denom.multiplier == 0) {
            return DivRemU32 {
                quotient: numerator >> @as(u5, @intCast(@ctz(denom.divisor))),
                remainder: numerator & (denom.divisor - 1),
            };
        }
        const num64: u64 = @as(u64, numerator);
        const multiplied_hi: u64 = num64 * (denom.multiplier >> 32);
        const multiplied_lo: u64 = (num64 * @as(u64, @as(u32, @truncate(denom.multiplier)))) >> 32;
        const quotient: u32 = @as(u32, @truncate((multiplied_hi + multiplied_lo) >> 32));
        const remainder: u32 = numerator - quotient * denom.divisor;
        return DivRemU32 { quotient: quotient, remainder: remainder };
    }

    /// Retrieve the value used to create this struct.
    pub fn get(): u32 {
        return _.divisor;
    }
}

/// Implements unsigned `u64` division and modulo via multiplication and shifts.
pub struct StrengthReducedU64 {
    pub multiplier: u128,
    pub divisor: u64,

    /// Creates a new divisor instance. Panics if `divisor` is 0.
    pub static fn new(divisor: u64): StrengthReducedU64 {
        if (divisor == 0) {
            @panic("divisor must be greater than 0");
        }
        if ((divisor & (divisor - 1)) == 0) {
            return StrengthReducedU64 { multiplier: 0, divisor: divisor };
        }
        const quotient = divide128MaxBy64(divisor);
        return StrengthReducedU64 { multiplier: quotient + 1, divisor: divisor };
    }

    /// Compute `numerator / denom` using strength reduction.
    pub fn div(numerator: u64): u64 {
        if (_.multiplier == 0) {
            return numerator >> @as(u6, @intCast(@ctz(_.divisor)));
        }
        const num128: u128 = @as(u128, numerator);
        const multiplied_hi: u128 = num128 * (_.multiplier >> 64);
        const multiplied_lo: u128 = (num128 * @as(u128, @as(u64, @truncate(_.multiplier)))) >> 64;
        return @as(u64, @truncate((multiplied_hi + multiplied_lo) >> 64));
    }

    /// Compute `numerator % denom` using strength reduction.
    pub fn rem(numerator: u64): u64 {
        if (_.multiplier == 0) {
            return numerator & (_.divisor - 1);
        }
        const quotient = _.div(numerator);
        return numerator - quotient * _.divisor;
    }

    /// Simultaneous truncated integer division and modulus. Returns `{ quotient, remainder }`.
    pub static fn divRem(numerator: u64, denom: StrengthReducedU64): DivRemU64 {
        if (denom.multiplier == 0) {
            return DivRemU64 {
                quotient: numerator >> @as(u6, @intCast(@ctz(denom.divisor))),
                remainder: numerator & (denom.divisor - 1),
            };
        }
        const num128: u128 = @as(u128, numerator);
        const multiplied_hi: u128 = num128 * (denom.multiplier >> 64);
        const multiplied_lo: u128 = (num128 * @as(u128, @as(u64, @truncate(denom.multiplier)))) >> 64;
        const quotient: u64 = @as(u64, @truncate((multiplied_hi + multiplied_lo) >> 64));
        const remainder: u64 = numerator - quotient * denom.divisor;
        return DivRemU64 { quotient: quotient, remainder: remainder };
    }

    /// Retrieve the value used to create this struct.
    pub fn get(): u64 {
        return _.divisor;
    }
}

/// Implements unsigned `usize` division and modulo via multiplication and shifts (64-bit platform).
pub struct StrengthReducedUsize {
    pub multiplier: u128,
    pub divisor: usize,

    /// Creates a new divisor instance. Panics if `divisor` is 0.
    pub static fn new(divisor: usize): StrengthReducedUsize {
        if (divisor == 0) {
            @panic("divisor must be greater than 0");
        }
        if ((divisor & (divisor - 1)) == 0) {
            return StrengthReducedUsize { multiplier: 0, divisor: divisor };
        }
        const quotient = divide128MaxBy64(@as(u64, @intCast(divisor)));
        return StrengthReducedUsize { multiplier: quotient + 1, divisor: divisor };
    }

    /// Compute `numerator / denom` using strength reduction.
    pub fn div(numerator: usize): usize {
        if (_.multiplier == 0) {
            return numerator >> @as(u6, @intCast(@ctz(_.divisor)));
        }
        const num128: u128 = @as(u128, numerator);
        const multiplied_hi: u128 = num128 * (_.multiplier >> 64);
        const multiplied_lo: u128 = (num128 * @as(u128, @as(u64, @truncate(_.multiplier)))) >> 64;
        return @as(usize, @intCast(@as(u64, @truncate((multiplied_hi + multiplied_lo) >> 64))));
    }

    /// Compute `numerator % denom` using strength reduction.
    pub fn rem(numerator: usize): usize {
        if (_.multiplier == 0) {
            return numerator & (_.divisor - 1);
        }
        const quotient = _.div(numerator);
        return numerator - quotient * _.divisor;
    }

    /// Simultaneous truncated integer division and modulus. Returns `{ quotient, remainder }`.
    pub static fn divRem(numerator: usize, denom: StrengthReducedUsize): DivRemUsize {
        if (denom.multiplier == 0) {
            return DivRemUsize {
                quotient: numerator >> @as(u6, @intCast(@ctz(denom.divisor))),
                remainder: numerator & (denom.divisor - 1),
            };
        }
        const num128: u128 = @as(u128, numerator);
        const multiplied_hi: u128 = num128 * (denom.multiplier >> 64);
        const multiplied_lo: u128 = (num128 * @as(u128, @as(u64, @truncate(denom.multiplier)))) >> 64;
        const quotient: usize = @as(usize, @intCast(@as(u64, @truncate((multiplied_hi + multiplied_lo) >> 64))));
        const remainder: usize = numerator - quotient * denom.divisor;
        return DivRemUsize { quotient: quotient, remainder: remainder };
    }

    /// Retrieve the value used to create this struct.
    pub fn get(): usize {
        return _.divisor;
    }
}

/// Implements unsigned `u128` division and modulo via multiplication and shifts.
pub struct StrengthReducedU128 {
    pub multiplier_hi: u128,
    pub multiplier_lo: u128,
    pub divisor: u128,

    /// Creates a new divisor instance. Panics if `divisor` is 0.
    pub static fn new(divisor: u128): StrengthReducedU128 {
        if (divisor == 0) {
            @panic("divisor must be greater than 0");
        }
        if ((divisor & (divisor - 1)) == 0) {
            return StrengthReducedU128 { multiplier_hi: 0, multiplier_lo: 0, divisor: divisor };
        }
        const pair = divide256MaxBy128(divisor);
        const multiplier_lo = pair.lo +% 1;
        const multiplier_hi = if (multiplier_lo == 0) pair.hi + 1 else pair.hi;
        return StrengthReducedU128 {
            multiplier_hi: multiplier_hi,
            multiplier_lo: multiplier_lo,
            divisor: divisor,
        };
    }

    /// Compute `numerator / denom` using strength reduction.
    pub fn div(numerator: u128): u128 {
        if (_.multiplier_hi == 0) {
            return numerator >> @as(u7, @intCast(@ctz(_.divisor)));
        }
        return multiply256By128Upperbits(_.multiplier_hi, _.multiplier_lo, numerator);
    }

    /// Compute `numerator % denom` using strength reduction.
    pub fn rem(numerator: u128): u128 {
        if (_.multiplier_hi == 0) {
            return numerator & (_.divisor - 1);
        }
        const quotient = multiply256By128Upperbits(_.multiplier_hi, _.multiplier_lo, numerator);
        return numerator - quotient * _.divisor;
    }

    /// Simultaneous truncated integer division and modulus. Returns `{ quotient, remainder }`.
    pub static fn divRem(numerator: u128, denom: StrengthReducedU128): DivRemU128 {
        const quotient = denom.div(numerator);
        const remainder = numerator - quotient * denom.divisor;
        return DivRemU128 { quotient: quotient, remainder: remainder };
    }

    /// Retrieve the value used to create this struct.
    pub fn get(): u128 {
        return _.divisor;
    }
}
