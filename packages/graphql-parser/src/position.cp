// Source position and span tracking matching upstream `graphql_parser::position`.

const std = @import("std");

/// Original position of an element in GraphQL source code (1-based line and column).
pub struct Pos {
    line: usize = 1;
    column: usize = 1;

    pub static fn init(line: usize, column: usize): Pos {
        return .{ .line = line, .column = column };
    }

    pub static fn start(): Pos {
        return .{ .line = 1, .column = 1 };
    }

    pub fn eql(other: Pos): bool {
        return _.line == other.line and _.column == other.column;
    }

    pub fn cmp(other: Pos): std.math.Order {
        if (_.line < other.line) return .lt;
        if (_.line > other.line) return .gt;
        if (_.column < other.column) return .lt;
        if (_.column > other.column) return .gt;
        return .eq;
    }

    pub fn formatTo(allocator: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(allocator, "{d}:{d}", .{ _.line, _.column });
    }
}

/// Inclusive start and end source positions for an AST span.
pub struct Span {
    start_pos: Pos = Pos.start();
    end_pos: Pos = Pos.start();

    pub static fn init(start_pos: Pos, end_pos: Pos): Span {
        return .{ .start_pos = start_pos, .end_pos = end_pos };
    }

    pub fn eql(other: Span): bool {
        return _.start_pos.eql(other.start_pos) and _.end_pos.eql(other.end_pos);
    }
}
