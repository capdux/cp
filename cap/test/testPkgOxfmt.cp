// Integration tests for @cap/oxfmt — official Rust oxc_formatter (Oxfmt) + cap:task multi-threaded plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    format,
    check,
    DEFAULT_OPTS,
    SINGLE_QUOTE_NO_SEMI_OPTS,
    oxfmtPlugin,
} from "@cap/oxfmt";
import { VinylPipeline } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/oxfmt — version, TS/JS formatting, .oxfmtrc options & check()", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "oxfmt-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const messy_ts = "export const   greet=(name:string):string=>{return 'hello '+name}\n";

    const fmt_default = format(alloc, messy_ts, "greet.ts", DEFAULT_OPTS)?;
    defer alloc.free(fmt_default);
    expect(std.mem.indexOf(u8, fmt_default, "export const greet = (name: string): string =>") != null).toBe(true);
    expect(std.mem.indexOf(u8, fmt_default, "\"hello \"") != null).toBe(true);

    // check() returns false on messy input and true on already-formatted output
    expect(check(alloc, messy_ts, "greet.ts", DEFAULT_OPTS)?).toBe(false);
    expect(check(alloc, fmt_default, "greet.ts", DEFAULT_OPTS)?).toBe(true);

    // Single-quote + no-semi style (like apbma/.oxfmtrc.jsonc)
    const fmt_apbma = format(alloc, messy_ts, "greet.ts", SINGLE_QUOTE_NO_SEMI_OPTS)?;
    defer alloc.free(fmt_apbma);
    expect(std.mem.indexOf(u8, fmt_apbma, "'hello '") != null).toBe(true);
    expect(std.mem.indexOf(u8, fmt_apbma, ";") == null).toBe(true);
});

test("2. @cap/oxfmt + cap:task — 4-thread parallel TS formatting pipeline", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_oxfmt_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_oxfmt_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const paths: [4][]const u8 = [
        "temp/test_pkg_oxfmt_mt/src/a.ts",
        "temp/test_pkg_oxfmt_mt/src/b.ts",
        "temp/test_pkg_oxfmt_mt/src/c.ts",
        "temp/test_pkg_oxfmt_mt/src/d.ts",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(io, "export const x:number=1+2\n")?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, "temp/test_pkg_oxfmt_mt/src", "*.ts")?;
    defer pipe.deinit();

    pipe.usePlugin(oxfmtPlugin(), 4)?;
    const written = pipe.dest("temp/test_pkg_oxfmt_mt/dist")?;
    expect(written).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_oxfmt_mt/dist/a.ts", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(std.mem.eql(u8, out_a, "export const x: number = 1 + 2;\n")).toBe(true);
});
