// Integration tests for @cap/rspack — native Rust Rspack bundler (zero Node.js)

const std = @import("std");
extern fn setenv(name: [*:0]const u8, val: [*:0]const u8, overwrite: c_int): c_int;
import { test, expect } from "cap:test";
import { version, bundleEntry } from "@cap/rspack";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/rspack — version & multi-module ES bundle + SourceMap in-process", () => {
    unsafe {
        * = setenv("RAYON_NUM_THREADS", "4", 0);
        * = setenv("TOKIO_WORKER_THREADS", "2", 0);
    }
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "rspack-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_rspack_app";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_rspack_app/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_rspack_app/src/math.js", .{})?;
        f.writeStreamingAll(io, "export function multiply(a, b) { return a * b; }\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_rspack_app/src/index.js", .{})?;
        f.writeStreamingAll(io, "import { multiply } from './math.js';\nconsole.log('result:', multiply(6, 7));\n")?;
        f.close(io);
    }

    const report = bundleEntry(
        alloc,
        dir,
        "./src/index.js",
        "dist",
        "bundle.js",
        true,
    )?;
    defer alloc.free(report);

    expect(std.mem.indexOf(u8, report, "\"ok\":true") != null).toBe(true);
    expect(std.mem.indexOf(u8, report, "bundle.js") != null).toBe(true);
    expect(std.mem.indexOf(u8, report, "bundle.js.map") != null).toBe(true);

    const js = cwd.readFileAlloc(io, "temp/test_pkg_rspack_app/dist/bundle.js", alloc, .limited(256 * 1024))?;
    defer alloc.free(js);
    expect(std.mem.indexOf(u8, js, "result:") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "sourceMappingURL=bundle.js.map") != null).toBe(true);

    const sm = cwd.readFileAlloc(io, "temp/test_pkg_rspack_app/dist/bundle.js.map", alloc, .limited(256 * 1024))?;
    defer alloc.free(sm);
    expect(std.mem.indexOf(u8, sm, "\"version\":3") != null).toBe(true);
});
