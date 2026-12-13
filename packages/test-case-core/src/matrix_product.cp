// Stateful lazy `MultiCartesianProduct` iterator and `TestMatrix` literal homogeneity validator
// mirroring `test-case-core/src/test_matrix/matrix_product.rs` and `test_matrix/mod.rs`.

const std = @import("std");
import { TestCaseComment, TestCaseCoreError, isAsciiAlnum } from "./utils.cp";
import { TestCaseExpression } from "./expr.cp";
import { TestCase, TestFnInfo, splitTopLevelArgs } from "./test_case.cp";
import { expandMatrixVariable, freeExpandedVariable } from "./test_matrix.cp";

/// Literal category used to enforce homogeneous matrix variable values.
pub enum LiteralKind {
    String,
    ByteString,
    Char,
    Int,
    Float,
    Bool,
    NonLiteral,
}

/// Classify an expression token string into its Rust literal kind.
pub fn classifyLiteralKind(expr: []const u8): LiteralKind {
    const t = std.mem.trim(u8, expr, " \t\r\n");
    if (t.len == 0) return .NonLiteral;
    if (std.mem.eql(u8, t, "true") or std.mem.eql(u8, t, "false")) return .Bool;
    if (t.len >= 2 and t[0] == '"' and t[t.len - 1] == '"') return .String;
    if (t.len >= 3 and t[0] == 'b' and t[1] == '"' and t[t.len - 1] == '"') return .ByteString;
    if (t.len >= 3 and t[0] == '\'' and t[t.len - 1] == '\'') return .Char;

    let start: usize = 0;
    if (t[0] == '-' or t[0] == '+') start = 1;
    if (start < t.len and t[start] >= '0' and t[start] <= '9') {
        let has_dot = false;
        let i = start;
        while (i < t.len) {
            if (t[i] == '.') has_dot = true;
            i += 1;
        }
        return if (has_dot) .Float else .Int;
    }
    return .NonLiteral;
}

/// Validate that all literal values in a matrix dimension share the same `LiteralKind`,
/// mirroring upstream `TestMatrix::parse` homogeneity check.
pub fn validateHomogeneousLiterals(values: []const []const u8): !void {
    let first_kind: LiteralKind? = null;
    let i: usize = 0;
    while (i < values.len) {
        const k = classifyLiteralKind(values[i]);
        if (k != .NonLiteral) {
            if (fk := first_kind) {
                if (fk != k) return TestCaseCoreError.HeterogeneousLiteralTypes;
            } else {
                first_kind = k;
            }
        }
        i += 1;
    }
}

/// Stateful lazy odometer iterator yielding each Cartesian combination on demand.
pub struct MultiCartesianProductIter {
    pub lists: []const []const []const u8,
    pub indices: []usize,
    pub done: bool,

    pub static fn init(allocator: std.mem.Allocator, lists: []const []const []const u8): !MultiCartesianProductIter {
        let indices = try allocator.alloc(usize, lists.len);
        @memset(indices, 0);
        let empty = lists.len == 0;
        let i: usize = 0;
        while (i < lists.len) {
            if (lists[i].len == 0) {
                empty = true;
                break;
            }
            i += 1;
        }
        return .{ .lists = lists, .indices = indices, .done = empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.indices);
    }

    /// Return total number of combinations in the Cartesian product.
    pub fn totalCombinations(): usize {
        if (_.lists.len == 0) return 0;
        let total: usize = 1;
        let i: usize = 0;
        while (i < _.lists.len) {
            total *= _.lists[i].len;
            i += 1;
        }
        return total;
    }

    /// Advance the iterator and return the next owned slice of dimension elements, or `null` when exhausted.
    pub fn next(*_, allocator: std.mem.Allocator): !(([][]const u8)?) {
        if (_.done) return null;

        let combo = try allocator.alloc([]const u8, _.lists.len);
        let d: usize = 0;
        while (d < _.lists.len) {
            combo[d] = _.lists[d][_.indices[d]];
            d += 1;
        }

        // Advance odometer
        let dim = _.lists.len;
        let wrapped = true;
        while (dim > 0) {
            dim -= 1;
            _.indices[dim] += 1;
            if (_.indices[dim] < _.lists[dim].len) {
                wrapped = false;
                break;
            }
            _.indices[dim] = 0;
        }
        if (wrapped) _.done = true;

        return combo;
    }
}

/// Structured `TestMatrix` builder supporting `pushArgument`, optional `=> expr` and `; "comment"`,
/// and prefixed test name generation.
pub struct TestMatrix {
    pub variables: std.ArrayListUnmanaged([][]u8),
    pub expression_raw: ([]const u8)?,
    pub comment: TestCaseComment?,

    pub static fn init(): TestMatrix {
        return .{
            .variables = .empty,
            .expression_raw = null,
            .comment = null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.variables.items.len) {
            freeExpandedVariable(allocator, _.variables.items[i]);
            i += 1;
        }
        _.variables.deinit(allocator);
    }

    pub fn pushRawDimension(*_, allocator: std.mem.Allocator, raw_expr: []const u8): !void {
        const vals = try expandMatrixVariable(allocator, raw_expr);
        errdefer freeExpandedVariable(allocator, vals);
        let const_view = try allocator.alloc([]const u8, vals.len);
        defer allocator.free(const_view);
        let i: usize = 0;
        while (i < vals.len) {
            const_view[i] = vals[i];
            i += 1;
        }
        try validateHomogeneousLiterals(const_view);
        try _.variables.append(allocator, vals);
    }

    /// Count total test cases that will be expanded from this matrix.
    pub fn caseCount(): usize {
        if (_.variables.items.len == 0) return 0;
        let total: usize = 1;
        let i: usize = 0;
        while (i < _.variables.items.len) {
            total *= _.variables.items[i].len;
            i += 1;
        }
        return total;
    }

    /// Render all expanded test cases with optional comment prefixing.
    pub fn renderAll(allocator: std.mem.Allocator, fn_info: TestFnInfo): ![]u8 {
        let views: std.ArrayListUnmanaged([]const []const u8) = .empty;
        defer {
            let k: usize = 0;
            while (k < views.items.len) {
                allocator.free(views.items[k]);
                k += 1;
            }
            views.deinit(allocator);
        }

        let i: usize = 0;
        while (i < _.variables.items.len) {
            const dim = _.variables.items[i];
            let v = try allocator.alloc([]const u8, dim.len);
            let j: usize = 0;
            while (j < dim.len) {
                v[j] = dim[j];
                j += 1;
            }
            try views.append(allocator, v);
            i += 1;
        }

        let iter = try MultiCartesianProductIter.init(allocator, views.items);
        defer iter.deinit(allocator);

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        let num: usize = 0;
        while (true) {
            const next_opt = try iter.next(allocator);
            const combo = next_opt orelse break;
            defer allocator.free(combo);
            num += 1;

            let raw_case: std.ArrayListUnmanaged(u8) = .empty;
            defer raw_case.deinit(allocator);
            let d: usize = 0;
            while (d < combo.len) {
                if (d > 0) try raw_case.appendSlice(allocator, ", ");
                try raw_case.appendSlice(allocator, combo[d]);
                d += 1;
            }
            if (er := _.expression_raw) {
                try raw_case.append(allocator, ' ');
                try raw_case.appendSlice(allocator, er);
            }

            let tc = try TestCase.parse(allocator, raw_case.items);
            defer tc.deinit(allocator);
            const rendered = try tc.render(allocator, fn_info, num);
            defer allocator.free(rendered);
            if (num > 1) try out.appendSlice(allocator, "\n\n");
            try out.appendSlice(allocator, rendered);
        }
        return out.toOwnedSlice(allocator);
    }
}
