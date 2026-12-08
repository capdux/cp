// QuickCheck test runner, TestResult, and automatic counterexample shrinking.
const std = @import("std");
import { Gen } from "./gen.cp";
import {
    BoolShrinker,
    UnsignedShrinkerU64,
    SignedShrinkerI64,
    FloatShrinkerF64,
    BoolSliceShrinker,
    I64SliceShrinker,
    StringShrinker,
    PairI64Shrinker,
} from "./shrink.cp";
import {
    arbitraryBool,
    arbitraryU64,
    arbitraryI64,
    arbitraryF64,
    arbitraryVecBool,
    arbitraryVecI64,
    arbitraryString,
} from "./arbitrary.cp";

/// Whether a single property test execution passed, failed, or was discarded.
pub enum Status {
    pass,
    fail,
    discard,
}

/// Errors returned by `QuickCheck.quickcheck`.
pub const QuickCheckError = error {
    TestFailed,
    InsufficientTests,
};

/// Describes the status of a single instance of a property test.
pub struct TestResult {
    status: Status,
    arguments: ([]const u8)?,
    err_msg: ([]const u8)?,
    owns_arguments: bool,
    owns_err: bool,

    /// Produces a test result that indicates the current test has passed.
    pub static fn passed(): TestResult {
        return TestResult.fromBool(true);
    }

    /// Produces a test result that indicates the current test has failed.
    pub static fn failed(): TestResult {
        return TestResult.fromBool(false);
    }

    /// Produces a test result that indicates failure from a runtime error message.
    pub static fn fromError(msg: []const u8): TestResult {
        return TestResult {
            status: Status.fail,
            arguments: null,
            err_msg: msg,
            owns_arguments: false,
            owns_err: false,
        };
    }

    /// Produces a test result that instructs `QuickCheck` to discard this sample.
    pub static fn discard(): TestResult {
        return TestResult {
            status: Status.discard,
            arguments: null,
            err_msg: null,
            owns_arguments: false,
            owns_err: false,
        };
    }

    /// Converts a `bool` to a `TestResult` (`true` -> pass, `false` -> fail).
    pub static fn fromBool(b: bool): TestResult {
        return TestResult {
            status: if (b) Status.pass else Status.fail,
            arguments: null,
            err_msg: null,
            owns_arguments: false,
            owns_err: false,
        };
    }

    /// Returns `true` if this result describes a failing test.
    pub fn isFailure(): bool {
        return _.status == Status.fail;
    }

    /// Returns `true` if this result describes a passing test.
    pub fn isPass(): bool {
        return _.status == Status.pass;
    }

    /// Returns `true` if this result describes a discarded sample.
    pub fn isDiscard(): bool {
        return _.status == Status.discard;
    }

    /// Returns `true` if this result describes a failure with an error message.
    pub fn isError(): bool {
        return _.isFailure() && _.err_msg != null;
    }

    /// Formats a human-readable failure report (caller owns returned slice).
    pub fn failedMsg(alloc: std.mem.Allocator): ![]u8 {
        const args_part = _.arguments orelse "No Arguments Provided";
        if (em := _.err_msg) {
            return try std.fmt.allocPrint(
                alloc,
                "[quickcheck] TEST FAILED (runtime error). Arguments: ({s})\nError: {s}",
                .{ args_part, em },
            );
        }
        return try std.fmt.allocPrint(
            alloc,
            "[quickcheck] TEST FAILED. Arguments: ({s})",
            .{ args_part },
        );
    }

    /// Release any heap-allocated argument or error buffers owned by this `TestResult`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owns_arguments) {
            if (a := _.arguments) {
                alloc.free(a);
            }
            _.arguments = null;
            _.owns_arguments = false;
        }
        if (_.owns_err) {
            if (e := _.err_msg) {
                alloc.free(e);
            }
            _.err_msg = null;
            _.owns_err = false;
        }
    }
}

/// Outcome of a `QuickCheck.quicktest*` run.
pub struct QuickCheckOutcome {
    passed: u64,
    discarded: u64,
    failure: TestResult?,

    pub fn isOk(): bool {
        return _.failure == null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (f := _.failure) {
            let mut_f = f;
            mut_f.deinit(alloc);
            _.failure = null;
        }
    }
}

pub const DEFAULT_TESTS: u64 = 100;
pub const DEFAULT_MAX_TESTS: u64 = 10_000;
pub const DEFAULT_GENERATOR_SIZE: usize = 100;
pub const DEFAULT_MIN_TESTS_PASSED: u64 = 0;

/// Property function signatures supported directly by `QuickCheck`.
pub type PropI64Fn = *const fn(v: i64) TestResult;
pub type PropU64Fn = *const fn(v: u64) TestResult;
pub type PropBoolFn = *const fn(v: bool) TestResult;
pub type PropF64Fn = *const fn(v: f64) TestResult;
pub type PropPairI64Fn = *const fn(a: i64, b: i64) TestResult;
pub type PropVecBoolFn = *const fn(xs: []const bool) TestResult;
pub type PropVecI64Fn = *const fn(xs: []const i64) TestResult;
pub type PropStringFn = *const fn(s: []const u8) TestResult;

/// The main `QuickCheck` type for configuring and executing property-based tests.
pub struct QuickCheck {
    n_tests: u64,
    n_max_tests: u64,
    n_min_tests_passed: u64,
    gen: Gen,

    /// Creates a new `QuickCheck` runner with default configuration
    /// (100 tests, 10000 max tests, generator size 100, min passed 0).
    pub static fn init(): QuickCheck {
        return QuickCheck {
            n_tests: DEFAULT_TESTS,
            n_max_tests: DEFAULT_MAX_TESTS,
            n_min_tests_passed: DEFAULT_MIN_TESTS_PASSED,
            gen: Gen.init(DEFAULT_GENERATOR_SIZE),
        };
    }

    /// Creates a default `QuickCheck` runner.
    pub static fn default(): QuickCheck {
        return QuickCheck.init();
    }

    /// Set the random number generator used by `QuickCheck`.
    pub fn withRng(rng_val: Gen): QuickCheck {
        return QuickCheck {
            n_tests: _.n_tests,
            n_max_tests: _.n_max_tests,
            n_min_tests_passed: _.n_min_tests_passed,
            gen: rng_val,
        };
    }

    /// Set the target number of passed tests.
    pub fn withTests(count: u64): QuickCheck {
        return QuickCheck {
            n_tests: count,
            n_max_tests: if (_.n_max_tests < count) count else _.n_max_tests,
            n_min_tests_passed: _.n_min_tests_passed,
            gen: _.gen,
        };
    }

    /// Set the maximum total invocations (including discards).
    pub fn withMaxTests(count: u64): QuickCheck {
        return QuickCheck {
            n_tests: _.n_tests,
            n_max_tests: count,
            n_min_tests_passed: _.n_min_tests_passed,
            gen: _.gen,
        };
    }

    /// Set the minimum number of passed tests required for success.
    pub fn withMinTestsPassed(count: u64): QuickCheck {
        return QuickCheck {
            n_tests: _.n_tests,
            n_max_tests: _.n_max_tests,
            n_min_tests_passed: count,
            gen: _.gen,
        };
    }

    /// Test an `i64` property with automatic counterexample shrinking.
    pub fn quicktestI64(*_, alloc: std.mem.Allocator, prop: PropI64Fn): !QuickCheckOutcome {
        let passed: u64 = 0;
        let discarded: u64 = 0;
        for (_iter of 0.._.n_max_tests) {
            if (passed >= _.n_tests) {
                break;
            }
            let witness = arbitraryI64(&_.gen);
            let res = prop(witness);
            if (res.isPass()) {
                passed += 1;
            } else if (res.isDiscard()) {
                discarded += 1;
            } else {
                // Shrink witness iteratively toward minimal failing case
                let shrinker = SignedShrinkerI64.init(witness);
                while (cand := shrinker.next()) {
                    const r2 = prop(cand);
                    if (r2.isFailure()) {
                        witness = cand;
                        res = r2;
                        shrinker = SignedShrinkerI64.init(witness);
                    }
                }
                res.arguments = try std.fmt.allocPrint(alloc, "{d}", .{ witness });
                res.owns_arguments = true;
                return QuickCheckOutcome { passed: passed, discarded: discarded, failure: res };
            }
        }
        return QuickCheckOutcome { passed: passed, discarded: discarded, failure: null };
    }

    /// Test a `u64` property with automatic counterexample shrinking.
    pub fn quicktestU64(*_, alloc: std.mem.Allocator, prop: PropU64Fn): !QuickCheckOutcome {
        let passed: u64 = 0;
        let discarded: u64 = 0;
        for (_iter of 0.._.n_max_tests) {
            if (passed >= _.n_tests) {
                break;
            }
            let witness = arbitraryU64(&_.gen);
            let res = prop(witness);
            if (res.isPass()) {
                passed += 1;
            } else if (res.isDiscard()) {
                discarded += 1;
            } else {
                let shrinker = UnsignedShrinkerU64.init(witness);
                while (cand := shrinker.next()) {
                    const r2 = prop(cand);
                    if (r2.isFailure()) {
                        witness = cand;
                        res = r2;
                        shrinker = UnsignedShrinkerU64.init(witness);
                    }
                }
                res.arguments = try std.fmt.allocPrint(alloc, "{d}", .{ witness });
                res.owns_arguments = true;
                return QuickCheckOutcome { passed: passed, discarded: discarded, failure: res };
            }
        }
        return QuickCheckOutcome { passed: passed, discarded: discarded, failure: null };
    }

    /// Test a `bool` property with automatic counterexample shrinking.
    pub fn quicktestBool(*_, alloc: std.mem.Allocator, prop: PropBoolFn): !QuickCheckOutcome {
        let passed: u64 = 0;
        let discarded: u64 = 0;
        for (_iter of 0.._.n_max_tests) {
            if (passed >= _.n_tests) {
                break;
            }
            let witness = arbitraryBool(&_.gen);
            let res = prop(witness);
            if (res.isPass()) {
                passed += 1;
            } else if (res.isDiscard()) {
                discarded += 1;
            } else {
                let shrinker = BoolShrinker.init(witness);
                while (cand := shrinker.next()) {
                    const r2 = prop(cand);
                    if (r2.isFailure()) {
                        witness = cand;
                        res = r2;
                        shrinker = BoolShrinker.init(witness);
                    }
                }
                res.arguments = try std.fmt.allocPrint(alloc, "{}", .{ witness });
                res.owns_arguments = true;
                return QuickCheckOutcome { passed: passed, discarded: discarded, failure: res };
            }
        }
        return QuickCheckOutcome { passed: passed, discarded: discarded, failure: null };
    }

    /// Test an `f64` property with automatic counterexample shrinking.
    pub fn quicktestF64(*_, alloc: std.mem.Allocator, prop: PropF64Fn): !QuickCheckOutcome {
        let passed: u64 = 0;
        let discarded: u64 = 0;
        for (_iter of 0.._.n_max_tests) {
            if (passed >= _.n_tests) {
                break;
            }
            let witness = arbitraryF64(&_.gen);
            let res = prop(witness);
            if (res.isPass()) {
                passed += 1;
            } else if (res.isDiscard()) {
                discarded += 1;
            } else {
                let shrinker = FloatShrinkerF64.init(witness);
                while (cand := shrinker.next()) {
                    const r2 = prop(cand);
                    if (r2.isFailure()) {
                        witness = cand;
                        res = r2;
                        shrinker = FloatShrinkerF64.init(witness);
                    }
                }
                res.arguments = try std.fmt.allocPrint(alloc, "{d}", .{ witness });
                res.owns_arguments = true;
                return QuickCheckOutcome { passed: passed, discarded: discarded, failure: res };
            }
        }
        return QuickCheckOutcome { passed: passed, discarded: discarded, failure: null };
    }

    /// Test a pair `(i64, i64)` property with automatic counterexample shrinking.
    pub fn quicktestPairI64(*_, alloc: std.mem.Allocator, prop: PropPairI64Fn): !QuickCheckOutcome {
        let passed: u64 = 0;
        let discarded: u64 = 0;
        for (_iter of 0.._.n_max_tests) {
            if (passed >= _.n_tests) {
                break;
            }
            let wa = arbitraryI64(&_.gen);
            let wb = arbitraryI64(&_.gen);
            let res = prop(wa, wb);
            if (res.isPass()) {
                passed += 1;
            } else if (res.isDiscard()) {
                discarded += 1;
            } else {
                let shrinker = PairI64Shrinker.init(wa, wb);
                while (cand := shrinker.next()) {
                    const r2 = prop(cand[0], cand[1]);
                    if (r2.isFailure()) {
                        wa = cand[0];
                        wb = cand[1];
                        res = r2;
                        shrinker = PairI64Shrinker.init(wa, wb);
                    }
                }
                res.arguments = try std.fmt.allocPrint(alloc, "{d}, {d}", .{ wa, wb });
                res.owns_arguments = true;
                return QuickCheckOutcome { passed: passed, discarded: discarded, failure: res };
            }
        }
        return QuickCheckOutcome { passed: passed, discarded: discarded, failure: null };
    }

    /// Test a `[]const bool` property with automatic counterexample shrinking
    /// (handles upstream regression issue #126: shrinks to `[true, true]`).
    pub fn quicktestVecBool(*_, alloc: std.mem.Allocator, prop: PropVecBoolFn): !QuickCheckOutcome {
        let passed: u64 = 0;
        let discarded: u64 = 0;
        for (_iter of 0.._.n_max_tests) {
            if (passed >= _.n_tests) {
                break;
            }
            let witness = try arbitraryVecBool(alloc, &_.gen);
            let res = prop(witness);
            if (res.isPass()) {
                alloc.free(witness);
                passed += 1;
            } else if (res.isDiscard()) {
                alloc.free(witness);
                discarded += 1;
            } else {
                let shrinker = BoolSliceShrinker.init(witness);
                while (cand := try shrinker.next(alloc)) {
                    const r2 = prop(cand);
                    if (r2.isFailure()) {
                        alloc.free(witness);
                        witness = cand;
                        res = r2;
                        shrinker = BoolSliceShrinker.init(witness);
                    } else {
                        alloc.free(cand);
                    }
                }
                res.arguments = try formatBoolSlice(alloc, witness);
                res.owns_arguments = true;
                alloc.free(witness);
                return QuickCheckOutcome { passed: passed, discarded: discarded, failure: res };
            }
        }
        return QuickCheckOutcome { passed: passed, discarded: discarded, failure: null };
    }

    /// Test a `[]const i64` property with automatic counterexample shrinking.
    pub fn quicktestVecI64(*_, alloc: std.mem.Allocator, prop: PropVecI64Fn): !QuickCheckOutcome {
        let passed: u64 = 0;
        let discarded: u64 = 0;
        for (_iter of 0.._.n_max_tests) {
            if (passed >= _.n_tests) {
                break;
            }
            let witness = try arbitraryVecI64(alloc, &_.gen);
            let res = prop(witness);
            if (res.isPass()) {
                alloc.free(witness);
                passed += 1;
            } else if (res.isDiscard()) {
                alloc.free(witness);
                discarded += 1;
            } else {
                let shrinker = I64SliceShrinker.init(witness);
                while (cand := try shrinker.next(alloc)) {
                    const r2 = prop(cand);
                    if (r2.isFailure()) {
                        alloc.free(witness);
                        witness = cand;
                        res = r2;
                        shrinker = I64SliceShrinker.init(witness);
                    } else {
                        alloc.free(cand);
                    }
                }
                res.arguments = try formatI64Slice(alloc, witness);
                res.owns_arguments = true;
                alloc.free(witness);
                return QuickCheckOutcome { passed: passed, discarded: discarded, failure: res };
            }
        }
        return QuickCheckOutcome { passed: passed, discarded: discarded, failure: null };
    }

    /// Test a UTF-8 string property with automatic counterexample shrinking.
    pub fn quicktestString(*_, alloc: std.mem.Allocator, prop: PropStringFn): !QuickCheckOutcome {
        let passed: u64 = 0;
        let discarded: u64 = 0;
        for (_iter of 0.._.n_max_tests) {
            if (passed >= _.n_tests) {
                break;
            }
            let witness = try arbitraryString(alloc, &_.gen);
            let res = prop(witness);
            if (res.isPass()) {
                alloc.free(witness);
                passed += 1;
            } else if (res.isDiscard()) {
                alloc.free(witness);
                discarded += 1;
            } else {
                let shrinker = StringShrinker.init(witness);
                while (cand := try shrinker.next(alloc)) {
                    const r2 = prop(cand);
                    if (r2.isFailure()) {
                        alloc.free(witness);
                        witness = cand;
                        res = r2;
                        shrinker = StringShrinker.init(witness);
                    } else {
                        alloc.free(cand);
                    }
                }
                res.arguments = try std.fmt.allocPrint(alloc, "\"{s}\"", .{ witness });
                res.owns_arguments = true;
                alloc.free(witness);
                return QuickCheckOutcome { passed: passed, discarded: discarded, failure: res };
            }
        }
        return QuickCheckOutcome { passed: passed, discarded: discarded, failure: null };
    }

    /// Enforce outcome against `min_tests_passed` and return error on failure.
    pub fn checkOutcome(outcome: QuickCheckOutcome): !u64 {
        if (!outcome.isOk()) {
            return QuickCheckError.TestFailed;
        }
        if (outcome.passed < _.n_min_tests_passed) {
            return QuickCheckError.InsufficientTests;
        }
        return outcome.passed;
    }
}

fn formatBoolSlice(alloc: std.mem.Allocator, xs: []const bool): ![]u8 {
    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);
    try buf.append(alloc, '[');
    for (i of 0..xs.len) {
        if (i > 0) {
            try buf.appendSlice(alloc, ", ");
        }
        try buf.appendSlice(alloc, if (xs[i]) "true" else "false");
    }
    try buf.append(alloc, ']');
    return try buf.toOwnedSlice(alloc);
}

fn formatI64Slice(alloc: std.mem.Allocator, xs: []const i64): ![]u8 {
    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);
    try buf.append(alloc, '[');
    for (i of 0..xs.len) {
        if (i > 0) {
            try buf.appendSlice(alloc, ", ");
        }
        const num = try std.fmt.allocPrint(alloc, "{d}", .{ xs[i] });
        defer alloc.free(num);
        try buf.appendSlice(alloc, num);
    }
    try buf.append(alloc, ']');
    return try buf.toOwnedSlice(alloc);
}

/// Convenience helper: run a default `QuickCheck` on an `i64` property.
pub fn quickcheckI64(alloc: std.mem.Allocator, prop: PropI64Fn): !u64 {
    let qc = QuickCheck.init();
    let out = try qc.quicktestI64(alloc, prop);
    defer out.deinit(alloc);
    return try qc.checkOutcome(out);
}

/// Convenience helper: run a default `QuickCheck` on a `[]const i64` property.
pub fn quickcheckVecI64(alloc: std.mem.Allocator, prop: PropVecI64Fn): !u64 {
    let qc = QuickCheck.init();
    let out = try qc.quicktestVecI64(alloc, prop);
    defer out.deinit(alloc);
    return try qc.checkOutcome(out);
}
