// cap/test/testCapFrontendRunner.cp — Permanent regression test for native `cap test` JS/TS/TSX runner
const std = @import("std");
import { expect, expect_eq } from "cap:test";

const TMP_ROOT = "/tmp/cp_frontend_reg_test";
const TMP_TEST_DIR = "/tmp/cp_frontend_reg_test/test";
const TMP_BAIL_DIR = "/tmp/cp_frontend_reg_test/bail_suite";
const TMP_JS_CACHE = "/tmp/cp_frontend_reg_test/.cap/js-cache";

fn cleanupTmpDir(alloc: std.mem.Allocator, io: std.Io) {
    const argv: [3][]const u8 = .{ "rm", "-rf", TMP_ROOT };
    if (res := std.process.run(alloc, io, .{ .argv = &argv }) catch null) {
        alloc.free(res.stdout);
        alloc.free(res.stderr);
    }
}

fn mkdirAll(io: std.Io, path: []const u8): !void {
    try std.Io.Dir.cwd().createDirPath(io, path);
}

fn writeTextFile(io: std.Io, path: []const u8, data: []const u8): !void {
    try std.Io.Dir.writeFile(.cwd(), io, .{ .sub_path = path, .data = data });
}

fn hasSubstring(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn exitCodeOf(term: std.process.Child.Term): i32 {
    switch (term) {
        .exited => |code| return @intCast(code),
        else => return -1,
    }
}

fn countFilesInDir(io: std.Io, dir_path: []const u8): usize {
    let dir = std.Io.Dir.openDir(.cwd(), io, dir_path, .{ .iterate = true }) catch return 0;
    defer dir.close(io);
    let it = dir.iterate();
    let count: usize = 0;
    while (true) {
        const next_opt = it.next(io) catch break;
        if (entry := next_opt) {
            if (entry.kind == .file) {
                count += 1;
            }
        } else {
            break;
        }
    }
    return count;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let io_impl = std.Io.Threaded.init(alloc, .{});
    defer io_impl.deinit();
    const io = io_impl.io();

    // Ensure clean start and guaranteed cleanup on exit
    cleanupTmpDir(alloc, io);
    defer cleanupTmpDir(alloc, io);

    try mkdirAll(io, TMP_ROOT);
    try mkdirAll(io, TMP_TEST_DIR);
    try mkdirAll(io, TMP_BAIL_DIR);

    // 1. ESM fixture + relative import (.test.js)
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/math_esm.js",
        "export function add(a, b) { return a + b; }\nexport const FACTOR = 3;\n",
    );
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/01_esm.test.js",
        "import test, { describe, it } from 'node:test';\n"
            ++ "import assert from 'node:assert';\n"
            ++ "import { add, FACTOR } from './math_esm.js';\n"
            ++ "describe('ESM suite', () => {\n"
            ++ "  it('supports relative ESM imports and assertions', () => {\n"
            ++ "    assert.strictEqual(add(4, 5) * FACTOR, 27);\n"
            ++ "  });\n"
            ++ "  test('supports async ESM tests', async () => {\n"
            ++ "    const val = await Promise.resolve(add(10, 32));\n"
            ++ "    assert.strictEqual(val, 42);\n"
            ++ "  });\n"
            ++ "});\n",
    );

    // 2. CJS fixtures: relative require('./helper.cjs') + require('./data.json') + circular require cache
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/helper.cjs",
        "exports.mul = function(a, b) { return a * b; };\nexports.tag = 'cjs-helper';\n",
    );
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/data.json",
        "{\"name\":\"cap-runner\",\"version\":1,\"items\":[10,20,30]}\n",
    );
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/circ_a.cjs",
        "exports.stage = 'init-a';\n"
            ++ "const b = require('./circ_b.cjs');\n"
            ++ "exports.fromB = b.fromA;\n"
            ++ "exports.bVal = b.bVal;\n"
            ++ "exports.stage = 'done-a';\n",
    );
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/circ_b.cjs",
        "const a = require('./circ_a.cjs');\n"
            ++ "exports.fromA = a.stage;\n"
            ++ "exports.bVal = 99;\n",
    );
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/02_cjs.test.cjs",
        "const test = require('node:test');\n"
            ++ "const assert = require('node:assert');\n"
            ++ "const helper = require('./helper.cjs');\n"
            ++ "const data = require('./data.json');\n"
            ++ "const circA = require('./circ_a.cjs');\n"
            ++ "const circA2 = require('./circ_a.cjs');\n"
            ++ "test('CJS relative require, JSON require, and circular require cache', () => {\n"
            ++ "  assert.strictEqual(helper.mul(6, 7), 42);\n"
            ++ "  assert.strictEqual(helper.tag, 'cjs-helper');\n"
            ++ "  assert.strictEqual(data.name, 'cap-runner');\n"
            ++ "  assert.deepStrictEqual(data.items, [10, 20, 30]);\n"
            ++ "  assert.strictEqual(circA.fromB, 'init-a');\n"
            ++ "  assert.strictEqual(circA.bVal, 99);\n"
            ++ "  assert.strictEqual(circA.stage, 'done-a');\n"
            ++ "  assert.strictEqual(circA, circA2);\n"
            ++ "});\n",
    );

    // 3. TypeScript (.test.ts) + TSX (.test.tsx) — SWC transpilation + .cap/js-cache/
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/03_ts.test.ts",
        "import test from 'node:test';\n"
            ++ "import assert from 'node:assert';\n"
            ++ "interface Box<T> { label: string; value: T; }\n"
            ++ "function mapBox<T, U>(box: Box<T>, fn: (v: T) => U): Box<U> {\n"
            ++ "  return { label: box.label, value: fn(box.value) };\n"
            ++ "}\n"
            ++ "test('TypeScript generics and interfaces transpile via SWC', () => {\n"
            ++ "  const b: Box<number> = { label: 'score', value: 21 };\n"
            ++ "  const doubled = mapBox(b, (n: number): number => n * 2);\n"
            ++ "  assert.strictEqual(doubled.label, 'score');\n"
            ++ "  assert.strictEqual(doubled.value, 42);\n"
            ++ "});\n",
    );
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/04_tsx.test.tsx",
        "import test from 'node:test';\n"
            ++ "import assert from 'node:assert';\n"
            ++ "interface VNode { tag: string; props: Record<string, any>; children: any[]; }\n"
            ++ "const React = {\n"
            ++ "  createElement(tag: string, props: Record<string, any> | null, ...children: any[]): VNode {\n"
            ++ "    return { tag, props: props || {}, children };\n"
            ++ "  },\n"
            ++ "};\n"
            ++ "test('TSX JSX elements transpile via SWC', () => {\n"
            ++ "  const el: VNode = <div id=\"app\" data-ok=\"yes\"><span>hello-tsx</span></div>;\n"
            ++ "  assert.strictEqual(el.tag, 'div');\n"
            ++ "  assert.strictEqual(el.props.id, 'app');\n"
            ++ "  assert.strictEqual(el.children.length, 1);\n"
            ++ "  assert.strictEqual(el.children[0].tag, 'span');\n"
            ++ "  assert.strictEqual(el.children[0].children[0], 'hello-tsx');\n"
            ++ "});\n",
    );

    // 4. WinterCG globals: URL, AbortController, Response.json(), Headers, TextEncoder/TextDecoder
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/05_wintercg.test.js",
        "import test from 'node:test';\n"
            ++ "import assert from 'node:assert';\n"
            ++ "test('WinterCG globals: URL, AbortController, Response.json, Headers, TextEncoder/Decoder', async () => {\n"
            ++ "  const u = new URL('https://cap.dev:8443/v1/run?lang=cp&fast=1#sec');\n"
            ++ "  assert.strictEqual(u.hostname, 'cap.dev');\n"
            ++ "  assert.strictEqual(u.port, '8443');\n"
            ++ "  assert.strictEqual(u.pathname, '/v1/run');\n"
            ++ "  assert.strictEqual(u.searchParams.get('lang'), 'cp');\n"
            ++ "  const ac = new AbortController();\n"
            ++ "  let abortedCalled = false;\n"
            ++ "  ac.signal.addEventListener('abort', () => { abortedCalled = true; });\n"
            ++ "  assert.strictEqual(ac.signal.aborted, false);\n"
            ++ "  ac.abort('cancel');\n"
            ++ "  assert.strictEqual(ac.signal.aborted, true);\n"
            ++ "  assert.strictEqual(abortedCalled, true);\n"
            ++ "  const h = new Headers({ 'X-Cap-Mode': 'native' });\n"
            ++ "  h.append('X-Cap-Mode', 'fast');\n"
            ++ "  assert.strictEqual(h.has('x-cap-mode'), true);\n"
            ++ "  assert.ok(h.get('x-cap-mode').includes('native'));\n"
            ++ "  const res = Response.json({ ok: true, count: 7 }, { status: 201 });\n"
            ++ "  assert.strictEqual(res.status, 201);\n"
            ++ "  assert.ok(res.headers.get('content-type').includes('application/json'));\n"
            ++ "  const payload = await res.json();\n"
            ++ "  assert.deepStrictEqual(payload, { ok: true, count: 7 });\n"
            ++ "  const raw = 'cap-wintercg-utf8-OK';\n"
            ++ "  const encoded = new TextEncoder().encode(raw);\n"
            ++ "  const decoded = new TextDecoder().decode(encoded);\n"
            ++ "  assert.strictEqual(decoded, raw);\n"
            ++ "});\n",
    );

    // 5. Real setInterval (>= 3 ticks) + clearInterval + setTimeout ordering
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/test/06_timers.test.js",
        "import test from 'node:test';\n"
            ++ "import assert from 'node:assert';\n"
            ++ "test('Real setInterval (>= 3 ticks) + clearInterval + setTimeout ordering', async () => {\n"
            ++ "  const order = [];\n"
            ++ "  await new Promise((resolve) => {\n"
            ++ "    setTimeout(() => { order.push('t1'); }, 2);\n"
            ++ "    setTimeout(() => { order.push('t2'); resolve(); }, 18);\n"
            ++ "  });\n"
            ++ "  assert.deepStrictEqual(order, ['t1', 't2']);\n"
            ++ "  let ticks = 0;\n"
            ++ "  await new Promise((resolve) => {\n"
            ++ "    const id = setInterval(() => {\n"
            ++ "      ticks += 1;\n"
            ++ "      if (ticks === 3) {\n"
            ++ "        clearInterval(id);\n"
            ++ "        setTimeout(() => { resolve(); }, 25);\n"
            ++ "      }\n"
            ++ "    }, 5);\n"
            ++ "  });\n"
            ++ "  assert.strictEqual(ticks, 3);\n"
            ++ "});\n",
    );

    // 6. Bail suite: 01_fail.test.js must fail and 02_never_run.test.js must NOT run under --bail / -x
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/bail_suite/01_fail.test.js",
        "import test from 'node:test';\n"
            ++ "import assert from 'node:assert';\n"
            ++ "test('intentional failure for --bail', () => {\n"
            ++ "  assert.strictEqual(1, 2);\n"
            ++ "});\n",
    );
    try writeTextFile(
        io,
        "/tmp/cp_frontend_reg_test/bail_suite/02_never_run.test.js",
        "import test from 'node:test';\n"
            ++ "import assert from 'node:assert';\n"
            ++ "test('should not execute after --bail', () => {\n"
            ++ "  assert.strictEqual(1, 1);\n"
            ++ "});\n",
    );

    // Run `cap test -m -o` inside TMP_ROOT
    {
        const argv: [4][]const u8 = .{ "/root/.cap/bin/cap", "test", "-m", "-o" };
        const res = std.process.run(alloc, io, .{
            .argv = &argv,
            .cwd = .{ .path = TMP_ROOT },
        })?;
        defer alloc.free(res.stdout);
        defer alloc.free(res.stderr);

        const code = exitCodeOf(res.term);
        if (code != 0) {
            std.debug.print("cap test -m -o failed (code={d}):\nSTDOUT:\n{s}\nSTDERR:\n{s}\n", .{ code, res.stdout, res.stderr });
        }
        expect_eq(code, 0);
        expect(hasSubstring(res.stderr, "6 passed, 0 failed, 6 total"));
        expect(hasSubstring(res.stderr, "01_esm.test.js"));
        expect(hasSubstring(res.stderr, "02_cjs.test.cjs"));
        expect(hasSubstring(res.stderr, "03_ts.test.ts"));
        expect(hasSubstring(res.stderr, "04_tsx.test.tsx"));
        expect(hasSubstring(res.stderr, "05_wintercg.test.js"));
        expect(hasSubstring(res.stderr, "06_timers.test.js"));

        // Verify SWC transpilation populated .cap/js-cache/ with at least 2 cached files (.ts + .tsx)
        const cached_files = countFilesInDir(io, TMP_JS_CACHE);
        expect(cached_files >= 2);
    }

    // Run `cap test bail_suite --bail` inside TMP_ROOT
    {
        const argv: [4][]const u8 = .{ "/root/.cap/bin/cap", "test", "bail_suite", "--bail" };
        const res = std.process.run(alloc, io, .{
            .argv = &argv,
            .cwd = .{ .path = TMP_ROOT },
        })?;
        defer alloc.free(res.stdout);
        defer alloc.free(res.stderr);

        expect(exitCodeOf(res.term) != 0);
        expect(hasSubstring(res.stderr, "01_fail.test.js"));
        expect(hasSubstring(res.stderr, "--bail triggered"));
        expect(hasSubstring(res.stderr, "0 passed, 1 failed, 2 total"));
        expect(!hasSubstring(res.stderr, "Running bail_suite/02_never_run.test.js"));
    }

    // Run `cap test bail_suite -x` shorthand inside TMP_ROOT
    {
        const argv: [4][]const u8 = .{ "/root/.cap/bin/cap", "test", "bail_suite", "-x" };
        const res = std.process.run(alloc, io, .{
            .argv = &argv,
            .cwd = .{ .path = TMP_ROOT },
        })?;
        defer alloc.free(res.stdout);
        defer alloc.free(res.stderr);

        expect(exitCodeOf(res.term) != 0);
        expect(hasSubstring(res.stderr, "--bail triggered"));
        expect(hasSubstring(res.stderr, "0 passed, 1 failed, 2 total"));
        expect(!hasSubstring(res.stderr, "Running bail_suite/02_never_run.test.js"));
    }

    // Run `cap test --json` inside TMP_ROOT and assert valid machine-readable JSON report
    {
        const argv: [3][]const u8 = .{ "/root/.cap/bin/cap", "test", "--json" };
        const res = std.process.run(alloc, io, .{
            .argv = &argv,
            .cwd = .{ .path = TMP_ROOT },
        })?;
        defer alloc.free(res.stdout);
        defer alloc.free(res.stderr);

        const code = exitCodeOf(res.term);
        if (code != 0) {
            std.debug.print("cap test --json failed (code={d}):\nSTDOUT:\n{s}\nSTDERR:\n{s}\n", .{ code, res.stdout, res.stderr });
        }
        expect_eq(code, 0);
        // Validate stdout is well-formed JSON
        const parsed = std.json.parseFromSlice(std.json.Value, alloc, res.stdout, .{})?;
        defer parsed.deinit();
        expect(hasSubstring(res.stdout, "\"passed\":6,\"failed\":0,\"total\":6"));
        expect(hasSubstring(res.stdout, "\"duration_ms\":"));
        expect(hasSubstring(res.stdout, "\"tests\":["));
        expect(hasSubstring(res.stdout, "\"status\":\"passed\""));
        expect(hasSubstring(res.stdout, "01_esm.test.js"));
        expect(hasSubstring(res.stdout, "06_timers.test.js"));
        expect(!hasSubstring(res.stderr, "CAP Test Runner"));
    }

    // Run `cap test bail_suite --bail --json` and assert non-zero exit + valid JSON error entry
    {
        const argv: [5][]const u8 = .{ "/root/.cap/bin/cap", "test", "bail_suite", "--bail", "--json" };
        const res = std.process.run(alloc, io, .{
            .argv = &argv,
            .cwd = .{ .path = TMP_ROOT },
        })?;
        defer alloc.free(res.stdout);
        defer alloc.free(res.stderr);

        expect(exitCodeOf(res.term) != 0);
        const parsed = std.json.parseFromSlice(std.json.Value, alloc, res.stdout, .{})?;
        defer parsed.deinit();
        expect(hasSubstring(res.stdout, "\"passed\":0,\"failed\":1,\"total\":2"));
        expect(hasSubstring(res.stdout, "\"status\":\"failed\""));
        expect(hasSubstring(res.stdout, "\"error\":\""));
        expect(hasSubstring(res.stdout, "01_fail.test.js"));
        expect(!hasSubstring(res.stdout, "02_never_run.test.js"));
        expect(!hasSubstring(res.stderr, "CAP Test Runner"));
    }

    // Run `cap test --jobs 4 --json` inside TMP_ROOT and assert parallel execution + deterministic ordering
    {
        const argv: [5][]const u8 = .{ "/root/.cap/bin/cap", "test", "--jobs", "4", "--json" };
        const res = std.process.run(alloc, io, .{
            .argv = &argv,
            .cwd = .{ .path = TMP_ROOT },
        })?;
        defer alloc.free(res.stdout);
        defer alloc.free(res.stderr);

        const code = exitCodeOf(res.term);
        if (code != 0) {
            std.debug.print("cap test --jobs 4 --json failed (code={d}):\nSTDOUT:\n{s}\nSTDERR:\n{s}\n", .{ code, res.stdout, res.stderr });
        }
        expect_eq(code, 0);
        const parsed = std.json.parseFromSlice(std.json.Value, alloc, res.stdout, .{})?;
        defer parsed.deinit();
        expect(hasSubstring(res.stdout, "\"passed\":6,\"failed\":0,\"total\":6"));
        expect(hasSubstring(res.stdout, "\"duration_ms\":"));
        expect(hasSubstring(res.stdout, "\"tests\":["));
        expect(!hasSubstring(res.stderr, "CAP Test Runner"));

        // Verify deterministic ordering of all 6 test files in JSON output
        const idx1 = std.mem.indexOf(u8, res.stdout, "01_esm.test.js") orelse 999999;
        const idx2 = std.mem.indexOf(u8, res.stdout, "02_cjs.test.cjs") orelse 999999;
        const idx3 = std.mem.indexOf(u8, res.stdout, "03_ts.test.ts") orelse 999999;
        const idx4 = std.mem.indexOf(u8, res.stdout, "04_tsx.test.tsx") orelse 999999;
        const idx5 = std.mem.indexOf(u8, res.stdout, "05_wintercg.test.js") orelse 999999;
        const idx6 = std.mem.indexOf(u8, res.stdout, "06_timers.test.js") orelse 999999;
        expect(idx1 < idx2);
        expect(idx2 < idx3);
        expect(idx3 < idx4);
        expect(idx4 < idx5);
        expect(idx5 < idx6);
        expect(idx6 < 999999);
    }

    // Verify `cap test --help` documents frontend extensions, --bail, and --json
    {
        const argv: [3][]const u8 = .{ "/root/.cap/bin/cap", "test", "--help" };
        const res = std.process.run(alloc, io, .{
            .argv = &argv,
            .cwd = .{ .path = TMP_ROOT },
        })?;
        defer alloc.free(res.stdout);
        defer alloc.free(res.stderr);

        expect_eq(exitCodeOf(res.term), 0);
        expect(hasSubstring(res.stderr, "--bail"));
        expect(hasSubstring(res.stderr, "--json"));
        expect(hasSubstring(res.stderr, ".tsx"));
    }

    std.debug.print("PASS: testCapFrontendRunner (ESM + CJS + TS/TSX + .cap/js-cache + WinterCG + Timers + --bail/-x + --json + --jobs 4 + --help)\n", .{});
}
