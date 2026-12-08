import { mkdir, writeFileSync, remove } from "cap:fs";
import {
    toJson,
    findTsConfig,
    findAll,
    parseTsConfig,
    TSConfckCache,
    TSConfckFindOptions,
    TSConfckFindAllOptions,
    TSConfckParseOptions,
    TSConfckError,
    getJsonField,
    isGlobMatch,
    isInNodeModules,
} from "../../packages/tsconfck/src/index.cp";
const std = @import("std");

fn skipNodeModules(name: []const u8): bool {
    return std.mem.eql(u8, name, "node_modules");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. toJson: UTF-8 BOM + // + /* */ comments + dangling commas + whitespace-only -> {}
    {
        const raw = "\xEF\xBB\xBF{\n  // single line\n  \"a\": \"http://not.comment\",\n  /* multi\n     line */\n  \"b\": [1, 2, ],\n}\n";
        const cleaned = try toJson(alloc, raw);
        defer alloc.free(cleaned);
        try std.testing.expect(std.mem.indexOf(u8, cleaned, "http://not.comment") != null);
        try std.testing.expect(std.mem.indexOf(u8, cleaned, "single line") == null);

        const empty = try toJson(alloc, "  // only comment\n  ");
        defer alloc.free(empty);
        try std.testing.expectEqualStrings("{}", empty);
    }

    // 2. isGlobMatch & isInNodeModules
    {
        try std.testing.expect(isInNodeModules("/proj/node_modules/pkg/index.ts"));
        try std.testing.expect(!isInNodeModules("/proj/src/index.ts"));

        const pats: [1][]const u8 = ["src"];
        try std.testing.expect(try isGlobMatch(alloc, "/proj/src/app/main.ts", "/proj", &pats, false));
        try std.testing.expect(!try isGlobMatch(alloc, "/proj/src/app/main.js", "/proj", &pats, false));
        try std.testing.expect(try isGlobMatch(alloc, "/proj/src/app/main.js", "/proj", &pats, true));
    }

    // 3. find, findAll, parse with extends chain + path rebasing + ${configDir} + references + cache
    {
        const root = "/tmp/test_tsconfck_proj";
        const base_dir = "/tmp/test_tsconfck_proj/configs";
        const app_dir = "/tmp/test_tsconfck_proj/packages/app";
        const src_dir = "/tmp/test_tsconfck_proj/packages/app/src";
        mkdir(root);
        mkdir(base_dir);
        mkdir("/tmp/test_tsconfck_proj/packages");
        mkdir(app_dir);
        mkdir(src_dir);

        writeFileSync("/tmp/test_tsconfck_proj/configs/base.json",
            "{\n  \"compilerOptions\": {\n    \"strict\": true,\n    \"outDir\": \"dist\",\n    \"rootDir\": \"${configDir}/src\",\n  },\n}\n"
        );
        defer remove("/tmp/test_tsconfck_proj/configs/base.json");

        writeFileSync("/tmp/test_tsconfck_proj/packages/app/tsconfig.json",
            "{\n  \"extends\": \"../../configs/base.json\",\n  \"compilerOptions\": { \"target\": \"ES2022\" },\n  \"include\": [\"src\"],\n}\n"
        );
        defer remove("/tmp/test_tsconfck_proj/packages/app/tsconfig.json");

        writeFileSync("/tmp/test_tsconfck_proj/tsconfig.json",
            "{\n  \"files\": [],\n  \"references\": [{ \"path\": \"./packages/app\" }],\n}\n"
        );
        defer remove("/tmp/test_tsconfck_proj/tsconfig.json");

        let cache = TSConfckCache.init(alloc);
        defer cache.deinit(alloc);

        // find() walks up from src file
        const found = try findTsConfig(alloc, "/tmp/test_tsconfck_proj/packages/app/src/index.ts", TSConfckFindOptions{
            root: root,
            cache: &cache,
        });
        try std.testing.expect(found.path != null);
        if (fp := found.path) {
            try std.testing.expectEqualStrings("/tmp/test_tsconfck_proj/packages/app/tsconfig.json", fp);
            alloc.free(fp);
        }

        // findAll() discovers both tsconfig.json files
        const all = try findAll(alloc, root, TSConfckFindAllOptions{ skip: skipNodeModules });
        defer {
            for (i of 0..all.len) alloc.free(all[i]);
            alloc.free(all);
        }
        try std.testing.expectEqual(@as(usize, 2), all.len);

        // parse() merges extends, rebases relative outDir, expands ${configDir}
        const parsed = try parseTsConfig(alloc, "/tmp/test_tsconfck_proj/packages/app/src/index.ts", TSConfckParseOptions{
            root: root,
            cache: &cache,
        });
        try std.testing.expect(parsed.tsconfig_file != null);
        if (tf := parsed.tsconfig_file) {
            try std.testing.expectEqualStrings("/tmp/test_tsconfck_proj/packages/app/tsconfig.json", tf);
        }
        try std.testing.expectEqual(@as(usize, 2), parsed.extended.len);
        const co_opt = getJsonField(parsed.tsconfig, "compilerOptions");
        try std.testing.expect(co_opt != null);
        if (co := co_opt) {
            const strict_v = getJsonField(co, "strict");
            try std.testing.expect(strict_v != null);
            if (sv := strict_v) try std.testing.expectEqual(true, sv.bool_val);

            const target_v = getJsonField(co, "target");
            try std.testing.expect(target_v != null);
            if (tv := target_v) try std.testing.expectEqualStrings("ES2022", tv.str_val);

            const out_v = getJsonField(co, "outDir");
            try std.testing.expect(out_v != null);
            if (ov := out_v) try std.testing.expectEqualStrings("../../configs/dist", ov.str_val);

            const root_v = getJsonField(co, "rootDir");
            try std.testing.expect(root_v != null);
            if (rv := root_v) try std.testing.expectEqualStrings("/tmp/test_tsconfck_proj/packages/app/src", rv.str_val);
        }

        // Solution-style tsconfig references resolution
        const sol = try parseTsConfig(alloc, "/tmp/test_tsconfck_proj/tsconfig.json", TSConfckParseOptions{
            root: root,
            resolve_solution: false,
        });
        try std.testing.expectEqual(@as(usize, 1), sol.referenced.len);
        if (rf := sol.referenced[0].tsconfig_file) {
            try std.testing.expectEqualStrings("/tmp/test_tsconfck_proj/packages/app/tsconfig.json", rf);
        }
    }

    // 4. Circular extends detection
    {
        const cyc = "/tmp/test_tsconfck_cyc";
        mkdir(cyc);
        writeFileSync("/tmp/test_tsconfck_cyc/a.json", "{\"extends\": \"./b.json\"}");
        writeFileSync("/tmp/test_tsconfck_cyc/b.json", "{\"extends\": \"./a.json\"}");
        defer remove("/tmp/test_tsconfck_cyc/a.json");
        defer remove("/tmp/test_tsconfck_cyc/b.json");

        try std.testing.expectError(TSConfckError.ExtendsCircular, parseTsConfig(alloc, "/tmp/test_tsconfck_cyc/a.json", TSConfckParseOptions{}));
    }

    std.debug.print("testPkgTsconfck: ALL PASSED\n", .{});
}
