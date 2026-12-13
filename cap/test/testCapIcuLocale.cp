// End-to-end native cdylib test for @cap/icu-locale (crates.io/icu_locale@2.4.0)
const std = @import("std");
import { canonicalize, maximize, minimize, version } from "@cap/icu-locale";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    try std.testing.expect(std.mem.startsWith(u8, version(), "icu_locale"));

    const canon = try canonicalize(allocator, "und-Latn-us");
    defer allocator.free(canon);
    try std.testing.expect(canon.len > 0);

    const max_zh = try maximize(allocator, "zh");
    defer allocator.free(max_zh);
    try std.testing.expectEqualStrings("zh-Hans-CN", max_zh);

    const min_en = try minimize(allocator, "en-Latn-US");
    defer allocator.free(min_en);
    try std.testing.expectEqualStrings("en", min_en);

    std.debug.print("testCapIcuLocale: PASS\n", .{});
}
