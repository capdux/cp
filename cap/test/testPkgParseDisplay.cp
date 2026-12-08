const std = @import("std");
import * as pd from "../../packages/parse-display/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Bidirectional DisplayTemplate render & parse ("{a}-{b}")
    const binds: [2]pd.FieldBinding = .{
        pd.FieldBinding.init("a", "10"),
        pd.FieldBinding.init("b", "20"),
    };
    const rendered = try pd.formatTemplate(allocator, "{a}-{b}", &binds);
    defer allocator.free(rendered);
    if (!std.mem.eql(u8, rendered, "10-20")) return error.BadRender;

    let parsed = try pd.parseTemplate(allocator, "{a}-{b}", "10-20");
    defer parsed.deinit(allocator);
    const a_val = try pd.parseBindingInt(u32, parsed.items, "a");
    const b_val = try pd.parseBindingInt(u32, parsed.items, "b");
    if (a_val != 10 or b_val != 20) return error.BadParsedInts;

    // 2. DisplayStyle enum conversion & variant matching
    const snake = try pd.convertStyle(allocator, "VarA", pd.DisplayStyle.LowerSnakeCase);
    defer allocator.free(snake);
    if (!std.mem.eql(u8, snake, "var_a")) return error.BadSnake;

    const kebab = try pd.convertStyle(allocator, "HTTPServerPort", pd.DisplayStyle.LowerKebabCase);
    defer allocator.free(kebab);
    if (!std.mem.eql(u8, kebab, "http-server-port")) return error.BadKebab;

    const variants: [2][]const u8 = .{ "VarA", "VarB" };
    const m_idx = try pd.matchEnumVariant(allocator, "var_b", &variants, pd.DisplayStyle.LowerSnakeCase);
    if (m_idx == null or m_idx.? != 1) return error.BadVariantMatch;

    // 3. FromStrRegex type inference & template toRegex
    if (!std.mem.eql(u8, pd.fromStrRegex(u32), "[0-9]+")) return error.BadU32Regex;
    if (!std.mem.eql(u8, pd.fromStrRegexByName("NonZero<i64>"), "-?[0-9]+")) return error.BadNonZeroRegex;

    let tmpl = try pd.DisplayTemplate.parse(allocator, "({x}, {y})");
    defer tmpl.deinit(allocator);
    const hints: [2]pd.FieldBinding = .{
        pd.FieldBinding.init("x", "i32"),
        pd.FieldBinding.init("y", "u32"),
    };
    const rx_str = try tmpl.toRegex(allocator, &hints);
    defer allocator.free(rx_str);
    if (!std.mem.eql(u8, rx_str, "^\\((-?[0-9]+), ([0-9]+)\\)$")) return error.BadToRegex;
}
