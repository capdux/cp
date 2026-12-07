// Scoped API for taking multiple values from mutable pointers within one scope.
// Tracks active unfilled holes and supports deterministic recovery on drop/error.

const std = @import("std");

/// Represents an unfilled mutable slot that must be filled before its Scope ends.
pub fn Hole(comptime T: type): type {
    return struct {
        active_holes: *usize,
        slot: *T,
        filled: bool,
        recover_fn: (*const fn (): T)?,

        /// Fill the hole with a new value, decrementing the scope's active hole count.
        pub fn fill(*_, value: T) {
            if (_.filled) return;
            _.slot.* = value;
            _.filled = true;
            _.active_holes.* -= 1;
        }

        /// Check whether this hole has already been filled.
        pub fn isFilled(): bool {
            return _.filled;
        }

        /// Drop the hole: if unfilled and a recovery function exists, fill via recovery.
        /// If unfilled and no recovery function exists, leaves active_holes non-zero so
        /// scope verification fails safely.
        pub fn deinit(*_) {
            if (_.filled) return;
            if (rf := _.recover_fn) {
                const recovered = rf();
                _.slot.* = recovered;
                _.filled = true;
                _.active_holes.* -= 1;
            }
        }
    };
}

/// Pair of the taken value and the Hole handle that must be refilled.
pub fn HoleResult(comptime T: type): type {
    return struct {
        value: T,
        hole: Hole(T),
    };
}

/// Scope tracks all active holes taken from mutable pointers within a closure.
pub struct Scope {
    pub active_holes: usize;

    pub static fn init(): Scope {
        return Scope{ active_holes: 0 };
    }

    /// Take a value from `ptr` and return both the value and a Hole with a recovery function.
    pub fn takeOrRecover(
        *_,
        comptime T: type,
        ptr: *T,
        recover: *const fn (): T,
    ): HoleResult(T) {
        if (_.active_holes == std.math.maxInt(usize)) {
            @panic("take-mut: too many active holes");
        }
        _.active_holes += 1;
        const val = ptr.*;
        const H = Hole(T);
        const R = HoleResult(T);
        return R{
            value: val,
            hole: H{
                active_holes: &_.active_holes,
                slot: ptr,
                filled: false,
                recover_fn: recover,
            },
        };
    }

    /// Take a value from `ptr` without a recovery function.
    /// If not filled before scope exit, `verifyEmpty` returns `error.UnfilledHoles`.
    pub fn take(*_, comptime T: type, ptr: *T): HoleResult(T) {
        if (_.active_holes == std.math.maxInt(usize)) {
            @panic("take-mut: too many active holes");
        }
        _.active_holes += 1;
        const val = ptr.*;
        const H = Hole(T);
        const R = HoleResult(T);
        return R{
            value: val,
            hole: H{
                active_holes: &_.active_holes,
                slot: ptr,
                filled: false,
                recover_fn: null,
            },
        };
    }

    /// Return the number of currently unfilled holes in this scope.
    pub fn activeHoles(): usize {
        return _.active_holes;
    }

    /// Verify that all holes taken in this scope have been filled.
    pub fn verifyEmpty(): !void {
        if (_.active_holes != 0) {
            return error.UnfilledHoles;
        }
    }
}

/// Run a scoped callback, verifying all holes are filled upon completion.
pub fn runScope(comptime R: type, body: *const fn (*Scope): !R): !R {
    let s = Scope.init();
    const res = try body(&s);
    try s.verifyEmpty();
    return res;
}
