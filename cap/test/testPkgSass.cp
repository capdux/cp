// Integration tests for @cap/sass — native Rust Grass C-ABI + cap:task multi-threaded plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    compile,
    compileFile,
    DEFAULT_OPTS,
    COMPRESSED_OPTS,
    sassPlugin,
} from "@cap/sass";
import { VinylPipeline, DestOptions } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/sass — version, SCSS variables/nesting/mixins & compressed output", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "grass-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const scss_src =
        "$primary: #336699;\n" ++
        "@mixin flex-center { display: flex; align-items: center; }\n" ++
        ".card {\n" ++
        "    @include flex-center;\n" ++
        "    color: $primary;\n" ++
        "    .title { font-weight: bold; }\n" ++
        "}\n";

    let expanded = compile(alloc, scss_src, DEFAULT_OPTS)?;
    defer expanded.deinit(alloc);

    expect(expanded.css.len > 0).toBe(true);
    expect(std.mem.indexOf(u8, expanded.css, "display: flex;") != null).toBe(true);
    expect(std.mem.indexOf(u8, expanded.css, "#336699") != null).toBe(true);
    expect(std.mem.indexOf(u8, expanded.css, ".card .title") != null).toBe(true);

    let compressed = compile(alloc, scss_src, COMPRESSED_OPTS)?;
    defer compressed.deinit(alloc);

    expect(compressed.css.len > 0).toBe(true);
    expect(compressed.css.len < expanded.css.len).toBe(true);
    expect(std.mem.indexOf(u8, compressed.css, ".card .title{font-weight:bold}") != null).toBe(true);
});

test("2. @cap/sass — compileFile with @use and load_paths", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_sass_file";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_sass_file/partials")?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_sass_file/partials/_tokens.scss", .{})?;
        f.writeStreamingAll(io, "$accent: #ff5500;\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_sass_file/main.scss", .{})?;
        f.writeStreamingAll(io, "@use \"tokens\";\nbody { color: tokens.$accent; }\n")?;
        f.close(io);
    }

    const opts = "{\"compressed\":true,\"load_paths\":[\"temp/test_pkg_sass_file/partials\"]}";
    let out = compileFile(alloc, "temp/test_pkg_sass_file/main.scss", opts)?;
    defer out.deinit(alloc);

    expect(std.mem.indexOf(u8, out.css, "body{color:#f50}") != null).toBe(true);
});

test("3. @cap/sass + cap:task — 4-thread parallel SCSS to CSS compilation", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_sass_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_sass_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const paths: [4][]const u8 = [
        "temp/test_pkg_sass_mt/src/a.scss",
        "temp/test_pkg_sass_mt/src/b.scss",
        "temp/test_pkg_sass_mt/src/c.scss",
        "temp/test_pkg_sass_mt/src/d.scss",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(io, "$c: #123456;\n.wrap { .inner { color: $c; } }\n")?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, "temp/test_pkg_sass_mt/src", "*.scss")?;
    defer pipe.deinit();

    pipe.usePlugin(sassPlugin(), 4)?;
    const written = pipe.destWithOptions("temp/test_pkg_sass_mt/dist", DestOptions{})?;
    expect(written).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_sass_mt/dist/a.css", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(std.mem.indexOf(u8, out_a, ".wrap .inner") != null).toBe(true);
    expect(std.mem.indexOf(u8, out_a, "#123456") != null).toBe(true);
});
