// Type definitions for CP

export enum CastError {
    Overflow,
    Underflow,
    Infinite,
    NaN
}

export trait Display {
    fn fmt(): string;
}

export trait StdError {
    fn description(): string;
}

export class CastResult {
    value: T,
    err: CastError?,
    fn ok(v: T): CastResult<T>;
    fn fail(e: CastError): CastResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrapOr(default_val: T): T;
    fn toOption(): T?;
}

export trait From {
    fn from(src: Src): Self;
}

export trait Cast {
    fn cast(src: Src): CastResult<Self>;
}

export fn castPromote(comptime Src: type, comptime Dst: type, src: Src): Dst;
export fn castHalfPromote(comptime Src: type, comptime Dst: type, src: Src): CastResult<Dst>;
export fn castFromUnsigned(comptime Src: type, comptime Dst: type, src: Src, dst_max: Src): CastResult<Dst>;
export fn castFromSigned(comptime Src: type, comptime Dst: type, src: Src, dst_min: Src, dst_max: Src): CastResult<Dst>;
export fn castFromF64(comptime Dst: type, src: f64, is_unsigned: bool, min_val: f64, max_val: f64): CastResult<Dst>;
export fn castFromF32(comptime Dst: type, src: f32, is_unsigned: bool, min_val: f32, max_val: f32): CastResult<Dst>;
export fn castFromFloatDstU128(src: f32): CastResult<u128>;
export fn prevUlpF64(x: f64): f64;
export fn prevUlpF32(x: f32): f32;
export fn f32FromF64(src: f64): CastResult<f32>;
export fn castU8FromI8(src: i8): CastResult<u8>;
export fn castU8FromI16(src: i16): CastResult<u8>;
export fn castU8FromI32(src: i32): CastResult<u8>;
export fn castU8FromI64(src: i64): CastResult<u8>;
export fn castU8FromI128(src: i128): CastResult<u8>;
export fn castU8FromIsize(src: isize): CastResult<u8>;
export fn castU8FromU16(src: u16): CastResult<u8>;
export fn castU8FromU32(src: u32): CastResult<u8>;
export fn castU8FromU64(src: u64): CastResult<u8>;
export fn castU8FromU128(src: u128): CastResult<u8>;
export fn castU8FromUsize(src: usize): CastResult<u8>;
export fn castU8FromF32(src: f32): CastResult<u8>;
export fn castU8FromF64(src: f64): CastResult<u8>;
export fn castU16FromI8(src: i8): CastResult<u16>;
export fn castU16FromI16(src: i16): CastResult<u16>;
export fn castU16FromI32(src: i32): CastResult<u16>;
export fn castU16FromI64(src: i64): CastResult<u16>;
export fn castU16FromI128(src: i128): CastResult<u16>;
export fn castU16FromU32(src: u32): CastResult<u16>;
export fn castU16FromU64(src: u64): CastResult<u16>;
export fn castU16FromU128(src: u128): CastResult<u16>;
export fn castU16FromUsize(src: usize): CastResult<u16>;
export fn castU16FromF32(src: f32): CastResult<u16>;
export fn castU16FromF64(src: f64): CastResult<u16>;
export fn castU32FromI32(src: i32): CastResult<u32>;
export fn castU32FromI64(src: i64): CastResult<u32>;
export fn castU32FromI128(src: i128): CastResult<u32>;
export fn castU32FromU64(src: u64): CastResult<u32>;
export fn castU32FromU128(src: u128): CastResult<u32>;
export fn castU32FromF32(src: f32): CastResult<u32>;
export fn castU32FromF64(src: f64): CastResult<u32>;
export fn castU64FromI64(src: i64): CastResult<u64>;
export fn castU64FromI128(src: i128): CastResult<u64>;
export fn castU64FromU128(src: u128): CastResult<u64>;
export fn castU64FromF32(src: f32): CastResult<u64>;
export fn castU64FromF64(src: f64): CastResult<u64>;
export fn castU128FromI128(src: i128): CastResult<u128>;
export fn castU128FromF32(src: f32): CastResult<u128>;
export fn castU128FromF64(src: f64): CastResult<u128>;
export fn castI8FromU8(src: u8): CastResult<i8>;
export fn castI8FromU16(src: u16): CastResult<i8>;
export fn castI8FromU32(src: u32): CastResult<i8>;
export fn castI8FromU64(src: u64): CastResult<i8>;
export fn castI8FromU128(src: u128): CastResult<i8>;
export fn castI8FromI16(src: i16): CastResult<i8>;
export fn castI8FromI32(src: i32): CastResult<i8>;
export fn castI8FromI64(src: i64): CastResult<i8>;
export fn castI8FromI128(src: i128): CastResult<i8>;
export fn castI8FromF32(src: f32): CastResult<i8>;
export fn castI8FromF64(src: f64): CastResult<i8>;
export fn castI16FromU16(src: u16): CastResult<i16>;
export fn castI16FromU32(src: u32): CastResult<i16>;
export fn castI16FromU64(src: u64): CastResult<i16>;
export fn castI16FromI32(src: i32): CastResult<i16>;
export fn castI16FromI64(src: i64): CastResult<i16>;
export fn castI16FromI128(src: i128): CastResult<i16>;
export fn castI16FromF32(src: f32): CastResult<i16>;
export fn castI16FromF64(src: f64): CastResult<i16>;
export fn castI32FromU32(src: u32): CastResult<i32>;
export fn castI32FromU64(src: u64): CastResult<i32>;
export fn castI32FromU128(src: u128): CastResult<i32>;
export fn castI32FromI64(src: i64): CastResult<i32>;
export fn castI32FromI128(src: i128): CastResult<i32>;
export fn castI32FromF32(src: f32): CastResult<i32>;
export fn castI32FromF64(src: f64): CastResult<i32>;
export fn castI64FromU64(src: u64): CastResult<i64>;
export fn castI64FromU128(src: u128): CastResult<i64>;
export fn castI64FromI128(src: i128): CastResult<i64>;
export fn castI64FromF32(src: f32): CastResult<i64>;
export fn castI64FromF64(src: f64): CastResult<i64>;
export fn castI128FromU128(src: u128): CastResult<i128>;
export fn castI128FromF32(src: f32): CastResult<i128>;
export fn castI128FromF64(src: f64): CastResult<i128>;
export fn castF32FromU128(src: u128): CastResult<f32>;
export fn castUsizeFromI64(src: i64): CastResult<usize>;
export fn castIsizeFromU64(src: u64): CastResult<isize>;
export fn castUsizeFromU64(src: u64): usize;
export fn castIsizeFromI64(src: i64): isize;
export fn castUsizeFromI64(src: i64): CastResult<usize>;
export fn castIsizeFromU64(src: u64): CastResult<isize>;
export class CastU8 {
    value: u8,
}

export class CastU16 {
    value: u16,
}

export class CastU32 {
    value: u32,
}

export class CastU64 {
    value: u64,
}

export class CastI32 {
    value: i32,
}

export class CastI64 {
    value: i64,
}

export class CastF32 {
    value: f32,
}

export class CastF64 {
    value: f64,
}

export fn verifyPromoteAndBack(comptime Src: type, comptime Dst: type, src: Src): bool;
export fn verifySymmetricCastI64U64(v: i64): bool;
export fn verifyFromFloatF64ToI32(v: f64): bool;
export fn u8FromI64(v: i64): u8?;
export fn u8FromU64(v: u64): u8?;
export fn u16FromI64(v: i64): u16?;
export fn u32FromI64(v: i64): u32?;
export fn u32FromU64(v: u64): u32?;
export fn i32FromU64(v: u64): i32?;
export fn i32FromI64(v: i64): i32?;
export fn u64FromI64(v: i64): u64?;
export fn i64FromU64(v: u64): i64?;
export fn usizeFromI64(v: i64): usize?;
export fn u32FromF64(v: f64): u32?;
export fn i32FromF64(v: f64): i32?;
export fn u8FromF64(v: f64): u8?;
export fn checkF64ToI32(v: f64): CastError?;
