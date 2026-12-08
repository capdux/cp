// Tests for lodash.truncate (npm/lodash.truncate@4.4.2)
const std = @import("std");
import {
    DEFAULT_TRUNC_LENGTH,
    DEFAULT_TRUNC_OMISSION,
    Separator,
    TruncateOptions,
    hasUnicode,
    stringSize,
    toNumberFromString,
    toFinite,
    toInteger,
    truncate,
    truncateDefault,
} from "../../packages/lodash.truncate/src/index.cp";

fn expectTrunc(
    allocator: std.mem.Allocator,
    input: []const u8,
    opts: TruncateOptions,
    expected: []const u8,
): !void {
    const got = try truncate(allocator, input, opts);
    defer allocator.free(got);
    try std.testing.expectEqualStrings(expected, got);
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Default options (length: 30, omission: "...")
    try std.testing.expectEqual(@as(i64, 30), DEFAULT_TRUNC_LENGTH);
    try std.testing.expectEqualStrings("...", DEFAULT_TRUNC_OMISSION);
    {
        const s = try truncateDefault(allocator, "hi-diddly-ho there, neighborino");
        defer allocator.free(s);
        try std.testing.expectEqualStrings("hi-diddly-ho there, neighbo...", s);
    }

    // 2. Literal separator ' '
    try expectTrunc(
        allocator,
        "hi-diddly-ho there, neighborino",
        TruncateOptions { length: 24, separator: Separator.fromString(" ") },
        "hi-diddly-ho there,...",
    );

    // 3. RegExp separator /,? +/
    try expectTrunc(
        allocator,
        "hi-diddly-ho there, neighborino",
        TruncateOptions { length: 24, separator: Separator.fromRegex(",? +") },
        "hi-diddly-ho there...",
    );

    // 4. Custom omission
    try expectTrunc(
        allocator,
        "hi-diddly-ho there, neighborino",
        TruncateOptions { omission: " [...]" },
        "hi-diddly-ho there, neig [...]",
    );

    // 5. Short string (<= length) returned unchanged
    try expectTrunc(allocator, "hello", TruncateOptions { length: 10 }, "hello");
    try expectTrunc(allocator, "hello", TruncateOptions { length: 5 }, "hello");

    // 6. Length <= omission length returns omission
    try expectTrunc(allocator, "hello world", TruncateOptions { length: 3 }, "...");
    try expectTrunc(allocator, "hello world", TruncateOptions { length: 0 }, "...");

    // 7. Unicode grapheme / astral emoji truncation
    const emoji_str = "hi \u{1F600}\u{1F601}\u{1F602} end";
    try std.testing.expect(hasUnicode(emoji_str));
    try std.testing.expectEqual(@as(usize, 10), stringSize(emoji_str));
    try expectTrunc(
        allocator,
        emoji_str,
        TruncateOptions { length: 8 },
        "hi \u{1F600}\u{1F601}...",
    );

    // 8. Number conversion helpers
    try std.testing.expectEqual(@as(f64, 3.2), toNumberFromString("  3.2  "));
    try std.testing.expectEqual(@as(f64, 10.0), toNumberFromString("0b1010"));
    try std.testing.expectEqual(@as(f64, 15.0), toNumberFromString("0o17"));
    try std.testing.expect(std.math.isNan(toNumberFromString("-0x1a")));
    try std.testing.expectEqual(@as(i64, 3), toInteger(3.8));
    try std.testing.expectEqual(@as(f64, 0.0), toFinite(std.math.nan(f64)));
}
