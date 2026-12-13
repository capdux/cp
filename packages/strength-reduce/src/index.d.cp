// Type definitions for CP

export fn multiply256By128Upperbits(a_hi: u128, a_lo: u128, b: u128): u128;
export fn longMultiply(a: &[]u64, b: u64, product: []u64);
export class U256Pair {
    hi: u128,
    lo: u128,
}

export fn divide128(numerator: u128, divisor: u128): u128;
export fn divide128By64Helper(numerator: u128, divisor: u64): u64;
export fn divide128MaxBy64(divisor: u64): u128;
export fn divide256MaxBy128(divisor: u128): U256Pair;
export class DivRemU8 {
    quotient: u8,
    remainder: u8,
}

export class DivRemU16 {
    quotient: u16,
    remainder: u16,
}

export class DivRemU32 {
    quotient: u32,
    remainder: u32,
}

export class DivRemU64 {
    quotient: u64,
    remainder: u64,
}

export class DivRemUsize {
    quotient: usize,
    remainder: usize,
}

export class DivRemU128 {
    quotient: u128,
    remainder: u128,
}

export class StrengthReducedU8 {
    multiplier: u16,
    divisor: u8,
    fn new(divisor: u8): StrengthReducedU8;
    fn div(numerator: u8): u8;
    fn rem(numerator: u8): u8;
    fn divRem(numerator: u8, denom: StrengthReducedU8): DivRemU8;
    fn get(): u8;
}

export class StrengthReducedU16 {
    multiplier: u32,
    divisor: u16,
    fn new(divisor: u16): StrengthReducedU16;
    fn div(numerator: u16): u16;
    fn rem(numerator: u16): u16;
    fn divRem(numerator: u16, denom: StrengthReducedU16): DivRemU16;
    fn get(): u16;
}

export class StrengthReducedU32 {
    multiplier: u64,
    divisor: u32,
    fn new(divisor: u32): StrengthReducedU32;
    fn div(numerator: u32): u32;
    fn rem(numerator: u32): u32;
    fn divRem(numerator: u32, denom: StrengthReducedU32): DivRemU32;
    fn get(): u32;
}

export class StrengthReducedU64 {
    multiplier: u128,
    divisor: u64,
    fn new(divisor: u64): StrengthReducedU64;
    fn div(numerator: u64): u64;
    fn rem(numerator: u64): u64;
    fn divRem(numerator: u64, denom: StrengthReducedU64): DivRemU64;
    fn get(): u64;
}

export class StrengthReducedUsize {
    multiplier: u128,
    divisor: usize,
    fn new(divisor: usize): StrengthReducedUsize;
    fn div(numerator: usize): usize;
    fn rem(numerator: usize): usize;
    fn divRem(numerator: usize, denom: StrengthReducedUsize): DivRemUsize;
    fn get(): usize;
}

export class StrengthReducedU128 {
    multiplier_hi: u128,
    multiplier_lo: u128,
    divisor: u128,
    fn new(divisor: u128): StrengthReducedU128;
    fn div(numerator: u128): u128;
    fn rem(numerator: u128): u128;
    fn divRem(numerator: u128, denom: StrengthReducedU128): DivRemU128;
    fn get(): u128;
}

