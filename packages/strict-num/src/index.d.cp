// Type definitions for CP

export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn isFiniteF32(n: f32): bool;
export fn isFiniteF64(n: f64): bool;
export fn f32ToBits(n: f32): u32;
export fn f64ToBits(n: f64): u64;
export fn clampF32(min_val: f32, val: f32, max_val: f32): f32;
export fn clampF64(min_val: f64, val: f64, max_val: f64): f64;
export fn hashU32(bits: u32): u64;
export fn hashU64(bits: u64): u64;
export class F32Margin {
    epsilon: f32,
    ulps: i32,
    fn default(): F32Margin;
    fn new(epsilon: f32, ulps: i32): F32Margin;
}

export class F64Margin {
    epsilon: f64,
    ulps: i64,
    fn default(): F64Margin;
    fn new(epsilon: f64, ulps: i64): F64Margin;
}

export fn approxEqUlpsF32(a: f32, b: f32, ulps: i32): bool;
export fn approxEqF32(a: f32, b: f32, margin: F32Margin): bool;
export fn approxEqUlpsF64(a: f64, b: f64, ulps: i64): bool;
export fn approxEqF64(a: f64, b: f64, margin: F64Margin): bool;
export class FiniteF32 {
    val: f32,
    fn new(n: f32): FiniteF32?;
    fn newUnchecked(n: f32): FiniteF32;
    fn default(): FiniteF32;
    fn get(): f32;
    fn eq(other: FiniteF32): bool;
    fn eqF32(other: f32): bool;
    fn cmp(other: FiniteF32): Ordering;
    fn partialCmp(other: FiniteF32): Ordering?;
    fn hash(): u64;
    fn approxEq(other: FiniteF32, margin: F32Margin): bool;
    fn approxEqUlps(other: FiniteF32, ulps: i32): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deserializeF32(v: f32): FiniteF32 ! SerdeError;
    fn deserializeF64(v: f64): FiniteF32 ! SerdeError;
    fn deserializeI64(v: i64): FiniteF32 ! SerdeError;
    fn deserializeU64(v: u64): FiniteF32 ! SerdeError;
}

export class FiniteF64 {
    val: f64,
    fn new(n: f64): FiniteF64?;
    fn newUnchecked(n: f64): FiniteF64;
    fn default(): FiniteF64;
    fn get(): f64;
    fn eq(other: FiniteF64): bool;
    fn eqF64(other: f64): bool;
    fn cmp(other: FiniteF64): Ordering;
    fn partialCmp(other: FiniteF64): Ordering?;
    fn hash(): u64;
    fn approxEq(other: FiniteF64, margin: F64Margin): bool;
    fn approxEqUlps(other: FiniteF64, ulps: i64): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deserializeF64(v: f64): FiniteF64 ! SerdeError;
    fn deserializeF32(v: f32): FiniteF64 ! SerdeError;
    fn deserializeI64(v: i64): FiniteF64 ! SerdeError;
    fn deserializeU64(v: u64): FiniteF64 ! SerdeError;
}

export class PositiveF32 {
    inner: FiniteF32,
    fn new(n: f32): PositiveF32?;
    fn newUnchecked(n: f32): PositiveF32;
    fn default(): PositiveF32;
    fn get(): f32;
    fn getFinite(): FiniteF32;
    fn eq(other: PositiveF32): bool;
    fn eqF32(other: f32): bool;
    fn cmp(other: PositiveF32): Ordering;
    fn hash(): u64;
    fn approxEq(other: PositiveF32, margin: F32Margin): bool;
    fn approxEqUlps(other: PositiveF32, ulps: i32): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deserializeF32(v: f32): PositiveF32 ! SerdeError;
    fn deserializeF64(v: f64): PositiveF32 ! SerdeError;
    fn deserializeI64(v: i64): PositiveF32 ! SerdeError;
    fn deserializeU64(v: u64): PositiveF32 ! SerdeError;
}

export class PositiveF64 {
    inner: FiniteF64,
    fn new(n: f64): PositiveF64?;
    fn newUnchecked(n: f64): PositiveF64;
    fn default(): PositiveF64;
    fn get(): f64;
    fn getFinite(): FiniteF64;
    fn eq(other: PositiveF64): bool;
    fn eqF64(other: f64): bool;
    fn cmp(other: PositiveF64): Ordering;
    fn hash(): u64;
    fn approxEq(other: PositiveF64, margin: F64Margin): bool;
    fn approxEqUlps(other: PositiveF64, ulps: i64): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deserializeF64(v: f64): PositiveF64 ! SerdeError;
    fn deserializeF32(v: f32): PositiveF64 ! SerdeError;
    fn deserializeI64(v: i64): PositiveF64 ! SerdeError;
    fn deserializeU64(v: u64): PositiveF64 ! SerdeError;
}

export class NonZeroPositiveF32 {
    inner: FiniteF32,
    fn new(n: f32): NonZeroPositiveF32?;
    fn newUnchecked(n: f32): NonZeroPositiveF32;
    fn get(): f32;
    fn getFinite(): FiniteF32;
    fn eq(other: NonZeroPositiveF32): bool;
    fn eqF32(other: f32): bool;
    fn cmp(other: NonZeroPositiveF32): Ordering;
    fn hash(): u64;
    fn approxEq(other: NonZeroPositiveF32, margin: F32Margin): bool;
    fn approxEqUlps(other: NonZeroPositiveF32, ulps: i32): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deserializeF32(v: f32): NonZeroPositiveF32 ! SerdeError;
    fn deserializeF64(v: f64): NonZeroPositiveF32 ! SerdeError;
    fn deserializeI64(v: i64): NonZeroPositiveF32 ! SerdeError;
    fn deserializeU64(v: u64): NonZeroPositiveF32 ! SerdeError;
}

export class NonZeroPositiveF64 {
    inner: FiniteF64,
    fn new(n: f64): NonZeroPositiveF64?;
    fn newUnchecked(n: f64): NonZeroPositiveF64;
    fn get(): f64;
    fn getFinite(): FiniteF64;
    fn eq(other: NonZeroPositiveF64): bool;
    fn eqF64(other: f64): bool;
    fn cmp(other: NonZeroPositiveF64): Ordering;
    fn hash(): u64;
    fn approxEq(other: NonZeroPositiveF64, margin: F64Margin): bool;
    fn approxEqUlps(other: NonZeroPositiveF64, ulps: i64): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deserializeF64(v: f64): NonZeroPositiveF64 ! SerdeError;
    fn deserializeF32(v: f32): NonZeroPositiveF64 ! SerdeError;
    fn deserializeI64(v: i64): NonZeroPositiveF64 ! SerdeError;
    fn deserializeU64(v: u64): NonZeroPositiveF64 ! SerdeError;
}

export class NormalizedF32 {
    inner: FiniteF32,
    fn new(n: f32): NormalizedF32?;
    fn newUnchecked(n: f32): NormalizedF32;
    fn newClamped(n: f32): NormalizedF32;
    fn newU8(n: u8): NormalizedF32;
    fn newU16(n: u16): NormalizedF32;
    fn get(): f32;
    fn getFinite(): FiniteF32;
    fn toU8(): u8;
    fn toU16(): u16;
    fn mul(rhs: NormalizedF32): NormalizedF32;
    fn eq(other: NormalizedF32): bool;
    fn eqF32(other: f32): bool;
    fn cmp(other: NormalizedF32): Ordering;
    fn hash(): u64;
    fn approxEq(other: NormalizedF32, margin: F32Margin): bool;
    fn approxEqUlps(other: NormalizedF32, ulps: i32): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deserializeF32(v: f32): NormalizedF32 ! SerdeError;
    fn deserializeF64(v: f64): NormalizedF32 ! SerdeError;
    fn deserializeI64(v: i64): NormalizedF32 ! SerdeError;
    fn deserializeU64(v: u64): NormalizedF32 ! SerdeError;
}

export class NormalizedF64 {
    inner: FiniteF64,
    fn new(n: f64): NormalizedF64?;
    fn newUnchecked(n: f64): NormalizedF64;
    fn newClamped(n: f64): NormalizedF64;
    fn newU8(n: u8): NormalizedF64;
    fn newU16(n: u16): NormalizedF64;
    fn get(): f64;
    fn getFinite(): FiniteF64;
    fn toU8(): u8;
    fn toU16(): u16;
    fn mul(rhs: NormalizedF64): NormalizedF64;
    fn eq(other: NormalizedF64): bool;
    fn eqF64(other: f64): bool;
    fn cmp(other: NormalizedF64): Ordering;
    fn hash(): u64;
    fn approxEq(other: NormalizedF64, margin: F64Margin): bool;
    fn approxEqUlps(other: NormalizedF64, ulps: i64): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn deserializeF64(v: f64): NormalizedF64 ! SerdeError;
    fn deserializeF32(v: f32): NormalizedF64 ! SerdeError;
    fn deserializeI64(v: i64): NormalizedF64 ! SerdeError;
    fn deserializeU64(v: u64): NormalizedF64 ! SerdeError;
}

