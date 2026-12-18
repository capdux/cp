// Source: crates.io/peg-runtime@0.8.6 (https://github.com/kevinmehall/rust-peg, MIT) | Upstream LOC: 337 -> CP LOC: 397 (117.8%)
const std = @import("std");

/// Generic matched payload for `RuleResult`.
pub fn Matched(comptime T: type): type {
    return struct {
        pub pos: usize;
        pub value: T;
    };
}

/// The result type used internally in a PEG parser.
pub fn RuleResult(comptime T: type): type {
    return union(enum) {
        matched: Matched(T),
        failed: void,

        pub static fn ok(pos: usize, value: T): @This() {
            return .{ .matched = .{ .pos = pos, .value = value } };
        }

        pub static fn fail(): @This() {
            return .{ .failed = @as(void, undefined) };
        }

        pub fn isMatched(): bool {
            return switch (_) {
                .matched => true,
                .failed => false,
            };
        }

        pub fn isFailed(): bool {
            return !_.isMatched();
        }
    };
}

/// Line and column within a UTF-8 string.
pub struct LineCol {
    /// Line (1-indexed).
    pub line: usize;
    /// Column in Unicode scalar values (1-indexed).
    pub column: usize;
    /// Byte offset from start of string (0-indexed).
    pub offset: usize;

    pub static fn init(line: usize, column: usize, offset: usize): LineCol {
        return LineCol {
            line: line,
            column: column,
            offset: offset,
        };
    }

    pub fn eql(other: LineCol): bool {
        return _.line == other.line and _.column == other.column and _.offset == other.offset;
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{d}:{d}", .{ _.line, _.column });
    }
}

/// A sorted, deduplicated set of literals or rule names that failed to match.
pub struct ExpectedSet {
    pub items: std.ArrayListUnmanaged([]const u8) = .empty;

    pub static fn init(): ExpectedSet {
        return ExpectedSet { items: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn tokens(): []const []const u8 {
        return _.items.items;
    }

    pub fn contains(token: []const u8): bool {
        for (item of _.items.items) {
            if (std.mem.eql(u8, item, token)) {
                return true;
            }
        }
        return false;
    }

    pub fn insert(*_, allocator: std.mem.Allocator, token: []const u8): !void {
        let idx: usize = 0;
        while (idx < _.items.items.len) {
            const ord = std.mem.order(u8, _.items.items[idx], token);
            if (ord == .eq) {
                return;
            }
            if (ord == .gt) {
                break;
            }
            idx += 1;
        }
        try _.items.insert(allocator, idx, token);
    }

    pub fn clone(allocator: std.mem.Allocator): !ExpectedSet {
        let out = ExpectedSet.init();
        errdefer out.deinit(allocator);
        try out.items.appendSlice(allocator, _.items.items);
        return out;
    }

    pub fn eql(other: ExpectedSet): bool {
        if (_.items.items.len != other.items.items.len) {
            return false;
        }
        for (i of 0.._.items.items.len) {
            if (!std.mem.eql(u8, _.items.items[i], other.items.items[i])) {
                return false;
            }
        }
        return true;
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        if (_.items.items.len == 0) {
            return try allocator.dupe(u8, "<unreported>");
        }
        if (_.items.items.len == 1) {
            return try allocator.dupe(u8, _.items.items[0]);
        }
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(allocator);
        try buf.appendSlice(allocator, "one of ");
        try buf.appendSlice(allocator, _.items.items[0]);
        for (i of 1.._.items.items.len) {
            try buf.appendSlice(allocator, ", ");
            try buf.appendSlice(allocator, _.items.items[i]);
        }
        return try buf.toOwnedSlice(allocator);
    }
}

/// A parse failure carrying the furthest location reached and expected tokens.
pub fn ParseError(comptime L: type): type {
    return struct {
        pub location: L;
        pub expected: ExpectedSet;

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            _.expected.deinit(allocator);
        }

        pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
            const exp_str = try _.expected.formatAlloc(allocator);
            defer allocator.free(exp_str);
            if (L == LineCol) {
                const loc_str = try _.location.formatAlloc(allocator);
                defer allocator.free(loc_str);
                return try std.fmt.allocPrint(allocator, "error at {s}: expected {s}", .{ loc_str, exp_str });
            }
            return try std.fmt.allocPrint(allocator, "error at {d}: expected {s}", .{ _.location, exp_str });
        }
    };
}

/// Internal error-tracking state used during two-pass PEG error reporting.
pub struct ErrorState {
    /// Furthest failure offset reached so far.
    pub max_err_pos: usize;
    /// Nesting depth of lookahead / quiet blocks suppressing failure tracking.
    pub suppress_fail: usize;
    /// Whether we are reparsing after failure to collect all expected tokens at `max_err_pos`.
    pub reparsing_on_error: bool;
    /// Set of expected tokens collected at `max_err_pos`.
    pub expected: ExpectedSet;

    pub static fn new(initial_pos: usize): ErrorState {
        return ErrorState {
            max_err_pos: initial_pos,
            suppress_fail: 0,
            reparsing_on_error: false,
            expected: ExpectedSet.init(),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.expected.deinit(allocator);
    }

    /// Set up for reparsing to record all expected alternatives at `max_err_pos`.
    pub fn reparseForError(*_) {
        _.suppress_fail = 0;
        _.reparsing_on_error = true;
    }

    pub fn markFailureSlowPath(*_, allocator: std.mem.Allocator, pos: usize, expected: []const u8): !void {
        if (pos == _.max_err_pos) {
            try _.expected.insert(allocator, expected);
        }
    }

    /// Flag a failure at `pos` expecting `expected`.
    pub fn markFailure(*_, allocator: std.mem.Allocator, pos: usize, expected: []const u8): !RuleResult(void) {
        if (_.suppress_fail == 0) {
            if (_.reparsing_on_error) {
                try _.markFailureSlowPath(allocator, pos, expected);
            } else if (pos > _.max_err_pos) {
                _.max_err_pos = pos;
            }
        }
        return RuleResult(void).fail();
    }

    /// Convert this error state into a `ParseError` for any location type `L`.
    pub fn intoParseError(*_, comptime L: type, loc: L): ParseError(L) {
        const exp = _.expected;
        _.expected = ExpectedSet.init();
        return .{
            .location = loc,
            .expected = exp,
        };
    }

    pub fn intoStrParseError(*_, input: StrInput): ParseError(LineCol) {
        return _.intoParseError(LineCol, input.positionRepr(_.max_err_pos));
    }

    pub fn intoByteSliceParseError(*_, input: ByteSliceInput): ParseError(usize) {
        return _.intoParseError(usize, input.positionRepr(_.max_err_pos));
    }
}

/// UTF-8 string parser input (equivalent to `impl Parse/ParseElem/ParseLiteral/ParseSlice for str`).
pub struct StrInput {
    pub data: []const u8;

    pub static fn init(data: []const u8): StrInput {
        return StrInput { data: data };
    }

    pub fn start(): usize {
        return 0;
    }

    pub fn isEof(pos: usize): bool {
        return pos >= _.data.len;
    }

    pub fn positionRepr(pos: usize): LineCol {
        const clamped = if (pos <= _.data.len) pos else _.data.len;
        const before = _.data[0..clamped];
        let line: usize = 1;
        let last_nl: usize = 0;
        let has_nl: bool = false;
        for (i of 0..before.len) {
            if (before[i] == '\n') {
                line += 1;
                last_nl = i + 1;
                has_nl = true;
            }
        }
        const line_slice = if (has_nl) before[last_nl..] else before;
        let column: usize = 1;
        let idx: usize = 0;
        while (idx < line_slice.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(line_slice[idx]) catch 1;
            const step = if (idx + seq_len <= line_slice.len) seq_len else 1;
            idx += step;
            column += 1;
        }
        return LineCol.init(line, column, clamped);
    }

    pub fn parseElem(pos: usize): RuleResult(u21) {
        if (pos >= _.data.len) {
            return RuleResult(u21).fail();
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(_.data[pos]) catch {
            return RuleResult(u21).fail();
        };
        if (pos + seq_len > _.data.len) {
            return RuleResult(u21).fail();
        }
        const cp = std.unicode.utf8Decode(_.data[pos..pos + seq_len]) catch {
            return RuleResult(u21).fail();
        };
        return RuleResult(u21).ok(pos + seq_len, cp);
    }

    pub fn parseStringLiteral(pos: usize, literal: []const u8): RuleResult(void) {
        const l = literal.len;
        if (_.data.len >= pos + l and std.mem.eql(u8, _.data[pos..pos + l], literal)) {
            return RuleResult(void).ok(pos + l, @as(void, undefined));
        }
        return RuleResult(void).fail();
    }

    pub fn parseSlice(p1: usize, p2: usize): []const u8 {
        if (p2 < p1) return _.data[0..0];
        return _.data[p1..p2];
    }
}

/// Byte slice parser input (equivalent to `impl Parse/ParseElem/ParseLiteral/ParseSlice for [u8]`).
pub struct ByteSliceInput {
    pub data: []const u8;

    pub static fn init(data: []const u8): ByteSliceInput {
        return ByteSliceInput { data: data };
    }

    pub fn start(): usize {
        return 0;
    }

    pub fn isEof(pos: usize): bool {
        return pos >= _.data.len;
    }

    pub fn positionRepr(pos: usize): usize {
        return pos;
    }

    pub fn parseElem(pos: usize): RuleResult(u8) {
        if (pos < _.data.len) {
            return RuleResult(u8).ok(pos + 1, _.data[pos]);
        }
        return RuleResult(u8).fail();
    }

    pub fn parseStringLiteral(pos: usize, literal: []const u8): RuleResult(void) {
        const l = literal.len;
        if (_.data.len >= pos + l and std.mem.eql(u8, _.data[pos..pos + l], literal)) {
            return RuleResult(void).ok(pos + l, @as(void, undefined));
        }
        return RuleResult(void).fail();
    }

    pub fn parseSlice(p1: usize, p2: usize): []const u8 {
        if (p2 < p1) return _.data[0..0];
        return _.data[p1..p2];
    }
}

/// Generic slice parser input (equivalent to `impl<T> Parse/ParseElem/ParseSlice for [T]`).
pub fn SliceInput(comptime T: type): type {
    return struct {
        pub data: []const T;

        pub static fn init(data: []const T): @This() {
            return .{ .data = data };
        }

        pub fn start(): usize {
            return 0;
        }

        pub fn isEof(pos: usize): bool {
            return pos >= _.data.len;
        }

        pub fn positionRepr(pos: usize): usize {
            return pos;
        }

        pub fn parseElem(pos: usize): RuleResult(T) {
            if (pos < _.data.len) {
                return RuleResult(T).ok(pos + 1, _.data[pos]);
            }
            return RuleResult(T).fail();
        }

        pub fn parseSlice(p1: usize, p2: usize): []const T {
            if (p2 < p1) return _.data[0..0];
            return _.data[p1..p2];
        }
    };
}

/// Invoke a custom parser closure `(input, pos) -> RuleResult(T)`.
pub fn callCustomClosure(
    comptime I: type,
    comptime T: type,
    f: fn (I, usize) RuleResult(T),
    input: I,
    pos: usize,
): RuleResult(T) {
    return f(input, pos);
}
