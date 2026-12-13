// konst/src/result.cp — Const Result<T, E> type and combinators.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/result.rs`).

import { Ordering } from "./ordering.cp";

pub struct KonstResult<T, E> {
    is_ok: bool = false;
    ok_val: T = undefined;
    err_val: E = undefined;

    pub static fn ok(v: T): KonstResult<T, E> {
        return KonstResult<T, E>{ is_ok: true, ok_val: v, err_val: undefined };
    }

    pub static fn err(e: E): KonstResult<T, E> {
        return KonstResult<T, E>{ is_ok: false, ok_val: undefined, err_val: e };
    }

    pub fn isOk(): bool { return _.is_ok; }
    pub fn isErr(): bool { return !_.is_ok; }

    pub fn okOpt(): T? {
        if (_.is_ok) { return _.ok_val; }
        return null;
    }

    pub fn errOpt(): E? {
        if (!_.is_ok) { return _.err_val; }
        return null;
    }

    pub fn unwrapOr(default_val: T): T {
        if (_.is_ok) { return _.ok_val; }
        return default_val;
    }

    pub fn unwrapErrOr(default_err: E): E {
        if (!_.is_ok) { return _.err_val; }
        return default_err;
    }

    pub fn orRes(other: KonstResult<T, E>): KonstResult<T, E> {
        if (_.is_ok) { return _; }
        return other;
    }

    pub fn andRes(other: KonstResult<T, E>): KonstResult<T, E> {
        if (_.is_ok) { return other; }
        return _;
    }
}

pub type ResU8 = KonstResult<u8, []const u8>;
pub fn resU8Ok(v: u8): ResU8 { return KonstResult<u8, []const u8>.ok(v); }
pub fn resU8Err(msg: []const u8): ResU8 { return KonstResult<u8, []const u8>.err(msg); }
pub fn resU8Map(r: ResU8, f: fn(u8): u8): ResU8 {
    if (r.is_ok) { return resU8Ok(f(r.ok_val)); }
    return r;
}
pub fn resU8MapOr(r: ResU8, fallback: u8, f: fn(u8): u8): u8 {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resU8AndThen(r: ResU8, f: fn(u8): ResU8): ResU8 {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resU8OrElse(r: ResU8, f: fn([]const u8): ResU8): ResU8 {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resU8IsOkAnd(r: ResU8, pred: fn(u8): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResU16 = KonstResult<u16, []const u8>;
pub fn resU16Ok(v: u16): ResU16 { return KonstResult<u16, []const u8>.ok(v); }
pub fn resU16Err(msg: []const u8): ResU16 { return KonstResult<u16, []const u8>.err(msg); }
pub fn resU16Map(r: ResU16, f: fn(u16): u16): ResU16 {
    if (r.is_ok) { return resU16Ok(f(r.ok_val)); }
    return r;
}
pub fn resU16MapOr(r: ResU16, fallback: u16, f: fn(u16): u16): u16 {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resU16AndThen(r: ResU16, f: fn(u16): ResU16): ResU16 {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resU16OrElse(r: ResU16, f: fn([]const u8): ResU16): ResU16 {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resU16IsOkAnd(r: ResU16, pred: fn(u16): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResU32 = KonstResult<u32, []const u8>;
pub fn resU32Ok(v: u32): ResU32 { return KonstResult<u32, []const u8>.ok(v); }
pub fn resU32Err(msg: []const u8): ResU32 { return KonstResult<u32, []const u8>.err(msg); }
pub fn resU32Map(r: ResU32, f: fn(u32): u32): ResU32 {
    if (r.is_ok) { return resU32Ok(f(r.ok_val)); }
    return r;
}
pub fn resU32MapOr(r: ResU32, fallback: u32, f: fn(u32): u32): u32 {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resU32AndThen(r: ResU32, f: fn(u32): ResU32): ResU32 {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resU32OrElse(r: ResU32, f: fn([]const u8): ResU32): ResU32 {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resU32IsOkAnd(r: ResU32, pred: fn(u32): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResU64 = KonstResult<u64, []const u8>;
pub fn resU64Ok(v: u64): ResU64 { return KonstResult<u64, []const u8>.ok(v); }
pub fn resU64Err(msg: []const u8): ResU64 { return KonstResult<u64, []const u8>.err(msg); }
pub fn resU64Map(r: ResU64, f: fn(u64): u64): ResU64 {
    if (r.is_ok) { return resU64Ok(f(r.ok_val)); }
    return r;
}
pub fn resU64MapOr(r: ResU64, fallback: u64, f: fn(u64): u64): u64 {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resU64AndThen(r: ResU64, f: fn(u64): ResU64): ResU64 {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resU64OrElse(r: ResU64, f: fn([]const u8): ResU64): ResU64 {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resU64IsOkAnd(r: ResU64, pred: fn(u64): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResUsize = KonstResult<usize, []const u8>;
pub fn resUsizeOk(v: usize): ResUsize { return KonstResult<usize, []const u8>.ok(v); }
pub fn resUsizeErr(msg: []const u8): ResUsize { return KonstResult<usize, []const u8>.err(msg); }
pub fn resUsizeMap(r: ResUsize, f: fn(usize): usize): ResUsize {
    if (r.is_ok) { return resUsizeOk(f(r.ok_val)); }
    return r;
}
pub fn resUsizeMapOr(r: ResUsize, fallback: usize, f: fn(usize): usize): usize {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resUsizeAndThen(r: ResUsize, f: fn(usize): ResUsize): ResUsize {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resUsizeOrElse(r: ResUsize, f: fn([]const u8): ResUsize): ResUsize {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resUsizeIsOkAnd(r: ResUsize, pred: fn(usize): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResI8 = KonstResult<i8, []const u8>;
pub fn resI8Ok(v: i8): ResI8 { return KonstResult<i8, []const u8>.ok(v); }
pub fn resI8Err(msg: []const u8): ResI8 { return KonstResult<i8, []const u8>.err(msg); }
pub fn resI8Map(r: ResI8, f: fn(i8): i8): ResI8 {
    if (r.is_ok) { return resI8Ok(f(r.ok_val)); }
    return r;
}
pub fn resI8MapOr(r: ResI8, fallback: i8, f: fn(i8): i8): i8 {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resI8AndThen(r: ResI8, f: fn(i8): ResI8): ResI8 {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resI8OrElse(r: ResI8, f: fn([]const u8): ResI8): ResI8 {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resI8IsOkAnd(r: ResI8, pred: fn(i8): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResI16 = KonstResult<i16, []const u8>;
pub fn resI16Ok(v: i16): ResI16 { return KonstResult<i16, []const u8>.ok(v); }
pub fn resI16Err(msg: []const u8): ResI16 { return KonstResult<i16, []const u8>.err(msg); }
pub fn resI16Map(r: ResI16, f: fn(i16): i16): ResI16 {
    if (r.is_ok) { return resI16Ok(f(r.ok_val)); }
    return r;
}
pub fn resI16MapOr(r: ResI16, fallback: i16, f: fn(i16): i16): i16 {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resI16AndThen(r: ResI16, f: fn(i16): ResI16): ResI16 {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resI16OrElse(r: ResI16, f: fn([]const u8): ResI16): ResI16 {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resI16IsOkAnd(r: ResI16, pred: fn(i16): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResI32 = KonstResult<i32, []const u8>;
pub fn resI32Ok(v: i32): ResI32 { return KonstResult<i32, []const u8>.ok(v); }
pub fn resI32Err(msg: []const u8): ResI32 { return KonstResult<i32, []const u8>.err(msg); }
pub fn resI32Map(r: ResI32, f: fn(i32): i32): ResI32 {
    if (r.is_ok) { return resI32Ok(f(r.ok_val)); }
    return r;
}
pub fn resI32MapOr(r: ResI32, fallback: i32, f: fn(i32): i32): i32 {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resI32AndThen(r: ResI32, f: fn(i32): ResI32): ResI32 {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resI32OrElse(r: ResI32, f: fn([]const u8): ResI32): ResI32 {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resI32IsOkAnd(r: ResI32, pred: fn(i32): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResI64 = KonstResult<i64, []const u8>;
pub fn resI64Ok(v: i64): ResI64 { return KonstResult<i64, []const u8>.ok(v); }
pub fn resI64Err(msg: []const u8): ResI64 { return KonstResult<i64, []const u8>.err(msg); }
pub fn resI64Map(r: ResI64, f: fn(i64): i64): ResI64 {
    if (r.is_ok) { return resI64Ok(f(r.ok_val)); }
    return r;
}
pub fn resI64MapOr(r: ResI64, fallback: i64, f: fn(i64): i64): i64 {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resI64AndThen(r: ResI64, f: fn(i64): ResI64): ResI64 {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resI64OrElse(r: ResI64, f: fn([]const u8): ResI64): ResI64 {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resI64IsOkAnd(r: ResI64, pred: fn(i64): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

pub type ResIsize = KonstResult<isize, []const u8>;
pub fn resIsizeOk(v: isize): ResIsize { return KonstResult<isize, []const u8>.ok(v); }
pub fn resIsizeErr(msg: []const u8): ResIsize { return KonstResult<isize, []const u8>.err(msg); }
pub fn resIsizeMap(r: ResIsize, f: fn(isize): isize): ResIsize {
    if (r.is_ok) { return resIsizeOk(f(r.ok_val)); }
    return r;
}
pub fn resIsizeMapOr(r: ResIsize, fallback: isize, f: fn(isize): isize): isize {
    if (r.is_ok) { return f(r.ok_val); }
    return fallback;
}
pub fn resIsizeAndThen(r: ResIsize, f: fn(isize): ResIsize): ResIsize {
    if (r.is_ok) { return f(r.ok_val); }
    return r;
}
pub fn resIsizeOrElse(r: ResIsize, f: fn([]const u8): ResIsize): ResIsize {
    if (r.is_ok) { return r; }
    return f(r.err_val);
}
pub fn resIsizeIsOkAnd(r: ResIsize, pred: fn(isize): bool): bool {
    if (r.is_ok) { return pred(r.ok_val); }
    return false;
}

