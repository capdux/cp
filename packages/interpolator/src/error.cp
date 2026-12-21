// Error types and formatting trait identifiers for interpolator.
const std = @import("std");

pub error InterpolatorError {
    MissingTraitImpl,
    FmtError,
    FormatSpecUnclosed,
    ExpectedToken,
    InvalidWidth,
    InvalidPrecision,
    UnsupportedFill,
    InvalidIterSpec,
    InvalidRangeBound,
    MissingValue,
    UnsupportedOption,
    UnmatchedClosingBrace,
    InvalidParamType,
    OutOfMemory,
}

/// The formatting trait requested by a format specifier.
pub enum Trait {
    binary,
    debug,
    display,
    lower_exp,
    lower_hex,
    octal,
    pointer,
    upper_exp,
    upper_hex,
    iter,

    pub fn name(): []const u8 {
        return switch (_) {
            .binary => "Binary",
            .debug => "Debug",
            .display => "Display",
            .lower_exp => "LowerExp",
            .lower_hex => "LowerHex",
            .octal => "Octal",
            .pointer => "Pointer",
            .upper_exp => "UpperExp",
            .upper_hex => "UpperHex",
            .iter => "Iter",
        };
    }

    pub fn specifier(): []const u8 {
        return switch (_) {
            .binary => "b",
            .debug => "?",
            .display => "",
            .lower_exp => "e",
            .lower_hex => "x",
            .octal => "o",
            .pointer => "p",
            .upper_exp => "E",
            .upper_hex => "X",
            .iter => "i",
        };
    }

    pub fn isNumeric(): bool {
        return switch (_) {
            .binary, .lower_exp, .lower_hex, .octal, .upper_exp, .upper_hex => true,
            else => false,
        };
    }
}

/// Structured parse error category.
pub enum ParseErrorKind {
    format_spec_unclosed,
    expected,
    invalid_width,
    invalid_precision,
    fill,
    iter,
    range_bound,
    unmatched_closing_brace,
}

/// Detailed parse error carrying byte offset and expected token context.
pub struct ParseError {
    pub kind: ParseErrorKind,
    pub index: usize,
    pub expected: []const u8,

    pub static fn formatSpecUnclosed(idx: usize): ParseError {
        return ParseError { kind: .format_spec_unclosed, index: idx, expected: "}" };
    }

    pub static fn expectedToken(tok: []const u8, idx: usize): ParseError {
        return ParseError { kind: .expected, index: idx, expected: tok };
    }

    pub static fn invalidWidth(idx: usize): ParseError {
        return ParseError { kind: .invalid_width, index: idx, expected: "usize" };
    }

    pub static fn invalidPrecision(idx: usize): ParseError {
        return ParseError { kind: .invalid_precision, index: idx, expected: "usize" };
    }

    pub static fn unsupportedFill(idx: usize): ParseError {
        return ParseError { kind: .fill, index: idx, expected: "" };
    }

    pub static fn invalidIter(idx: usize): ParseError {
        return ParseError { kind: .iter, index: idx, expected: "" };
    }

    pub static fn invalidRangeBound(idx: usize): ParseError {
        return ParseError { kind: .range_bound, index: idx, expected: "isize" };
    }

    pub static fn unmatchedClosingBrace(idx: usize): ParseError {
        return ParseError { kind: .unmatched_closing_brace, index: idx, expected: "}}" };
    }

    pub fn addIdx(offset: usize): ParseError {
        return ParseError {
            kind: _.kind,
            index: _.index + offset,
            expected: _.expected,
        };
    }

    pub fn toError(): InterpolatorError {
        return switch (_.kind) {
            .format_spec_unclosed => error.FormatSpecUnclosed,
            .expected => error.ExpectedToken,
            .invalid_width => error.InvalidWidth,
            .invalid_precision => error.InvalidPrecision,
            .fill => error.UnsupportedFill,
            .iter => error.InvalidIterSpec,
            .range_bound => error.InvalidRangeBound,
            .unmatched_closing_brace => error.UnmatchedClosingBrace,
        };
    }

    pub fn formatMessage(allocator: std.mem.Allocator): ([]u8)! {
        return switch (_.kind) {
            .format_spec_unclosed => std.fmt.allocPrint(allocator, "Format spec at {d} is never closed with a `}}`", .{ _.index }),
            .expected => std.fmt.allocPrint(allocator, "Expected `{s}` at {d}", .{ _.expected, _.index }),
            .invalid_width => std.fmt.allocPrint(allocator, "Unable to parse width at {d} as usize", .{ _.index }),
            .invalid_precision => std.fmt.allocPrint(allocator, "Unable to parse precision at {d} as usize", .{ _.index }),
            .fill => std.fmt.allocPrint(allocator, "Fill is not supported at {d}", .{ _.index }),
            .iter => std.fmt.allocPrint(allocator, "Width, precision, `-`, `+` and `#` are not supported for `i` at {d}", .{ _.index }),
            .range_bound => std.fmt.allocPrint(allocator, "Unable to parse range bound at {d} as isize", .{ _.index }),
            .unmatched_closing_brace => std.fmt.allocPrint(allocator, "Unmatched `}}` at {d}", .{ _.index }),
        };
    }
}

/// Structured diagnostic detail for any `interpolator` failure.
pub union(enum) ErrorDetail {
    missing_trait_impl: struct {
        trait: Trait,
        index: usize,
    },
    fmt_error: struct {
        index: usize,
    },
    parse: ParseError,
    missing_value: struct {
        ident: []const u8,
        index: usize,
    },
    unsupported_option: struct {
        option: []const u8,
        feature: []const u8,
        index: usize,
    },

    pub fn addIdx(offset: usize): ErrorDetail {
        return switch (_) {
            .missing_trait_impl => |m| ErrorDetail {
                .missing_trait_impl = .{ .trait = m.trait, .index = m.index + offset },
            },
            .fmt_error => |f| ErrorDetail {
                .fmt_error = .{ .index = f.index + offset },
            },
            .parse => |p| ErrorDetail { .parse = p.addIdx(offset) },
            .missing_value => |mv| ErrorDetail {
                .missing_value = .{ .ident = mv.ident, .index = mv.index + offset },
            },
            .unsupported_option => |uo| ErrorDetail {
                .unsupported_option = .{
                    .option = uo.option,
                    .feature = uo.feature,
                    .index = uo.index + offset,
                },
            },
        };
    }

    pub fn toError(): InterpolatorError {
        return switch (_) {
            .missing_trait_impl => error.MissingTraitImpl,
            .fmt_error => error.FmtError,
            .parse => |p| p.toError(),
            .missing_value => error.MissingValue,
            .unsupported_option => error.UnsupportedOption,
        };
    }

    pub fn formatMessage(allocator: std.mem.Allocator): ([]u8)! {
        return switch (_) {
            .missing_trait_impl => |m| std.fmt.allocPrint(
                allocator,
                "trait `{s}` not implemented, used by format argument at {d}",
                .{ m.trait.name(), m.index },
            ),
            .fmt_error => |f| std.fmt.allocPrint(
                allocator,
                "error while formatting at {d}",
                .{ f.index },
            ),
            .parse => |p| {
                const sub = try p.formatMessage(allocator);
                defer { unsafe { allocator.free(sub); } }
                return std.fmt.allocPrint(allocator, "error while parsing input: {s}", .{ sub });
            },
            .missing_value => |mv| std.fmt.allocPrint(
                allocator,
                "specified value not in context `{s}` at {d}",
                .{ mv.ident, mv.index },
            ),
            .unsupported_option => |uo| std.fmt.allocPrint(
                allocator,
                "option `{s}` is not supported without feature `{s}` at {d}",
                .{ uo.option, uo.feature, uo.index },
            ),
        };
    }
}

/// Helper to record an `ErrorDetail` into an optional out-pointer if provided.
pub fn recordDetail(slot: (*ErrorDetail)?, detail: ErrorDetail) {
    if (ptr := slot) {
        ptr.* = detail;
    }
}
