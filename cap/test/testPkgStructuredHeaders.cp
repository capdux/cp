// Unit tests for packages/structured-headers (npm/structured-headers@2.1.1)
const std = @import("std");
import {
    parseDictionary,
    parseItem,
    parseList,
    serializeDictionary,
    serializeItem,
    serializeList,
} from "../../packages/structured-headers/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Parse & serialize Item with parameters, string escapes, decimal, bytes, date, display string
    let item1 = try parseItem(alloc, "\"hello \\\"world\\\"\";foo=bar;baz=?0;flag");
    defer item1.deinit(alloc);
    try std.testing.expectEqualStrings("hello \"world\"", item1.value.string);
    try std.testing.expectEqualStrings("bar", item1.params.get("foo").?.token);
    try std.testing.expectEqual(false, item1.params.get("baz").?.boolean);
    try std.testing.expectEqual(true, item1.params.get("flag").?.boolean);
    const s1 = try serializeItem(alloc, item1);
    defer alloc.free(s1);
    try std.testing.expectEqualStrings("\"hello \\\"world\\\"\";foo=bar;baz=?0;flag", s1);

    // 2. Byte sequence & DisplayString (RFC 9651)
    let item_bs = try parseItem(alloc, ":cHJldGVuZCB0aGlzIGlzIGJpbmFyeSBjb250ZW50Lg==:");
    defer item_bs.deinit(alloc);
    try std.testing.expectEqualStrings("pretend this is binary content.", item_bs.value.bytes);
    const s_bs = try serializeItem(alloc, item_bs);
    defer alloc.free(s_bs);
    try std.testing.expectEqualStrings(":cHJldGVuZCB0aGlzIGlzIGJpbmFyeSBjb250ZW50Lg==:", s_bs);

    let item_ds = try parseItem(alloc, "%\"f%c3%bc%c3%bc\"");
    defer item_ds.deinit(alloc);
    try std.testing.expectEqualStrings("f\xc3\xbc\xc3\xbc", item_ds.value.display_string);
    const s_ds = try serializeItem(alloc, item_ds);
    defer alloc.free(s_ds);
    try std.testing.expectEqualStrings("%\"f%c3%bc%c3%bc\"", s_ds);

    // 3. Date
    let item_dt = try parseItem(alloc, "@1659578233");
    defer item_dt.deinit(alloc);
    try std.testing.expectEqual(@as(i64, 1659578233), item_dt.value.date);
    const s_dt = try serializeItem(alloc, item_dt);
    defer alloc.free(s_dt);
    try std.testing.expectEqualStrings("@1659578233", s_dt);

    // 4. Parse & serialize List with InnerList
    let list = try parseList(alloc, "sugar, tea, (rum \"coke\");a=1.5");
    defer list.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 3), list.len());
    try std.testing.expect(list.members.items[2].isInnerList());
    const slist = try serializeList(alloc, list);
    defer alloc.free(slist);
    try std.testing.expectEqualStrings("sugar, tea, (rum \"coke\");a=1.5", slist);

    // 5. Parse & serialize Dictionary
    let dict = try parseDictionary(alloc, "a=(1 2), b=3, c=4;aa=bb, d=(5 6);valid, e");
    defer dict.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 5), dict.len());
    const sdict = try serializeDictionary(alloc, dict);
    defer alloc.free(sdict);
    try std.testing.expectEqualStrings("a=(1 2), b=3, c=4;aa=bb, d=(5 6);valid, e", sdict);

    std.debug.print("PASS testPkgStructuredHeaders\n", .{});
}
