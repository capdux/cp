// Core FST primitives: VERSION, CompiledAddr, Output, Transition, Bound.
// Mirrors fst/src/raw/mod.rs core value types.
const std = @import("std");

/// Binary FST format version (v3, with Castagnoli CRC32C checksum).
pub const VERSION: u64 = 3;

/// Sentinel address for the unique empty final state (no transitions, is_final = true).
pub const EMPTY_ADDRESS: usize = 0;

/// Sentinel address representing an invalid/missing state.
pub const NONE_ADDRESS: usize = 1;

/// Type alias for node addresses inside a serialized FST byte buffer.
pub type CompiledAddr = usize;

/// Type alias for user-defined FST type tags stored in header bytes 8..16.
pub type FstType = u64;

/// An output value associated with an FST transition or final state.
/// Outputs form a tropical-like monoid under `prefix` (min), `sub` (-), and `cat` (+).
pub struct Output {
    pub val: u64,

    pub static fn zero(): Output {
        return Output { val: 0 };
    }

    pub static fn new(v: u64): Output {
        return Output { val: v };
    }

    pub fn value(): u64 {
        return _.val;
    }

    pub fn isZero(): bool {
        return _.val == 0;
    }

    /// Longest common prefix of two outputs (`min(self, other)`).
    pub fn prefix(other: Output): Output {
        return Output { val: @min(_.val, other.val) };
    }

    /// Subtracts a prefix output (`self - other`).
    pub fn sub(other: Output): Output {
        std.debug.assert(_.val >= other.val);
        return Output { val: _.val - other.val };
    }

    /// Concatenates two outputs (`self + other`).
    pub fn cat(other: Output): Output {
        return Output { val: _.val + other.val };
    }

    pub fn eql(other: Output): bool {
        return _.val == other.val;
    }

    pub fn cmp(other: Output): std.math.Order {
        return std.math.order(_.val, other.val);
    }
}

/// A transition from one FST node to another on input byte `inp`, emitting `out`.
pub struct Transition {
    pub inp: u8,
    pub out: Output,
    pub addr: CompiledAddr,

    pub static fn new(inp: u8, out: Output, addr: CompiledAddr): Transition {
        return Transition { inp: inp, out: out, addr: addr };
    }

    pub fn eql(other: Transition): bool {
        return _.inp == other.inp && _.out.val == other.out.val && _.addr == other.addr;
    }
}

/// Range bound kind for FST range queries (`ge`, `gt`, `le`, `lt`).
pub enum BoundKind {
    Unbounded,
    Included,
    Excluded,
}

/// An owned or borrowed range bound for streaming FST queries.
pub struct Bound {
    pub kind: BoundKind,
    pub key: []const u8,

    pub static fn unbounded(): Bound {
        return Bound { kind: .Unbounded, key: "" };
    }

    pub static fn included(k: []const u8): Bound {
        return Bound { kind: .Included, key: k };
    }

    pub static fn excluded(k: []const u8): Bound {
        return Bound { kind: .Excluded, key: k };
    }

    pub fn isUnbounded(): bool {
        return _.kind == .Unbounded;
    }

    pub fn isIncluded(): bool {
        return _.kind == .Included;
    }

    pub fn isExcluded(): bool {
        return _.kind == .Excluded;
    }

    pub fn isEmpty(): bool {
        return _.kind != .Unbounded && _.key.len == 0;
    }

    /// Returns true if `inp` exceeds this upper bound.
    pub fn exceededBy(inp: []const u8): bool {
        return switch (_.kind) {
            .Unbounded => false,
            .Included => std.mem.order(u8, inp, _.key) == .gt,
            .Excluded => std.mem.order(u8, inp, _.key) != .lt,
        };
    }

    /// Returns true if `inp` satisfies this lower bound.
    pub fn satisfiedLowerBy(inp: []const u8): bool {
        return switch (_.kind) {
            .Unbounded => true,
            .Included => std.mem.order(u8, inp, _.key) != .lt,
            .Excluded => std.mem.order(u8, inp, _.key) == .gt,
        };
    }
}

/// A key-value pair yielded by FST streams.
pub struct StreamItem {
    pub key: []const u8,
    pub output: Output,

    pub fn value(): u64 {
        return _.output.val;
    }
}
