import {
    tokenize,
    parse,
    toOnigurumaAst,
    generate,
    optimize,
    countAstNodes,
    getOptionalOptimizations,
    isPosixClass,
    resolveUnicodePropertyAlias,
    TokenizeOptions,
    OptimizeOptions,
    NodeType,
    TokenType,
} from "../../packages/oniguruma-parser/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Tokenize Oniguruma syntax (named groups, POSIX classes, atomic groups, possessive quantifiers, callouts)
    const tok_res = try tokenize(alloc, "(?<word>[[:alpha:]]++)\\k<word>(*FAIL)", TokenizeOptions{ flags: "im" });
    try std.testing.expect(tok_res.flags.ignore_case);
    try std.testing.expect(tok_res.flags.dot_all);
    try std.testing.expect(tok_res.tokens.len >= 6);
    try std.testing.expectEqual(TokenType.group_open, tok_res.tokens[0].kind);
    try std.testing.expectEqualStrings("word", tok_res.tokens[0].name);

    // 2. Parse to AST and generate back
    const ast = try toOnigurumaAst(alloc, "^(?<id>[a-z_][a-z0-9_]*)(?:\\s*=\\s*(?<val>\\d+))?$", TokenizeOptions{});
    try std.testing.expectEqual(NodeType.regex, ast.kind);
    try std.testing.expectEqual(@as(u32, 2), ast.capture_number);
    try std.testing.expect(countAstNodes(ast) >= 10);

    const gen = try generate(alloc, ast);
    try std.testing.expectEqualStrings("^(?<id>[a-z_][a-z0-9_]*)(?:\\s*=\\s*(?<val>\\d+))?$", gen.pattern);

    // 3. Optimize: unwrap useless groups/classes, [0-9] -> \d, (?:a|b|c) -> [abc], merge ranges
    const opt1 = try optimize(alloc, "(?:[0-9])+(?:[a])(?:x|y|z)(?:foo)(?:)(?:b|)", OptimizeOptions{});
    try std.testing.expectEqualStrings("\\d+a[xyz]foob?", opt1.pattern);

    const opt2 = try optimize(alloc, "[a-cd-f]", OptimizeOptions{});
    try std.testing.expectEqualStrings("[a-f]", opt2.pattern);

    // 4. Unicode aliases & POSIX helpers
    try std.testing.expect(isPosixClass("xdigit"));
    try std.testing.expect(!isPosixClass("not_posix"));
    const resolved = try resolveUnicodePropertyAlias(alloc, "Lu");
    try std.testing.expectEqualStrings("Uppercase_Letter", resolved);

    const disabled = getOptionalOptimizations(true);
    try std.testing.expect(!disabled.use_shorthands);

    // 5. Extended mode (?x) skips whitespace and # comments
    const ast_x = try parse(alloc, "a b # comment\nc", TokenizeOptions{ flags: "x" });
    const gen_x = try generate(alloc, ast_x);
    try std.testing.expectEqualStrings("abc", gen_x.pattern);
    try std.testing.expectEqualStrings("x", gen_x.flags);
}
