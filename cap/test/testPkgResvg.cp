// Integration tests for @cap/resvg — native Rust resvg C-ABI + cap:task multi-threaded SVG-to-PNG plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    renderPng,
    svgToPngPlugin,
} from "@cap/resvg";
import { src } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/resvg — version and SVG-to-PNG rendering", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "resvg-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const svg_src =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"64\" height=\"64\">" ++
        "<rect x=\"4\" y=\"4\" width=\"56\" height=\"56\" rx=\"8\" fill=\"#3366ff\"/>" ++
        "</svg>";

    const png = renderPng(alloc, svg_src, 0, 0)?;
    defer alloc.free(png);

    expect(png.len > 16).toBe(true);
    // Valid PNG magic header: \x89PNG
    expect(png[0]).toEqual(0x89);
    expect(png[1]).toEqual('P');
    expect(png[2]).toEqual('N');
    expect(png[3]).toEqual('G');

    // Render with explicit target dimensions (128x128)
    const png_scaled = renderPng(alloc, svg_src, 128, 128)?;
    defer alloc.free(png_scaled);
    expect(png_scaled.len > 16).toBe(true);
    expect(png_scaled[0]).toEqual(0x89);
    expect(png_scaled[1]).toEqual('P');
    expect(png_scaled[2]).toEqual('N');
    expect(png_scaled[3]).toEqual('G');
});

test("2. @cap/resvg + cap:task — 4-thread parallel SVG-to-PNG VinylPipeline", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_resvg_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_resvg_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const svg_src =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">" ++
        "<circle cx=\"16\" cy=\"16\" r=\"12\" fill=\"#ff5500\"/>" ++
        "</svg>";

    const paths: [4][]const u8 = [
        "temp/test_pkg_resvg_mt/src/icon_a.svg",
        "temp/test_pkg_resvg_mt/src/icon_b.svg",
        "temp/test_pkg_resvg_mt/src/icon_c.svg",
        "temp/test_pkg_resvg_mt/src/icon_d.svg",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(io, svg_src)?;
        f.close(io);
    }

    let pipe = src(alloc, "temp/test_pkg_resvg_mt/src/*.svg")?;
    defer pipe.deinit();

    * = pipe.usePlugin(svgToPngPlugin(), 4)?;
    * = pipe.dest("temp/test_pkg_resvg_mt/dist")?;
    expect(pipe.written_count).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_resvg_mt/dist/icon_a.png", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(out_a.len > 16).toBe(true);
    expect(out_a[0]).toEqual(0x89);
    expect(out_a[1]).toEqual('P');
    expect(out_a[2]).toEqual('N');
    expect(out_a[3]).toEqual('G');
});
