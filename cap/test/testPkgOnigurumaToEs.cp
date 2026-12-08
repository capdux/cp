import {
    toRegExpDetails,
    toRegExp,
    ToRegExpOptions,
    Target,
    getIgnoreCaseMatchChars,
    getCodePointRangesFromChars,
    remapRawCaptures,
    resolveOriginalGroupName,
    lookupNamedCaptureValue,
} from "../../packages/oniguruma-to-es/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Anchors \A, \z, \Z, ^, $ and flags
    const d1 = try toRegExpDetails(alloc, "\\Ahello\\z", ToRegExpOptions{ flags: "i", target: .es2025 });
    try std.testing.expectEqualStrings("^hello$", d1.pattern);
    try std.testing.expectEqualStrings("iv", d1.flags);

    // 2. Leading \G becomes sticky `y` flag
    const d2 = try toRegExpDetails(alloc, "\\G[0-9]+", ToRegExpOptions{ target: .es2024 });
    try std.testing.expect(d2.strategy.has_leading_g);
    try std.testing.expectEqualStrings("vy", d2.flags);
    try std.testing.expectEqualStrings("\\d+", d2.pattern);

    // 3. Atomic group (?>...) & possessive quantifier ++ emulation with hidden capture
    const d3 = try toRegExpDetails(alloc, "(?>ab)+c", ToRegExpOptions{ target: .es2025 });
    try std.testing.expect(d3.strategy.has_atomic_emulation);
    try std.testing.expectEqual(@as(usize, 1), d3.options.hidden_captures.len);
    try std.testing.expect(std.mem.indexOf(u8, d3.pattern, "(?=(ab))\\1") != null);

    // 4. Inline flag modifiers on ES2025 vs ES2018
    const d4 = try toRegExpDetails(alloc, "(?i:abc)def", ToRegExpOptions{ target: .es2025 });
    try std.testing.expectEqualStrings("(?i:abc)def", d4.pattern);
    const d4_old = try toRegExpDetails(alloc, "(?i:abc)def", ToRegExpOptions{ target: .es2018 });
    try std.testing.expectEqualStrings("u", d4_old.flags);

    // 5. POSIX classes, \h, \R, Unicode properties, absence function (?~...)
    const d5 = try toRegExpDetails(alloc, "[[:xdigit:]]+\\R\\p{Lu}", ToRegExpOptions{ target: .es2025 });
    try std.testing.expect(std.mem.indexOf(u8, d5.pattern, "0-9A-Fa-f") != null);
    try std.testing.expect(std.mem.indexOf(u8, d5.pattern, "\\p{Uppercase_Letter}") != null);

    const d6 = try toRegExpDetails(alloc, "(?~end)", ToRegExpOptions{ target: .es2025 });
    try std.testing.expect(d6.strategy.has_absence_functions);
    try std.testing.expectEqualStrings("(?:(?!end)[\\s\\S])*", d6.pattern);

    // 6. EmulatedRegExp capture & duplicate/non-JS name remapping
    const re = try toRegExp(alloc, "(?>a+)(?<my-id>\\d+)", ToRegExpOptions{ target: .es2025 });
    try std.testing.expectEqual(@as(u32, 1), re.capture_map.user_capture_count);
    const raw_caps: [2]([]const u8)? = [ "aaa", "42" ];
    const user_caps = try remapRawCaptures(alloc, re.capture_map, &raw_caps);
    try std.testing.expectEqual(@as(usize, 1), user_caps.len);
    try std.testing.expectEqualStrings("42", user_caps[0].?);
    const named_val = lookupNamedCaptureValue(re.name_map, user_caps, "my-id");
    try std.testing.expectEqualStrings("42", named_val.?);
    const orig_name = resolveOriginalGroupName(re.name_map, re.name_map.entries[0].js_name);
    try std.testing.expectEqualStrings("my-id", orig_name.?);

    // 7. Unicode case-fold & range compaction
    const k_folds = try getIgnoreCaseMatchChars(alloc, 'k');
    try std.testing.expectEqual(@as(usize, 3), k_folds.len);
    const chars: [5]u32 = [ 'c', 'a', 'b', 'f', 'e' ];
    const ranges = try getCodePointRangesFromChars(alloc, &chars);
    try std.testing.expectEqual(@as(usize, 2), ranges.len);
    try std.testing.expectEqual(@as(u32, 'a'), ranges[0].min);
    try std.testing.expectEqual(@as(u32, 'c'), ranges[0].max);
}
