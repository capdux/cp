// serde_tokenstream::error — Spanned diagnostic errors, InternalError, and error combining
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Source location span within a `TokenStream` (1-based line & column, 0-based byte offsets).
pub struct Span {
    pub start: usize = 0,
    pub end: usize = 0,
    pub line: u32 = 1,
    pub column: u32 = 1,

    pub static fn callSite(): Span {
        return .{ .start = 0, .end = 0, .line = 1, .column = 1 };
    }

    pub static fn init(start: usize, end: usize, line: u32, column: u32): Span {
        return .{
            .start = start,
            .end = end,
            .line = line,
            .column = column,
        };
    }

    pub fn join(other: Span): Span {
        const s = if (_.start <= other.start) _.start else other.start;
        const e = if (_.end >= other.end) _.end else other.end;
        const use_self = _.start <= other.start;
        return .{
            .start = s,
            .end = e,
            .line = if (use_self) _.line else other.line,
            .column = if (use_self) _.column else other.column,
        };
    }

    pub fn len(): usize {
        return if (_.end >= _.start) _.end - _.start else 0;
    }

    pub fn eql(other: Span): bool {
        return _.start == other.start and _.end == other.end and _.line == other.line and _.column == other.column;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{d}:{d}..{d}", .{ _.line, _.column, _.end });
    }
}

/// Low-level error set returned by `serde_tokenstream` functions.
pub const SerdeTokenStreamError = error{
    UnexpectedToken,
    UnexpectedEndOfInput,
    UnclosedDelimiter,
    InvalidLiteral,
    InvalidEscapeSequence,
    InvalidInteger,
    InvalidFloat,
    InvalidChar,
    InvalidBool,
    ExpectedIdent,
    ExpectedEquals,
    ExpectedComma,
    ExpectedGroup,
    DuplicateKey,
    UnknownField,
    MissingField,
    TypeMismatch,
    TrailingTokens,
    CustomError,
    OutOfMemory,
};

/// Detailed error category mirroring `serde_tokenstream::InternalError` and `syn::Error`.
pub const ErrorKind = enum {
    Syntax,
    TypeMismatch,
    MissingField,
    UnknownField,
    DuplicateKey,
    TrailingTokens,
    InvalidLiteral,
    Custom,

    pub fn label(): []const u8 {
        return switch (_) {
            .Syntax => "syntax error",
            .TypeMismatch => "type mismatch",
            .MissingField => "missing field",
            .UnknownField => "unknown field",
            .DuplicateKey => "duplicate key",
            .TrailingTokens => "trailing tokens",
            .InvalidLiteral => "invalid literal",
            .Custom => "custom error",
        };
    }
};

/// A rich spanned diagnostic (`syn::Error` equivalent used as `serde_tokenstream::Error`).
pub struct SpannedError {
    pub kind: ErrorKind,
    pub span: Span,
    pub message: []u8,
    pub secondary: std.ArrayList(SecondaryError),

    pub static fn init(allocator: std.mem.Allocator, kind: ErrorKind, span: Span, msg: []const u8): !SpannedError {
        return .{
            .kind = kind,
            .span = span,
            .message = try unsafe { allocator.dupe(u8, msg) },
            .secondary = .empty,
        };
    }

    pub static fn syntax(allocator: std.mem.Allocator, span: Span, msg: []const u8): !SpannedError {
        return try SpannedError.init(allocator, .Syntax, span, msg);
    }

    pub static fn custom(allocator: std.mem.Allocator, span: Span, msg: []const u8): !SpannedError {
        return try SpannedError.init(allocator, .Custom, span, msg);
    }

    pub fn combine(*_, allocator: std.mem.Allocator, other_span: Span, other_msg: []const u8): !void {
        try _.secondary.append(allocator, .{
            .span = other_span,
            .message = try unsafe { allocator.dupe(u8, other_msg) },
        });
    }

    pub fn errorCount(): usize {
        return 1 + _.secondary.items.len;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        const primary = try std.fmt.allocPrint(
            allocator,
            "error[{s}] at {d}:{d}: {s}",
            .{ _.kind.label(), _.span.line, _.span.column, _.message },
        );
        defer { unsafe { allocator.free(primary); } }
        try out.appendSlice(primary);
        for (sec of _.secondary.items) {
            const line = try std.fmt.allocPrint(
                allocator,
                "\n  note at {d}:{d}: {s}",
                .{ sec.span.line, sec.span.column, sec.message },
            );
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        }
        return try out.toOwnedSlice();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.message); }
        for (sec of _.secondary.items) unsafe { allocator.free(sec.message); }
        _.secondary.deinit(allocator);
    }
}

/// Additional combined error attached to a `SpannedError`.
pub struct SecondaryError {
    pub span: Span,
    pub message: []u8,
}

/// Internal error state tracked during `TokenDe` deserialization.
pub struct InternalErrorState {
    pub last_error: SpannedError?,

    pub static fn empty(): InternalErrorState {
        return .{ .last_error = null };
    }

    pub fn record(*_, allocator: std.mem.Allocator, kind: ErrorKind, span: Span, msg: []const u8): !void {
        if (_.last_error != null) {
            try _.last_error.?.combine(allocator, span, msg);
        } else {
            _.last_error = try SpannedError.init(allocator, kind, span, msg);
        }
    }

    pub fn hasError(): bool {
        return _.last_error != null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.last_error != null) {
            _.last_error.?.deinit(allocator);
            _.last_error = null;
        }
    }
}
