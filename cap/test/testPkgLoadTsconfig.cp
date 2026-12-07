// Tests for load-tsconfig (npm/load-tsconfig@0.2.5)
const std = @import("std");
import { test, expect } from "cap:test";
import { mkdir, writeFileSync } from "cap:fs";
import { loadTsConfig, jsoncParse, findUp } from "load-tsconfig";

test("load-tsconfig: jsoncParse strips comments and trailing commas", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const raw =
        \\{
        \\  // single-line comment
        \\  "compilerOptions": {
        \\    /* block comment */
        \\    "strict": true,
        \\    "target": "ES2022",
        \\  },
        \\}
    ;
    const doc = jsoncParse(alloc, raw);
    expect(doc.isObject()).toBe(true);
    const co = doc.get("compilerOptions").?;
    expect(co.get("strict").?.asBool().?).toBe(true);
    expect(std.mem.eql(u8, co.get("target").?.asString().?, "ES2022")).toBe(true);
});

test("load-tsconfig: resolves extends chain, merges compilerOptions, resolves baseUrl", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const base_dir = "/tmp/cp_test_load_tsconfig_pkg";
    const sub_dir = "/tmp/cp_test_load_tsconfig_pkg/packages/app";
    mkdir(base_dir);
    mkdir("/tmp/cp_test_load_tsconfig_pkg/packages");
    mkdir(sub_dir);

    writeFileSync(
        "/tmp/cp_test_load_tsconfig_pkg/tsconfig.base.json",
        "{\n  // base config\n  \"compilerOptions\": { \"strict\": true, \"target\": \"ES2020\", \"baseUrl\": \"./src\" },\n  \"exclude\": [\"dist\"]\n}\n"
    );
    writeFileSync(
        "/tmp/cp_test_load_tsconfig_pkg/packages/app/tsconfig.json",
        "{\n  \"extends\": \"../../tsconfig.base.json\",\n  \"compilerOptions\": { \"target\": \"ES2022\", \"jsx\": \"react-jsx\" },\n  \"include\": [\"src\"]\n}\n"
    );

    const res = loadTsConfig(alloc, sub_dir, null).?;
    expect(std.mem.endsWith(u8, res.path, "/packages/app/tsconfig.json")).toBe(true);
    expect(res.files.len).toBe(2);
    expect(std.mem.endsWith(u8, res.files[0], "tsconfig.base.json")).toBe(true);
    expect(std.mem.endsWith(u8, res.files[1], "/packages/app/tsconfig.json")).toBe(true);

    // extends key is removed from final merged config
    expect(res.data.get("extends") == null).toBe(true);

    const co = res.data.get("compilerOptions").?;
    expect(co.get("strict").?.asBool().?).toBe(true);
    expect(std.mem.eql(u8, co.get("target").?.asString().?, "ES2022")).toBe(true);
    expect(std.mem.eql(u8, co.get("jsx").?.asString().?, "react-jsx")).toBe(true);
    expect(std.mem.eql(u8, co.get("baseUrl").?.asString().?, "/tmp/cp_test_load_tsconfig_pkg/src")).toBe(true);
});

test("load-tsconfig: findUp locates config in parent directory", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const nested = "/tmp/cp_test_load_tsconfig_pkg/packages/app/src";
    mkdir(nested);
    const found = findUp(alloc, "tsconfig.json", nested, "/tmp/cp_test_load_tsconfig_pkg").?;
    expect(std.mem.endsWith(u8, found, "/packages/app/tsconfig.json")).toBe(true);
});
