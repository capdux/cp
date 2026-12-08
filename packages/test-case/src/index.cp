// Source: crates.io/test-case@3.4.1 (https://github.com/frondeus/test-case, MIT) | Upstream LOC: 98 -> CP LOC: 100 (102.0%)
// Parametrized test case descriptor (`TestCase`), Cartesian `testMatrix2`, and test-name sanitizer.

const std = @import("std");

/// Single parametrized test case entry (`#[test_case(input ; "description")]`).
pub fn TestCase(comptime Input: type, comptime Expected: type): type {
    return struct {
        pub input: Input,
        pub expected: Expected,
        pub description: []const u8,

        pub static fn init(input: Input, expected: Expected, description: []const u8): @This() {
            return @This(){
                .input = input,
                .expected = expected,
                .description = description,
            };
        }
    };
}

/// Summary report returned after executing a batch of parametrized test cases.
pub struct CaseRunReport {
    pub total: usize,
    pub passed: usize,
    pub failed: usize,

    pub fn allPassed(): bool {
        return _.failed == 0 and _.passed == _.total;
    }
}

/// Run a slice of `TestCase(Input, Expected)` against `func` and verify equality via `eq`.
pub fn runCases(
    comptime Input: type,
    comptime Expected: type,
    cases: []const TestCase(Input, Expected),
    func: *const fn (Input) Expected,
    eq: *const fn (Expected, Expected) bool,
): CaseRunReport {
    let passed: usize = 0;
    let failed: usize = 0;
    let i: usize = 0;
    while (i < cases.len) {
        const actual = func(cases[i].input);
        if (eq(actual, cases[i].expected)) {
            passed += 1;
        } else {
            failed += 1;
        }
        i += 1;
    }
    return CaseRunReport{ .total = cases.len, .passed = passed, .failed = failed };
}

/// Execute a 2D Cartesian `#[test_matrix(xs, ys)]` over all `(x, y)` pairs.
pub fn runMatrix2(
    comptime A: type,
    comptime B: type,
    xs: []const A,
    ys: []const B,
    check: *const fn (A, B) bool,
): CaseRunReport {
    let total: usize = 0;
    let passed: usize = 0;
    let failed: usize = 0;
    let i: usize = 0;
    while (i < xs.len) {
        let j: usize = 0;
        while (j < ys.len) {
            total += 1;
            if (check(xs[i], ys[j])) {
                passed += 1;
            } else {
                failed += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return CaseRunReport{ .total = total, .passed = passed, .failed = failed };
}

/// Sanitize a human description into a valid Rust/CP test identifier (`test_case_<idx>_<slug>`).
pub fn formatCaseIdentifier(allocator: std.mem.Allocator, index: usize, desc: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    const prefix = try std.fmt.allocPrint(allocator, "test_case_{d}_", .{index});
    defer allocator.free(prefix);
    try out.appendSlice(allocator, prefix);
    let i: usize = 0;
    while (i < desc.len) {
        const c = desc[i];
        const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9');
        try out.append(allocator, if (ok) c else '_');
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}
