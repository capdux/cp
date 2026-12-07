import { ParserStream, ParserStreamOptions, HtmlTokenKind } from "../../packages/parse5-parser-stream/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Basic streaming + flushCharacters
    let ps = ParserStream.init(ParserStreamOptions{});
    defer ps.deinit(alloc);

    try ps.write(alloc, "<p>hello");
    try ps.flushCharacters(alloc);
    try std.testing.expectEqual(@as(usize, 2), ps.tokens.items.len);
    try std.testing.expectEqual(HtmlTokenKind.StartTag, ps.tokens.items[0].kind);
    try std.testing.expectEqualStrings("p", ps.tokens.items[0].data);
    try std.testing.expectEqualStrings("hello", ps.tokens.items[1].data);

    try ps.end(alloc, " world</p>");
    try std.testing.expect(ps.ended);
    try std.testing.expectEqual(@as(usize, 4), ps.tokens.items.len);
    try std.testing.expectEqualStrings(" world", ps.tokens.items[2].data);
    try std.testing.expectEqual(HtmlTokenKind.EndTag, ps.tokens.items[3].kind);

    // Fragment stream + script pause/resume + documentWrite
    let frag = ParserStream.getFragmentStream("div");
    defer frag.deinit(alloc);
    try std.testing.expectEqualStrings("div", frag.options.fragment_context.?);
    try frag.write(alloc, "<script>x()</script>");
    try std.testing.expect(frag.paused);
    try std.testing.expectEqual(@as(usize, 1), frag.script_events);

    try frag.documentWrite(alloc, "<span>injected</span>");
    try frag.resumeParsing(alloc);
    try std.testing.expect(!frag.paused);
    try frag.end(alloc, "");
    try std.testing.expect(frag.tokens.items.len >= 6);
}
