// Tests for renderkid (npm/renderkid@3.0.0)
const std = @import("std");
import { JsonParser } from "cap:json";
import {
    RenderKid,
    RenderKidConfig,
    StyleProp,
    Selector,
    SpecialString,
    paint,
    stripAnsi,
    quote,
    expandBoxShorthand,
    parseBullet,
} from "../../packages/renderkid/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. AnsiPainter paint & stripAnsi
    const painted = try paint(alloc, "<red>Error:</red> <bg-blue><bright-white>oops &lt;1&gt;</bright-white></bg-blue>");
    defer alloc.free(painted);
    try std.testing.expect(std.mem.indexOf(u8, painted, "\x1b[31m") != null);
    try std.testing.expect(std.mem.indexOf(u8, painted, "\x1b[44m") != null);
    try std.testing.expect(std.mem.indexOf(u8, painted, "<1>") != null);

    const stripped = try stripAnsi(alloc, painted);
    defer alloc.free(stripped);
    try std.testing.expectEqualStrings("Error: oops <1>", stripped);

    // 2. quote escaping
    const q = try quote(alloc, "<a & \"b\">");
    defer alloc.free(q);
    try std.testing.expectEqualStrings("&lt;a &amp; &quot;b&quot;&gt;", q);

    // 3. SpecialString visibleLength & word-aware split
    let ss = try SpecialString.init(alloc, "<red>hello world</red>");
    defer ss.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 11), ss.visibleLength());

    let split = try ss.splitAtWord(alloc, 7);
    defer split.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 5), split.left.visibleLength());
    try std.testing.expectEqual(@as(usize, 5), split.right.visibleLength());

    // 4. CSS selector specificity & box shorthand & bullet parsing
    try std.testing.expectEqual(@as(i64, 102), Selector.calculatePriority("#main"));
    try std.testing.expectEqual(@as(i64, 1), Selector.calculatePriority("*"));
    const box = expandBoxShorthand("1 2 3");
    try std.testing.expectEqualStrings("1", box.top);
    try std.testing.expectEqualStrings("2", box.right);
    try std.testing.expectEqualStrings("3", box.bottom);
    try std.testing.expectEqualStrings("2", box.left);

    let bullet = try parseBullet(alloc, "\"*\" green left");
    defer bullet.deinit(alloc);
    try std.testing.expect(bullet.enabled);
    try std.testing.expectEqualStrings("*", bullet.char_str);
    try std.testing.expectEqualStrings("green", bullet.color);

    // 5. Full RenderKid HTML + CSS layout rendering (block, inline, colors, bullets, display:none, <br>, wrapping)
    let rk = try RenderKid.init(alloc, RenderKidConfig{ terminal_width: 40 });
    defer rk.deinit();

    const h1_props: [2]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "color", val: "bright-cyan" },
    ];
    try rk.style("h1", &h1_props);

    const li_props: [3]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "marginLeft", val: "2" },
        StyleProp{ prop: "bullet", val: "\"-\" yellow left" },
    ];
    try rk.style("li", &li_props);

    const hidden_props: [1]StyleProp = [ StyleProp{ prop: "display", val: "none" } ];
    try rk.style(".hidden", &hidden_props);

    const html = "<h1>Title</h1><span class=\"hidden\">secret</span><ul><li>First item</li><li>Second item</li></ul>";
    const colored = try rk.render(html, true);
    defer alloc.free(colored);
    try std.testing.expect(std.mem.indexOf(u8, colored, "\x1b[96m") != null); // bright-cyan
    try std.testing.expect(std.mem.indexOf(u8, colored, "\x1b[33m") != null); // yellow bullet

    const plain = try rk.render(html, false);
    defer alloc.free(plain);
    try std.testing.expect(std.mem.indexOf(u8, plain, "Title") != null);
    try std.testing.expect(std.mem.indexOf(u8, plain, "- First item") != null);
    try std.testing.expect(std.mem.indexOf(u8, plain, "- Second item") != null);
    try std.testing.expect(std.mem.indexOf(u8, plain, "secret") == null);

    // 6. Render from JSON object via dom-converter
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const json_val = try JsonParser.parse(arena.allocator(), "{\"h1\":\"Object Heading\"}");
    const obj_plain = try rk.renderObject(json_val, false);
    defer alloc.free(obj_plain);
    try std.testing.expect(std.mem.indexOf(u8, obj_plain, "Object Heading") != null);

    // 7. CSS string parser
    const added = try rk.styleCss("p.lead { display: block; color: bright-green; margin-left: 2; }");
    try std.testing.expectEqual(@as(usize, 1), added);
    const css_out = try rk.render("<p class=\"lead\">Styled paragraph</p>", true);
    defer alloc.free(css_out);
    try std.testing.expect(std.mem.indexOf(u8, css_out, "\x1b[92m") != null);
}
