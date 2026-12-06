// Integration tests for @cap/oxlint — native Rust Oxc linter + cap:task multi-threaded plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    lint,
    DEFAULT_LINT_OPTS,
    oxlintPlugin,
} from "@cap/oxlint";
import { VinylPipeline } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/oxlint — version & detects debugger, no-var, eqeqeq, no-eval, no-unused-vars", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "oxlint-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const bad_ts =
        "var x: number = 1;\n" ++
        "const unusedVal = 42;\n" ++
        "if (x == 1) { debugger; eval('1+1'); }\n";

    let res = lint(alloc, bad_ts, "bad.ts", DEFAULT_LINT_OPTS)?;
    defer res.deinit(alloc);

    expect(res.count >= 5).toBe(true);
    expect(std.mem.indexOf(u8, res.report_json, "eslint/no-var") != null).toBe(true);
    expect(std.mem.indexOf(u8, res.report_json, "eslint/eqeqeq") != null).toBe(true);
    expect(std.mem.indexOf(u8, res.report_json, "eslint/no-debugger") != null).toBe(true);
    expect(std.mem.indexOf(u8, res.report_json, "eslint/no-eval") != null).toBe(true);
    expect(std.mem.indexOf(u8, res.report_json, "eslint/no-unused-vars") != null).toBe(true);
});

test("2. @cap/oxlint — clean TypeScript file reports 0 diagnostics", () => {
    const alloc = std.heap.page_allocator;
    const clean_ts =
        "export function add(a: number, b: number): number {\n" ++
        "    if (a === b) { return a * 2; }\n" ++
        "    return a + b;\n" ++
        "}\n";

    let res = lint(alloc, clean_ts, "clean.ts", DEFAULT_LINT_OPTS)?;
    defer res.deinit(alloc);

    expect(res.count).toEqual(0);
});

test("3. @cap/oxlint + cap:task — 4-thread parallel lint across clean TS files", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_oxlint_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_oxlint_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const paths: [4][]const u8 = [
        "temp/test_pkg_oxlint_mt/src/f0.ts",
        "temp/test_pkg_oxlint_mt/src/f1.ts",
        "temp/test_pkg_oxlint_mt/src/f2.ts",
        "temp/test_pkg_oxlint_mt/src/f3.ts",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(io, "export const ok = (x: number): number => x + 1;\n")?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, "temp/test_pkg_oxlint_mt/src", "*.ts")?;
    defer pipe.deinit();

    pipe.usePlugin(oxlintPlugin(), 4)?;
    expect(pipe.len()).toEqual(4);
});
