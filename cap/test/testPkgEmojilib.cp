// Tests for emojilib (npm/emojilib@4.0.3)
const std = @import("std");
import {
    EMOJI_COUNT,
    KEYWORD_COUNT,
    len,
    totalKeywords,
    get,
    has,
    primaryKeyword,
    at,
    findByKeyword,
    searchExact,
    searchPrefix,
    search,
    keys,
} from "../../packages/emojilib/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Dataset size matches upstream emojilib@4.0.3 (1914 emojis, 15412 keywords)
    try std.testing.expectEqual(@as(usize, 1914), len());
    try std.testing.expectEqual(@as(usize, 1914), EMOJI_COUNT);
    try std.testing.expectEqual(@as(usize, 15412), totalKeywords());
    try std.testing.expectEqual(@as(usize, 15412), KEYWORD_COUNT);

    // 2. Exact emoji lookup
    try std.testing.expect(has("😀"));
    try std.testing.expect(!has("not-an-emoji"));
    const grinning = get("😀").?;
    try std.testing.expectEqual(@as(usize, 8), grinning.len);
    try std.testing.expectEqualStrings("grinning_face", grinning[0]);
    try std.testing.expectEqualStrings("grinning_face", primaryKeyword("😀").?);

    // 3. Indexed access
    const first = at(0).?;
    try std.testing.expectEqualStrings("😀", first.emoji);
    try std.testing.expect(at(1913) != null);
    try std.testing.expect(at(1914) == null);

    // 4. Reverse keyword lookup
    const found = findByKeyword("grinning_face").?;
    try std.testing.expectEqualStrings("😀", found);

    let exact_res = try searchExact(alloc, "smile");
    defer exact_res.deinit(alloc);
    try std.testing.expect(exact_res.items.len > 0);

    let prefix_res = try searchPrefix(alloc, "grin");
    defer prefix_res.deinit(alloc);
    try std.testing.expect(prefix_res.items.len > 0);

    let sub_res = try search(alloc, "rocket");
    defer sub_res.deinit(alloc);
    try std.testing.expect(sub_res.items.len > 0);

    let all_keys = try keys(alloc);
    defer all_keys.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1914), all_keys.items.len);
}
