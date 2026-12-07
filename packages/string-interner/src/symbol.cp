// Symbol types for string-interner (crates.io/string-interner@0.20.0)
const std = @import("std");

/// Error set returned when interning exceeds symbol capacity or allocation fails.
pub const InternerError = error{
    OutOfMemory,
    SymbolOverflow,
    InvalidFormat,
};

/// Symbol that is 16-bit in size, stored as non-zero (`index + 1`).
/// Supports indices `0 ..= 65534` (65,535 distinct symbols).
pub struct SymbolU16 {
    /// Non-zero internal value (`index + 1`).
    pub value: u16,

    /// Create a `SymbolU16` from a raw `u16` index. Returns `null` on overflow (`0xFFFF`).
    pub static fn new(index: u16): SymbolU16? {
        if (index == std.math.maxInt(u16)) return null;
        return SymbolU16 { value: index + 1 };
    }

    /// Create a `SymbolU16` from a `usize` index. Returns `null` if out of bounds.
    pub static fn tryFromUsize(index: usize): SymbolU16? {
        if (index >= @as(usize, std.math.maxInt(u16))) return null;
        return SymbolU16 { value: @as(u16, @intCast(index)) + 1 };
    }

    /// Return the zero-based `usize` index of this symbol.
    pub fn toUsize(): usize {
        return @as(usize, _.value) - 1;
    }

    /// Compare two `SymbolU16` values for equality.
    pub fn eql(other: SymbolU16): bool {
        return _.value == other.value;
    }

    /// Ordering comparison between two `SymbolU16` values.
    pub fn order(other: SymbolU16): std.math.Order {
        return std.math.order(_.value, other.value);
    }
}

/// Symbol that is 32-bit in size, stored as non-zero (`index + 1`).
/// Supports indices `0 ..= 4_294_967_294`.
pub struct SymbolU32 {
    /// Non-zero internal value (`index + 1`).
    pub value: u32,

    /// Create a `SymbolU32` from a raw `u32` index. Returns `null` on overflow (`0xFFFF_FFFF`).
    pub static fn new(index: u32): SymbolU32? {
        if (index == std.math.maxInt(u32)) return null;
        return SymbolU32 { value: index + 1 };
    }

    /// Create a `SymbolU32` from a `usize` index. Returns `null` if out of bounds.
    pub static fn tryFromUsize(index: usize): SymbolU32? {
        if (index >= @as(usize, std.math.maxInt(u32))) return null;
        return SymbolU32 { value: @as(u32, @intCast(index)) + 1 };
    }

    /// Return the zero-based `usize` index of this symbol.
    pub fn toUsize(): usize {
        return @as(usize, _.value) - 1;
    }

    /// Compare two `SymbolU32` values for equality.
    pub fn eql(other: SymbolU32): bool {
        return _.value == other.value;
    }

    /// Ordering comparison between two `SymbolU32` values.
    pub fn order(other: SymbolU32): std.math.Order {
        return std.math.order(_.value, other.value);
    }
}

/// Symbol that is pointer-sized (`usize`), stored as non-zero (`index + 1`).
pub struct SymbolUsize {
    /// Non-zero internal value (`index + 1`).
    pub value: usize,

    /// Create a `SymbolUsize` from a raw `usize` index. Returns `null` on `maxInt(usize)`.
    pub static fn new(index: usize): SymbolUsize? {
        if (index == std.math.maxInt(usize)) return null;
        return SymbolUsize { value: index + 1 };
    }

    /// Create a `SymbolUsize` from a `usize` index. Returns `null` if out of bounds.
    pub static fn tryFromUsize(index: usize): SymbolUsize? {
        return SymbolUsize.new(index);
    }

    /// Return the zero-based `usize` index of this symbol.
    pub fn toUsize(): usize {
        return _.value - 1;
    }

    /// Compare two `SymbolUsize` values for equality.
    pub fn eql(other: SymbolUsize): bool {
        return _.value == other.value;
    }

    /// Ordering comparison between two `SymbolUsize` values.
    pub fn order(other: SymbolUsize): std.math.Order {
        return std.math.order(_.value, other.value);
    }
}

/// The symbol type used by default (`SymbolU32`).
pub const DefaultSymbol = SymbolU32;

/// Convert a `usize` index to symbol type `S`, returning `InternerError.SymbolOverflow`
/// if the index cannot be represented by `S`.
pub fn expectValidSymbol(comptime S: type, index: usize) -> InternerError!S {
    return S.tryFromUsize(index) ?? return InternerError.SymbolOverflow;
}

/// Helper to convert any symbol type `S` back to `usize`.
pub fn symbolToUsize(comptime S: type, sym: S): usize {
    return sym.toUsize();
}

/// Entry yielded by backend and interner iterators.
pub fn SymbolEntry(comptime S: type): type {
    return struct {
        pub symbol: S,
        pub str: []const u8,
    };
}
