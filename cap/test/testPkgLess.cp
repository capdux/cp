// Integration tests for @cap/less — native Rust Less 4.x compiler (undercoat) + cap:task plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    compile,
    DEFAULT_LESS_OPTS,
    DEFAULT_LESS_SOURCEMAP_OPTS,
    lessPlugin,
} from "@cap/less";
import { src, DestOptions } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/less — version, Less variables, nesting, mixins & SourceMap", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "less-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const less_src =
        "@brand: #3b82f6;\n" ++
        ".rounded(@r: 8px) { border-radius: @r; }\n" ++
        "#taptop-apbma-home {\n" ++
        "    color: @brand;\n" ++
        "    .btn { .rounded(4px); padding: 4px + 4px; }\n" ++
        "}\n";

    let out = compile(alloc, less_src, "home.less", DEFAULT_LESS_SOURCEMAP_OPTS)?;
    defer out.deinit(alloc);

    expect(std.mem.indexOf(u8, out.css, "#taptop-apbma-home") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.css, "#3b82f6") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.css, "border-radius: 4px") != null).toBe(true);
    expect(std.mem.indexOf(u8, out.css, "padding: 8px") != null).toBe(true);
    expect(out.map != null).toBe(true);
});

test("2. @cap/less + cap:task — 4-thread parallel .less -> .css + .css.map", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_less_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_less_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const paths: [4][]const u8 = [
        "temp/test_pkg_less_mt/src/p0.less",
        "temp/test_pkg_less_mt/src/p1.less",
        "temp/test_pkg_less_mt/src/p2.less",
        "temp/test_pkg_less_mt/src/p3.less",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(io, "@c: #123456;\n.page { .title { color: @c; } }\n")?;
        f.close(io);
    }

    let pipe = src(alloc, "temp/test_pkg_less_mt/src/*.less")?;
    defer pipe.deinit();

    * = pipe.usePlugin(lessPlugin(), 4)?;
    * = pipe.destWithOptions("temp/test_pkg_less_mt/dist", DestOptions{
        .sourcemaps = true,
    })?;
    expect(pipe.written_count).toEqual(4);

    const css0 = cwd.readFileAlloc(io, "temp/test_pkg_less_mt/dist/p0.css", alloc, .limited(64 * 1024))?;
    defer alloc.free(css0);
    expect(std.mem.indexOf(u8, css0, ".page .title") != null).toBe(true);
    expect(std.mem.indexOf(u8, css0, "#123456") != null).toBe(true);

    const map0 = cwd.readFileAlloc(io, "temp/test_pkg_less_mt/dist/p0.css.map", alloc, .limited(64 * 1024))?;
    defer alloc.free(map0);
    expect(std.mem.indexOf(u8, map0, "\"version\":3") != null).toBe(true);
});
