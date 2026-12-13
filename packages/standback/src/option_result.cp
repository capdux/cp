// standback::option_result — Rust 1.37 - 1.59 Option, ControlFlow, NonZero, mem::take & available_parallelism
const std = @import("std");

/// Non-zero `usize` wrapper (`core::num::NonZeroUsize`).
pub struct NonZeroUsize {
    pub value: usize,

    pub static fn new(val: usize): NonZeroUsize? {
        if (val == 0) return null;
        return .{ .value = val };
    }

    pub fn get(): usize {
        return _.value;
    }

    pub fn isPowerOfTwo(): bool {
        return (_.value & (_.value - 1)) == 0;
    }
}

/// Return an estimate of the default amount of parallelism a program should use
/// (`std::thread::available_parallelism`, Rust 1.59, `src/free/v1_59/available_parallelism.rs`).
pub fn availableParallelism(): NonZeroUsize {
    const count = std.Thread.getCpuCount() catch 1;
    return NonZeroUsize.new(if (count == 0) 1 else count) orelse NonZeroUsize{ .value = 1 };
}

/// Control flow signal for short-circuiting iteration (`core::ops::ControlFlow`, Rust 1.55).
pub fn ControlFlow(comptime B: type, comptime C: type): type {
    return union(enum) {
        const Self = @This();
        continue_val: C,
        break_val: B,

        pub static fn cont(c: C): Self {
            return .{ .continue_val = c };
        }

        pub static fn brk(b: B): Self {
            return .{ .break_val = b };
        }

        pub fn isContinue(): bool {
            return switch (_) {
                .continue_val => true,
                .break_val => false,
            };
        }

        pub fn isBreak(): bool {
            return switch (_) {
                .continue_val => false,
                .break_val => true,
            };
        }

        pub fn continueValue(): C? {
            return switch (_) {
                .continue_val => |c| c,
                .break_val => null,
            };
        }

        pub fn breakValue(): B? {
            return switch (_) {
                .continue_val => null,
                .break_val => |b| b,
            };
        }
    };
}

/// Return `Some(x)` if exactly one of `a` or `b` is non-null, else `null` (`Option::xor`, Rust 1.37).
pub fn optionXorI64(a: i64?, b: i64?): i64? {
    if (a != null and b != null) return null;
    if (va := a) return va;
    return b;
}

/// Return `true` if `opt` holds a value equal to `target` (`Option::contains`, Rust 1.40).
pub fn optionContainsI64(opt: i64?, target: i64): bool {
    if (v := opt) return v == target;
    return false;
}

/// Pair produced by `optionZipI64` (`Option::zip`, Rust 1.46).
pub struct OptionPairI64 {
    pub first: i64,
    pub second: i64,
}

/// Zip two optional `i64` values (`Option::zip`, Rust 1.46).
pub fn optionZipI64(a: i64?, b: i64?): OptionPairI64? {
    const va = a orelse return null;
    const vb = b orelse return null;
    return .{ .first = va, .second = vb };
}

/// Return `Some(val)` if `cond` is `true`, else `null` (`bool::then_some`, Rust 1.62).
pub fn boolThenSomeI64(cond: bool, val: i64): i64? {
    return if (cond) val else null;
}

/// Replace `dest.*` with `default_val` and return the previous value (`core::mem::take`, Rust 1.40).
pub fn memTakeUsize(dest: *usize): usize {
    const prev = dest.*;
    dest.* = 0;
    return prev;
}

/// Replace `dest.*` with `src` and return the previous value (`core::mem::replace`).
pub fn memReplaceUsize(dest: *usize, src: usize): usize {
    const prev = dest.*;
    dest.* = src;
    return prev;
}

/// Swap two `usize` values in place (`core::mem::swap`).
pub fn memSwapUsize(a: *usize, b: *usize) {
    const tmp = a.*;
    a.* = b.*;
    b.* = tmp;
}

/// Inclusive range `[start, end]` helper (`core::ops::RangeInclusive::is_empty`, Rust 1.47).
pub struct RangeInclusiveI64 {
    pub start: i64,
    pub end: i64,

    pub static fn init(start: i64, end: i64): RangeInclusiveI64 {
        return .{ .start = start, .end = end };
    }

    pub fn isEmpty(): bool {
        return _.start > _.end;
    }

    pub fn contains(val: i64): bool {
        return val >= _.start and val <= _.end;
    }

    pub fn len(): u64 {
        if (_.isEmpty()) return 0;
        return @intCast(_.end - _.start + 1);
    }
}
