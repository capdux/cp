// Tests for strip-literal (npm strip-literal@4.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    FILL_COMMENT,
    TokenType,
    Token,
    StripLiteralOptions,
    stripLiteral,
    stripLiteralDetailed,
    stripLiteralJsTokens,
} from "../../packages/strip-literal/src/index.cp";

fn keepHello(body: []const u8) -> bool {
    return !std.mem.eql(u8, body, "keep");
}

test("1. strip-literal — comments and string literals preserve length", () => {
    const alloc = std.testing.allocator;
    expect(FILL_COMMENT).toBe(' ');

    const src = "const a = 'hello'; // comment\nconst b = \"world\";";
    const stripped = try stripLiteral(alloc, src, StripLiteralOptions{});
    defer alloc.free(stripped);

    expect(stripped.len).toBe(src.len);
    expect(std.mem.eql(u8, stripped, "const a = '     ';           \nconst b = \"     \";")).toBe(true);
});

test("2. strip-literal — multiline comments, templates, and regex literals", () => {
    const alloc = std.testing.allocator;

    const src = "/* line1\nline2 */\nconst s = `hi ${x} there`;\nconst r = /abc+/g;";
    const stripped = try stripLiteral(alloc, src, StripLiteralOptions{});
    defer alloc.free(stripped);

    expect(stripped.len).toBe(src.len);
    expect(std.mem.eql(u8, stripped, "        \n        \nconst s = `   ${x}      `;\nconst r = /    /g;")).toBe(true);
});

test("3. strip-literal — custom fillChar, filter, and stripLiteralDetailed", () => {
    const alloc = std.testing.allocator;

    const src = "const a = 'keep'; const b = 'drop';";
    let detailed = try stripLiteralDetailed(alloc, src, StripLiteralOptions{
        .fillChar = '*',
        .filter = keepHello,
    });
    defer detailed.deinit(alloc);

    expect(std.mem.eql(u8, detailed.result, "const a = 'keep'; const b = '****';")).toBe(true);
    expect(detailed.tokens.len > 0).toBe(true);

    let alias_res = try stripLiteralJsTokens(alloc, src, StripLiteralOptions{});
    defer alias_res.deinit(alloc);
    expect(alias_res.result.len).toBe(src.len);
});
