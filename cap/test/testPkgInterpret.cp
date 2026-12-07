// Tests for interpret (npm/interpret@3.1.1)
const std = @import("std");
import {
    CJS_STUB,
    MJS_STUB,
    endsInJsx,
    endsInBabelTs,
    endsInSwcTsx,
    isNodeModules,
    buildEsbuildTarget,
    allJsVariantExtensions,
    lookupExtension,
    lookupJsVariant,
    isJsVariant,
    matchExtensionForFile,
} from "interpret";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Stub constants & matcher predicates
    try std.testing.expectEqualStrings("cjs-stub", CJS_STUB);
    try std.testing.expectEqualStrings("mjs-stub", MJS_STUB);
    try std.testing.expect(endsInJsx("app.jsx"));
    try std.testing.expect(!endsInJsx("app.js"));
    try std.testing.expect(endsInBabelTs("gulpfile.babel.ts"));
    try std.testing.expect(endsInSwcTsx("index.swc.tsx"));

    // 2. isNodeModules using cap:path relativePosix
    try std.testing.expect(isNodeModules("/workspace/proj", "/workspace/proj/node_modules/foo/index.js"));
    try std.testing.expect(!isNodeModules("/workspace/proj", "/workspace/proj/src/index.js"));

    // 3. buildEsbuildTarget
    const target = try buildEsbuildTarget(alloc, "v20.11.1");
    defer alloc.free(target);
    try std.testing.expectEqualStrings("node20.11.1", target);

    // 4. Lookup extensions & jsVariants
    try std.testing.expectEqual(@as(usize, 27), allJsVariantExtensions().len);
    const ts_entry = lookupExtension(".ts").?;
    try std.testing.expectEqual(@as(usize, 5), ts_entry.loaders.len);
    try std.testing.expectEqualStrings("ts-node/register", ts_entry.loaders[0].module);
    try std.testing.expectEqualStrings("@swc/register", ts_entry.loaders[4].module);
    try std.testing.expect(isJsVariant(".ts"));
    try std.testing.expect(!isJsVariant(".yaml"));
    try std.testing.expect(lookupJsVariant(".json") == null);

    // 5. Native null & yml lookup
    const js_entry = lookupExtension(".js").?;
    try std.testing.expect(js_entry.is_native_null);
    const yml_entry = lookupExtension(".yml").?;
    try std.testing.expectEqualStrings("yaml-hook/register", yml_entry.loaders[0].module);

    // 6. Longest-suffix file matching
    const matched_babel = matchExtensionForFile("/repo/gulpfile.babel.ts").?;
    try std.testing.expectEqualStrings(".babel.ts", matched_babel.ext);
    try std.testing.expectEqualStrings("@babel/register", matched_babel.loaders[0].module);

    const matched_plain_ts = matchExtensionForFile("/repo/gulpfile.ts").?;
    try std.testing.expectEqualStrings(".ts", matched_plain_ts.ext);
    try std.testing.expect(matchExtensionForFile("/repo/README.txt") == null);
}
