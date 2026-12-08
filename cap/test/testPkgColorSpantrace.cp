// Comprehensive tests for packages/color-spantrace (crates.io/color-spantrace@0.3.0)
const std = @import("std");
import {
    Style,
    style,
    Theme,
    InstallThemeError,
    installThemeErrorMessage,
    setTheme,
    getOrInitTheme,
    isThemeSet,
    resetTheme,
    SpanMetadata,
    SpanEntry,
    SpanTrace,
    Verbosity,
    ColorSpanTrace,
    colorize,
    colorizeWithTheme,
    stripColor,
} from "../../packages/color-spantrace/src/index.cp";
import { writeFileSync, remove } from "cap:fs";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn testThemeAndGlobalOnceCell(): !void {
    resetTheme();
    try assertTrue(!isThemeSet());
    try setTheme(Theme.light());
    try assertTrue(isThemeSet());

    let dup_failed = false;
    setTheme(Theme.dark()) catch |e| {
        if (e == error.ThemeAlreadySet) dup_failed = true;
    };
    try assertTrue(dup_failed);
    try assertTrue(std.mem.indexOf(u8, installThemeErrorMessage(), "already set") != null);

    resetTheme();
    const dark = getOrInitTheme();
    try assertTrue(isThemeSet());
    try assertTrue(!dark.target.isPlain());
    try assertTrue(!dark.fields.isPlain());
    try assertTrue(Theme.new().target.isPlain());
    resetTheme();
}

fn testVerbosityParsing(): !void {
    try assertTrue(Verbosity.convertEnv(null) == Verbosity.Minimal);
    try assertTrue(Verbosity.convertEnv("1") == Verbosity.Medium);
    try assertTrue(Verbosity.convertEnv("full") == Verbosity.Full);
}

fn testColorizeBasicAndStrip(alloc: std.mem.Allocator): !void {
    resetTheme();
    let list = std.ArrayListUnmanaged(SpanEntry).empty;
    defer list.deinit(alloc);
    try list.append(alloc, SpanEntry {
        metadata: SpanMetadata {
            target: "color_spantrace_usage",
            name: "two",
            file: "examples/usage.rs",
            line: 18,
        },
        fields: "",
    });
    try list.append(alloc, SpanEntry {
        metadata: SpanMetadata {
            target: "color_spantrace_usage",
            name: "one",
            file: "examples/usage.rs",
            line: 13,
        },
        fields: "i=42",
    });
    try list.append(alloc, SpanEntry {
        metadata: SpanMetadata {
            target: "unknown_mod",
            name: "anon",
            file: null,
            line: null,
        },
        fields: "",
    });

    const trace = SpanTrace.fromEntries(list.items);
    try assertTrue(trace.len() == 3);
    try assertTrue(!trace.isEmpty());

    const formatted = try colorize(trace).formatWithVerbosity(alloc, Verbosity.Medium);
    defer alloc.free(formatted);

    try assertTrue(std.mem.indexOf(u8, formatted, " SPANTRACE ") != null);
    try assertTrue(std.mem.indexOf(u8, formatted, "\x1b[") != null);
    try assertTrue(std.mem.indexOf(u8, formatted, "i=42") != null);
    try assertTrue(std.mem.indexOf(u8, formatted, "<unknown source file>") != null);

    const plain = try stripColor(alloc, formatted);
    defer alloc.free(plain);
    try assertTrue(std.mem.indexOf(u8, plain, "\x1b[") == null);
    try assertTrue(std.mem.indexOf(u8, plain, " 0: color_spantrace_usage::two") != null);
    try assertTrue(std.mem.indexOf(u8, plain, "    at examples/usage.rs:18") != null);
    try assertTrue(std.mem.indexOf(u8, plain, " 1: color_spantrace_usage::one with i=42") != null);
    try assertTrue(std.mem.indexOf(u8, plain, "    at examples/usage.rs:13") != null);
}

fn testSourceSnippetFullVerbosity(alloc: std.mem.Allocator): !void {
    const tmp_file = "/tmp/cp_test_color_spantrace_src.txt";
    const src = "line one\nline two\nline three active\nline four\nline five\nline six\n";
    writeFileSync(tmp_file, src);
    defer remove(tmp_file);

    let list = std.ArrayListUnmanaged(SpanEntry).empty;
    defer list.deinit(alloc);
    try list.append(alloc, SpanEntry {
        metadata: SpanMetadata {
            target: "app",
            name: "handler",
            file: tmp_file,
            line: 3,
        },
        fields: "req_id=9",
    });

    const trace = SpanTrace.fromEntries(list.items);
    const custom_theme = Theme.dark()
        .withFile(style().blue())
        .withLineNumber(style().red())
        .withTarget(style().brightRed().bold())
        .withFields(style().brightCyan().italic())
        .withActiveLine(style().white().bold().underline());

    const formatted = try colorizeWithTheme(trace, custom_theme).formatWithVerbosity(alloc, Verbosity.Full);
    defer alloc.free(formatted);

    const plain = try stripColor(alloc, formatted);
    defer alloc.free(plain);

    try assertTrue(std.mem.indexOf(u8, plain, "       1 │ line one") != null);
    try assertTrue(std.mem.indexOf(u8, plain, "       2 │ line two") != null);
    try assertTrue(std.mem.indexOf(u8, plain, "       3 > line three active") != null);
    try assertTrue(std.mem.indexOf(u8, plain, "       4 │ line four") != null);
    try assertTrue(std.mem.indexOf(u8, plain, "       5 │ line five") != null);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testThemeAndGlobalOnceCell();
    try testVerbosityParsing();
    try testColorizeBasicAndStrip(alloc);
    try testSourceSnippetFullVerbosity(alloc);
    std.debug.print("PASS: testPkgColorSpantrace\n", .{});
}
