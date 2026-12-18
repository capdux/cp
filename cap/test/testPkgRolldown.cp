// Integration tests for @cap/rolldown — native Rust Rolldown bundler (zero Node.js)

const std = @import("std");
extern fn setenv(name: [*:0]const u8, val: [*:0]const u8, overwrite: c_int): c_int;
import { test, expect } from "cap:test";
import { version, bundleEntry } from "@cap/rolldown";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/rolldown — version & multi-module ES bundle in-process", () => {
    unsafe {
        * = setenv("RAYON_NUM_THREADS", "4", 0);
        * = setenv("TOKIO_WORKER_THREADS", "2", 0);
    }
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "rolldown-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_rolldown_app";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_rolldown_app/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_rolldown_app/src/math.js", .{})?;
        f.writeStreamingAll(io, "export function multiply(a, b) { return a * b; }\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_rolldown_app/src/index.js", .{})?;
        f.writeStreamingAll(io, "import { multiply } from './math.js';\nexport const answer = multiply(6, 7);\nconsole.log('rolldown-result:', answer);\n")?;
        f.close(io);
    }

    const report = bundleEntry(
        alloc,
        dir,
        "./src/index.js",
        "dist",
        true,
    )?;
    defer alloc.free(report);

    expect(std.mem.indexOf(u8, report, "\"ok\":true") != null).toBe(true);
    expect(std.mem.indexOf(u8, report, "index.js") != null).toBe(true);

    const js = cwd.readFileAlloc(io, "temp/test_pkg_rolldown_app/dist/index.js", alloc, .limited(256 * 1024))?;
    defer alloc.free(js);
    expect(js.len > 0).toBe(true);
    expect(std.mem.indexOf(u8, js, "rolldown-result:") != null).toBe(true);
});
