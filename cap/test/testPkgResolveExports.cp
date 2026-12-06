// Unit tests for packages/resolve.exports (1:1 port of npm resolve.exports@2.0.4)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    ResolveError,
    ResolveOptions,
    LegacyBrowserMode,
    LegacyOptions,
    LegacyKind,
    resolve,
    exports,
    imports,
    legacy,
} from "../../packages/resolve.exports/src/index.cp";

const SAMPLE_PKG =
    "{" ++
    "\"name\":\"foobar\"," ++
    "\"module\":\"dist/module.mjs\"," ++
    "\"main\":\"dist/require.js\"," ++
    "\"imports\":{" ++
    "  \"#hash\":{" ++
    "    \"import\":{\"browser\":\"./hash/web.mjs\",\"node\":\"./hash/node.mjs\"}," ++
    "    \"default\":\"./hash/detect.js\"" ++
    "  }," ++
    "  \"#internal/*\":\"./src/internal/*.js\"" ++
    "}," ++
    "\"exports\":{" ++
    "  \".\":{\"import\":\"./dist/module.mjs\",\"require\":\"./dist/require.js\"}," ++
    "  \"./lite\":{" ++
    "    \"worker\":{\"browser\":\"./lite/worker.browser.js\",\"node\":\"./lite/worker.node.js\"}," ++
    "    \"import\":\"./lite/module.mjs\"," ++
    "    \"require\":\"./lite/require.js\"" ++
    "  }," ++
    "  \"./utils/*\":\"./dist/utils/*.mjs\"," ++
    "  \"./legacy/\":\"./dist/legacy/\"" ++
    "}" ++
    "}";

test("1. resolve.exports — exports() default/import/require/browser/custom conditions", () => {
    const alloc = std.heap.page_allocator;

    // Default conditions: ["default", "import", "node"]
    let r1 = (exports(alloc, SAMPLE_PKG, null, ResolveOptions{})?) ?? unreachable;
    defer r1.deinit();
    expect(r1.len()).toEqual(1);
    expect(std.mem.eql(u8, r1.get(0) ?? "", "./dist/module.mjs")).toBe(true);

    // Package-prefixed specifier "foobar/lite" with require: true
    let r2 = (exports(alloc, SAMPLE_PKG, "foobar/lite", ResolveOptions{ .require = true })?) ?? unreachable;
    defer r2.deinit();
    expect(std.mem.eql(u8, r2.get(0) ?? "", "./lite/require.js")).toBe(true);

    // Custom condition "worker" + browser: true
    const conds: [1][]const u8 = ["worker"];
    let r3 = (exports(alloc, SAMPLE_PKG, "./lite", ResolveOptions{
        .conditions = conds[0..],
        .browser = true,
    })?) ?? unreachable;
    defer r3.deinit();
    expect(std.mem.eql(u8, r3.get(0) ?? "", "./lite/worker.browser.js")).toBe(true);

    // unsafe: true disables import/require/node/browser -> NoKnownConditions for ./lite
    let saw_no_cond = false;
    const custom: [1][]const u8 = ["custom"];
    * = exports(alloc, SAMPLE_PKG, "./lite", ResolveOptions{
        .conditions = custom[0..],
        .unsafe = true,
    }) catch |e| {
        saw_no_cond = (e == ResolveError.NoKnownConditions);
    };
    expect(saw_no_cond).toBe(true);

    // Missing specifier -> MissingSpecifier
    let saw_missing = false;
    * = exports(alloc, SAMPLE_PKG, "./does-not-exist", ResolveOptions{}) catch |e| {
        saw_missing = (e == ResolveError.MissingSpecifier);
    };
    expect(saw_missing).toBe(true);
});

test("2. resolve.exports — wildcard * and trailing / subpath pattern matching", () => {
    const alloc = std.heap.page_allocator;

    let r_star = (exports(alloc, SAMPLE_PKG, "foobar/utils/math", ResolveOptions{})?) ?? unreachable;
    defer r_star.deinit();
    expect(r_star.len()).toEqual(1);
    expect(std.mem.eql(u8, r_star.get(0) ?? "", "./dist/utils/math.mjs")).toBe(true);

    let r_slash = (exports(alloc, SAMPLE_PKG, "./legacy/a/b.js", ResolveOptions{})?) ?? unreachable;
    defer r_slash.deinit();
    expect(r_slash.len()).toEqual(1);
    expect(std.mem.eql(u8, r_slash.get(0) ?? "", "./dist/legacy/a/b.js")).toBe(true);
});

test("3. resolve.exports — imports() & unified resolve() for #specifiers", () => {
    const alloc = std.heap.page_allocator;

    let r_node = (imports(alloc, SAMPLE_PKG, "#hash", ResolveOptions{})?) ?? unreachable;
    defer r_node.deinit();
    expect(std.mem.eql(u8, r_node.get(0) ?? "", "./hash/node.mjs")).toBe(true);

    let r_web = (resolve(alloc, SAMPLE_PKG, "foobar/#hash", ResolveOptions{ .browser = true })?) ?? unreachable;
    defer r_web.deinit();
    expect(std.mem.eql(u8, r_web.get(0) ?? "", "./hash/web.mjs")).toBe(true);

    let r_def = (imports(alloc, SAMPLE_PKG, "#hash", ResolveOptions{ .unsafe = true })?) ?? unreachable;
    defer r_def.deinit();
    expect(std.mem.eql(u8, r_def.get(0) ?? "", "./hash/detect.js")).toBe(true);

    let r_wild = (resolve(alloc, SAMPLE_PKG, "#internal/crypto", ResolveOptions{})?) ?? unreachable;
    defer r_wild.deinit();
    expect(std.mem.eql(u8, r_wild.get(0) ?? "", "./src/internal/crypto.js")).toBe(true);
});

test("4. resolve.exports — shorthand exports & legacy() resolution", () => {
    const alloc = std.heap.page_allocator;

    // Shorthand string exports
    const short_pkg = "{\"name\":\"tiny\",\"exports\":\"./index.js\"}";
    let r_short = (exports(alloc, short_pkg, null, ResolveOptions{})?) ?? unreachable;
    defer r_short.deinit();
    expect(std.mem.eql(u8, r_short.get(0) ?? "", "./index.js")).toBe(true);

    // legacy() defaults to ["module", "main"]
    let leg1 = legacy(alloc, SAMPLE_PKG, LegacyOptions{})?;
    defer leg1.deinit();
    expect(leg1.kind == LegacyKind.Path).toBe(true);
    expect(std.mem.eql(u8, leg1.path, "./dist/module.mjs")).toBe(true);

    // legacy() custom field order ["main", "module"]
    const custom_fields: [2][]const u8 = ["main", "module"];
    let leg2 = legacy(alloc, SAMPLE_PKG, LegacyOptions{ .fields = custom_fields[0..] })?;
    defer leg2.deinit();
    expect(std.mem.eql(u8, leg2.path, "./dist/require.js")).toBe(true);

    // legacy() browser map with string remap and false disable
    const browser_pkg = "{\"name\":\"b\",\"main\":\"index.js\",\"browser\":{\"./foo.js\":\"./bar.js\",\"fs\":false}}";
    let leg3 = legacy(alloc, browser_pkg, LegacyOptions{
        .browser_mode = LegacyBrowserMode.Subpath,
        .browser_subpath = "./foo.js",
    })?;
    defer leg3.deinit();
    expect(leg3.kind == LegacyKind.Path).toBe(true);
    expect(std.mem.eql(u8, leg3.path, "./bar.js")).toBe(true);

    let leg4 = legacy(alloc, browser_pkg, LegacyOptions{
        .browser_mode = LegacyBrowserMode.Subpath,
        .browser_subpath = "fs",
    })?;
    defer leg4.deinit();
    expect(leg4.kind == LegacyKind.FalseDisabled).toBe(true);
});
