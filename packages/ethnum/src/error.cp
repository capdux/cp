// Error types for `ethnum` parsing, conversion, formatting, and serialization.
// Mirrors `crates.io/ethnum@1.5.3/src/error.rs`.

/// Ordering result for comparing two 256-bit integers.
pub enum Ordering {
    Less,
    Equal,
    Greater,

    pub fn isLt(): bool {
        return _ == Ordering.Less;
    }

    pub fn isEq(): bool {
        return _ == Ordering.Equal;
    }

    pub fn isGt(): bool {
        return _ == Ordering.Greater;
    }

    pub fn reverse(): Ordering {
        return switch (_) {
            .Less => Ordering.Greater,
            .Equal => Ordering.Equal,
            .Greater => Ordering.Less,
        };
    }
}

/// Specific reason why integer string parsing failed (mirrors `core::num::IntErrorKind`).
pub enum IntErrorKind {
    /// Input string was empty (or contained only a sign/prefix with no digits).
    Empty,
    /// Input contained a character that is not a valid digit in the selected radix.
    InvalidDigit,
    /// Parsed value exceeded the maximum representable value for the target type.
    PosOverflow,
    /// Parsed value was below the minimum representable value for the target type.
    NegOverflow,
    /// Value was zero when a non-zero integer was required.
    Zero,
    /// Provided radix was outside the supported range `2..=36`.
    InvalidRadix,

    /// Human-readable description matching Rust `ParseIntError::Display`.
    pub fn description(): []const u8 {
        return switch (_) {
            .Empty => "cannot parse integer from empty string",
            .InvalidDigit => "invalid digit found in string",
            .PosOverflow => "number too large to fit in target type",
            .NegOverflow => "number too small to fit in target type",
            .Zero => "number would be zero for non-zero type",
            .InvalidRadix => "radix must be in the range 2..=36",
        };
    }
}

/// Error set for 256-bit integer string parsing (`ethnum::ParseIntError`).
pub const ParseIntError = error{
    Empty,
    InvalidDigit,
    PosOverflow,
    NegOverflow,
    Zero,
    InvalidRadix,
};

/// Convert an `IntErrorKind` into the corresponding `ParseIntError` (`ethnum::error::pie`).
pub fn pie(kind: IntErrorKind): ParseIntError {
    return switch (kind) {
        .Empty => ParseIntError.Empty,
        .InvalidDigit => ParseIntError.InvalidDigit,
        .PosOverflow => ParseIntError.PosOverflow,
        .NegOverflow => ParseIntError.NegOverflow,
        .Zero => ParseIntError.Zero,
        .InvalidRadix => ParseIntError.InvalidRadix,
    };
}

/// Convert a `ParseIntError` back into its `IntErrorKind`.
pub fn parseErrorKind(err: ParseIntError): IntErrorKind {
    return switch (err) {
        ParseIntError.Empty => IntErrorKind.Empty,
        ParseIntError.InvalidDigit => IntErrorKind.InvalidDigit,
        ParseIntError.PosOverflow => IntErrorKind.PosOverflow,
        ParseIntError.NegOverflow => IntErrorKind.NegOverflow,
        ParseIntError.Zero => IntErrorKind.Zero,
        ParseIntError.InvalidRadix => IntErrorKind.InvalidRadix,
    };
}

/// Error set for fallible narrowing/signedness integer conversions (`TryFromIntError`).
pub const TryFromIntError = error{
    OutOfRange,
};

/// Error set for buffer formatting operations.
pub const FormatError = error{
    BufferTooSmall,
    InvalidRadix,
    OutOfMemory,
};

/// Error set for `ethnum::serde` encoding and decoding helpers.
pub const SerdeError = error{
    BufferTooSmall,
    InvalidLength,
    InvalidPrefix,
    InvalidHex,
    InvalidDecimal,
    Overflow,
    Underflow,
    EmptyInput,
    OutOfMemory,
};

/// Result pair returned by `overflowing_*` operations.
pub fn OverflowResult(comptime T: type): type {
    return struct {
        value: T,
        overflow: bool,
    };
}

/// Result pair returned by `divRem` / `divRemEuclid` operations.
pub fn DivRemResult(comptime T: type): type {
    return struct {
        quot: T,
        rem: T,
    };
}

/// Result triple returned by `overflowingDivRem` / `overflowingDivRemEuclid` operations.
pub fn OverflowDivRemResult(comptime T: type): type {
    return struct {
        quot: T,
        rem: T,
        overflow: bool,
    };
}

/// Result pair returned by `wideningMul` (low 256 bits, high 256 bits).
pub fn WideningMulResult(comptime T: type): type {
    return struct {
        low: T,
        high: T,
    };
}

/// Result pair returned by `carryingAdd` / `borrowingSub`.
pub fn CarryResult(comptime T: type): type {
    return struct {
        value: T,
        carry: bool,
    };
}
