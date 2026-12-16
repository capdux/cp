// Integration tests for @cap/lightningcss — native Rust LightningCSS C-ABI + cap:task multi-threaded plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    transform,
    bundle,
    DEFAULT_MINIFY_OPTS,
    lightningCssPlugin,
} from "@cap/lightningcss";
import { src, DestOptions } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/lightningcss — version, CSS nesting lowering, vendor prefixes, minify & SourceMap", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "lightningcss-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const css_src =
        ".card {\n" ++
        "    user-select: none;\n" ++
        "    color: #ffffff;\n" ++
        "    & .title { font-weight: bold; }\n" ++
        "}\n";

    let out = transform(alloc, css_src, "card.css", DEFAULT_MINIFY_OPTS)?;
    defer out.deinit(alloc);

    expect(out.code.len > 0).toBe(true);
    // Vendor prefix added, color #ffffff minified to #fff, nesting lowered to .card .title
    expect(std.mem.indexOf(u8, out.code, "-webkit-user-select:none") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.code, "#fff") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.code, ".card .title") != null).toBe(true);
    // SourceMap v3 emitted
    expect(out.map != null).toBe(true);
    if (m := out.map) {
        expect(std.mem.indexOf(u8, m, "\"version\":3") != null).toBe(true);
    }
});

test("2. @cap/lightningcss — @import CSS bundling", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_lcss_bundle";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, dir)?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_lcss_bundle/tokens.css", .{})?;
        f.writeStreamingAll(io, ":root { --brand: #112233; }\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_lcss_bundle/main.css", .{})?;
        f.writeStreamingAll(io, "@import \"./tokens.css\";\nbody { color: var(--brand); }\n")?;
        f.close(io);
    }

    let out = bundle(alloc, "temp/test_pkg_lcss_bundle/main.css", DEFAULT_MINIFY_OPTS)?;
    defer out.deinit(alloc);

    expect(std.mem.indexOf(u8, out.code, "--brand:#123") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.code, "var(--brand)") != null).toBe(true);
});

test("3. @cap/lightningcss + cap:task — 4-thread parallel CSS transform + SourceMap emit", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_lcss_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_lcss_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const paths: [4][]const u8 = [
        "temp/test_pkg_lcss_mt/src/a.css",
        "temp/test_pkg_lcss_mt/src/b.css",
        "temp/test_pkg_lcss_mt/src/c.css",
        "temp/test_pkg_lcss_mt/src/d.css",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(io, ".box { margin: 0px 0px; & .inner { color: #ff0000; } }\n")?;
        f.close(io);
    }

    let pipe = src(alloc, "temp/test_pkg_lcss_mt/src/*.css")?;
    defer pipe.deinit();

    * = pipe.usePlugin(lightningCssPlugin(), 4)?;
    * = pipe.destWithOptions("temp/test_pkg_lcss_mt/dist", DestOptions{
        .sourcemaps = true,
    })?;
    expect(pipe.written_count).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_lcss_mt/dist/a.css", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(std.mem.indexOf(u8, out_a, ".box .inner{color:red}") != null).toBe(true);

    const map_a = cwd.readFileAlloc(io, "temp/test_pkg_lcss_mt/dist/a.css.map", alloc, .limited(64 * 1024))?;
    defer alloc.free(map_a);
    expect(std.mem.indexOf(u8, map_a, "\"version\":3") != null).toBe(true);
});
