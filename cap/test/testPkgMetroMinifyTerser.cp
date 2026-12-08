import {
    TerserOutputConfig,
    TerserMangleConfig,
    TerserSourceMapConfig,
    TerserConfig,
    MinifierOptions,
    MinifierResult,
    minify,
    minifier,
} from "../../packages/metro-minify-terser/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Basic JS minification without source map
    const src = "/* comment */\nfunction add(a, b) {\n  // sum\n  return a + b;\n}\n";
    let res = try minifier(allocator, MinifierOptions{
        code: src,
        filename: "add.js",
    });
    defer res.deinit(allocator);
    try std.testing.expect(res.code.len > 0);
    try std.testing.expect(res.code.len < src.len);
    try std.testing.expect(std.mem.indexOf(u8, res.code, "return a+b") != null || std.mem.indexOf(u8, res.code, "return a + b") != null);
    try std.testing.expect(res.getMap() == null);
    try std.testing.expect(res.comments_removed >= 2);

    // 2. Minification with input source map patches sources: [filename]
    let res_map = try minifier(allocator, MinifierOptions{
        code: "const x = 1; // hi\n",
        filename: "app/index.js",
        map: "{\"version\":3,\"names\":[],\"mappings\":\"AAAA\"}",
    });
    defer res_map.deinit(allocator);
    try std.testing.expect(res_map.getMap() != null);
    const m = res_map.getMap().?;
    try std.testing.expect(std.mem.indexOf(u8, m, "\"sources\":[\"app/index.js\"]") != null);
    try std.testing.expect(std.mem.indexOf(u8, m, "\"mappings\":\"AAAA\"") != null);

    // 3. Disabled sourceMap config suppresses map even when input map provided
    let res_nomap = try minify(allocator, MinifierOptions{
        code: "const y = 2;",
        filename: "no_map.js",
        map: "{\"version\":3,\"mappings\":\"\"}",
        config: TerserConfig{
            source_map: TerserSourceMapConfig{ enabled: false },
        },
    });
    defer res_nomap.deinit(allocator);
    try std.testing.expect(res_nomap.getMap() == null);

    // 4. Preserve comments when output.comments = true
    let res_comments = try minifier(allocator, MinifierOptions{
        code: "/* keep me */ const z = 3;",
        filename: "keep.js",
        config: TerserConfig{
            output: TerserOutputConfig{ comments: true },
        },
    });
    defer res_comments.deinit(allocator);
    try std.testing.expect(std.mem.indexOf(u8, res_comments.code, "keep me") != null);
}
