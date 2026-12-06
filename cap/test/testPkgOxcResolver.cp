// Integration tests for @cap/oxc-resolver — native Rust oxc_resolver C-ABI bindings

const std = @import("std");
import { test, expect } from "cap:test";
import { version, resolve } from "@cap/oxc-resolver";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/oxc-resolver — version & relative .ts resolution", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "oxc_resolver-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_oxc_resolver_rel";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_oxc_resolver_rel/src/utils")?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_oxc_resolver_rel/src/utils/math.ts", .{})?;
        f.writeStreamingAll(io, "export const add = (a: number, b: number) => a + b;\n")?;
        f.close(io);
    }

    const resolved = resolve(alloc, "temp/test_pkg_oxc_resolver_rel/src", "./utils/math")?;
    defer alloc.free(resolved);

    expect(std.mem.endsWith(u8, resolved, "/src/utils/math.ts")).toBe(true);
});

test("2. @cap/oxc-resolver — node_modules package.json exports resolution", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_oxc_resolver_exports";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_oxc_resolver_exports/node_modules/my-lib/dist")?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_oxc_resolver_exports/node_modules/my-lib/package.json", .{})?;
        f.writeStreamingAll(
            io,
            "{\"name\":\"my-lib\",\"exports\":{\".\":{\"import\":\"./dist/index.mjs\",\"require\":\"./dist/index.cjs\"},\"./sub\":\"./dist/sub.js\"}}\n",
        )?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_oxc_resolver_exports/node_modules/my-lib/dist/index.mjs", .{})?;
        f.writeStreamingAll(io, "export const ok = true;\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_oxc_resolver_exports/node_modules/my-lib/dist/sub.js", .{})?;
        f.writeStreamingAll(io, "module.exports = { sub: 1 };\n")?;
        f.close(io);
    }

    const main_resolved = resolve(alloc, "temp/test_pkg_oxc_resolver_exports", "my-lib")?;
    defer alloc.free(main_resolved);
    expect(std.mem.endsWith(u8, main_resolved, "/node_modules/my-lib/dist/index.mjs")).toBe(true);

    const sub_resolved = resolve(alloc, "temp/test_pkg_oxc_resolver_exports", "my-lib/sub")?;
    defer alloc.free(sub_resolved);
    expect(std.mem.endsWith(u8, sub_resolved, "/node_modules/my-lib/dist/sub.js")).toBe(true);
});
