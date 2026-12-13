// cap/test/testPkgEscape8259.cp — End-to-end test suite for packages/escape8259 (crates.io/escape8259@0.5.4)

const std = @import("std");
import {
    UnescapeError,
    unescapeErrorMessage,
    CowStr,
    isSafeChar,
    findFirstUnsafe,
    escape,
    escapeStr,
    escapeString,
    unescape,
    unescapeStr,
    unescapeString,
} from "../../packages/escape8259/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertRoundTrip(allocator: std.mem.Allocator, s: []const u8): void! {
    const e1 = try escape(allocator, s);
    const e2 = try escapeStr(allocator, s);
    const e3 = try escapeString(allocator, s);
    assertTrue(std.mem.eql(u8, e1, e2.asStr()), "escape == escapeStr");
    assertTrue(std.mem.eql(u8, e1, e3), "escape == escapeString");

    const un1 = try unescape(allocator, e1);
    const un2 = try unescapeStr(allocator, e2.asStr());
    const un3 = try unescapeString(allocator, e3);
    assertTrue(std.mem.eql(u8, s, un1), "roundtrip unescape");
    assertTrue(std.mem.eql(u8, s, un2.asStr()), "roundtrip unescapeStr");
    assertTrue(std.mem.eql(u8, s, un3), "roundtrip unescapeString");
}

fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. Upstream round-trip vectors
    try assertRoundTrip(alloc, "abc");
    try assertRoundTrip(alloc, "\n\r\t\x08\x0c\x00");
    try assertRoundTrip(alloc, "\\");
    try assertRoundTrip(alloc, "\"");
    try assertRoundTrip(alloc, "Σ𝄞");
    try assertRoundTrip(alloc, "\\𝄞");
    try assertRoundTrip(alloc, "(╯°□°）╯︵ ┻━┻");

    // 2. Exact escape vectors
    assertTrue(std.mem.eql(u8, try escape(alloc, "\x00"), "\\u0000"), "escape NUL");
    assertTrue(std.mem.eql(u8, try escape(alloc, "\x1f"), "\\u001f"), "escape 0x1F");
    assertTrue(std.mem.eql(u8, try escape(alloc, "\n"), "\\n"), "escape LF");
    assertTrue(std.mem.eql(u8, try escape(alloc, "\\"), "\\\\"), "escape backslash");
    assertTrue(std.mem.eql(u8, try escape(alloc, "\""), "\\\""), "escape quote");
    assertTrue(std.mem.eql(u8, try escape(alloc, "Σ"), "Σ"), "escape Greek Sigma");
    assertTrue(std.mem.eql(u8, try escape(alloc, "𝄞"), "𝄞"), "escape Musical G Clef");

    // 3. Zero-allocation CowStr fast path
    const cow_safe = try escapeStr(alloc, "hello world 123");
    assertTrue(!cow_safe.isOwned(), "escapeStr borrowed fast path");
    const cow_esc = try escapeStr(alloc, "hello\nworld");
    assertTrue(cow_esc.isOwned(), "escapeStr owned when escaped");
    const ucow_safe = try unescapeStr(alloc, "hello world 123");
    assertTrue(!ucow_safe.isOwned(), "unescapeStr borrowed fast path");

    // 4. Exact unescape & UTF-16 surrogate pair vectors
    assertTrue(std.mem.eql(u8, try unescape(alloc, "abc"), "abc"), "unescape abc");
    assertTrue(std.mem.eql(u8, try unescape(alloc, "ab\\nc"), "ab\nc"), "unescape \\n");
    assertTrue(std.mem.eql(u8, try unescape(alloc, " \\\"abc\\\" "), " \"abc\" "), "unescape quotes");
    assertTrue(std.mem.eql(u8, try unescape(alloc, "𝄞"), "𝄞"), "unescape raw UTF-8");
    assertTrue(std.mem.eql(u8, try unescape(alloc, "\\uD834\\uDD1E"), "𝄞"), "unescape surrogate G clef");
    assertTrue(std.mem.eql(u8, try unescape(alloc, "This is a crab: \\ud83e\\udd80"), "This is a crab: 🦀"), "unescape crab surrogate");
    assertTrue(std.mem.eql(u8, try unescape(alloc, "\\u0041\\n"), "A\n"), "unescape \\u0041\\n");

    // 5. Error rejection cases
    let failed_count: usize = 0;
    const bad_inputs: [5][]const u8 = [
        "ab\\zc",
        "\\𝄞",
        "\\uD834",
        "\\uDD1E",
        "\t",
    ];
    let i: usize = 0;
    while (i < 5) {
        let got_err = false;
        const _res = unescape(alloc, bad_inputs[i]) catch {
            got_err = true;
            failed_count += 1;
            i += 1;
            continue;
        };
        * = _res;
        assertTrue(got_err, "expected unescape error");
        i += 1;
    }
    assertTrue(failed_count == 5, "all 5 invalid inputs rejected");
    assertTrue(std.mem.eql(u8, unescapeErrorMessage(), "failed rfc8259 unescape"), "error message");
    assertTrue(isSafeChar('a') and !isSafeChar('"') and !isSafeChar('\\') and !isSafeChar(0x19), "isSafeChar");
    assertTrue(findFirstUnsafe("abc") == null and findFirstUnsafe("a\\b") == 1, "findFirstUnsafe");

    std.debug.print("PASS testPkgEscape8259 (all assertions passed)\n", .{});
}
