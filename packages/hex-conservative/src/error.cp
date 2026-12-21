// packages/hex-conservative/src/error.cp
// 1:1 port of hex-conservative 1.3.0 `src/error.rs`

const std = @import("std");

/// Invalid hex character error.
///
/// Returned when hex decoding encounters a byte that is not in `[0-9a-fA-F]`.
pub struct InvalidCharError {
    /// The invalid character byte.
    pub invalid: u8,
    /// The 0-based byte position of the invalid character.
    pub pos: usize,

    /// Construct a new `InvalidCharError`.
    pub static fn init(invalid: u8, pos: usize): InvalidCharError {
        return InvalidCharError {
            invalid: invalid,
            pos: pos,
        };
    }

    /// Returns the invalid character byte.
    pub fn invalidChar(): u8 {
        return _.invalid;
    }

    /// Returns the 0-based byte position of the invalid character.
    pub fn position(): usize {
        return _.pos;
    }

    /// Adds `by_bytes` to all character positions stored inside.
    ///
    /// Useful when parsing a larger string consisting of multiple hex sub-strings so callers
    /// can report the exact position relative to the start of the entire input.
    pub fn offset(by_bytes: usize): InvalidCharError {
        return InvalidCharError {
            invalid: _.invalid,
            pos: _.pos + by_bytes,
        };
    }

    /// Equality comparison.
    pub fn eq(other: InvalidCharError): bool {
        return _.invalid == other.invalid && _.pos == other.pos;
    }

    /// Formats the error message using 1-based ordinal position (e.g., "the 1st character, 'g', is not a valid hex digit").
    pub fn toDisplayString(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        try out.appendSlice(alloc, "the ");
        if (_.pos == 0) {
            try out.appendSlice(alloc, "1st");
        } else if (_.pos == 1) {
            try out.appendSlice(alloc, "2nd");
        } else if (_.pos == 2) {
            try out.appendSlice(alloc, "3rd");
        } else {
            const ord = try std.fmt.allocPrint(alloc, "{d}th", .{_.pos + 1});
            defer { unsafe { alloc.free(ord); } }
            try out.appendSlice(alloc, ord);
        }

        try out.appendSlice(alloc, " character, ");

        const c = _.invalid;
        if (c < 128) {
            try out.append(alloc, '\'');
            if (c == '\t') {
                try out.appendSlice(alloc, "\\t");
            } else if (c == '\r') {
                try out.appendSlice(alloc, "\\r");
            } else if (c == '\n') {
                try out.appendSlice(alloc, "\\n");
            } else if (c == '\\') {
                try out.appendSlice(alloc, "\\\\");
            } else if (c == '\'') {
                try out.appendSlice(alloc, "\\'");
            } else if (c >= 0x20 && c <= 0x7E) {
                try out.append(alloc, c);
            } else {
                const esc = try std.fmt.allocPrint(alloc, "\\x{x:0>2}", .{c});
                defer { unsafe { alloc.free(esc); } }
                try out.appendSlice(alloc, esc);
            }
            try out.append(alloc, '\'');
        } else {
            const hex_s = try std.fmt.allocPrint(alloc, "0x{x:0>2}", .{c});
            defer { unsafe { alloc.free(hex_s); } }
            try out.appendSlice(alloc, hex_s);
        }

        try out.appendSlice(alloc, ", is not a valid hex digit");
        return out.toOwnedSlice(alloc);
    }
}

/// Purported hex string had odd length.
pub struct OddLengthStringError {
    /// The odd length of the input string.
    pub len: usize,

    /// Construct a new `OddLengthStringError`.
    pub static fn init(len: usize): OddLengthStringError {
        return OddLengthStringError { len: len };
    }

    /// Returns the odd length of the input string.
    pub fn length(): usize {
        return _.len;
    }

    /// Equality comparison.
    pub fn eq(other: OddLengthStringError): bool {
        return _.len == other.len;
    }

    /// Formats the error message.
    pub fn toDisplayString(alloc: std.mem.Allocator): ![]u8 {
        if (_.len == 1) {
            return unsafe { alloc.dupe(u8, "the hex string is 1 byte long which is not an even number") };
        }
        return std.fmt.allocPrint(
            alloc,
            "the hex string is {d} bytes long which is not an even number",
            .{_.len},
        );
    }
}

/// Tried to parse fixed-length hash from a string with the wrong length.
pub struct InvalidLengthError {
    /// The expected length (in hex bytes/chars, always even).
    pub expected: usize,
    /// The invalid length actually passed.
    pub invalid: usize,

    /// Construct a new `InvalidLengthError`.
    pub static fn init(expected: usize, invalid: usize): InvalidLengthError {
        return InvalidLengthError {
            expected: expected,
            invalid: invalid,
        };
    }

    /// Returns the expected length.
    ///
    /// Note that this represents both the number of bytes and the number of characters that need
    /// to be passed into the decoder, since hex digits are ASCII and always 1-byte long.
    pub fn expectedLength(): usize {
        return _.expected;
    }

    /// Returns the number of *hex bytes* passed to the hex decoder.
    pub fn invalidLength(): usize {
        return _.invalid;
    }

    /// Equality comparison.
    pub fn eq(other: InvalidLengthError): bool {
        return _.expected == other.expected && _.invalid == other.invalid;
    }

    /// Formats the error message.
    pub fn toDisplayString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "the hex string is {d} bytes long but exactly {d} bytes were required",
            .{ _.invalid, _.expected },
        );
    }
}

/// Discriminator tag for `DecodeVariableLengthBytesError`.
pub enum DecodeVariableLengthErrorKind {
    /// Non-hexadecimal character.
    InvalidChar,
    /// Purported hex string had odd (not even) length.
    OddLengthString,
}

/// Error returned when hex decoding a hex string with variable length.
///
/// This represents the first error encountered during decoding.
/// Differs from `DecodeFixedLengthBytesError` in that the number of bytes is only known at run time.
pub struct DecodeVariableLengthBytesError {
    /// Error variant kind.
    pub kind: DecodeVariableLengthErrorKind,
    /// Payload when `kind == InvalidChar`.
    pub invalid_char: InvalidCharError,
    /// Payload when `kind == OddLengthString`.
    pub odd_length: OddLengthStringError,

    /// Construct from `InvalidCharError`.
    pub static fn fromInvalidChar(e: InvalidCharError): DecodeVariableLengthBytesError {
        return DecodeVariableLengthBytesError {
            kind: DecodeVariableLengthErrorKind.InvalidChar,
            invalid_char: e,
            odd_length: OddLengthStringError.init(0),
        };
    }

    /// Construct from `OddLengthStringError`.
    pub static fn fromOddLength(e: OddLengthStringError): DecodeVariableLengthBytesError {
        return DecodeVariableLengthBytesError {
            kind: DecodeVariableLengthErrorKind.OddLengthString,
            invalid_char: InvalidCharError.init(0, 0),
            odd_length: e,
        };
    }

    /// Returns true if this is an `InvalidChar` error.
    pub fn isInvalidChar(): bool {
        return _.kind == DecodeVariableLengthErrorKind.InvalidChar;
    }

    /// Returns true if this is an `OddLengthString` error.
    pub fn isOddLength(): bool {
        return _.kind == DecodeVariableLengthErrorKind.OddLengthString;
    }

    /// Adds `by_bytes` to all character positions stored inside.
    pub fn offset(by_bytes: usize): DecodeVariableLengthBytesError {
        if (_.kind == DecodeVariableLengthErrorKind.InvalidChar) {
            return DecodeVariableLengthBytesError.fromInvalidChar(_.invalid_char.offset(by_bytes));
        }
        return DecodeVariableLengthBytesError.fromOddLength(_.odd_length);
    }

    /// Equality comparison.
    pub fn eq(other: DecodeVariableLengthBytesError): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == DecodeVariableLengthErrorKind.InvalidChar) {
            return _.invalid_char.eq(other.invalid_char);
        }
        return _.odd_length.eq(other.odd_length);
    }

    /// Formats the error message (including underlying source cause).
    pub fn toDisplayString(alloc: std.mem.Allocator): ![]u8 {
        if (_.kind == DecodeVariableLengthErrorKind.InvalidChar) {
            const inner = try _.invalid_char.toDisplayString(alloc);
            defer { unsafe { alloc.free(inner); } }
            return std.fmt.allocPrint(alloc, "failed to decode hex: {s}", .{inner});
        }
        const inner = try _.odd_length.toDisplayString(alloc);
        defer { unsafe { alloc.free(inner); } }
        return std.fmt.allocPrint(alloc, "failed to decode hex: {s}", .{inner});
    }
}

/// Discriminator tag for `DecodeFixedLengthBytesError`.
pub enum DecodeFixedLengthErrorKind {
    /// Non-hexadecimal character.
    InvalidChar,
    /// Tried to parse fixed-length hash from a string with the wrong length.
    InvalidLength,
}

/// Error returned when hex decoding bytes whose length is known at compile time.
///
/// Differs from `DecodeVariableLengthBytesError` in that the number of bytes is known at compile time.
pub struct DecodeFixedLengthBytesError {
    /// Error variant kind.
    pub kind: DecodeFixedLengthErrorKind,
    /// Payload when `kind == InvalidChar`.
    pub invalid_char: InvalidCharError,
    /// Payload when `kind == InvalidLength`.
    pub invalid_length: InvalidLengthError,

    /// Construct from `InvalidCharError`.
    pub static fn fromInvalidChar(e: InvalidCharError): DecodeFixedLengthBytesError {
        return DecodeFixedLengthBytesError {
            kind: DecodeFixedLengthErrorKind.InvalidChar,
            invalid_char: e,
            invalid_length: InvalidLengthError.init(0, 0),
        };
    }

    /// Construct from `InvalidLengthError`.
    pub static fn fromInvalidLength(e: InvalidLengthError): DecodeFixedLengthBytesError {
        return DecodeFixedLengthBytesError {
            kind: DecodeFixedLengthErrorKind.InvalidLength,
            invalid_char: InvalidCharError.init(0, 0),
            invalid_length: e,
        };
    }

    /// Returns true if this is an `InvalidChar` error.
    pub fn isInvalidChar(): bool {
        return _.kind == DecodeFixedLengthErrorKind.InvalidChar;
    }

    /// Returns true if this is an `InvalidLength` error.
    pub fn isInvalidLength(): bool {
        return _.kind == DecodeFixedLengthErrorKind.InvalidLength;
    }

    /// Adds `by_bytes` to all character positions stored inside.
    pub fn offset(by_bytes: usize): DecodeFixedLengthBytesError {
        if (_.kind == DecodeFixedLengthErrorKind.InvalidChar) {
            return DecodeFixedLengthBytesError.fromInvalidChar(_.invalid_char.offset(by_bytes));
        }
        return DecodeFixedLengthBytesError.fromInvalidLength(_.invalid_length);
    }

    /// Equality comparison.
    pub fn eq(other: DecodeFixedLengthBytesError): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == DecodeFixedLengthErrorKind.InvalidChar) {
            return _.invalid_char.eq(other.invalid_char);
        }
        return _.invalid_length.eq(other.invalid_length);
    }

    /// Formats the error message (including underlying source cause).
    pub fn toDisplayString(alloc: std.mem.Allocator): ![]u8 {
        if (_.kind == DecodeFixedLengthErrorKind.InvalidChar) {
            const inner = try _.invalid_char.toDisplayString(alloc);
            defer { unsafe { alloc.free(inner); } }
            return std.fmt.allocPrint(alloc, "failed to parse hex: {s}", .{inner});
        }
        const inner = try _.invalid_length.toDisplayString(alloc);
        defer { unsafe { alloc.free(inner); } }
        return std.fmt.allocPrint(alloc, "failed to parse hex: {s}", .{inner});
    }
}
