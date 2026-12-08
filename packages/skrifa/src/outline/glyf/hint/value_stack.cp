// TrueType hinting VM 32-bit signed integer value stack.
//
// Ported from `skrifa::outline::glyf::hint::value_stack` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { HintError } from "../../error.cp";

// ============================================================================
// ValueStack
// ============================================================================

/// Default maximum stack depth when `maxp.maxStackElements` is small or absent.
pub const DEFAULT_VALUE_STACK_CAP: usize = 512;

/// TrueType hinting VM value stack holding 32-bit signed integers (which
/// represent plain integers, `F26Dot6` coordinates, `F2Dot14` unit vectors,
/// point indices, CVT indices, etc.).
pub struct ValueStack {
    values: std.ArrayListUnmanaged(i32),
    allocator: std.mem.Allocator,
    maxDepth: usize,
    isPedantic: bool,

    /// Creates a new `ValueStack` with the given maximum depth.
    pub static fn init(allocator: std.mem.Allocator, maxDepth: usize, isPedantic: bool): ValueStack {
        const cap = @max(maxDepth, 64);
        return ValueStack {
            .values = std.ArrayListUnmanaged(i32).empty,
            .allocator = allocator,
            .maxDepth = cap,
            .isPedantic = isPedantic,
        };
    }

    /// Releases heap memory owned by the value stack.
    pub fn deinit(*_) {
        _.values.deinit(_.allocator);
    }

    /// Clears all elements from the stack while retaining capacity.
    pub fn clear(*_) {
        _.values.clearRetainingCapacity();
    }

    /// Returns the number of elements currently on the stack.
    pub fn len(): usize {
        return _.values.items.len;
    }

    /// Returns true if the stack is empty.
    pub fn isEmpty(): bool {
        return _.values.items.len == 0;
    }

    /// Returns a read-only slice of the current stack contents (bottom to top).
    pub fn slice(): []const i32 {
        return _.values.items;
    }

    /// Pushes `value` onto the top of the stack.
    pub fn push(*_, value: i32): void! {
        if (_.values.items.len >= _.maxDepth) {
            return HintError.ValueStackOverflow;
        }
        _.values.append(_.allocator, value) catch return HintError.OutOfMemory;
    }

    /// Pops and returns the top value from the stack.
    /// In non-pedantic mode (FreeType compatibility), underflow returns `0`.
    pub fn pop(*_): i32! {
        if (_.values.items.len == 0) {
            if (_.isPedantic) return HintError.ValueStackUnderflow;
            return 0;
        }
        return _.values.pop().?;
    }

    /// Pops a value as a `usize` (returning error if negative in pedantic mode).
    pub fn popUsize(*_): usize! {
        const v = try _.pop();
        if (v < 0) {
            if (_.isPedantic) return HintError.InvalidPointIndex;
            return 0;
        }
        return @intCast(v);
    }

    /// Peeks the top value without popping, or `null` if empty.
    pub fn peek(): i32? {
        if (_.values.items.len == 0) return null;
        return _.values.items[_.values.items.len - 1];
    }

    /// `DUP` (0x20): duplicates the top element.
    pub fn dup(*_): void! {
        const v = _.peek() orelse {
            if (_.isPedantic) return HintError.ValueStackUnderflow;
            try _.push(0);
            return;
        };
        try _.push(v);
    }

    /// `SWAP` (0x23): swaps the top two elements.
    pub fn swap(*_): void! {
        const n = _.values.items.len;
        if (n < 2) {
            if (_.isPedantic) return HintError.ValueStackUnderflow;
            return;
        }
        const tmp = _.values.items[n - 1];
        _.values.items[n - 1] = _.values.items[n - 2];
        _.values.items[n - 2] = tmp;
    }

    /// `DEPTH` (0x24): pushes the current stack depth onto the stack.
    pub fn pushDepth(*_): void! {
        try _.push(@intCast(_.values.items.len));
    }

    /// `CINDEX` (0x25): pops 1-based index `k` and copies the `k`-th element from
    /// the top onto the top of the stack.
    pub fn copyIndex(*_): void! {
        const k = try _.pop();
        if (k <= 0) {
            if (_.isPedantic) return HintError.ValueStackUnderflow;
            try _.push(0);
            return;
        }
        const ku: usize = @intCast(k);
        if (ku > _.values.items.len) {
            if (_.isPedantic) return HintError.ValueStackUnderflow;
            try _.push(0);
            return;
        }
        const val = _.values.items[_.values.items.len - ku];
        try _.push(val);
    }

    /// `MINDEX` (0x26): pops 1-based index `k` and moves the `k`-th element from
    /// the top to the top of the stack.
    pub fn moveIndex(*_): void! {
        const k = try _.pop();
        if (k <= 0) {
            if (_.isPedantic) return HintError.ValueStackUnderflow;
            return;
        }
        const ku: usize = @intCast(k);
        if (ku > _.values.items.len) {
            if (_.isPedantic) return HintError.ValueStackUnderflow;
            return;
        }
        if (ku == 1) return;
        const idx = _.values.items.len - ku;
        const val = _.values.items[idx];
        let i = idx;
        while (i + 1 < _.values.items.len) : (i += 1) {
            _.values.items[i] = _.values.items[i + 1];
        }
        _.values.items[_.values.items.len - 1] = val;
    }

    /// `ROLL` (0x8A): rolls the top three stack elements (`a b c -> b c a`).
    pub fn roll(*_): void! {
        const n = _.values.items.len;
        if (n < 3) {
            if (_.isPedantic) return HintError.ValueStackUnderflow;
            return;
        }
        const a = _.values.items[n - 3];
        const b = _.values.items[n - 2];
        const c = _.values.items[n - 1];
        _.values.items[n - 3] = b;
        _.values.items[n - 2] = c;
        _.values.items[n - 1] = a;
    }
}
