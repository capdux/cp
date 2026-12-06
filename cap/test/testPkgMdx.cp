// Integration tests for @cap/mdx — native Rust mdxjs-rs C-ABI + cap:task multi-threaded plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    compile,
    DEFAULT_OPTS,
    JSX_OPTS,
    mdxPlugin,
} from "@cap/mdx";
import { VinylPipeline, DestOptions } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/mdx — version, MDX heading + JSX component compilation", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "mdxjs-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const mdx_src =
        "# Hello MDX\n\n" ++
        "Welcome to **CP**.\n\n" ++
        "<Card title=\"Demo\">Inside component</Card>\n";

    let js_out = compile(alloc, mdx_src, DEFAULT_OPTS)?;
    defer js_out.deinit(alloc);

    expect(js_out.code.len > 0).toBe(true);
    expect(std.mem.indexOf(u8, js_out.code, "Hello MDX") != null).toBe(true);
    expect(std.mem.indexOf(u8, js_out.code, "Card") != null).toBe(true);
    expect(std.mem.indexOf(u8, js_out.code, "MDXContent") != null).toBe(true);

    let jsx_out = compile(alloc, mdx_src, JSX_OPTS)?;
    defer jsx_out.deinit(alloc);

    expect(jsx_out.code.len > 0).toBe(true);
    expect(std.mem.indexOf(u8, jsx_out.code, "<h1>") != null).toBe(true);
    expect(std.mem.indexOf(u8, jsx_out.code, "<Card") != null).toBe(true);
});

test("2. @cap/mdx + cap:task — 4-thread parallel MDX to JSX compilation", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_mdx_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_mdx_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const paths: [4][]const u8 = [
        "temp/test_pkg_mdx_mt/src/a.mdx",
        "temp/test_pkg_mdx_mt/src/b.mdx",
        "temp/test_pkg_mdx_mt/src/c.mdx",
        "temp/test_pkg_mdx_mt/src/d.mdx",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(io, "# Doc Page\n\n<Badge kind=\"ok\" />\n")?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, "temp/test_pkg_mdx_mt/src", "*.mdx")?;
    defer pipe.deinit();

    pipe.usePlugin(mdxPlugin(), 4)?;
    const written = pipe.destWithOptions("temp/test_pkg_mdx_mt/dist", DestOptions{})?;
    expect(written).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_mdx_mt/dist/a.jsx", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(std.mem.indexOf(u8, out_a, "<h1>") != null).toBe(true);
    expect(std.mem.indexOf(u8, out_a, "Doc Page") != null).toBe(true);
    expect(std.mem.indexOf(u8, out_a, "<Badge") != null).toBe(true);
});
