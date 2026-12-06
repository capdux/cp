// Integration tests for @cap/swc — native Rust SWC C-ABI bindings + cap:task multi-threaded pipeline

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    transform,
    minify,
    DEFAULT_TS_OPTS,
    DEFAULT_MINIFY_OPTS,
    swcTransformPlugin,
    swcMinifyPlugin,
} from "@cap/swc";
import { VinylPipeline, DestOptions } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/swc — version & TypeScript to ES2022 JS transform with SourceMap", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "swc-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const ts_src =
        "export interface User { id: number; name: string; }\n" ++
        "export const greet = (u: User): string => `Hello, ${u.name}!`;\n";

    let out = transform(alloc, ts_src, "user.ts", DEFAULT_TS_OPTS)?;
    defer out.deinit(alloc);

    // TypeScript interface & type annotations must be stripped
    expect(std.mem.indexOf(u8, out.code, "interface User") == null).toBe(true);
    expect(std.mem.indexOf(u8, out.code, "export const greet") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.code, "Hello, ${u.name}!") != null).toBe(true);

    // SourceMap must be emitted
    expect(out.map != null).toBe(true);
    if (m := out.map) {
        expect(std.mem.indexOf(u8, m, "\"version\":3") != null).toBe(true);
        expect(std.mem.indexOf(u8, m, "user.ts") != null).toBe(true);
    }
});

test("2. @cap/swc — Production JS minification (compress + mangle)", () => {
    const alloc = std.heap.page_allocator;
    const js_src =
        "function computeTotal(firstValue, secondValue) {\n" ++
        "    const intermediateSum = firstValue + secondValue;\n" ++
        "    const deadCode = 999;\n" ++
        "    return intermediateSum * 2;\n" ++
        "}\n" ++
        "console.log(computeTotal(10, 20));\n";

    let out = minify(alloc, js_src, DEFAULT_MINIFY_OPTS)?;
    defer out.deinit(alloc);

    expect(out.code.len > 0).toBe(true);
    expect(out.code.len < js_src.len).toBe(true);
    expect(std.mem.indexOf(u8, out.code, "deadCode") == null).toBe(true);
    expect(std.mem.indexOf(u8, out.code, "console.log") != null).toBe(true);
});

test("3. @cap/swc + cap:task — 4-thread parallel TS transform + minify + SourceMap emit", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const base_dir = "temp/test_pkg_swc_mt";
    cwd.deleteTree(io, base_dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_swc_mt/src")?;
    defer cwd.deleteTree(io, base_dir) catch {};

    // Write 8 TypeScript source files to transpile concurrently across 4 OS threads
    const paths: [8][]const u8 = [
        "temp/test_pkg_swc_mt/src/m0.ts",
        "temp/test_pkg_swc_mt/src/m1.ts",
        "temp/test_pkg_swc_mt/src/m2.ts",
        "temp/test_pkg_swc_mt/src/m3.ts",
        "temp/test_pkg_swc_mt/src/m4.ts",
        "temp/test_pkg_swc_mt/src/m5.ts",
        "temp/test_pkg_swc_mt/src/m6.ts",
        "temp/test_pkg_swc_mt/src/m7.ts",
    ];
    const sources: [8][]const u8 = [
        "export const v0: number = 10 + 0;",
        "export const v1: number = 10 + 1;",
        "export const v2: number = 10 + 2;",
        "export const v3: number = 10 + 3;",
        "export const v4: number = 10 + 4;",
        "export const v5: number = 10 + 5;",
        "export const v6: number = 10 + 6;",
        "export const v7: number = 10 + 7;",
    ];
    let idx: usize = 0;
    while (idx < paths.len) : (idx += 1) {
        let f = cwd.createFile(io, paths[idx], .{})?;
        f.writeStreamingAll(io, sources[idx])?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, "temp/test_pkg_swc_mt/src", "*.ts")?;
    defer pipe.deinit();

    expect(pipe.len()).toEqual(8);

    // Run SWC TS->JS transform across 4 OS threads, then minify across 4 OS threads
    pipe.usePlugin(swcTransformPlugin(), 4)?;
    pipe.usePlugin(swcMinifyPlugin(), 4)?;

    const written = pipe.destWithOptions("temp/test_pkg_swc_mt/dist", DestOptions{
        .sourcemaps = true,
    })?;
    expect(written).toEqual(8);

    // Verify .js and .js.map outputs exist and are valid minified JS
    const js0 = cwd.readFileAlloc(io, "temp/test_pkg_swc_mt/dist/m0.js", alloc, .limited(64 * 1024))?;
    defer alloc.free(js0);
    expect(std.mem.indexOf(u8, js0, ": number") == null).toBe(true);
    expect(std.mem.indexOf(u8, js0, "v0") != null).toBe(true);
    expect(std.mem.indexOf(u8, js0, "sourceMappingURL=m0.js.map") != null).toBe(true);

    const map0 = cwd.readFileAlloc(io, "temp/test_pkg_swc_mt/dist/m0.js.map", alloc, .limited(64 * 1024))?;
    defer alloc.free(map0);
    expect(std.mem.indexOf(u8, map0, "\"version\":3") != null).toBe(true);
});
