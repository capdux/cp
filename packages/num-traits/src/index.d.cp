// Type definitions for CP

import { FEATURE_STD, FEATURE_I128, Wrapping } from "./identities.cp";
import { I64_MAX, I64_MIN, U64_MAX } from "./bounds.cp";
import { checkedAdd, checkedSub, checkedMul } from "./ops_checked.cp";
import { saturatingAdd, saturatingSub, saturatingMul } from "./ops_wrapping_sat.cp";
import { checked_pow } from "./pow.cp";
import { primCountOnes, primLeadingZeros, primTrailingZeros, primRotateLeft, primRotateRight } from "./int.cp";
import { floatPowi } from "./float.cp";
export enum FloatErrorKind {
    Empty,
    Invalid
}

export class ParseFloatError {
    kind: FloatErrorKind,
    fn description(): string;
}

export enum IntErrorKind {
    Empty,
    InvalidDigit,
    PosOverflow,
    NegOverflow,
    InvalidRadix
}

export class ParseIntError {
    kind: IntErrorKind,
    fn description(): string;
}

export class ParseResult {
    value: T,
    err: E?,
    fn ok(v: T): ParseResult<T, E>;
    fn fail(e: E): ParseResult<T, E>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrapOr(fallback: T): T;
}

export trait Num {
    fn from_str_radix(src: string, radix: u32): Self?;
}

export trait NumOps {
    fn num_add(rhs: Self): Self;
    fn num_sub(rhs: Self): Self;
    fn num_mul(rhs: Self): Self;
    fn num_div(rhs: Self): Self;
    fn num_rem(rhs: Self): Self;
}

export trait NumRef {
}

export trait RefNum {
}

export trait NumAssignOps {
    fn add_assign_val(rhs: Self): Self;
    fn sub_assign_val(rhs: Self): Self;
    fn mul_assign_val(rhs: Self): Self;
    fn div_assign_val(rhs: Self): Self;
    fn rem_assign_val(rhs: Self): Self;
}

export trait NumAssign {
}

export trait NumAssignRef {
}

export fn asciiDigitValue(ch: u8, radix: u32): u32?;
export fn strToAsciiLowerEq(a: string, b: string): bool;
export fn parseUnsignedRadix(comptime T: type, src: string, radix: u32): ParseResult<T, ParseIntError>;
export fn parseSignedRadix(comptime T: type, src: string, radix: u32): ParseResult<T, ParseIntError>;
export fn parseFloatRadix(comptime T: type, src: string, radix: u32): ParseResult<T, ParseFloatError>;
export fn forwardValue(comptime T: type, val: T): T;
export fn constantValue(comptime T: type, val: f64): T;
export fn clamp(comptime T: type, input: T, min_val: T, max_val: T): T;
export fn clamp_min(comptime T: type, input: T, min_val: T): T;
export fn clamp_max(comptime T: type, input: T, max_val: T): T;
export fn checkedAddI64(a: i64, b: i64): i64?;
export fn checkedSubI64(a: i64, b: i64): i64?;
export fn checkedMulI64(a: i64, b: i64): i64?;
export fn checkedAddU64(a: u64, b: u64): u64?;
export fn checkedSubU64(a: u64, b: u64): u64?;
export fn checkedMulU64(a: u64, b: u64): u64?;
export fn saturatingAddU64(a: u64, b: u64): u64;
export fn saturatingSubU64(a: u64, b: u64): u64;
export fn saturatingMulU64(a: u64, b: u64): u64;
export fn saturatingAddI64(a: i64, b: i64): i64;
export fn saturatingSubI64(a: i64, b: i64): i64;
export fn clampI64(v: i64, lo: i64, hi: i64): i64;
export fn clampF64(v: f64, lo: f64, hi: f64): f64;
export fn signumI64(v: i64): i64;
export fn absDiffU64(a: u64, b: u64): u64;
export fn checkedPowU64(base: u64, exp: u32): u64?;
export fn isPowerOfTwoU64(n: u64): bool;
export fn nextPowerOfTwoU64(n: u64): u64?;
export fn countOnesU64(n: u64): u32;
export fn leadingZerosU64(n: u64): u32;
export fn trailingZerosU64(n: u64): u32;
export fn rotateLeftU64(n: u64, k: u32): u64;
export fn rotateRightU64(n: u64, k: u32): u64;
