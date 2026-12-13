// Source: crates.io/test-case-core@3.4.1 (https://github.com/frondeus/test-case, MIT) | Upstream LOC: 1821 -> CP LOC: 1487 (81.7%)
// Core parser, complex expectation DSL, test-matrix Cartesian product, and Rust test renderer for `test-case`.

const std = @import("std");
export * from "./utils.cp";
export * from "./complex_expr.cp";
export * from "./expr.cp";
export * from "./test_case.cp";
export * from "./test_matrix.cp";
export * from "./matrix_product.cp";

import { TestCase, TestFnInfo, splitTopLevelArgs } from "./test_case.cp";
import { expandMatrixVariable, freeCartesianProduct, freeExpandedVariable, multiCartesianProduct } from "./test_matrix.cp";

/// Parse and render a single `#[test_case(...)]` invocation for `fn_info`.
pub fn renderSingleTestCase(
    allocator: std.mem.Allocator,
    raw_attr_args: []const u8,
    fn_info: TestFnInfo,
    test_number: usize,
): ![]u8 {
    let tc = try TestCase.parse(allocator, raw_attr_args);
    defer tc.deinit(allocator);
    return tc.render(allocator, fn_info, test_number);
}

/// Expand a `#[test_matrix(var1, var2, ...)]` argument list into all Cartesian combinations
/// and render every generated test function concatenated with blank lines.
pub fn renderTestMatrix(
    allocator: std.mem.Allocator,
    raw_matrix_args: []const u8,
    fn_info: TestFnInfo,
): ![]u8 {
    const var_exprs = try splitTopLevelArgs(allocator, raw_matrix_args);
    defer allocator.free(var_exprs);

    let expanded_owned: std.ArrayListUnmanaged([][]u8) = .empty;
    defer {
        let k: usize = 0;
        while (k < expanded_owned.items.len) {
            freeExpandedVariable(allocator, expanded_owned.items[k]);
            k += 1;
        }
        expanded_owned.deinit(allocator);
    }

    let const_views: std.ArrayListUnmanaged([]const []const u8) = .empty;
    defer {
        let k: usize = 0;
        while (k < const_views.items.len) {
            allocator.free(const_views.items[k]);
            k += 1;
        }
        const_views.deinit(allocator);
    }

    let i: usize = 0;
    while (i < var_exprs.len) {
        const vals = try expandMatrixVariable(allocator, var_exprs[i]);
        try expanded_owned.append(allocator, vals);
        let view = try allocator.alloc([]const u8, vals.len);
        let j: usize = 0;
        while (j < vals.len) {
            view[j] = vals[j];
            j += 1;
        }
        try const_views.append(allocator, view);
        i += 1;
    }

    const combos = try multiCartesianProduct(allocator, const_views.items);
    defer freeCartesianProduct(allocator, combos);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let ci: usize = 0;
    while (ci < combos.len) {
        let joined: std.ArrayListUnmanaged(u8) = .empty;
        defer joined.deinit(allocator);
        let di: usize = 0;
        while (di < combos[ci].len) {
            if (di > 0) try joined.appendSlice(allocator, ", ");
            try joined.appendSlice(allocator, combos[ci][di]);
            di += 1;
        }
        const rendered = try renderSingleTestCase(allocator, joined.items, fn_info, ci + 1);
        defer allocator.free(rendered);
        if (ci > 0) try out.appendSlice(allocator, "\n\n");
        try out.appendSlice(allocator, rendered);
        ci += 1;
    }
    return out.toOwnedSlice(allocator);
}
