// Fluent assertion engine, code/output predicates, and rich failure diagnostics.
// Mirrors crates.io/assert_cmd/src/assert.rs.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { startsWith, endsWith } from "cap:ascii";
import { formatUnifiedDiff } from "cap:diff";
import { Palette } from "./color.cp";
import { ExitStatus, Output, writeDebugBytes } from "./output.cp";
import { Command } from "./cmd.cp";

// ============================================================================
// Code Predicates (EqCodePredicate, NeCodePredicate, InCodePredicate, Range)
// ============================================================================

/// Kind of exit-code predicate.
pub enum CodePredicateKind: u8 {
    eq,
    ne,
    in_slice,
    in_range,
    custom,
}

/// Custom predicate callback for exit codes.
pub type CodePredicateFn = *const fn (code: i32) bool;

/// Predicate evaluated against a process exit code (`i32`).
pub struct CodePredicate {
    kind: CodePredicateKind,
    target: i32,
    range_end: i32,
    allowed: []const i32,
    custom_fn: CodePredicateFn?,
    description: []const u8,

    /// Match an exact exit code (`code == expected`).
    pub static fn eq(expected: i32): CodePredicate {
        return CodePredicate {
            kind: CodePredicateKind.eq,
            target: expected,
            range_end: expected,
            allowed: &.{},
            custom_fn: null,
            description: "eq",
        };
    }

    /// Match any exit code not equal to `forbidden` (`code != forbidden`).
    pub static fn ne(forbidden: i32): CodePredicate {
        return CodePredicate {
            kind: CodePredicateKind.ne,
            target: forbidden,
            range_end: forbidden,
            allowed: &.{},
            custom_fn: null,
            description: "ne",
        };
    }

    /// Match if exit code is contained in `codes`.
    pub static fn inSlice(codes: []const i32): CodePredicate {
        return CodePredicate {
            kind: CodePredicateKind.in_slice,
            target: 0,
            range_end: 0,
            allowed: codes,
            custom_fn: null,
            description: "in",
        };
    }

    /// Match if exit code is within inclusive range `[min_code, max_code]`.
    pub static fn inRange(min_code: i32, max_code: i32): CodePredicate {
        return CodePredicate {
            kind: CodePredicateKind.in_range,
            target: min_code,
            range_end: max_code,
            allowed: &.{},
            custom_fn: null,
            description: "range",
        };
    }

    /// Match using a custom predicate function.
    pub static fn fromFn(desc: []const u8, func: CodePredicateFn): CodePredicate {
        return CodePredicate {
            kind: CodePredicateKind.custom,
            target: 0,
            range_end: 0,
            allowed: &.{},
            custom_fn: func,
            description: desc,
        };
    }

    /// Evaluate the predicate against an exit code.
    pub fn eval(code: i32): bool {
        switch (_.kind) {
            CodePredicateKind.eq => return code == _.target,
            CodePredicateKind.ne => return code != _.target,
            CodePredicateKind.in_slice => {
                for (c of _.allowed) {
                    if (c == code) {
                        return true;
                    }
                }
                return false;
            },
            CodePredicateKind.in_range => return code >= _.target and code <= _.range_end,
            CodePredicateKind.custom => {
                if (f := _.custom_fn) {
                    return f(code);
                }
                return false;
            },
        }
    }

    /// Format a human-readable description of this code predicate.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        let buf: [32]u8 = undefined;

        switch (_.kind) {
            CodePredicateKind.eq => {
                try out.appendSlice("let == ");
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.target}) catch "0";
                try out.appendSlice(s);
            },
            CodePredicateKind.ne => {
                try out.appendSlice("let != ");
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.target}) catch "0";
                try out.appendSlice(s);
            },
            CodePredicateKind.in_slice => {
                try out.appendSlice("let in [");
                let i: usize = 0;
                while (i < _.allowed.len) {
                    if (i > 0) {
                        try out.appendSlice(", ");
                    }
                    const s = std.fmt.bufPrint(&buf, "{d}", .{_.allowed[i]}) catch "0";
                    try out.appendSlice(s);
                    i += 1;
                }
                try out.appendByte(']');
            },
            CodePredicateKind.in_range => {
                try out.appendSlice("let in ");
                const lo = std.fmt.bufPrint(&buf, "{d}", .{_.target}) catch "0";
                try out.appendSlice(lo);
                try out.appendSlice("..=");
                const hi = std.fmt.bufPrint(&buf, "{d}", .{_.range_end}) catch "0";
                try out.appendSlice(hi);
            },
            CodePredicateKind.custom => {
                try out.appendSlice(_.description);
            },
        }
        return try out.toOwnedSlice();
    }
}

/// Named alias matching upstream `EqCodePredicate`.
pub struct EqCodePredicate {
    expected: i32,

    pub static fn init(expected: i32): EqCodePredicate {
        return EqCodePredicate { expected: expected };
    }

    pub fn eval(code: i32): bool {
        return code == _.expected;
    }

    pub fn toCodePredicate(): CodePredicate {
        return CodePredicate.eq(_.expected);
    }
}

/// Named alias matching upstream `InCodePredicate`.
pub struct InCodePredicate {
    codes: []const i32,

    pub static fn init(codes: []const i32): InCodePredicate {
        return InCodePredicate { codes: codes };
    }

    pub fn eval(code: i32): bool {
        for (c of _.codes) {
            if (c == code) {
                return true;
            }
        }
        return false;
    }

    pub fn toCodePredicate(): CodePredicate {
        return CodePredicate.inSlice(_.codes);
    }
}

// ============================================================================
// Output Predicates (BytesContent, StrContent, StrPredicate, Glob, Custom)
// ============================================================================

/// Kind of output predicate evaluated on stdout or stderr bytes.
pub enum OutputPredicateKind: u8 {
    bytes_eq,
    bytes_contains,
    str_eq,
    str_ne,
    str_contains,
    str_starts_with,
    str_ends_with,
    str_is_empty,
    str_not_empty,
    str_glob,
    str_line_count,
    custom_bytes,
    custom_str,
}

pub type BytesPredicateFn = *const fn (actual: []const u8) bool;
pub type StrPredicateFn = *const fn (actual: []const u8) bool;

/// Predicate evaluated against stdout or stderr output.
pub struct OutputPredicate {
    kind: OutputPredicateKind,
    expected_bytes: []const u8,
    expected_count: usize,
    negated: bool,
    trim_whitespace: bool,
    case_insensitive: bool,
    bytes_fn: BytesPredicateFn?,
    str_fn: StrPredicateFn?,
    description: []const u8,

    /// Exact byte equality (`BytesContentOutputPredicate`).
    pub static fn bytesEq(expected: []const u8): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.bytes_eq,
            expected_bytes: expected,
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "bytes_eq",
        };
    }

    /// Raw byte subsequence search.
    pub static fn bytesContains(needle: []const u8): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.bytes_contains,
            expected_bytes: needle,
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "bytes_contains",
        };
    }

    /// Exact UTF-8 string equality (`StrContentOutputPredicate`).
    pub static fn strEq(expected: []const u8): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_eq,
            expected_bytes: expected,
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "str_eq",
        };
    }

    /// UTF-8 string inequality.
    pub static fn strNe(expected: []const u8): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_ne,
            expected_bytes: expected,
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "str_ne",
        };
    }

    /// UTF-8 substring containment.
    pub static fn strContains(needle: []const u8): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_contains,
            expected_bytes: needle,
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "str_contains",
        };
    }

    /// UTF-8 prefix match.
    pub static fn strStartsWith(prefix: []const u8): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_starts_with,
            expected_bytes: prefix,
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "str_starts_with",
        };
    }

    /// UTF-8 suffix match.
    pub static fn strEndsWith(suffix: []const u8): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_ends_with,
            expected_bytes: suffix,
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "str_ends_with",
        };
    }

    /// Output must be empty (`len == 0`).
    pub static fn isEmpty(): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_is_empty,
            expected_bytes: "",
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "is_empty",
        };
    }

    /// Output must be non-empty (`len > 0`).
    pub static fn notEmpty(): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_not_empty,
            expected_bytes: "",
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "not_empty",
        };
    }

    /// Wildcard glob match (`*` matches any sequence, `?` matches any single byte).
    pub static fn strGlob(pattern: []const u8): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_glob,
            expected_bytes: pattern,
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "str_glob",
        };
    }

    /// Assert exact number of lines in UTF-8 output.
    pub static fn lineCount(count: usize): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.str_line_count,
            expected_bytes: "",
            expected_count: count,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: null,
            description: "line_count",
        };
    }

    /// Custom byte-slice predicate.
    pub static fn fromBytesFn(desc: []const u8, func: BytesPredicateFn): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.custom_bytes,
            expected_bytes: "",
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: func,
            str_fn: null,
            description: desc,
        };
    }

    /// Custom UTF-8 string predicate (fails if actual bytes are invalid UTF-8).
    pub static fn fromStrFn(desc: []const u8, func: StrPredicateFn): OutputPredicate {
        return OutputPredicate {
            kind: OutputPredicateKind.custom_str,
            expected_bytes: "",
            expected_count: 0,
            negated: false,
            trim_whitespace: false,
            case_insensitive: false,
            bytes_fn: null,
            str_fn: func,
            description: desc,
        };
    }

    /// Negate this predicate.
    pub fn not(): OutputPredicate {
        return OutputPredicate {
            kind: _.kind,
            expected_bytes: _.expected_bytes,
            expected_count: _.expected_count,
            negated: !_.negated,
            trim_whitespace: _.trim_whitespace,
            case_insensitive: _.case_insensitive,
            bytes_fn: _.bytes_fn,
            str_fn: _.str_fn,
            description: _.description,
        };
    }

    /// Trim leading and trailing ASCII whitespace before comparing strings.
    pub fn trim(): OutputPredicate {
        return OutputPredicate {
            kind: _.kind,
            expected_bytes: _.expected_bytes,
            expected_count: _.expected_count,
            negated: _.negated,
            trim_whitespace: true,
            case_insensitive: _.case_insensitive,
            bytes_fn: _.bytes_fn,
            str_fn: _.str_fn,
            description: _.description,
        };
    }

    /// Enable ASCII case-insensitive comparison.
    pub fn ignoreCase(): OutputPredicate {
        return OutputPredicate {
            kind: _.kind,
            expected_bytes: _.expected_bytes,
            expected_count: _.expected_count,
            negated: _.negated,
            trim_whitespace: _.trim_whitespace,
            case_insensitive: true,
            bytes_fn: _.bytes_fn,
            str_fn: _.str_fn,
            description: _.description,
        };
    }

    /// Returns true if this predicate requires valid UTF-8 input.
    pub fn requiresUtf8(): bool {
        switch (_.kind) {
            OutputPredicateKind.bytes_eq,
            OutputPredicateKind.bytes_contains,
            OutputPredicateKind.custom_bytes => return false,
            else => return true,
        }
    }

    /// Evaluate the predicate against raw output bytes.
    pub fn eval(actual: []const u8): bool {
        if (_.requiresUtf8() and !std.unicode.utf8ValidateSlice(actual)) {
            return false;
        }
        const subject = if (_.trim_whitespace) trimAscii(actual) else actual;
        const expected = if (_.trim_whitespace) trimAscii(_.expected_bytes) else _.expected_bytes;

        let matched = false;
        switch (_.kind) {
            OutputPredicateKind.bytes_eq => {
                matched = std.mem.eql(u8, actual, _.expected_bytes);
            },
            OutputPredicateKind.bytes_contains => {
                matched = std.mem.indexOf(u8, actual, _.expected_bytes) != null;
            },
            OutputPredicateKind.str_eq => {
                matched = if (_.case_insensitive) asciiEqlIgnoreCase(subject, expected) else std.mem.eql(u8, subject, expected);
            },
            OutputPredicateKind.str_ne => {
                matched = if (_.case_insensitive) !asciiEqlIgnoreCase(subject, expected) else !std.mem.eql(u8, subject, expected);
            },
            OutputPredicateKind.str_contains => {
                matched = if (_.case_insensitive) asciiContainsIgnoreCase(subject, expected) else (std.mem.indexOf(u8, subject, expected) != null);
            },
            OutputPredicateKind.str_starts_with => {
                matched = if (_.case_insensitive) asciiStartsWithIgnoreCase(subject, expected) else startsWith(subject, expected);
            },
            OutputPredicateKind.str_ends_with => {
                matched = if (_.case_insensitive) asciiEndsWithIgnoreCase(subject, expected) else endsWith(subject, expected);
            },
            OutputPredicateKind.str_is_empty => {
                matched = subject.len == 0;
            },
            OutputPredicateKind.str_not_empty => {
                matched = subject.len > 0;
            },
            OutputPredicateKind.str_glob => {
                matched = globMatch(expected, subject);
            },
            OutputPredicateKind.str_line_count => {
                matched = countLines(subject) == _.expected_count;
            },
            OutputPredicateKind.custom_bytes => {
                if (f := _.bytes_fn) {
                    matched = f(actual);
                }
            },
            OutputPredicateKind.custom_str => {
                if (f := _.str_fn) {
                    matched = f(subject);
                }
            },
        }
        return if (_.negated) !matched else matched;
    }

    /// Format a diagnostic explanation of why the predicate failed on `actual`.
    pub fn formatFailure(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), actual: []const u8, palette: Palette): !void {
        if (_.requiresUtf8() and !std.unicode.utf8ValidateSlice(actual)) {
            try palette.writeError(alloc, out, "Invalid UTF-8 in command output");
            try out.append(alloc, '\n');
            return;
        }

        if (_.negated) {
            try out.appendSlice(alloc, "not(");
        }
        try out.appendSlice(alloc, _.description);
        if (_.negated) {
            try out.append(alloc, ')');
        }

        switch (_.kind) {
            OutputPredicateKind.str_eq, OutputPredicateKind.bytes_eq => {
                try out.appendSlice(alloc, "\nexpected=");
                try writeDebugBytes(alloc, out, _.expected_bytes);
                try out.appendSlice(alloc, "\n  actual=");
                try writeDebugBytes(alloc, out, actual);
                try out.append(alloc, '\n');
                if (_.kind == OutputPredicateKind.str_eq and std.unicode.utf8ValidateSlice(actual)) {
                    const unified = formatUnifiedDiff(alloc, "expected", "actual", _.expected_bytes, actual, 3) catch null;
                    if (u := unified) {
                        defer { unsafe { alloc.free(u); } }
                        if (u.len > 0) {
                            try out.appendSlice(alloc, "diff:\n");
                            try out.appendSlice(alloc, u);
                        }
                    }
                }
            },
            OutputPredicateKind.str_contains,
            OutputPredicateKind.bytes_contains,
            OutputPredicateKind.str_starts_with,
            OutputPredicateKind.str_ends_with,
            OutputPredicateKind.str_glob => {
                try out.appendSlice(alloc, "\npattern=");
                try writeDebugBytes(alloc, out, _.expected_bytes);
                try out.appendSlice(alloc, "\n actual=");
                try writeDebugBytes(alloc, out, actual);
                try out.append(alloc, '\n');
            },
            OutputPredicateKind.str_line_count => {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "\nexpected_lines={d}, actual_lines={d}\n", .{ _.expected_count, countLines(actual) }) catch "\n";
                try out.appendSlice(alloc, s);
            },
            else => {
                try out.appendSlice(alloc, "\nactual=");
                try writeDebugBytes(alloc, out, actual);
                try out.append(alloc, '\n');
            },
        }
    }
}

/// Named alias matching upstream `BytesContentOutputPredicate`.
pub struct BytesContentOutputPredicate {
    expected: []const u8,

    pub static fn init(expected: []const u8): BytesContentOutputPredicate {
        return BytesContentOutputPredicate { expected: expected };
    }

    pub fn eval(actual: []const u8): bool {
        return std.mem.eql(u8, actual, _.expected);
    }

    pub fn toOutputPredicate(): OutputPredicate {
        return OutputPredicate.bytesEq(_.expected);
    }
}

/// Named alias matching upstream `StrContentOutputPredicate`.
pub struct StrContentOutputPredicate {
    expected: []const u8,

    pub static fn init(expected: []const u8): StrContentOutputPredicate {
        return StrContentOutputPredicate { expected: expected };
    }

    pub fn eval(actual: []const u8): bool {
        if (!std.unicode.utf8ValidateSlice(actual)) {
            return false;
        }
        return std.mem.eql(u8, actual, _.expected);
    }

    pub fn toOutputPredicate(): OutputPredicate {
        return OutputPredicate.strEq(_.expected);
    }
}

// ============================================================================
// AssertReason, ContextEntry, AssertError, Assert
// ============================================================================

/// Categorizes why an assertion on command output failed.
pub enum AssertReason: u8 {
    unexpected_failure,
    unexpected_success,
    unexpected_completion,
    unexpected_return_code,
    unexpected_stdout,
    unexpected_stderr,
}

/// Additional key/value context entry attached to an Assert via `appendContext`.
pub struct ContextEntry {
    name: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = &.{};
        }
        if (_.value.len > 0) {
            unsafe { alloc.free(_.value); }
            _.value = &.{};
        }
    }
}

/// Detailed error produced when a `try_*` assertion fails.
pub struct AssertError {
    reason: AssertReason,
    detail: []u8,
    cmd_repr: []u8,
    output_val: Output,
    palette: Palette,

    pub static fn init(
        alloc: std.mem.Allocator,
        reason: AssertReason,
        detail: []const u8,
        cmd_repr: []const u8,
        output: Output,
        palette: Palette,
    ): !AssertError {
        const d_copy = try unsafe { alloc.dupe(u8, detail) };
        errdefer { unsafe { alloc.free(d_copy); } }
        const c_copy = try unsafe { alloc.dupe(u8, cmd_repr) };
        errdefer { unsafe { alloc.free(c_copy); } }
        const o_copy = try output.clone(alloc);
        return AssertError {
            reason: reason,
            detail: d_copy,
            cmd_repr: c_copy,
            output_val: o_copy,
            palette: palette,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) {
            unsafe { alloc.free(_.detail); }
            _.detail = &.{};
        }
        if (_.cmd_repr.len > 0) {
            unsafe { alloc.free(_.cmd_repr); }
            _.cmd_repr = &.{};
        }
        _.output_val.deinit(alloc);
    }

    pub fn getReason(): AssertReason {
        return _.reason;
    }

    pub fn getDetail(): []const u8 {
        return _.detail;
    }

    pub fn getOutput(*_): *const Output {
        return &_.output_val;
    }

    /// Format full diagnostic message including reason, command, code, stdout, stderr.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.writeTo(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        const heading = switch (_.reason) {
            AssertReason.unexpected_failure => "Unexpected failure.",
            AssertReason.unexpected_success => "Unexpected success.",
            AssertReason.unexpected_completion => "Command completed instead of being interrupted.",
            AssertReason.unexpected_return_code => "Unexpected return code.",
            AssertReason.unexpected_stdout => "Unexpected stdout, failed predicate.",
            AssertReason.unexpected_stderr => "Unexpected stderr, failed predicate.",
        };
        try _.palette.writeError(alloc, out, heading);
        try out.append(alloc, '\n');

        if (_.detail.len > 0) {
            try out.appendSlice(alloc, _.detail);
            if (_.detail[_.detail.len - 1] != '\n') {
                try out.append(alloc, '\n');
            }
        }

        if (_.cmd_repr.len > 0) {
            try _.palette.writeInfo(alloc, out, "command=");
            try out.append(alloc, '`');
            try out.appendSlice(alloc, _.cmd_repr);
            try out.appendSlice(alloc, "`\n");
        }

        try _.palette.writeInfo(alloc, out, "code=");
        if (c := _.output_val.status.code()) {
            let num_buf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&num_buf, "{d}", .{c}) catch "0";
            try out.appendSlice(alloc, s);
        } else {
            try out.appendSlice(alloc, "<interrupted>");
        }
        try out.append(alloc, '\n');

        try _.palette.writeInfo(alloc, out, "stdout=");
        try writeDebugBytes(alloc, out, _.output_val.stdout);
        try out.append(alloc, '\n');

        try _.palette.writeInfo(alloc, out, "stderr=");
        try writeDebugBytes(alloc, out, _.output_val.stderr);
        try out.append(alloc, '\n');
    }
}

/// Result of a fallible assertion (`trySuccess`, `tryFailure`, `tryCode`, `tryStdout`, `tryStderr`).
pub struct AssertResult {
    passed: bool,
    err: AssertError?,

    pub static fn ok(): AssertResult {
        return AssertResult { passed: true, err: null };
    }

    pub static fn fail(e: AssertError): AssertResult {
        return AssertResult { passed: false, err: e };
    }

    pub fn isOk(): bool {
        return _.passed;
    }

    pub fn isErr(): bool {
        return !_.passed;
    }

    pub fn unwrapErr(): AssertError? {
        return _.err;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.err != null) {
            _.err.?.deinit(alloc);
            _.err = null;
        }
    }
}

/// Fluent assertion wrapper around a completed command's `Output`.
pub struct Assert {
    output_val: Output,
    cmd_repr: []u8,
    context: std.ArrayListUnmanaged(ContextEntry),
    palette: Palette,
    last_error: AssertError?,

    /// Create a new Assert taking ownership of `output`.
    pub static fn init(alloc: std.mem.Allocator, output: Output): !Assert {
        return Assert {
            output_val: output,
            cmd_repr: try unsafe { alloc.dupe(u8, "") },
            context: std.ArrayListUnmanaged(ContextEntry).empty,
            palette: Palette.autoDetect(),
            last_error: null,
        };
    }

    /// Create a new Assert with a command display string.
    pub static fn withCommand(alloc: std.mem.Allocator, output: Output, cmd_repr: []const u8): !Assert {
        return Assert {
            output_val: output,
            cmd_repr: try unsafe { alloc.dupe(u8, cmd_repr) },
            context: std.ArrayListUnmanaged(ContextEntry).empty,
            palette: Palette.autoDetect(),
            last_error: null,
        };
    }

    /// Execute a Command and wrap its Output in an Assert.
    pub static fn fromCommand(alloc: std.mem.Allocator, cmd: *const Command): !Assert {
        const cmd_str = try cmd.formatCommandAlloc(alloc);
        errdefer { unsafe { alloc.free(cmd_str); } }
        const out = try cmd.output(alloc);
        return Assert {
            output_val: out,
            cmd_repr: cmd_str,
            context: std.ArrayListUnmanaged(ContextEntry).empty,
            palette: cmd.palette,
            last_error: null,
        };
    }

    /// Release all memory owned by this Assert.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.output_val.deinit(alloc);
        if (_.cmd_repr.len > 0) {
            unsafe { alloc.free(_.cmd_repr); }
            _.cmd_repr = &.{};
        }
        for (*c of _.context.items) {
            c.deinit(alloc);
        }
        _.context.deinit(alloc);
        if (_.last_error != null) {
            _.last_error.?.deinit(alloc);
            _.last_error = null;
        }
    }

    /// Attach additional diagnostic context key/value pairs (e.g., `"stdin"`, `"test_case"`).
    pub fn appendContext(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): !*Assert {
        const n_copy = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(n_copy); } }
        const v_copy = try unsafe { alloc.dupe(u8, value) };
        errdefer { unsafe { alloc.free(v_copy); } }
        try _.context.append(alloc, ContextEntry { name: n_copy, value: v_copy });
        return _;
    }

    /// Set the ANSI palette for failure messages.
    pub fn setPalette(*_, palette: Palette): *Assert {
        _.palette = palette;
        return _;
    }

    /// Access the underlying `Output`.
    pub fn getOutput(*_): *const Output {
        return &_.output_val;
    }

    /// Return the number of attached context entries.
    pub fn contextCount(): usize {
        return _.context.items.len;
    }

    /// Non-panicking check that the command exited with status 0.
    pub fn trySuccess(alloc: std.mem.Allocator): !AssertResult {
        if (_.output_val.status.success()) {
            return AssertResult.ok();
        }
        const e = try AssertError.init(
            alloc,
            AssertReason.unexpected_failure,
            "expected exit code 0",
            _.cmd_repr,
            _.output_val,
            _.palette,
        );
        return AssertResult.fail(e);
    }

    /// Assert that the command exited with status 0; returns error.AssertionFailed on failure.
    pub fn success(*_, alloc: std.mem.Allocator): !*Assert {
        let res = try _.trySuccess(alloc);
        if (res.isOk()) {
            return _;
        }
        _.storeError(alloc, res.err.?);
        res.err = null;
        return error.AssertionFailed;
    }

    /// Non-panicking check that the command exited with a non-zero status (or signal).
    pub fn tryFailure(alloc: std.mem.Allocator): !AssertResult {
        if (!_.output_val.status.success()) {
            return AssertResult.ok();
        }
        const e = try AssertError.init(
            alloc,
            AssertReason.unexpected_success,
            "expected non-zero exit status",
            _.cmd_repr,
            _.output_val,
            _.palette,
        );
        return AssertResult.fail(e);
    }

    /// Assert that the command failed (non-zero exit code or signal).
    pub fn failure(*_, alloc: std.mem.Allocator): !*Assert {
        let res = try _.tryFailure(alloc);
        if (res.isOk()) {
            return _;
        }
        _.storeError(alloc, res.err.?);
        res.err = null;
        return error.AssertionFailed;
    }

    /// Non-panicking check that the command was terminated by a signal.
    pub fn tryInterrupted(alloc: std.mem.Allocator): !AssertResult {
        if (_.output_val.status.isInterrupted()) {
            return AssertResult.ok();
        }
        const e = try AssertError.init(
            alloc,
            AssertReason.unexpected_completion,
            "expected process to be terminated by signal",
            _.cmd_repr,
            _.output_val,
            _.palette,
        );
        return AssertResult.fail(e);
    }

    /// Assert that the command was interrupted by a signal.
    pub fn interrupted(*_, alloc: std.mem.Allocator): !*Assert {
        let res = try _.tryInterrupted(alloc);
        if (res.isOk()) {
            return _;
        }
        _.storeError(alloc, res.err.?);
        res.err = null;
        return error.AssertionFailed;
    }

    /// Non-panicking check of the exit code against a `CodePredicate`.
    pub fn tryCode(alloc: std.mem.Allocator, pred: CodePredicate): !AssertResult {
        if (actual_code := _.output_val.status.code()) {
            if (pred.eval(actual_code)) {
                return AssertResult.ok();
            }
            const pred_desc = try pred.formatAlloc(alloc);
            defer { unsafe { alloc.free(pred_desc); } }
            let detail = OwnedBytes.init(alloc);
            try detail.appendSlice("predicate=`");
            try detail.appendSlice(pred_desc);
            try detail.appendSlice("`");
            const e = try AssertError.init(
                alloc,
                AssertReason.unexpected_return_code,
                detail.items,
                _.cmd_repr,
                _.output_val,
                _.palette,
            );
            return AssertResult.fail(e);
        }
        const e = try AssertError.init(
            alloc,
            AssertReason.unexpected_return_code,
            "process was interrupted by signal (no exit code)",
            _.cmd_repr,
            _.output_val,
            _.palette,
        );
        return AssertResult.fail(e);
    }

    /// Assert that the exit code satisfies `pred`.
    pub fn code(*_, alloc: std.mem.Allocator, pred: CodePredicate): !*Assert {
        let res = try _.tryCode(alloc, pred);
        if (res.isOk()) {
            return _;
        }
        _.storeError(alloc, res.err.?);
        res.err = null;
        return error.AssertionFailed;
    }

    /// Shorthand: assert exact exit code equality (`code == expected`).
    pub fn codeEq(*_, alloc: std.mem.Allocator, expected: i32): !*Assert {
        return try _.code(alloc, CodePredicate.eq(expected));
    }

    /// Non-panicking check of stdout against an `OutputPredicate`.
    pub fn tryStdout(alloc: std.mem.Allocator, pred: OutputPredicate): !AssertResult {
        if (pred.eval(_.output_val.stdout)) {
            return AssertResult.ok();
        }
        let detail = std.ArrayListUnmanaged(u8).empty;
        defer detail.deinit(alloc);
        try pred.formatFailure(alloc, &detail, _.output_val.stdout, _.palette);
        const e = try AssertError.init(
            alloc,
            AssertReason.unexpected_stdout,
            detail.items,
            _.cmd_repr,
            _.output_val,
            _.palette,
        );
        return AssertResult.fail(e);
    }

    /// Assert that stdout satisfies `pred`.
    pub fn stdout(*_, alloc: std.mem.Allocator, pred: OutputPredicate): !*Assert {
        let res = try _.tryStdout(alloc, pred);
        if (res.isOk()) {
            return _;
        }
        _.storeError(alloc, res.err.?);
        res.err = null;
        return error.AssertionFailed;
    }

    /// Shorthand: assert exact stdout string equality.
    pub fn stdoutEq(*_, alloc: std.mem.Allocator, expected: []const u8): !*Assert {
        return try _.stdout(alloc, OutputPredicate.strEq(expected));
    }

    /// Non-panicking check of stderr against an `OutputPredicate`.
    pub fn tryStderr(alloc: std.mem.Allocator, pred: OutputPredicate): !AssertResult {
        if (pred.eval(_.output_val.stderr)) {
            return AssertResult.ok();
        }
        let detail = std.ArrayListUnmanaged(u8).empty;
        defer detail.deinit(alloc);
        try pred.formatFailure(alloc, &detail, _.output_val.stderr, _.palette);
        const e = try AssertError.init(
            alloc,
            AssertReason.unexpected_stderr,
            detail.items,
            _.cmd_repr,
            _.output_val,
            _.palette,
        );
        return AssertResult.fail(e);
    }

    /// Assert that stderr satisfies `pred`.
    pub fn stderr(*_, alloc: std.mem.Allocator, pred: OutputPredicate): !*Assert {
        let res = try _.tryStderr(alloc, pred);
        if (res.isOk()) {
            return _;
        }
        _.storeError(alloc, res.err.?);
        res.err = null;
        return error.AssertionFailed;
    }

    /// Shorthand: assert exact stderr string equality.
    pub fn stderrEq(*_, alloc: std.mem.Allocator, expected: []const u8): !*Assert {
        return try _.stderr(alloc, OutputPredicate.strEq(expected));
    }

    /// Return the last recorded AssertError, if an assertion failed.
    pub fn lastError(): AssertError? {
        return _.last_error;
    }

    /// Format the full Assert state including context entries.
    pub fn formatContextAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        for (c of _.context.items) {
            try _.palette.writeInfo(alloc, &out, c.name);
            try out.append(alloc, '=');
            try out.appendSlice(alloc, c.value);
            try out.append(alloc, '\n');
        }
        return try out.toOwnedSlice(alloc);
    }

    fn storeError(*_, alloc: std.mem.Allocator, e: AssertError) {
        if (_.last_error != null) {
            _.last_error.?.deinit(alloc);
        }
        _.last_error = e;
    }
}

/// Extension helper mirroring `OutputAssertExt::assert`.
pub fn assertOutput(alloc: std.mem.Allocator, output: Output): !Assert {
    return try Assert.init(alloc, output);
}

/// Extension helper mirroring `Command::assert`.
pub fn assertCommand(alloc: std.mem.Allocator, cmd: *const Command): !Assert {
    return try Assert.fromCommand(alloc, cmd);
}

// ============================================================================
// Internal string / glob helpers
// ============================================================================

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and isAsciiSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start and isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == '\r' or b == 0x0b or b == 0x0c;
}

fn asciiLower(b: u8): u8 {
    if (b >= 'A' and b <= 'Z') {
        return b + 32;
    }
    return b;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLower(a[i]) != asciiLower(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn asciiStartsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) {
        return false;
    }
    return asciiEqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn asciiEndsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) {
        return false;
    }
    return asciiEqlIgnoreCase(haystack[haystack.len - suffix.len..], suffix);
}

fn asciiContainsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) {
        return true;
    }
    if (needle.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (asciiEqlIgnoreCase(haystack[i..i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn countLines(s: []const u8): usize {
    if (s.len == 0) {
        return 0;
    }
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\n') {
            count += 1;
        }
        i += 1;
    }
    if (s[s.len - 1] != '\n') {
        count += 1;
    }
    return count;
}

/// Iterative glob matcher supporting `*` (0+ chars) and `?` (any 1 char).
pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    let p: usize = 0;
    let t: usize = 0;
    let star_p: usize? = null;
    let star_t: usize = 0;

    while (t < text.len) {
        if (p < pattern.len and (pattern[p] == '?' or pattern[p] == text[t])) {
            p += 1;
            t += 1;
        } else if (p < pattern.len and pattern[p] == '*') {
            star_p = p;
            star_t = t;
            p += 1;
        } else if (sp := star_p) {
            p = sp + 1;
            star_t += 1;
            t = star_t;
        } else {
            return false;
        }
    }

    while (p < pattern.len and pattern[p] == '*') {
        p += 1;
    }
    return p == pattern.len;
}
