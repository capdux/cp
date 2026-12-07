const std = @import("std");
import {
    LoaderValue,
    LoaderExecResult,
    LoaderModule,
    LoaderRegistry,
    LoaderSpec,
    LoaderContext,
    RunLoadersOptions,
    utf8BufferToString,
    escapeHash,
    parseIdentifier,
    dirname,
    getContext,
    runLoaders,
} from "../../packages/loader-runner/src/index.cp";

fn upperLoader(ctx_raw: *anyopaque, val: LoaderValue): LoaderExecResult {
    let ctx: *LoaderContext = unsafe { @ptrCast(@alignCast(ctx_raw)) };
    ctx.addContextDependency("/virtual/ctx");
    if (std.mem.eql(u8, val.bytes, "hello")) {
        return LoaderExecResult{ value: LoaderValue.fromString("HELLO"), has_value: true };
    }
    return LoaderExecResult{ value: LoaderValue.fromString("WRAPPED"), has_value: true };
}

fn wrapLoader(ctx_raw: *anyopaque, val: LoaderValue): LoaderExecResult {
    * = ctx_raw;
    if (std.mem.eql(u8, val.bytes, "HELLO")) {
        return LoaderExecResult{ value: LoaderValue.fromString("[HELLO]"), has_value: true };
    }
    return LoaderExecResult{ value: val, has_value: true };
}

fn pitchingLoader(
    ctx_raw: *anyopaque,
    rem: []const u8,
    prev: []const u8,
    data: *std.StringHashMap([]const u8),
): LoaderExecResult {
    * = ctx_raw;
    * = prev;
    data.put("seen", rem) catch {};
    return LoaderExecResult{ value: LoaderValue.fromString("HELLO"), has_value: true };
}

fn mockReadResource(path: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, path, "/app/src/main.js")) {
        return "\xef\xbb\xbfhello"; // with UTF-8 BOM
    }
    return null;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. UTF-8 BOM stripping
    try std.testing.expectEqualStrings("abc", utf8BufferToString("\xef\xbb\xbfabc"));
    try std.testing.expectEqualStrings("abc", utf8BufferToString("abc"));

    // 2. escapeHash & parseIdentifier (including \0 escape)
    const esc = try escapeHash(alloc, "a#b#c");
    defer alloc.free(esc);
    try std.testing.expectEqualStrings("a\x00#b\x00#c", esc);

    let p1 = try parseIdentifier(alloc, "/dir/file.js?foo=1#bar");
    defer p1.deinit(alloc);
    try std.testing.expectEqualStrings("/dir/file.js", p1.path);
    try std.testing.expectEqualStrings("?foo=1", p1.query);
    try std.testing.expectEqualStrings("#bar", p1.fragment);

    let p2 = try parseIdentifier(alloc, "/dir/a\x00#b.js?x=1#frag");
    defer p2.deinit(alloc);
    try std.testing.expectEqualStrings("/dir/a#b.js", p2.path);
    try std.testing.expectEqualStrings("?x=1", p2.query);
    try std.testing.expectEqualStrings("#frag", p2.fragment);

    // 3. dirname & getContext
    try std.testing.expectEqualStrings("/", dirname("/"));
    try std.testing.expectEqualStrings("/a/b", dirname("/a/b/c.js"));
    try std.testing.expectEqualStrings("/", dirname("/c.js"));
    const ctx_dir = try getContext(alloc, "/app/src/index.js?v=1");
    defer alloc.free(ctx_dir);
    try std.testing.expectEqualStrings("/app/src", ctx_dir);

    // 4. Normal loader chain (right-to-left: upperLoader then wrapLoader, with BOM stripped)
    let reg = LoaderRegistry.init(alloc);
    defer reg.deinit();
    try reg.register("wrap-loader", LoaderModule{ normal: wrapLoader });
    try reg.register("upper-loader", LoaderModule{ normal: upperLoader });
    try reg.register("pitch-loader", LoaderModule{ pitch: pitchingLoader, normal: upperLoader });

    const specs1: []const LoaderSpec = [
        LoaderSpec.fromString("wrap-loader?opt=1"),
        LoaderSpec.fromString("upper-loader"),
    ];
    let res1 = try runLoaders(alloc, RunLoadersOptions{
        resource: "/app/src/main.js?raw=1#top",
        loaders: specs1,
        registry: &reg,
        readResource: mockReadResource,
    });
    defer res1.deinit();
    try std.testing.expect(res1.err_msg == null);
    try std.testing.expect(res1.cacheable);
    try std.testing.expectEqualStrings("[HELLO]", res1.result.bytes);
    try std.testing.expectEqual(@as(usize, 1), res1.fileDependencies.items.len);
    try std.testing.expectEqual(@as(usize, 1), res1.contextDependencies.items.len);

    // 5. Pitching short-circuit: wrap-loader -> pitch-loader (returns "HELLO", skipping resource read, running wrap-loader normal)
    const specs2: []const LoaderSpec = [
        LoaderSpec.fromString("wrap-loader"),
        LoaderSpec.fromString("pitch-loader"),
    ];
    let res2 = try runLoaders(alloc, RunLoadersOptions{
        resource: "/app/src/missing.js",
        loaders: specs2,
        registry: &reg,
        readResource: mockReadResource,
    });
    defer res2.deinit();
    try std.testing.expect(res2.err_msg == null);
    try std.testing.expectEqualStrings("[HELLO]", res2.result.bytes);
    try std.testing.expectEqual(@as(usize, 0), res2.fileDependencies.items.len);
}
