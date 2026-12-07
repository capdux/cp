// cap/test/testPkgJju.cp — Tests for jju package (parse, tokenize, stringify, analyze, Document/update, utils)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    parse,
    tokenize,
    stringify,
    analyze,
    update,
    Document,
    diagnoseJsonError,
    ParseOptions,
    StringifyOptions,
} from "jju";

test("jju: parse JSON5 features and strict JSON mode", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const src =
        \\{
        \\  // single line comment
        \\  unquoted: 'hello\x20world',
        \\  /* block comment */
        \\  hex: 0x2A,
        \\  oct: 0o10,
        \\  frac: .5,
        \\  arr: [1, 2, 3,],
        \\}
    ;
    const val = try parse(alloc, src, ParseOptions{});
    expect(std.mem.eql(u8, val.object.get("unquoted").?.string, "hello world")).toBe(true);
    expect(val.object.get("hex").?.integer == 42).toBe(true);
    expect(val.object.get("oct").?.integer == 8).toBe(true);
    expect(val.object.get("frac").?.float == 0.5).toBe(true);
    expect(val.object.get("arr").?.array.items.len == 3).toBe(true);

    // Strict JSON mode rejects trailing commas and comments
    const bad1 = parse(alloc, "{\"a\": 1,}", ParseOptions{ mode: .json });
    expect(bad1 == error.TrailingComma).toBe(true);

    // Reserved keys: throw_err rejects __proto__
    const bad2 = parse(alloc, "{\"__proto__\": 1}", ParseOptions{ reserved_keys: .throw_err });
    expect(bad2 == error.ReservedKey).toBe(true);

    // diagnoseJsonError produces row/column info
    const diag = (try diagnoseJsonError(alloc, "{\"a\": \n  bad}")).?;
    expect(diag.row == 2).toBe(true);
    expect(diag.message.len > 0).toBe(true);
});

test("jju: stringify JSON5 and JSON modes", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const val = try parse(alloc, "{b: 'hi', a: '</script>'}", ParseOptions{});

    // JSON5 mode with sort_keys and single quotes
    const s5 = try stringify(alloc, val, StringifyOptions{ sort_keys: true, indent: null });
    expect(std.mem.eql(u8, s5, "{a:'<\\/script>',b:'hi'}")).toBe(true);

    // Strict JSON mode forces double quotes and quoted keys
    const sj = try stringify(alloc, val, StringifyOptions{ mode: .json, sort_keys: true, indent: null });
    expect(std.mem.eql(u8, sj, "{\"a\":\"<\\/script>\",\"b\":\"hi\"}")).toBe(true);
});

test("jju: analyze and comment-preserving Document update", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const src = "{\n  // keep this comment\n  foo: 'old',\n  bar: 1,\n}\n";
    let stats = try analyze(alloc, src, ParseOptions{});
    defer stats.deinit(alloc);
    expect(stats.has_comments).toBe(true);
    expect(stats.has_trailing_comma).toBe(true);
    expect(stats.quote == '\'').toBe(true);
    expect(stats.quote_keys == false).toBe(true);
    expect(std.mem.eql(u8, stats.indent, "  ")).toBe(true);

    // Update via Document: modify foo, add baz, keep comment
    let doc = try Document.init(alloc, src, ParseOptions{});
    defer doc.deinit();
    expect(doc.has("foo")).toBe(true);
    try doc.set("foo", std.json.Value{ .string = "new" });
    try doc.set("baz", std.json.Value{ .integer = 99 });
    const out = try doc.toString(alloc);
    expect(std.mem.indexOf(u8, out, "// keep this comment") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "'new'") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "baz: 99") != null).toBe(true);

    // Top-level update() diffing
    const target = try parse(alloc, "{foo: 'final', bar: 2}", ParseOptions{});
    const updated = try update(alloc, src, target, ParseOptions{});
    expect(std.mem.indexOf(u8, updated, "// keep this comment") != null).toBe(true);
    const reparsed = try parse(alloc, updated, ParseOptions{});
    expect(std.mem.eql(u8, reparsed.object.get("foo").?.string, "final")).toBe(true);
    expect(reparsed.object.get("bar").?.integer == 2).toBe(true);
});
