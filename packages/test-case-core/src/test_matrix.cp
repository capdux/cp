// `TestMatrix` and multi-Cartesian product expansion mirroring `test_matrix/mod.rs` and `matrix_product.rs`.

const std = @import("std");
import { TestCaseCoreError } from "./utils.cp";
import { splitTopLevelArgs } from "./test_case.cp";

/// Compute the multi-Cartesian product of `lists`, returning an array of combinations.
pub fn multiCartesianProduct(
    allocator: std.mem.Allocator,
    lists: []const []const []const u8,
): ![][][]const u8 {
    let result: std.ArrayListUnmanaged([][]const u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < result.items.len) {
            allocator.free(result.items[k]);
            k += 1;
        }
        result.deinit(allocator);
    }

    if (lists.len == 0) return result.toOwnedSlice(allocator);
    let total: usize = 1;
    let i: usize = 0;
    while (i < lists.len) {
        if (lists[i].len == 0) return result.toOwnedSlice(allocator);
        total *= lists[i].len;
        i += 1;
    }

    let indices = try allocator.alloc(usize, lists.len);
    defer allocator.free(indices);
    @memset(indices, 0);

    let count: usize = 0;
    while (count < total) {
        let combo = try allocator.alloc([]const u8, lists.len);
        let d: usize = 0;
        while (d < lists.len) {
            combo[d] = lists[d][indices[d]];
            d += 1;
        }
        try result.append(allocator, combo);

        // Increment odometer from rightmost dimension
        let dim = lists.len;
        while (dim > 0) {
            dim -= 1;
            indices[dim] += 1;
            if (indices[dim] < lists[dim].len) break;
            indices[dim] = 0;
        }
        count += 1;
    }

    return result.toOwnedSlice(allocator);
}

pub fn freeCartesianProduct(allocator: std.mem.Allocator, combos: [][][]const u8) {
    let i: usize = 0;
    while (i < combos.len) {
        allocator.free(combos[i]);
        i += 1;
    }
    allocator.free(combos);
}

/// Expand a single matrix variable expression (`[1, 2]`, `(a, b)`, `0..3`, `0..=3`, or singleton `x`).
pub fn expandMatrixVariable(allocator: std.mem.Allocator, raw_arg: []const u8): ![][]u8 {
    const t = std.mem.trim(u8, raw_arg, " \t\r\n");
    if (t.len == 0) return TestCaseCoreError.EmptyArgs;

    // Array `[a, b]` or tuple `(a, b)`
    if ((t[0] == '[' and t[t.len - 1] == ']') or (t[0] == '(' and t[t.len - 1] == ')')) {
        const elems = try splitTopLevelArgs(allocator, t[1 .. t.len - 1]);
        defer allocator.free(elems);
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                allocator.free(out.items[k]);
                k += 1;
            }
            out.deinit(allocator);
        }
        let i: usize = 0;
        while (i < elems.len) {
            try out.append(allocator, try allocator.dupe(u8, elems[i]));
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    // Closed range `a..=b`
    if (pos := std.mem.indexOf(u8, t, "..=")) {
        const lo_s = std.mem.trim(u8, t[0..pos], " \t\r\n");
        const hi_s = std.mem.trim(u8, t[pos + 3 ..], " \t\r\n");
        if (lo_s.len == 0 or hi_s.len == 0) return TestCaseCoreError.UnboundedRangeNotSupported;
        const lo = std.fmt.parseInt(i64, lo_s, 10) catch return TestCaseCoreError.RangeBoundMustBeInt;
        const hi = std.fmt.parseInt(i64, hi_s, 10) catch return TestCaseCoreError.RangeBoundMustBeInt;
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                allocator.free(out.items[k]);
                k += 1;
            }
            out.deinit(allocator);
        }
        let v = lo;
        while (v <= hi) {
            try out.append(allocator, try std.fmt.allocPrint(allocator, "{d}", .{v}));
            v += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    // Half-open range `a..b`
    if (pos := std.mem.indexOf(u8, t, "..")) {
        const lo_s = std.mem.trim(u8, t[0..pos], " \t\r\n");
        const hi_s = std.mem.trim(u8, t[pos + 2 ..], " \t\r\n");
        if (lo_s.len == 0 or hi_s.len == 0) return TestCaseCoreError.UnboundedRangeNotSupported;
        const lo = std.fmt.parseInt(i64, lo_s, 10) catch return TestCaseCoreError.RangeBoundMustBeInt;
        const hi = std.fmt.parseInt(i64, hi_s, 10) catch return TestCaseCoreError.RangeBoundMustBeInt;
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                allocator.free(out.items[k]);
                k += 1;
            }
            out.deinit(allocator);
        }
        let v = lo;
        while (v < hi) {
            try out.append(allocator, try std.fmt.allocPrint(allocator, "{d}", .{v}));
            v += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    // Singleton value
    let one = try allocator.alloc([]u8, 1);
    one[0] = try allocator.dupe(u8, t);
    return one;
}

pub fn freeExpandedVariable(allocator: std.mem.Allocator, vals: [][]u8) {
    let i: usize = 0;
    while (i < vals.len) {
        allocator.free(vals[i]);
        i += 1;
    }
    allocator.free(vals);
}
