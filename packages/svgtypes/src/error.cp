// Copyright 2018 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2 (`src/error.rs`).

const std = @import("std");

/// Error set for SVG parsing operations.
pub err SvgError {
    /// An input data ended earlier than expected.
    UnexpectedEndOfStream,
    /// An input text contains unknown data.
    UnexpectedData,
    /// A provided string doesn't have valid data.
    InvalidValue,
    /// An invalid CSS ident.
    InvalidIdent,
    /// An invalid/unexpected character.
    InvalidChar,
    /// An unexpected string instead of an expected token.
    InvalidString,
    /// An invalid number.
    InvalidNumber,
}

/// Discriminant kind for rich `ParseError` diagnostics matching upstream `svgtypes::Error`.
pub enum ParseErrorKind {
    /// An input data ended earlier than expected.
    UnexpectedEndOfStream,
    /// An input text contains unknown data at a 1-based char position.
    UnexpectedData,
    /// A provided string doesn't have valid data.
    InvalidValue,
    /// An invalid CSS ident.
    InvalidIdent,
    /// An invalid/unexpected character at a 1-based char position.
    InvalidChar,
    /// An unexpected string at a 1-based char position.
    InvalidString,
    /// An invalid number at a 1-based char position.
    InvalidNumber,
}

/// Rich diagnostic error structure matching upstream `svgtypes::Error` variants and Display messages.
pub struct ParseError {
    kind: ParseErrorKind;
    pos: usize;
    actual_char: u8;
    expected_char: u8;
    actual_str: []const u8;
    expected_str: []const u8;

    /// Constructs `UnexpectedEndOfStream`.
    pub static fn unexpectedEndOfStream(): ParseError {
        return ParseError {
            kind: .UnexpectedEndOfStream,
            pos: 0,
            actual_char: 0,
            expected_char: 0,
            actual_str: "",
            expected_str: "",
        };
    }

    /// Constructs `UnexpectedData(pos)`.
    pub static fn unexpectedData(pos: usize): ParseError {
        return ParseError {
            kind: .UnexpectedData,
            pos: pos,
            actual_char: 0,
            expected_char: 0,
            actual_str: "",
            expected_str: "",
        };
    }

    /// Constructs `InvalidValue`.
    pub static fn invalidValue(): ParseError {
        return ParseError {
            kind: .InvalidValue,
            pos: 0,
            actual_char: 0,
            expected_char: 0,
            actual_str: "",
            expected_str: "",
        };
    }

    /// Constructs `InvalidIdent`.
    pub static fn invalidIdent(): ParseError {
        return ParseError {
            kind: .InvalidIdent,
            pos: 0,
            actual_char: 0,
            expected_char: 0,
            actual_str: "",
            expected_str: "",
        };
    }

    /// Constructs `InvalidChar(actual, expected, pos)`.
    pub static fn invalidChar(actual: u8, expected: u8, pos: usize): ParseError {
        return ParseError {
            kind: .InvalidChar,
            pos: pos,
            actual_char: actual,
            expected_char: expected,
            actual_str: "",
            expected_str: "",
        };
    }

    /// Constructs `InvalidString(actual, expected, pos)`.
    pub static fn invalidString(actual: []const u8, expected: []const u8, pos: usize): ParseError {
        return ParseError {
            kind: .InvalidString,
            pos: pos,
            actual_char: 0,
            expected_char: 0,
            actual_str: actual,
            expected_str: expected,
        };
    }

    /// Constructs `InvalidNumber(pos)`.
    pub static fn invalidNumber(pos: usize): ParseError {
        return ParseError {
            kind: .InvalidNumber,
            pos: pos,
            actual_char: 0,
            expected_char: 0,
            actual_str: "",
            expected_str: "",
        };
    }

    /// Returns the human-readable description matching `core::error::Error::description`.
    pub fn description(): []const u8 {
        return "an SVG data parsing error";
    }

    /// Formats the error matching upstream `core::fmt::Display`.
    pub fn toDisplayString(alloc: std.mem.Allocator): []u8! {
        switch (_.kind) {
            .UnexpectedEndOfStream => return try unsafe { alloc.dupe(u8, "unexpected end of stream") },
            .UnexpectedData => return try std.fmt.allocPrint(alloc, "unexpected data at position {d}", .{_.pos}),
            .InvalidValue => return try unsafe { alloc.dupe(u8, "invalid value") },
            .InvalidIdent => return try unsafe { alloc.dupe(u8, "invalid ident") },
            .InvalidChar => return try std.fmt.allocPrint(
                alloc,
                "expected '{c}' not '{c}' at position {d}",
                .{ _.expected_char, _.actual_char, _.pos },
            ),
            .InvalidString => return try std.fmt.allocPrint(
                alloc,
                "expected '{s}' not '{s}' at position {d}",
                .{ _.expected_str, _.actual_str, _.pos },
            ),
            .InvalidNumber => return try std.fmt.allocPrint(alloc, "invalid number at position {d}", .{_.pos}),
        }
    }
}
