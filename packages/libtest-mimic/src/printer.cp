// Output formatting and ANSI styling for libtest-mimic.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Arguments, ColorSetting, FormatSetting } from "./args.cp";

/// ANSI color sequences matching `anstyle::AnsiColor`.
pub enum AnsiColor {
    Green,
    Red,
    Yellow,
    Cyan,

    pub fn fgSeq(): []const u8 {
        return switch (_) {
            AnsiColor.Green => "\x1b[32m",
            AnsiColor.Red => "\x1b[31m",
            AnsiColor.Yellow => "\x1b[33m",
            AnsiColor.Cyan => "\x1b[36m",
        };
    }

    pub static fn resetSeq(): []const u8 {
        return "\x1b[0m";
    }
}

/// Metadata describing a single trial (name, optional kind, flags).
pub struct TestInfo {
    pub name: []const u8,
    pub kind: []const u8,
    pub is_ignored: bool,
    pub is_bench: bool,

    pub static fn init(name: []const u8, is_bench: bool): TestInfo {
        return TestInfo {
            name: name,
            kind: "",
            is_ignored: false,
            is_bench: is_bench,
        };
    }

    /// Writes `[kind] name` (or just `name` if `kind` is empty) into `buf`.
    pub fn formatNameWithKind(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
        if (_.kind.len == 0) {
            try buf.appendSlice(alloc, _.name);
        } else {
            try buf.append(alloc, '[');
            try buf.appendSlice(alloc, _.kind);
            try buf.appendSlice(alloc, "] ");
            try buf.appendSlice(alloc, _.name);
        }
    }
}

/// Output of a benchmark measurement.
pub struct Measurement {
    /// Average time in nanoseconds per iteration.
    pub avg: u64,
    /// Variance in nanoseconds.
    pub variance: u64,
}

/// Indicates that a test or benchmark failed, optionally with a message.
pub struct Failed {
    pub msg: ([]const u8)?,

    pub static fn withoutMessage(): Failed {
        return Failed { msg: null };
    }

    pub static fn fromMessage(m: []const u8): Failed {
        return Failed { msg: m };
    }

    pub fn message(): ([]const u8)? {
        return _.msg;
    }
}

/// The outcome of executing a single trial.
pub enum Outcome {
    passed: void,
    failed: Failed,
    ignored: void,
    runtime_ignored: ([]const u8)?,
    measured: Measurement,
}

/// Summary counters for an entire test run.
pub struct Conclusion {
    /// Number of tests and benchmarks filtered out by filter/skip/--ignored.
    pub num_filtered_out: u64,
    /// Number of passed tests.
    pub num_passed: u64,
    /// Number of failed tests and benchmarks.
    pub num_failed: u64,
    /// Number of ignored tests and benchmarks.
    pub num_ignored: u64,
    /// Number of benchmarks that ran and produced measurements.
    pub num_measured: u64,

    pub static fn empty(): Conclusion {
        return Conclusion {
            num_filtered_out: 0,
            num_passed: 0,
            num_failed: 0,
            num_ignored: 0,
            num_measured: 0,
        };
    }

    /// Returns `true` if at least one test or benchmark failed.
    pub fn hasFailed(): bool {
        return _.num_failed > 0;
    }

    /// Returns 0 on success or 101 if any test failed (matching Rust libtest).
    pub fn exitCode(): u8 {
        if (_.hasFailed()) return 101;
        return 0;
    }

    /// Exits the process with 101 if any test failed, otherwise returns normally.
    pub fn exitIfFailed() {
        if (_.hasFailed()) {
            std.process.exit(101);
        }
    }

    /// Exits the process with 0 (pass) or 101 (failure).
    pub fn exit(): noreturn {
        _.exitIfFailed();
        std.process.exit(0);
    }

    pub fn eql(other: Conclusion): bool {
        return _.num_filtered_out == other.num_filtered_out &&
            _.num_passed == other.num_passed &&
            _.num_failed == other.num_failed &&
            _.num_ignored == other.num_ignored &&
            _.num_measured == other.num_measured;
    }
}

/// Record of a failed test for the final failures report.
pub struct FailureRecord {
    pub info: TestInfo,
    pub msg: ([]const u8)?,
}

/// Counts UTF-8 Unicode scalar values in a byte slice (matching Rust `.chars().count()`).
pub fn utf8CharCount(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if ((b & 0xC0) != 0x80) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

/// Formats an integer with `,` as thousand separator (e.g. `1234567` -> `"1,234,567"`).
pub fn fmtWithThousandSep(alloc: std.mem.Allocator, v_in: u64): ![]u8 {
    let digits: [32]u8 = undefined;
    let dlen: usize = 0;
    let v = v_in;
    if (v == 0) {
        digits[0] = '0';
        dlen = 1;
    } else {
        while (v > 0) {
            digits[dlen] = @as(u8, @intCast(v % 10)) + '0';
            dlen += 1;
            v /= 10;
        }
    }
    let out = OwnedBytes.init(alloc);
    let idx: usize = dlen;
    while (idx > 0) {
        idx -= 1;
        try out.appendByte(digits[idx]);
        if (idx > 0 && (idx % 3) == 0) {
            try out.appendByte(',');
        }
    }
    return out.toOwnedSlice();
}

/// Escapes a UTF-8 string according to RFC 8259 JSON string rules.
pub fn writeJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    const hex = "0123456789abcdef";
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0C => try out.appendSlice(alloc, "\\f"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => {
                if (c < 0x20) {
                    try out.appendSlice(alloc, "\\u00");
                    try out.append(alloc, hex[(c >> 4) & 0xF]);
                    try out.append(alloc, hex[c & 0xF]);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
}

/// Returns the ANSI color associated with a given test outcome.
pub fn colorOfOutcome(outcome: Outcome): AnsiColor {
    return switch (outcome) {
        .passed => AnsiColor.Green,
        .failed => AnsiColor.Red,
        .ignored => AnsiColor.Yellow,
        .runtime_ignored => AnsiColor.Yellow,
        .measured => AnsiColor.Cyan,
    };
}

/// Formats and buffers all harness output (`Pretty`, `Terse`, `Json`).
pub struct Printer {
    pub buf: std.ArrayList(u8),
    pub format: FormatSetting,
    pub use_color: bool,
    pub name_width: usize,
    pub kind_width: usize,

    pub static fn init(args: *const Arguments, infos: []const TestInfo): Printer {
        const color_arg = args.effectiveColor();
        const use_color = switch (color_arg) {
            ColorSetting.Always => true,
            ColorSetting.Never => false,
            ColorSetting.Auto => args.logfile == null,
        };
        const format = args.effectiveFormat();

        let name_width: usize = 0;
        let kind_width: usize = 0;
        for (info of infos) {
            const nw = utf8CharCount(info.name);
            if (nw > name_width) name_width = nw;
            const kw: usize = if (info.kind.len == 0) 0 else utf8CharCount(info.kind) + 3;
            if (kw > kind_width) kind_width = kw;
        }

        return Printer {
            buf: std.ArrayList(u8).empty,
            format: format,
            use_color: use_color,
            name_width: name_width,
            kind_width: kind_width,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn output(): []const u8 {
        return _.buf.items;
    }

    fn writeStr(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        try _.buf.appendSlice(alloc, s);
    }

    fn writeByte(*_, alloc: std.mem.Allocator, b: u8): !void {
        try _.buf.append(alloc, b);
    }

    fn writeSpaces(*_, alloc: std.mem.Allocator, count: usize): !void {
        let i: usize = 0;
        while (i < count) {
            try _.buf.append(alloc, ' ');
            i += 1;
        }
    }

    fn writeU64(*_, alloc: std.mem.Allocator, v: u64): !void {
        let tmp: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return;
        try _.buf.appendSlice(alloc, s);
    }

    fn writeF64TwoDec(*_, alloc: std.mem.Allocator, secs: f64): !void {
        let tmp: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d:.2}", .{secs}) catch return;
        try _.buf.appendSlice(alloc, s);
    }

    fn writeF64Json(*_, alloc: std.mem.Allocator, secs: f64): !void {
        let tmp: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d:.6}", .{secs}) catch return;
        try _.buf.appendSlice(alloc, s);
    }

    /// Prints the first line "running N tests" or the JSON suite-started event.
    pub fn printTitle(*_, alloc: std.mem.Allocator, num_tests: u64): !void {
        switch (_.format) {
            FormatSetting.Pretty, FormatSetting.Terse => {
                try _.writeByte(alloc, '\n');
                try _.writeStr(alloc, "running ");
                try _.writeU64(alloc, num_tests);
                if (num_tests == 1) {
                    try _.writeStr(alloc, " test\n");
                } else {
                    try _.writeStr(alloc, " tests\n");
                }
            },
            FormatSetting.Json => {
                try _.writeStr(alloc, "{ \"type\": \"suite\", \"event\": \"started\", \"test_count\": ");
                try _.writeU64(alloc, num_tests);
                try _.writeStr(alloc, " }\n");
            },
        }
    }

    /// Prints the announcement line for a single test (`test foo ... `).
    pub fn printTest(*_, alloc: std.mem.Allocator, info: *const TestInfo): !void {
        switch (_.format) {
            FormatSetting.Pretty => {
                try _.writeStr(alloc, "test ");
                let kind_chars: usize = 0;
                if (info.kind.len > 0) {
                    try _.writeByte(alloc, '[');
                    try _.writeStr(alloc, info.kind);
                    try _.writeStr(alloc, "] ");
                    kind_chars = utf8CharCount(info.kind) + 3;
                }
                if (_.kind_width > kind_chars) {
                    try _.writeSpaces(alloc, _.kind_width - kind_chars);
                }
                try _.writeStr(alloc, info.name);
                const name_chars = utf8CharCount(info.name);
                if (_.name_width > name_chars) {
                    try _.writeSpaces(alloc, _.name_width - name_chars);
                }
                try _.writeStr(alloc, " ... ");
            },
            FormatSetting.Terse => {},
            FormatSetting.Json => {
                try _.writeStr(alloc, "{ \"type\": \"test\", \"event\": \"started\", \"name\": \"");
                try writeJsonEscaped(alloc, &_.buf, info.name);
                try _.writeStr(alloc, "\" }\n");
            },
        }
    }

    /// Prints the outcome of a single test or benchmark.
    pub fn printSingleOutcome(*_, alloc: std.mem.Allocator, info: *const TestInfo, outcome: Outcome): !void {
        switch (_.format) {
            FormatSetting.Pretty => {
                try _.printOutcomePretty(alloc, outcome);
                try _.writeByte(alloc, '\n');
            },
            FormatSetting.Terse => {
                switch (outcome) {
                    .measured => {
                        try _.printOutcomePretty(alloc, outcome);
                        try _.writeByte(alloc, '\n');
                        return;
                    },
                    else => {},
                }
                const ch: u8 = switch (outcome) {
                    .passed => '.',
                    .failed => 'F',
                    .ignored => 'i',
                    .runtime_ignored => 'i',
                    .measured => '.',
                };
                if (_.use_color) {
                    try _.writeStr(alloc, colorOfOutcome(outcome).fgSeq());
                    try _.writeByte(alloc, ch);
                    try _.writeStr(alloc, AnsiColor.resetSeq());
                } else {
                    try _.writeByte(alloc, ch);
                }
            },
            FormatSetting.Json => {
                switch (outcome) {
                    .measured => |m| {
                        try _.writeStr(alloc, "{ \"type\": \"bench\", \"name\": \"");
                        try writeJsonEscaped(alloc, &_.buf, info.name);
                        try _.writeStr(alloc, "\", \"median\": ");
                        try _.writeU64(alloc, m.avg);
                        try _.writeStr(alloc, ", \"deviation\": ");
                        try _.writeU64(alloc, m.variance);
                        try _.writeStr(alloc, " }\n");
                    },
                    else => {
                        try _.writeStr(alloc, "{ \"type\": \"test\", \"name\": \"");
                        try writeJsonEscaped(alloc, &_.buf, info.name);
                        try _.writeStr(alloc, "\", \"event\": \"");
                        const ev: []const u8 = switch (outcome) {
                            .passed => "ok",
                            .failed => "failed",
                            .ignored => "ignored",
                            .runtime_ignored => "ignored",
                            .measured => "ok",
                        };
                        try _.writeStr(alloc, ev);
                        try _.writeByte(alloc, '"');
                        switch (outcome) {
                            .failed => |f| {
                                if (m := f.msg) {
                                    try _.writeStr(alloc, ", \"stdout\": \"Error: \\\"");
                                    try writeJsonEscaped(alloc, &_.buf, m);
                                    try _.writeStr(alloc, "\\\"\\n\"");
                                }
                            },
                            else => {},
                        }
                        try _.writeStr(alloc, " }\n");
                    },
                }
            },
        }
    }

    /// Prints the colored `ok`/`FAILED`/`ignored`/`bench` label.
    pub fn printOutcomePretty(*_, alloc: std.mem.Allocator, outcome: Outcome): !void {
        const color = colorOfOutcome(outcome);
        if (_.use_color) {
            try _.writeStr(alloc, color.fgSeq());
        }
        switch (outcome) {
            .passed => try _.writeStr(alloc, "ok"),
            .failed => try _.writeStr(alloc, "FAILED"),
            .ignored => try _.writeStr(alloc, "ignored"),
            .measured => try _.writeStr(alloc, "bench"),
            .runtime_ignored => |reason_opt| {
                try _.writeStr(alloc, "ignored");
                if (r := reason_opt) {
                    try _.writeStr(alloc, " (");
                    try _.writeStr(alloc, r);
                    try _.writeByte(alloc, ')');
                }
            },
        }
        if (_.use_color) {
            try _.writeStr(alloc, AnsiColor.resetSeq());
        }
        switch (outcome) {
            .measured => |m| {
                const avg_s = try fmtWithThousandSep(alloc, m.avg);
                defer { unsafe { alloc.free(avg_s); } }
                const var_s = try fmtWithThousandSep(alloc, m.variance);
                defer { unsafe { alloc.free(var_s); } }
                try _.writeStr(alloc, ": ");
                if (avg_s.len < 11) {
                    try _.writeSpaces(alloc, 11 - avg_s.len);
                }
                try _.writeStr(alloc, avg_s);
                try _.writeStr(alloc, " ns/iter (+/- ");
                try _.writeStr(alloc, var_s);
                try _.writeByte(alloc, ')');
            },
            else => {},
        }
    }

    /// Prints the final summary line after all tests have executed.
    pub fn printSummary(*_, alloc: std.mem.Allocator, conclusion: *const Conclusion, exec_secs: f64): !void {
        switch (_.format) {
            FormatSetting.Pretty, FormatSetting.Terse => {
                const outcome: Outcome = if (conclusion.hasFailed())
                    Outcome { failed: Failed.withoutMessage() }
                else
                    Outcome.passed;

                try _.writeByte(alloc, '\n');
                try _.writeStr(alloc, "test result: ");
                try _.printOutcomePretty(alloc, outcome);
                try _.writeStr(alloc, ". ");
                try _.writeU64(alloc, conclusion.num_passed);
                try _.writeStr(alloc, " passed; ");
                try _.writeU64(alloc, conclusion.num_failed);
                try _.writeStr(alloc, " failed; ");
                try _.writeU64(alloc, conclusion.num_ignored);
                try _.writeStr(alloc, " ignored; ");
                try _.writeU64(alloc, conclusion.num_measured);
                try _.writeStr(alloc, " measured; ");
                try _.writeU64(alloc, conclusion.num_filtered_out);
                try _.writeStr(alloc, " filtered out; finished in ");
                try _.writeF64TwoDec(alloc, exec_secs);
                try _.writeStr(alloc, "s\n\n");
            },
            FormatSetting.Json => {
                try _.writeStr(alloc, "{ \"type\": \"suite\", \"event\": \"");
                try _.writeStr(alloc, if (conclusion.num_failed > 0) "failed" else "ok");
                try _.writeStr(alloc, "\", \"passed\": ");
                try _.writeU64(alloc, conclusion.num_passed);
                try _.writeStr(alloc, ", \"failed\": ");
                try _.writeU64(alloc, conclusion.num_failed);
                try _.writeStr(alloc, ", \"ignored\": ");
                try _.writeU64(alloc, conclusion.num_ignored);
                try _.writeStr(alloc, ", \"measured\": ");
                try _.writeU64(alloc, conclusion.num_measured);
                try _.writeStr(alloc, ", \"filtered_out\": ");
                try _.writeU64(alloc, conclusion.num_filtered_out);
                try _.writeStr(alloc, ", \"exec_time\": ");
                try _.writeF64Json(alloc, exec_secs);
                try _.writeStr(alloc, " }\n");
            },
        }
    }

    /// Prints a list of all tests (`--list`).
    pub fn printList(*_, alloc: std.mem.Allocator, infos: []const TestInfo, ignored_only: bool): !void {
        try Printer.writeList(alloc, infos, ignored_only, &_.buf);
    }

    pub static fn writeList(
        alloc: std.mem.Allocator,
        infos: []const TestInfo,
        ignored_only: bool,
        out: *std.ArrayList(u8),
    ): !void {
        for (info of infos) {
            if (ignored_only && !info.is_ignored) {
                continue;
            }
            if (info.kind.len > 0) {
                try out.append(alloc, '[');
                try out.appendSlice(alloc, info.kind);
                try out.appendSlice(alloc, "] ");
            }
            try out.appendSlice(alloc, info.name);
            try out.appendSlice(alloc, ": ");
            try out.appendSlice(alloc, if (info.is_bench) "bench\n" else "test\n");
        }
    }

    /// Prints detailed failure messages and the summary list of failed tests.
    pub fn printFailures(*_, alloc: std.mem.Allocator, fails: []const FailureRecord): !void {
        if (_.format == FormatSetting.Json) return;
        try _.writeStr(alloc, "\nfailures:\n\n");
        for (rec of fails) {
            try _.writeStr(alloc, "---- ");
            try _.writeStr(alloc, rec.info.name);
            try _.writeStr(alloc, " ----\n");
            if (m := rec.msg) {
                try _.writeStr(alloc, m);
                try _.writeByte(alloc, '\n');
            }
            try _.writeByte(alloc, '\n');
        }
        try _.writeStr(alloc, "\nfailures:\n");
        for (rec of fails) {
            try _.writeStr(alloc, "    ");
            try _.writeStr(alloc, rec.info.name);
            try _.writeByte(alloc, '\n');
        }
    }
}
