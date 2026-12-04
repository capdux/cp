// Type definitions for CP

export class RangeU32 {
    start: u32,
    end: u32,
    fn new(start: u32, end: u32): RangeU32;
    fn isEmpty(): bool;
    fn len(): u32;
}

export class RangeU64 {
    start: u64,
    end: u64,
    fn new(start: u64, end: u64): RangeU64;
    fn isEmpty(): bool;
    fn len(): u64;
}

export class Rand32State {
    state: u64,
    inc: u64,
}

export class Rand64State {
    state: u128,
    inc: u128,
}

export trait RngCore32 {
    fn nextU32(_: auto): u32;
    fn nextI32(_: auto): i32;
    fn nextFloat32(_: auto): f32;
    fn fillBytes(_: auto, dst: []u8);
}

export trait RngCore64 {
    fn nextU64(_: auto): u64;
    fn nextI64(_: auto): i64;
    fn nextFloat64(_: auto): f64;
    fn fillBytes(_: auto, dst: []u8);
}

export trait From {
    fn from(val: T): Self;
}

export trait Default {
    fn default(): Self;
}

export fn oorStep(st: u64, inc: u64): u64;
export fn oorOutput(oldstate: u64): u32;
export fn oorAdvanceState(st_in: u64, inc: u64, delta_in: u64): u64;
export fn oorStep128(st: u128, inc: u128): u128;
export fn oorOutput128(oldstate: u128): u64;
export fn oorAdvanceState128(st_in: u128, inc: u128, delta_in: u128): u128;
export class Rand32 {
    st: u64,
    inc: u64,
    fn newInc(seed: u64, inc: u64): Rand32;
    fn new_inc(seed: u64, increment: u64): Rand32;
    fn new(seed: u64): Rand32;
    fn fromState(st: u64, inc: u64): Rand32;
    fn from_state(saved: Rand32State): Rand32;
    fn randU32(_: auto): u32;
    fn rand_u32(_: auto): u32;
    fn randI32(_: auto): i32;
    fn rand_i32(_: auto): i32;
    fn randFloat(_: auto): f32;
    fn rand_float(_: auto): f32;
    fn randBool(_: auto): bool;
    fn randRange(_: auto, start: u32, end: u32): u32;
    fn rand_range(_: auto, range: RangeU32): u32;
    fn randRangeI32(_: auto, start: i32, end: i32): i32;
    fn advance(_: auto, delta: u64);
    fn state(): u64;
    fn statePair(): [2]u64;
    fn savedState(): Rand32State;
    fn eq(other: Rand32): bool;
}

export class Rand64 {
    lo: Rand32,
    hi: Rand32,
    fn new(seed: u64): Rand64;
    fn newInc(seed_lo: u64, seed_hi: u64, inc_lo: u64, inc_hi: u64): Rand64;
    fn fromStatePairs(lo_st: u64, lo_inc: u64, hi_st: u64, hi_inc: u64): Rand64;
    fn randU64(_: auto): u64;
    fn rand_u64(_: auto): u64;
    fn randI64(_: auto): i64;
    fn rand_i64(_: auto): i64;
    fn randFloat(_: auto): f64;
    fn rand_float(_: auto): f64;
    fn randBool(_: auto): bool;
    fn randRange(_: auto, start: u64, end: u64): u64;
    fn rand_range(_: auto, range: RangeU64): u64;
    fn randRangeI64(_: auto, start: i64, end: i64): i64;
    fn advance(_: auto, delta: u64);
    fn state(): [2]u64;
    fn eq(other: Rand64): bool;
}

export class Pcg64 {
    st: u128,
    inc: u128,
    fn new(seed: u128): Pcg64;
    fn newInc(seed: u128, increment: u128): Pcg64;
    fn new_inc(seed: u128, increment: u128): Pcg64;
    fn state(): Rand64State;
    fn fromState(saved: Rand64State): Pcg64;
    fn from_state(saved: Rand64State): Pcg64;
    fn randU64(_: auto): u64;
    fn rand_u64(_: auto): u64;
    fn randI64(_: auto): i64;
    fn rand_i64(_: auto): i64;
    fn randFloat(_: auto): f64;
    fn rand_float(_: auto): f64;
    fn randBool(_: auto): bool;
    fn randRange(_: auto, start: u64, end: u64): u64;
    fn rand_range(_: auto, range: RangeU64): u64;
    fn advance(_: auto, delta: u128);
    fn eq(other: Pcg64): bool;
}

