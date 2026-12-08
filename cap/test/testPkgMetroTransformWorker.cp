import {
    RESERVED_STRING,
    TransformWorkerError,
    DynamicDepsBehavior,
    countLines,
    getDynamicDepsBehavior,
    checkReservedStrings,
    TransformFileType,
    OutputType,
    JsTransformerConfig,
    JsTransformOptions,
    transform,
    getCacheKey,
} from "../../packages/metro-transform-worker/src/index.cp";
const std = @import("std");

fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const allocator = arena.allocator();

    // 1. countLines (LF, CRLF, CR, U+2028)
    const lc1 = countLines("a\nb\r\nc");
    try std.testing.expectEqual(@as(usize, 3), lc1.line_count);
    try std.testing.expectEqual(@as(usize, 1), lc1.last_line_column);
    const lc2 = countLines("single line");
    try std.testing.expectEqual(@as(usize, 1), lc2.line_count);
    try std.testing.expectEqual(@as(usize, 11), lc2.last_line_column);

    // 2. getDynamicDepsBehavior
    try std.testing.expectEqual(DynamicDepsBehavior.Reject, try getDynamicDepsBehavior("reject", "node_modules/pkg/a.js"));
    try std.testing.expectEqual(DynamicDepsBehavior.ThrowAtRuntime, try getDynamicDepsBehavior("throwAtRuntime", "node_modules/pkg/a.js"));
    try std.testing.expectEqual(DynamicDepsBehavior.Reject, try getDynamicDepsBehavior("throwAtRuntime", "src/app.js"));

    // 3. checkReservedStrings
    try checkReservedStrings("const x = 1;", null);
    try std.testing.expectError(TransformWorkerError.ReservedStringFound, checkReservedStrings(RESERVED_STRING, null));

    const cfg = JsTransformerConfig{};

    // 4. transform JS module (prod: __DEV__ + Platform.OS + dependency collection + wrapping + minification)
    const js_src = "const React = require('react');\nconst mod = import('./lazy');\nif (__DEV__) { console.log(Platform.OS); }\nmodule.exports = React;";
    const js_res = try transform(
        allocator,
        cfg,
        "/app",
        "src/index.js",
        js_src,
        JsTransformOptions{ dev: false, inline_platform: true, platform: "android", minify: true },
        null,
    );
    try std.testing.expectEqual(@as(usize, 2), js_res.dependencies.len);
    try std.testing.expectEqualStrings("react", js_res.dependencies[0].name);
    try std.testing.expect(!js_res.dependencies[0].is_async);
    try std.testing.expectEqualStrings("./lazy", js_res.dependencies[1].name);
    try std.testing.expect(js_res.dependencies[1].is_async);
    try std.testing.expectEqual(@as(usize, 1), js_res.output.len);
    try std.testing.expectEqual(OutputType.JsModule, js_res.output[0].output_type);
    try std.testing.expect(std.mem.indexOf(u8, js_res.output[0].data.code, "__d(") != null);
    try std.testing.expect(std.mem.indexOf(u8, js_res.output[0].data.code, "\"android\"") != null);
    try std.testing.expect(std.mem.indexOf(u8, js_res.output[0].data.code, "__DEV__") == null);
    try std.testing.expect(js_res.output[0].data.map.len >= 1);

    // 5. transform JSON
    const json_res = try transform(
        allocator,
        cfg,
        "/app",
        "src/data.json",
        "{\"hello\":\"world\",\"n\":42}",
        JsTransformOptions{ dev: true, minify: false },
        null,
    );
    try std.testing.expectEqual(@as(usize, 0), json_res.dependencies.len);
    try std.testing.expect(std.mem.indexOf(u8, json_res.output[0].data.code, "module.exports = {\"hello\":\"world\",\"n\":42};") != null);

    // 6. transform Asset
    const asset_res = try transform(
        allocator,
        cfg,
        "/app",
        "assets/logo.png",
        "\x89PNG\r\n\x1a\nfakebytes",
        JsTransformOptions{ file_type: TransformFileType.Asset },
        null,
    );
    try std.testing.expectEqual(@as(usize, 1), asset_res.dependencies.len);
    try std.testing.expectEqual(OutputType.JsModuleAsset, asset_res.output[0].output_type);
    try std.testing.expect(std.mem.indexOf(u8, asset_res.output[0].data.code, "registerAsset") != null);
    try std.testing.expect(std.mem.indexOf(u8, asset_res.output[0].data.code, "\"name\":\"logo\"") != null);
    try std.testing.expect(std.mem.indexOf(u8, asset_res.output[0].data.code, "\"type\":\"png\"") != null);

    // 7. transform Script
    const script_res = try transform(
        allocator,
        cfg,
        "/app",
        "polyfills/console.js",
        "global.myPolyfill = true;",
        JsTransformOptions{ file_type: TransformFileType.Script },
        null,
    );
    try std.testing.expectEqual(OutputType.JsScript, script_res.output[0].output_type);
    try std.testing.expect(std.mem.indexOf(u8, script_res.output[0].data.code, "(function (global)") != null);

    // 8. getCacheKey determinism & sensitivity
    const k1 = try getCacheKey(allocator, cfg, "/app");
    const k2 = try getCacheKey(allocator, cfg, "/app");
    try std.testing.expectEqualStrings(k1, k2);
    let cfg2 = cfg;
    cfg2.global_prefix = "CUSTOM_";
    const k3 = try getCacheKey(allocator, cfg2, "/app");
    try std.testing.expect(!std.mem.eql(u8, k1, k3));

    std.debug.print("testPkgMetroTransformWorker PASS\n", .{});
}
