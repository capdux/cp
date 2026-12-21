// Source position tracking and parser error types.
// Mirrors crates.io/async-graphql-parser pos.rs and lib.rs Error.
const std = @import("std");

/// 1-based line and column position inside a GraphQL document.
pub struct Pos {
    line: usize,
    column: usize,

    pub static fn init(line: usize, column: usize): Pos {
        return Pos { line: line, column: column };
    }

    pub static fn zero(): Pos {
        return Pos { line: 0, column: 0 };
    }

    pub fn eql(other: Pos): bool {
        return _.line == other.line && _.column == other.column;
    }

    pub fn order(other: Pos): std.math.Order {
        if (_.line < other.line) return .lt;
        if (_.line > other.line) return .gt;
        if (_.column < other.column) return .lt;
        if (_.column > other.column) return .gt;
        return .eq;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "{d}:{d}", .{ _.line, _.column });
    }
}

/// Kind of syntax or semantic parse error encountered in a GraphQL document.
pub enum ParseErrorKind: u8 {
    Syntax,
    UnexpectedToken,
    UnexpectedEof,
    InvalidNumber,
    InvalidString,
    InvalidDirectiveLocation,
    MultipleOperationsWithoutName,
    DuplicateOperationName,
    DuplicateFragmentName,
    RecursionLimit,
}

/// Detailed parse error with source position and human-readable message.
pub struct ParseError {
    kind: ParseErrorKind,
    pos: Pos,
    message: []u8,

    pub static fn init(alloc: std.mem.Allocator, kind: ParseErrorKind, pos: Pos, msg: []const u8): !ParseError {
        return ParseError {
            kind: kind,
            pos: pos,
            message: try unsafe { alloc.dupe(u8, msg) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) unsafe { alloc.free(_.message); }
        _.message = "";
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "Parse error at {d}:{d}: {s}", .{ _.pos.line, _.pos.column, _.message });
    }
}
