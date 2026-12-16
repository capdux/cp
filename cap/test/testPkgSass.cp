// Integration tests for @cap/sass — native Rust undercoat (Dart Sass 1.93.2) + SourceMap v3 + cap:task plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    compile,
    compileFile,
    DEFAULT_OPTS,
    SOURCEMAP_OPTS,
    sassPlugin,
} from "@cap/sass";
import { src, DestOptions } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/sass — version, SCSS variables/nesting/mixins & SourceMap v3", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "sass-undercoat-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const scss_src =
        "$primary: #336699;\n" ++
        "@mixin flex-center { display: flex; align-items: center; }\n" ++
        ".card {\n" ++
        "    @include flex-center;\n" ++
        "    color: $primary;\n" ++
        "    .title { font-weight: bold; }\n" ++
        "}\n";

    let out = compile(alloc, scss_src, SOURCEMAP_OPTS)?;
    defer out.deinit(alloc);

    expect(out.css.len > 0).toBe(true);
    expect(std.mem.indexOf(u8, out.css, "display: flex;") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.css, "#336699") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.css, ".card .title") != null).toBe(true);
    expect(out.map != null).toBe(true);
    if (m := out.map) {
        expect(std.mem.indexOf(u8, m, "\"version\":3") != null).toBe(true);
    }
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

    const opts = "{\"source_map\":true,\"load_paths\":[\"temp/test_pkg_sass_file/partials\"]}";
    let out = compileFile(alloc, "temp/test_pkg_sass_file/main.scss", opts)?;
    defer out.deinit(alloc);

    expect(std.mem.indexOf(u8, out.css, "#ff5500") != null).toBe(true);
    expect(out.map != null).toBe(true);
});

test("3. @cap/sass + cap:task — 4-thread parallel SCSS to CSS + SourceMap compilation", () => {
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

    let pipe = src(alloc, "temp/test_pkg_sass_mt/src/*.scss")?;
    defer pipe.deinit();

    * = pipe.usePlugin(sassPlugin(), 4)?;
    * = pipe.destWithOptions("temp/test_pkg_sass_mt/dist", DestOptions{
        .sourcemaps = true,
    })?;
    expect(pipe.written_count).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_sass_mt/dist/a.css", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(std.mem.indexOf(u8, out_a, ".wrap .inner") != null).toBe(true);
    expect(std.mem.indexOf(u8, out_a, "#123456") != null).toBe(true);

    const map_a = cwd.readFileAlloc(io, "temp/test_pkg_sass_mt/dist/a.css.map", alloc, .limited(64 * 1024))?;
    defer alloc.free(map_a);
    expect(std.mem.indexOf(u8, map_a, "\"version\":3") != null).toBe(true);
});
