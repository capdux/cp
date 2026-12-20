// Source: @cap/rolldown plugin pipeline, alias, asset query, manualChunks & CSS extraction tests
// Unit & integration tests for @cap/rolldown pure-CP plugin system

const std = @import("std");
import { test, expect } from "cap:test";
import {
    AliasEntry,
    resolveAliasPath,
    AssetQueryKind,
    parseAssetQuery,
    transformAssetModule,
    ManualChunkRule,
    assignManualChunk,
    CssExtractCollector,
    RolldownPlugin,
    RolldownPluginPipeline,
} from "@cap/rolldown";

fn virtualResolveId(alloc: std.mem.Allocator, source: []const u8, importer: []const u8): ([]u8)? {
    * = importer;
    if (std.mem.eql(u8, source, "virtual:env")) {
        return alloc.dupe(u8, "\x00virtual:env") catch null;
    }
    return null;
}

fn virtualLoad(alloc: std.mem.Allocator, id: []const u8): ([]u8)? {
    if (std.mem.eql(u8, id, "\x00virtual:env")) {
        return alloc.dupe(u8, "export const MODE = 'production';") catch null;
    }
    return null;
}

fn bannerTransform(alloc: std.mem.Allocator, code: []const u8, id: []const u8): ([]u8)? {
    return std.fmt.allocPrint(alloc, "/* transformed:{s} */\n{s}", .{ id, code }) catch null;
}

fn defineTransform(alloc: std.mem.Allocator, code: []const u8, id: []const u8): ([]u8)? {
    * = id;
    return std.mem.replaceOwned(u8, alloc, code, "__VERSION__", "\"1.0.0\"") catch null;
}

fn footerGenerateBundle(alloc: std.mem.Allocator, chunk_name: []const u8, code: []const u8): ([]u8)? {
    return std.fmt.allocPrint(alloc, "{s}\n//# chunk={s}\n", .{ code, chunk_name }) catch null;
}

fn main() {
    test("1. @cap/rolldown — AliasEntry & resolveAliasPath (@openclaw/* -> /abs/path/src/*)", () => {
        const alloc = std.heap.page_allocator;
        const aliases: [3]AliasEntry = [
            AliasEntry{ find: "@openclaw/*", replacement: "/abs/path/src/*" },
            AliasEntry{ find: "@theme", replacement: "/abs/path/theme/default.css" },
            AliasEntry{ find: "@shared", replacement: "/abs/path/shared" },
        ];

        const r1 = (resolveAliasPath(alloc, "@openclaw/ui/button.ts", &aliases) catch unreachable) orelse unreachable;
        defer alloc.free(r1);
        expect(std.mem.eql(u8, r1, "/abs/path/src/ui/button.ts")).toBe(true);

        const r2 = (resolveAliasPath(alloc, "@theme", &aliases) catch unreachable) orelse unreachable;
        defer alloc.free(r2);
        expect(std.mem.eql(u8, r2, "/abs/path/theme/default.css")).toBe(true);

        const r3 = (resolveAliasPath(alloc, "@shared/utils.js", &aliases) catch unreachable) orelse unreachable;
        defer alloc.free(r3);
        expect(std.mem.eql(u8, r3, "/abs/path/shared/utils.js")).toBe(true);

        const r4 = resolveAliasPath(alloc, "./local.ts", &aliases) catch unreachable;
        expect(r4 == null).toBe(true);
    });

    test("2. @cap/rolldown — AssetQueryKind parseAssetQuery & transformAssetModule (?raw, ?url, ?inline)", () => {
        const alloc = std.heap.page_allocator;

        const q_raw = parseAssetQuery("./shader.wgsl?raw");
        expect(std.mem.eql(u8, q_raw.base_path, "./shader.wgsl")).toBe(true);
        expect(q_raw.kind == AssetQueryKind.Raw).toBe(true);

        const q_url = parseAssetQuery("./logo.svg?url");
        expect(std.mem.eql(u8, q_url.base_path, "./logo.svg")).toBe(true);
        expect(q_url.kind == AssetQueryKind.Url).toBe(true);

        const q_inline = parseAssetQuery("./icon.svg?inline");
        expect(std.mem.eql(u8, q_inline.base_path, "./icon.svg")).toBe(true);
        expect(q_inline.kind == AssetQueryKind.Inline).toBe(true);

        const q_none = parseAssetQuery("./app.ts");
        expect(q_none.kind == AssetQueryKind.None).toBe(true);

        // ?raw emits escaped JS string default export
        const raw_mod = transformAssetModule(alloc, AssetQueryKind.Raw, "./notes.txt", "hello \"world\"\nline2") catch unreachable;
        defer alloc.free(raw_mod);
        expect(std.mem.eql(u8, raw_mod, "export default \"hello \\\"world\\\"\\nline2\";\n")).toBe(true);

        // ?inline emits base64 data URI with MIME type
        const inline_mod = transformAssetModule(alloc, AssetQueryKind.Inline, "./icon.svg", "<svg/>") catch unreachable;
        defer alloc.free(inline_mod);
        expect(std.mem.startsWith(u8, inline_mod, "export default \"data:image/svg+xml;base64,")).toBe(true);
        expect(std.mem.indexOf(u8, inline_mod, "PHN2Zy8+") != null).toBe(true);

        // ?url emits deterministic hashed asset path
        const url_mod1 = transformAssetModule(alloc, AssetQueryKind.Url, "/src/assets/logo.svg", "<svg/>") catch unreachable;
        defer alloc.free(url_mod1);
        const url_mod2 = transformAssetModule(alloc, AssetQueryKind.Url, "/src/assets/logo.svg", "<svg/>") catch unreachable;
        defer alloc.free(url_mod2);
        expect(std.mem.startsWith(u8, url_mod1, "export default \"/assets/logo-")).toBe(true);
        expect(std.mem.endsWith(u8, url_mod1, ".svg\";\n")).toBe(true);
        expect(std.mem.eql(u8, url_mod1, url_mod2)).toBe(true);
    });

    test("3. @cap/rolldown — ManualChunkRule & assignManualChunk code splitting", () => {
        const rules: [3]ManualChunkRule = [
            ManualChunkRule{ chunk_name: "vendor-lit", pattern: "node_modules/lit" },
            ManualChunkRule{ chunk_name: "openclaw-ui", pattern: "@openclaw/ui/*" },
            ManualChunkRule{ chunk_name: "styles", pattern: "*.css" },
        ];

        const c1 = assignManualChunk("/proj/node_modules/lit/index.js", &rules) orelse unreachable;
        expect(std.mem.eql(u8, c1, "vendor-lit")).toBe(true);

        const c2 = assignManualChunk("@openclaw/ui/sidebar.ts", &rules) orelse unreachable;
        expect(std.mem.eql(u8, c2, "openclaw-ui")).toBe(true);

        const c3 = assignManualChunk("/proj/src/app.css", &rules) orelse unreachable;
        expect(std.mem.eql(u8, c3, "styles")).toBe(true);

        const c4 = assignManualChunk("/proj/src/main.ts", &rules);
        expect(c4 == null).toBe(true);
    });

    test("4. @cap/rolldown — CssExtractCollector addCss & emitBundleCss", () => {
        const alloc = std.heap.page_allocator;
        let collector = CssExtractCollector.init(alloc);
        defer collector.deinit();

        collector.addCss("src/reset.css", "body { margin: 0; }") catch unreachable;
        collector.addCss("src/app.css", ".app { color: red; }") catch unreachable;
        // Updating existing module_id preserves order and deduplicates
        collector.addCss("src/app.css", ".app { color: blue; }") catch unreachable;

        expect(collector.count() == 2).toBe(true);

        const bundle_css = collector.emitBundleCss(alloc) catch unreachable;
        defer alloc.free(bundle_css);

        expect(std.mem.indexOf(u8, bundle_css, "/* src/reset.css */\nbody { margin: 0; }\n") != null).toBe(true);
        expect(std.mem.indexOf(u8, bundle_css, "/* src/app.css */\n.app { color: blue; }\n") != null).toBe(true);
        expect(std.mem.indexOf(u8, bundle_css, "color: red") == null).toBe(true);
    });

    test("5. @cap/rolldown — RolldownPluginPipeline hooks (resolveId, load, transform, generateBundle)", () => {
        const alloc = std.heap.page_allocator;
        let pipeline = RolldownPluginPipeline.init(alloc);
        defer pipeline.deinit();

        pipeline.addAlias("@openclaw/*", "/workspace/src/*") catch unreachable;
        pipeline.addManualChunk("vendor-core", "node_modules/lit") catch unreachable;

        pipeline.addPlugin(RolldownPlugin{
            name: "virtual-env",
            resolve_id_fn: &virtualResolveId,
            load_fn: &virtualLoad,
            transform_fn: &defineTransform,
            generate_bundle_fn: null,
        }) catch unreachable;

        pipeline.addPlugin(RolldownPlugin{
            name: "banner-and-footer",
            resolve_id_fn: null,
            load_fn: null,
            transform_fn: &bannerTransform,
            generate_bundle_fn: &footerGenerateBundle,
        }) catch unreachable;

        // resolveId with alias
        const aliased = pipeline.runResolveId(alloc, "@openclaw/app.ts", "/workspace/index.ts") catch unreachable;
        defer alloc.free(aliased);
        expect(std.mem.eql(u8, aliased, "/workspace/src/app.ts")).toBe(true);

        // resolveId + load with virtual plugin
        const resolved = pipeline.runResolveId(alloc, "virtual:env", "/workspace/index.ts") catch unreachable;
        defer alloc.free(resolved);
        expect(std.mem.eql(u8, resolved, "\x00virtual:env")).toBe(true);

        const loaded = pipeline.runLoad(alloc, resolved) orelse unreachable;
        defer alloc.free(loaded);
        expect(std.mem.eql(u8, loaded, "export const MODE = 'production';")).toBe(true);

        // Chained transform hooks
        const transformed = pipeline.runTransform(alloc, "export const v = __VERSION__;", "src/ver.ts") catch unreachable;
        defer alloc.free(transformed);
        expect(std.mem.eql(u8, transformed, "/* transformed:src/ver.ts */\nexport const v = \"1.0.0\";")).toBe(true);

        // generateBundle hook
        const bundled = pipeline.runGenerateBundle(alloc, "main.js", transformed) catch unreachable;
        defer alloc.free(bundled);
        expect(std.mem.indexOf(u8, bundled, "//# chunk=main.js") != null).toBe(true);

        // resolveChunkName
        const chunk = pipeline.resolveChunkName("/app/node_modules/lit/html.js") orelse unreachable;
        expect(std.mem.eql(u8, chunk, "vendor-core")).toBe(true);
    });
}
