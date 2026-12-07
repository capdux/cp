// Source: crates.io/take_mut@0.2.2 (https://github.com/Sgeo/take_mut, MIT) | Upstream LOC: 217 -> CP LOC: 206 (94.9%)
// Take ownership of a T from a mutable pointer temporarily, transforming or recovering it.

import * as scoped_mod from "./scoped.cp";
pub const Scope = scoped_mod.Scope;
pub const Hole = scoped_mod.Hole;
pub const HoleResult = scoped_mod.HoleResult;
pub const runScope = scoped_mod.runScope;

/// Take `T` out of `ptr`, pass it to `transform`, and write the returned `T` back into `ptr`.
pub fn take(comptime T: type, ptr: *T, transform: *const fn (T): T) {
    const old_val = ptr.*;
    const new_val = transform(old_val);
    ptr.* = new_val;
}

/// Context-carrying variant of `take` allowing stateful transformations without closures.
pub fn takeWithCtx(
    comptime T: type,
    comptime Ctx: type,
    ptr: *T,
    ctx: Ctx,
    transform: *const fn (Ctx, T): T,
) {
    const old_val = ptr.*;
    const new_val = transform(ctx, old_val);
    ptr.* = new_val;
}

/// Take `T` out of `ptr` and run fallible `transform`.
/// If `transform` returns an error, invoke `recover` to restore a valid `T` into `ptr`
/// before propagating the original error.
pub fn takeOrRecover(
    comptime T: type,
    ptr: *T,
    recover: *const fn (): T,
    transform: *const fn (T): !T,
): !void {
    const old_val = ptr.*;
    errdefer {
        ptr.* = recover();
    }
    const new_val = try transform(old_val);
    ptr.* = new_val;
}

/// Context-carrying variant of `takeOrRecover`.
pub fn takeOrRecoverWithCtx(
    comptime T: type,
    comptime Ctx: type,
    ptr: *T,
    ctx: Ctx,
    recover: *const fn (Ctx): T,
    transform: *const fn (Ctx, T): !T,
): !void {
    const old_val = ptr.*;
    errdefer {
        ptr.* = recover(ctx);
    }
    const new_val = try transform(ctx, old_val);
    ptr.* = new_val;
}

/// Replace the value at `ptr` with `new_val` and return the previous value.
pub fn replace(comptime T: type, ptr: *T, new_val: T): T {
    const old_val = ptr.*;
    ptr.* = new_val;
    return old_val;
}

/// Take `T` out of `ptr`, transform it into `T` plus an auxiliary result `R`,
/// write the new `T` back into `ptr`, and return `R`.
pub fn takeReturning(
    comptime T: type,
    comptime R: type,
    ptr: *T,
    transform: *const fn (T): struct { next: T, result: R },
): R {
    const old_val = ptr.*;
    const pair = transform(old_val);
    ptr.* = pair.next;
    return pair.result;
}
