// Source: crates.io/nodrop@0.1.14 (https://github.com/bluss/arrayvec, MIT/Apache-2.0) | Upstream LOC: 126 -> CP LOC: 137 (108.7%)
// A wrapper type to inhibit drop (destructor), with Flagged and Union variants.

const std = @import("std");

/// State tag mirroring Rust `#[repr(u8)] enum Flag<T> { Alive(T), Dropped(u8) }`.
/// Uses an explicit u8 tag so non-nullable pointer layout optimizations cannot elide it.
pub enum FlagState : u8 {
    Alive = 0,
    Dropped = 1,
}

/// Returns whether type `T` conceptually requires drop handling.
/// Mirrors `nodrop::imp::needs_drop<T>()`.
pub fn typeNeedsDrop(comptime T: type): bool {
    const info = @typeInfo(T);
    return switch (info) {
        .@"struct", .@"union", .@"enum", .array, .pointer, .optional => true,
        else => false,
    };
}

/// A flagged wrapper holding `T` that inhibits automatic destruction when dropped.
///
/// Mirrors `crates.io/nodrop::NoDrop<T>` (default flagged implementation).
/// In CP, `deinit()` marks the slot as `FlagState.Dropped` without invoking any
/// destructor on the inner `T` value, preventing automatic cleanup.
pub struct NoDrop<T> {
    state: FlagState = FlagState.Alive;
    value: T = undefined;
    dropped_pad: u8 = 0;

    /// Create a new `NoDrop<T>` wrapping `value` in the `Alive` state.
    pub static fn new(value: T): NoDrop<T> {
        return NoDrop<T> {
            state: FlagState.Alive,
            value: value,
            dropped_pad: 0,
        };
    }

    /// Returns `true` if the wrapper still holds an active value.
    pub fn isAlive(): bool {
        return _.state == FlagState.Alive;
    }

    /// Extract the inner value and mark this wrapper as dropped (inhibiting any
    /// further drop on this wrapper). Once extracted, the caller owns `T` again.
    pub fn intoInner(*_): T {
        std.debug.assert(_.state == FlagState.Alive);
        const out = _.value;
        _.state = FlagState.Dropped;
        return out;
    }

    /// Borrow the inner value immutably (`Deref`).
    pub fn deref(*_): *const T {
        std.debug.assert(_.state == FlagState.Alive);
        return &_.value;
    }

    /// Borrow the inner value mutably (`DerefMut`).
    pub fn derefMut(*_): *T {
        std.debug.assert(_.state == FlagState.Alive);
        return &_.value;
    }

    /// Return a copy of the inner value by value.
    pub fn get(): T {
        std.debug.assert(_.state == FlagState.Alive);
        return _.value;
    }

    /// Replace the inner value and return the previous value.
    pub fn replace(*_, next_val: T): T {
        std.debug.assert(_.state == FlagState.Alive);
        const prev = _.value;
        _.value = next_val;
        return prev;
    }

    /// Returns whether `T` needs drop handling.
    pub static fn needsDrop(): bool {
        return typeNeedsDrop(T);
    }

    /// Inhibit drop: overwrite the flag state to `Dropped` without running `T`'s destructor.
    pub fn drop(*_) {
        if (typeNeedsDrop(T)) {
            _.state = FlagState.Dropped;
            _.dropped_pad = 0;
        }
    }

    /// Alias for `drop()` compatible with CP `defer` patterns.
    pub fn deinit(*_) {
        _.drop();
    }
}

/// Union-backed zero-overhead variant mirroring `nodrop` with `feature = "use_union"`
/// (`nodrop-union`). Stores `T` directly without a discriminant tag or destructor.
pub struct NoDropUnion<T> {
    storage: T = undefined;

    /// Create a new `NoDropUnion<T>` wrapping `value`.
    pub static fn new(value: T): NoDropUnion<T> {
        return NoDropUnion<T> { storage: value };
    }

    /// Extract the inner value by move/copy.
    pub fn intoInner(): T {
        return _.storage;
    }

    /// Borrow the inner value immutably (`Deref`).
    pub fn deref(*_): *const T {
        return &_.storage;
    }

    /// Borrow the inner value mutably (`DerefMut`).
    pub fn derefMut(*_): *T {
        return &_.storage;
    }

    /// Return the inner value.
    pub fn get(): T {
        return _.storage;
    }

    /// Replace the inner value and return the previous value.
    pub fn replace(*_, next_val: T): T {
        const prev = _.storage;
        _.storage = next_val;
        return prev;
    }
}
