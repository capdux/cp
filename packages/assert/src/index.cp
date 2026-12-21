// Source: npm/assert@2.1.0 (git+https://github.com/browserify/commonjs-assert.git, MIT) | Upstream LOC: 1777 -> CP LOC: 1563 (88.0%)
const std = @import("std");

import {
    ErrorCode,
    NodeError,
    errorCodeName,
    errorBaseName,
    formatAmbiguousArgument,
    formatInvalidArgType,
    formatInvalidArgValue,
    formatInvalidReturnValue,
    formatMissingArgs,
} from "./errors.cp";

import {
    ValueKind,
    Value,
    Entry,
    MapEntry,
    RegExpVal,
    ErrVal,
    objectIs,
    numberObjectIs,
    strictEqualVal,
    looseEqual,
    isDeepEqual,
    isDeepStrictEqual,
} from "./comparisons.cp";

import {
    DiffMode,
    AssertionErrorOptions,
    AssertionError,
    readableOperator,
    inspectValue,
    createErrDiff,
    generateMessage,
} from "./assertion_error.cp";

pub const AssertErrorCode = ErrorCode;
pub const AssertNodeError = NodeError;
pub const AssertValueKind = ValueKind;
pub const AssertValue = Value;
pub const AssertEntry = Entry;
pub const AssertMapEntry = MapEntry;
pub const AssertRegExp = RegExpVal;
pub const AssertErrVal = ErrVal;
pub const AssertDiffMode = DiffMode;
pub const AssertErrorOptions = AssertionErrorOptions;
pub const AssertAssertionError = AssertionError;

pub const isDeepEqualFn = isDeepEqual;
pub const isDeepStrictEqualFn = isDeepStrictEqual;
pub const objectIsFn = objectIs;
pub const looseEqualFn = looseEqual;
pub const strictEqualFn = strictEqualVal;
pub const inspectValueFn = inspectValue;

pub const AssertResult = struct {
    passed: bool,
    failure: AssertionError? = null,

    pub static fn pass(): AssertResult {
        return AssertResult { passed: true, failure: null };
    }

    pub static fn failed(err: AssertionError): AssertResult {
        return AssertResult { passed: false, failure: err };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.failure != null) {
            let f = _.failure.?;
            f.deinit(alloc);
            _.failure = null;
        }
    }

    pub fn message(): ([]const u8)? {
        if (f := _.failure) return f.msg;
        return null;
    }

    pub fn operator(): ([]const u8)? {
        if (f := _.failure) return f.operator;
        return null;
    }
};

fn makeFailure(
    alloc: std.mem.Allocator,
    actual: Value,
    expected: Value,
    operator: []const u8,
    msg: ([]const u8)?,
): !AssertResult {
    const ae = try AssertionError.init(alloc, AssertionErrorOptions {
        msg: msg,
        actual: actual,
        expected: expected,
        operator: operator,
    });
    return AssertResult.failed(ae);
}

pub fn ok(alloc: std.mem.Allocator, val: Value, msg: ([]const u8)?): !AssertResult {
    if (val.isTruthy()) return AssertResult.pass();
    const eff_msg = msg ?? "The expression evaluated to a falsy value";
    return makeFailure(alloc, val, Value.boolean(true), "==", eff_msg);
}

pub fn equal(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
    if (looseEqual(actual, expected)) return AssertResult.pass();
    return makeFailure(alloc, actual, expected, "==", msg);
}

pub fn notEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
    if (!looseEqual(actual, expected)) return AssertResult.pass();
    return makeFailure(alloc, actual, expected, "!=", msg);
}

pub fn strictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
    if (objectIs(actual, expected)) return AssertResult.pass();
    return makeFailure(alloc, actual, expected, "strictEqual", msg);
}

pub fn notStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
    if (!objectIs(actual, expected)) return AssertResult.pass();
    return makeFailure(alloc, actual, expected, "notStrictEqual", msg);
}

pub fn deepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
    if (isDeepEqual(actual, expected)) return AssertResult.pass();
    return makeFailure(alloc, actual, expected, "deepEqual", msg);
}

pub fn notDeepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
    if (!isDeepEqual(actual, expected)) return AssertResult.pass();
    return makeFailure(alloc, actual, expected, "notDeepEqual", msg);
}

pub fn deepStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
    if (isDeepStrictEqual(actual, expected)) return AssertResult.pass();
    return makeFailure(alloc, actual, expected, "deepStrictEqual", msg);
}

pub fn notDeepStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
    if (!isDeepStrictEqual(actual, expected)) return AssertResult.pass();
    return makeFailure(alloc, actual, expected, "notDeepStrictEqual", msg);
}

pub fn fail(alloc: std.mem.Allocator, msg: ([]const u8)?): !AssertResult {
    const eff_msg = msg ?? "Failed";
    let ae = try AssertionError.init(alloc, AssertionErrorOptions {
        msg: eff_msg,
        actual: Value.undef(),
        expected: Value.undef(),
        operator: "fail",
    });
    if (msg == null) ae.generated_message = true;
    return AssertResult.failed(ae);
}

pub fn failWith(
    alloc: std.mem.Allocator,
    actual: Value,
    expected: Value,
    msg: ([]const u8)?,
    operator: ([]const u8)?,
): !AssertResult {
    const op = operator ?? "!=";
    return makeFailure(alloc, actual, expected, op, msg);
}

pub fn ifError(alloc: std.mem.Allocator, val: Value): !AssertResult {
    if (val.isNullish()) return AssertResult.pass();
    const inspected = try inspectValue(alloc, val, false);
    defer { unsafe { alloc.free(inspected); } }
    const full_msg = try std.fmt.allocPrint(alloc, "ifError got unwanted exception: {s}", .{ inspected });
    defer { unsafe { alloc.free(full_msg); } }
    return makeFailure(alloc, val, Value.nil(), "ifError", full_msg);
}

// ============================================================================
// Pattern / Regular Expression Matching (for assert.match & assert.doesNotMatch)
// ============================================================================

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn charEq(a: u8, b: u8, case_insensitive: bool): bool {
    if (case_insensitive) return toLowerAscii(a) == toLowerAscii(b);
    return a == b;
}

fn isWordChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn isDigitChar(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isSpaceChar(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0b || c == 0x0c;
}

const TokenMatch = struct {
    matched: bool,
    next_pi: usize,
};

fn matchClass(pat: []const u8, pi: usize, ch: u8, ci: bool): TokenMatch {
    let i = pi + 1;
    let negate = false;
    if (i < pat.len && pat[i] == '^') {
        negate = true;
        i += 1;
    }
    let found = false;
    while (i < pat.len && pat[i] != ']') {
        if (i + 2 < pat.len && pat[i + 1] == '-' && pat[i + 2] != ']') {
            const lo = if (ci) toLowerAscii(pat[i]) else pat[i];
            const hi = if (ci) toLowerAscii(pat[i + 2]) else pat[i + 2];
            const c = if (ci) toLowerAscii(ch) else ch;
            if (c >= lo && c <= hi) found = true;
            i += 3;
        } else {
            if (charEq(pat[i], ch, ci)) found = true;
            i += 1;
        }
    }
    const next_i = if (i < pat.len && pat[i] == ']') i + 1 else i;
    return TokenMatch {
        matched: if (negate) !found else found,
        next_pi: next_i,
    };
}

fn atomEnd(pat: []const u8, pi: usize): usize {
    if (pi >= pat.len) return pi;
    if (pat[pi] == '\\' && pi + 1 < pat.len) return pi + 2;
    if (pat[pi] == '[') {
        let j = pi + 1;
        if (j < pat.len && pat[j] == '^') j += 1;
        while (j < pat.len && pat[j] != ']') j += 1;
        return if (j < pat.len) j + 1 else j;
    }
    return pi + 1;
}

fn matchAtom(pat: []const u8, pi: usize, ch: u8, ci: bool): bool {
    if (pi >= pat.len) return false;
    const pc = pat[pi];
    if (pc == '.') return ch != '\n';
    if (pc == '\\' && pi + 1 < pat.len) {
        const esc = pat[pi + 1];
        return switch (esc) {
            'd' => isDigitChar(ch),
            'D' => !isDigitChar(ch),
            'w' => isWordChar(ch),
            'W' => !isWordChar(ch),
            's' => isSpaceChar(ch),
            'S' => !isSpaceChar(ch),
            'n' => ch == '\n',
            'r' => ch == '\r',
            't' => ch == '\t',
            else => charEq(esc, ch, ci),
        };
    }
    if (pc == '[') {
        return matchClass(pat, pi, ch, ci).matched;
    }
    return charEq(pc, ch, ci);
}

fn matchHere(pat: []const u8, pi: usize, text: []const u8, ti: usize, ci: bool, depth: usize): bool {
    if (depth > 256) return false;
    if (pi >= pat.len) return true;
    if (pat[pi] == '$' && pi + 1 == pat.len) return ti == text.len;

    const end_pi = atomEnd(pat, pi);
    if (end_pi < pat.len) {
        const q = pat[end_pi];
        if (q == '*') {
            if (matchHere(pat, end_pi + 1, text, ti, ci, depth + 1)) return true;
            let k = ti;
            while (k < text.len && matchAtom(pat, pi, text[k], ci)) {
                k += 1;
                if (matchHere(pat, end_pi + 1, text, k, ci, depth + 1)) return true;
            }
            return false;
        }
        if (q == '+') {
            let k = ti;
            while (k < text.len && matchAtom(pat, pi, text[k], ci)) {
                k += 1;
                if (matchHere(pat, end_pi + 1, text, k, ci, depth + 1)) return true;
            }
            return false;
        }
        if (q == '?') {
            if (matchHere(pat, end_pi + 1, text, ti, ci, depth + 1)) return true;
            if (ti < text.len && matchAtom(pat, pi, text[ti], ci)) {
                return matchHere(pat, end_pi + 1, text, ti + 1, ci, depth + 1);
            }
            return false;
        }
    }

    if (ti < text.len && matchAtom(pat, pi, text[ti], ci)) {
        return matchHere(pat, end_pi, text, ti + 1, ci, depth + 1);
    }
    return false;
}

pub fn regexpTest(re: RegExpVal, text: []const u8): bool {
    let ci = false;
    for (f of re.flags) {
        if (f == 'i') ci = true;
    }
    if (re.source.len == 0) return true;
    if (re.source[0] == '^') {
        return matchHere(re.source, 1, text, 0, ci, 0);
    }
    let start: usize = 0;
    while (start <= text.len) {
        if (matchHere(re.source, 0, text, start, ci, 0)) return true;
        start += 1;
    }
    return false;
}

pub fn assertMatch(alloc: std.mem.Allocator, text: []const u8, pattern: RegExpVal, msg: ([]const u8)?): !AssertResult {
    if (regexpTest(pattern, text)) return AssertResult.pass();
    return makeFailure(
        alloc,
        Value.str(text),
        Value.regexp(pattern.source, pattern.flags),
        "match",
        msg,
    );
}

pub fn doesNotMatch(alloc: std.mem.Allocator, text: []const u8, pattern: RegExpVal, msg: ([]const u8)?): !AssertResult {
    if (!regexpTest(pattern, text)) return AssertResult.pass();
    return makeFailure(
        alloc,
        Value.str(text),
        Value.regexp(pattern.source, pattern.flags),
        "doesNotMatch",
        msg,
    );
}

// ============================================================================
// Exception / Rejection Assertions (throws, doesNotThrow, rejects, doesNotReject)
// ============================================================================

pub const ErrorExpectationKind = enum { any_error, by_name, by_message, by_regex, by_code };

pub struct ErrorExpectation {
    kind: ErrorExpectationKind = .any_error,
    text: []const u8 = "",
    flags: []const u8 = "",

    pub static fn any(): ErrorExpectation { return ErrorExpectation { kind: .any_error }; }
    pub static fn name(n: []const u8): ErrorExpectation { return ErrorExpectation { kind: .by_name, text: n }; }
    pub static fn message(m: []const u8): ErrorExpectation { return ErrorExpectation { kind: .by_message, text: m }; }
    pub static fn regex(src: []const u8, fl: []const u8): ErrorExpectation {
        return ErrorExpectation { kind: .by_regex, text: src, flags: fl };
    }
    pub static fn code(c: []const u8): ErrorExpectation { return ErrorExpectation { kind: .by_code, text: c }; }
}

fn matchesExpectedError(thrown: ErrVal, exp: ErrorExpectation): bool {
    return switch (exp.kind) {
        .any_error => true,
        .by_name => std.mem.eql(u8, thrown.name, exp.text),
        .by_message => std.mem.eql(u8, thrown.msg, exp.text),
        .by_regex => regexpTest(RegExpVal { source: exp.text, flags: exp.flags }, thrown.msg),
        .by_code => if (c := thrown.code) std.mem.eql(u8, c, exp.text) else false,
    };
}

pub fn throws(
    alloc: std.mem.Allocator,
    thrown: ErrVal?,
    expected: ErrorExpectation,
    msg: ([]const u8)?,
): !AssertResult {
    if (thrown == null) {
        const eff_msg = msg ?? "Missing expected exception.";
        return makeFailure(alloc, Value.undef(), Value.str(expected.text), "throws", eff_msg);
    }
    const err_val = thrown.?;
    if (matchesExpectedError(err_val, expected)) return AssertResult.pass();
    const eff_msg = msg ?? "The thrown error did not match the expected error.";
    return makeFailure(
        alloc,
        Value.err(err_val.name, err_val.msg),
        Value.str(expected.text),
        "throws",
        eff_msg,
    );
}

pub fn doesNotThrow(
    alloc: std.mem.Allocator,
    thrown: ErrVal?,
    expected: ErrorExpectation?,
    msg: ([]const u8)?,
): !AssertResult {
    if (thrown == null) return AssertResult.pass();
    const err_val = thrown.?;
    if (exp := expected) {
        if (!matchesExpectedError(err_val, exp)) return AssertResult.pass();
    }
    const eff_msg = msg ?? "Got unwanted exception.";
    return makeFailure(
        alloc,
        Value.err(err_val.name, err_val.msg),
        Value.undef(),
        "doesNotThrow",
        eff_msg,
    );
}

pub fn rejects(
    alloc: std.mem.Allocator,
    rejected: ErrVal?,
    expected: ErrorExpectation,
    msg: ([]const u8)?,
): !AssertResult {
    if (rejected == null) {
        const eff_msg = msg ?? "Missing expected rejection.";
        return makeFailure(alloc, Value.undef(), Value.str(expected.text), "rejects", eff_msg);
    }
    const err_val = rejected.?;
    if (matchesExpectedError(err_val, expected)) return AssertResult.pass();
    const eff_msg = msg ?? "The rejected error did not match the expected error.";
    return makeFailure(
        alloc,
        Value.err(err_val.name, err_val.msg),
        Value.str(expected.text),
        "rejects",
        eff_msg,
    );
}

pub fn doesNotReject(
    alloc: std.mem.Allocator,
    rejected: ErrVal?,
    expected: ErrorExpectation?,
    msg: ([]const u8)?,
): !AssertResult {
    if (rejected == null) return AssertResult.pass();
    const err_val = rejected.?;
    if (exp := expected) {
        if (!matchesExpectedError(err_val, exp)) return AssertResult.pass();
    }
    const eff_msg = msg ?? "Got unwanted rejection.";
    return makeFailure(
        alloc,
        Value.err(err_val.name, err_val.msg),
        Value.undef(),
        "doesNotReject",
        eff_msg,
    );
}

// ============================================================================
// Strict Mode Helpers (assert.strict)
// ============================================================================

pub struct StrictAssert {
    pub static fn ok(alloc: std.mem.Allocator, val: Value, msg: ([]const u8)?): !AssertResult {
        if (val.isTruthy()) return AssertResult.pass();
        return makeFailure(alloc, val, Value.boolean(true), "==", msg ?? "The expression evaluated to a falsy value");
    }

    pub static fn equal(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
        return strictEqual(alloc, actual, expected, msg);
    }

    pub static fn notEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
        return notStrictEqual(alloc, actual, expected, msg);
    }

    pub static fn deepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
        return deepStrictEqual(alloc, actual, expected, msg);
    }

    pub static fn notDeepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: ([]const u8)?): !AssertResult {
        return notDeepStrictEqual(alloc, actual, expected, msg);
    }
}

// ============================================================================
// Node.js assert.CallTracker
// ============================================================================

pub struct TrackedCall {
    id: usize,
    name: []const u8,
    expected: usize,
    actual: usize = 0,
}

pub struct CallTracker {
    alloc: std.mem.Allocator,
    tracked: std.ArrayListUnmanaged(TrackedCall) = .empty,

    pub static fn init(alloc: std.mem.Allocator): CallTracker {
        return CallTracker { alloc: alloc };
    }

    pub fn deinit(*_) {
        _.tracked.deinit(_.alloc);
    }

    pub fn calls(*_, name: []const u8, exact: usize): !usize {
        const id = _.tracked.items.len;
        try _.tracked.append(_.alloc, TrackedCall {
            id: id,
            name: name,
            expected: exact,
            actual: 0,
        });
        return id;
    }

    pub fn record(*_, id: usize): bool {
        if (id >= _.tracked.items.len) return false;
        _.tracked.items[id].actual += 1;
        return true;
    }

    pub fn report(alloc: std.mem.Allocator): ![]TrackedCall {
        let out: std.ArrayListUnmanaged(TrackedCall) = .empty;
        errdefer out.deinit(alloc);
        for (c of _.tracked.items) {
            if (c.actual != c.expected) {
                try out.append(alloc, c);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn verify(alloc: std.mem.Allocator): !AssertResult {
        const failed_calls = try _.report(alloc);
        defer { unsafe { alloc.free(failed_calls); } }
        if (failed_calls.len == 0) return AssertResult.pass();
        const first = failed_calls[0];
        const msg = try std.fmt.allocPrint(
            alloc,
            "Expected the {s} function to be executed {d} time(s) but was executed {d} time(s).",
            .{ first.name, first.expected, first.actual },
        );
        defer { unsafe { alloc.free(msg); } }
        return makeFailure(
            alloc,
            Value.int(@intCast(first.actual)),
            Value.int(@intCast(first.expected)),
            "CallTracker.verify",
            msg,
        );
    }

    pub fn reset(*_) {
        _.tracked.clearRetainingCapacity();
    }
}
