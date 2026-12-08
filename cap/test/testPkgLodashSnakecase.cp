// Tests for lodash.snakecase (npm/lodash.snakecase@4.1.1)
const std = @import("std");
import {
    deburrLetter,
    deburr,
    hasUnicodeWord,
    words,
    snakeCase,
    snakeCaseOptional,
} from "../../packages/lodash.snakecase/src/index.cp";

fn expectSnake(allocator: std.mem.Allocator, input: []const u8, expected: []const u8): !void {
    const got = try snakeCase(allocator, input);
    defer allocator.free(got);
    try std.testing.expectEqualStrings(expected, got);
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // Core lodash.snakecase examples
    try expectSnake(allocator, "Foo Bar", "foo_bar");
    try expectSnake(allocator, "fooBar", "foo_bar");
    try expectSnake(allocator, "--FOO-BAR--", "foo_bar");
    try expectSnake(allocator, "__FOO_BAR__", "foo_bar");
    try expectSnake(allocator, "XMLHttpRequest", "xml_http_request");
    try expectSnake(allocator, "foo2Bar", "foo_2_bar");
    try expectSnake(allocator, "123abc", "123_abc");
    try expectSnake(allocator, "", "");

    // Deburr & Latin-1 / Latin Extended-A + apostrophe stripping
    try expectSnake(allocator, "déjà vu", "deja_vu");
    try expectSnake(allocator, "Fred's Bar", "freds_bar");
    try expectSnake(allocator, "can\u{2019}t stop", "cant_stop");
    try expectSnake(allocator, "Æther Straße", "aether_strasse");

    // Optional null input -> ""
    {
        const s = try snakeCaseOptional(allocator, null);
        defer allocator.free(s);
        try std.testing.expectEqualStrings("", s);
    }

    // deburr & deburrLetter helpers
    try std.testing.expectEqualStrings("e", deburrLetter(0xE9).?);
    try std.testing.expectEqualStrings("ss", deburrLetter(0xDF).?);
    try std.testing.expectEqualStrings("Oe", deburrLetter(0x0152).?);
    try std.testing.expect(deburrLetter('a') == null);

    {
        const d = try deburr(allocator, "déjà vu");
        defer allocator.free(d);
        try std.testing.expectEqualStrings("deja vu", d);
    }

    // hasUnicodeWord & words
    try std.testing.expect(!hasUnicodeWord("foo bar"));
    try std.testing.expect(hasUnicodeWord("fooBar"));
    try std.testing.expect(hasUnicodeWord("XMLHttp"));
    try std.testing.expect(hasUnicodeWord("foo2bar"));

    {
        const ws = try words(allocator, "fred, barney, & pebbles");
        defer allocator.free(ws);
        try std.testing.expectEqual(@as(usize, 3), ws.len);
        try std.testing.expectEqualStrings("fred", ws[0]);
        try std.testing.expectEqualStrings("barney", ws[1]);
        try std.testing.expectEqualStrings("pebbles", ws[2]);
    }
}
