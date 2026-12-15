// End-to-end regression test for @cap/quickjs (QuickJS-NG 0.18.0 pure-C ES2023/ES2024 engine)

const std = @import("std");
import { mkdir, writeFileSync, remove, rmdir } from "cap:fs";
import {
    version,
    JsEngine,
    evalOnce,
    allocModuleBuffer,
} from "@cap/quickjs";

fn tsTestLoader(
    userdata: usize,
    name: [*]const u8,
    name_len: usize,
    out_code: *([*]u8)?,
    out_len: *usize,
): i32 callconv(.c) {
    * = userdata;
    let path = unsafe { name[0..name_len] };
    if (std.mem.endsWith(u8, path, ".ts")) {
        // Simulate on-the-fly TS -> JS transpilation (e.g. @cap/swc)
        let transpiled = "export function doubleVal(n) { return n * 2; }\n";
        let buf = allocModuleBuffer(transpiled);
        if (b := buf) {
            unsafe {
                out_code.* = b;
                out_len.* = transpiled.len;
            }
            return 0;
        }
    }
    // Non-.ts: fallback to built-in filesystem loader
    return -1;
}

pub fn main(): void! {
    let alloc = std.heap.page_allocator;

    // 1. Version check
    let ver = version();
    std.debug.assert(ver.len > 0);
    std.debug.print("[PASS] QuickJS-NG version = {s}\n", .{ver});

    // 2. One-shot evalOnce
    let r1 = try evalOnce(alloc, "const xs = [1, 2, 3, 4]; xs.map(x => x * x).reduce((a, b) => a + b, 0);");
    defer alloc.free(r1);
    std.debug.assert(std.mem.eql(u8, r1, "30"));
    std.debug.print("[PASS] evalOnce = {s}\n", .{r1});

    // 3. Persistent JsEngine + setGlobalString + Promise microtask draining + evalJson
    let eng = try JsEngine.init(16 * 1024 * 1024, 512 * 1024);
    defer eng.deinit();

    try eng.setGlobalString(alloc, "CAP_PROJECT", "cappage");
    let r2 = try eng.eval(alloc, "`hello-${CAP_PROJECT}`", "greet.js");
    defer alloc.free(r2);
    std.debug.assert(std.mem.eql(u8, r2, "hello-cappage"));
    std.debug.print("[PASS] setGlobalString + template literal = {s}\n", .{r2});

    // Promise microtask drain test
    let r3 = try eng.eval(alloc, "globalThis.__resolved = 0; Promise.resolve(41).then(v => { globalThis.__resolved = v + 1; }); 'queued';", "promise.js");
    defer alloc.free(r3);
    let r3b = try eng.eval(alloc, "globalThis.__resolved", "promise_check.js");
    defer alloc.free(r3b);
    std.debug.assert(std.mem.eql(u8, r3b, "42"));
    std.debug.print("[PASS] Promise microtask drained -> __resolved = {s}\n", .{r3b});

    // JSON stringify bridge
    let r4 = try eng.evalJson(alloc, "({ ok: true, passed: 12, engine: 'quickjs-ng' })", "json.js");
    defer alloc.free(r4);
    std.debug.assert(std.mem.eql(u8, r4, "{\"ok\":true,\"passed\":12,\"engine\":\"quickjs-ng\"}"));
    std.debug.print("[PASS] evalJson = {s}\n", .{r4});

    // ES Module eval (self-contained)
    let r5 = try eng.evalModule(alloc, "export const x = 7; globalThis.__esm_val = x * 6;", "mod.mjs");
    defer alloc.free(r5);
    let r5b = try eng.eval(alloc, "globalThis.__esm_val", "mod_check.js");
    defer alloc.free(r5b);
    std.debug.assert(std.mem.eql(u8, r5b, "42"));
    std.debug.print("[PASS] evalModule -> __esm_val = {s}\n", .{r5b});

    // 4. Built-in filesystem ESM loader + virtual modules + custom TS transpiler callback
    mkdir("/tmp/cp_qjs_esm_test");
    mkdir("/tmp/cp_qjs_esm_test/src");
    mkdir("/tmp/cp_qjs_esm_test/test");
    mkdir("/tmp/cp_qjs_esm_test/node_modules");
    mkdir("/tmp/cp_qjs_esm_test/node_modules/mini-pkg");
    defer {
        remove("/tmp/cp_qjs_esm_test/src/signal.js");
        remove("/tmp/cp_qjs_esm_test/src/typed.ts");
        remove("/tmp/cp_qjs_esm_test/node_modules/mini-pkg/package.json");
        remove("/tmp/cp_qjs_esm_test/node_modules/mini-pkg/esm.js");
        rmdir("/tmp/cp_qjs_esm_test/node_modules/mini-pkg");
        rmdir("/tmp/cp_qjs_esm_test/node_modules");
        rmdir("/tmp/cp_qjs_esm_test/src");
        rmdir("/tmp/cp_qjs_esm_test/test");
        rmdir("/tmp/cp_qjs_esm_test");
    }

    writeFileSync("/tmp/cp_qjs_esm_test/src/signal.js", "export function signal(v) { return { value: v }; }\n");
    writeFileSync("/tmp/cp_qjs_esm_test/src/typed.ts", "export function doubleVal(n: number): number { return n * 2; }\n");
    writeFileSync("/tmp/cp_qjs_esm_test/node_modules/mini-pkg/package.json", "{\"name\":\"mini-pkg\",\"module\":\"esm.js\"}\n");
    writeFileSync("/tmp/cp_qjs_esm_test/node_modules/mini-pkg/esm.js", "export const PKG_MAGIC = 100;\n");

    // 4a. Virtual module (node:assert)
    try eng.addVirtualModule(
        alloc,
        "node:assert",
        "export function strictEqual(a, b) { if (a !== b) throw new Error('assert failed: ' + a + ' !== ' + b); }\n"
    );

    // 4b. Custom loader callback (transpiles .ts, falls back to filesystem for .js / node_modules)
    eng.setModuleLoader(&tsTestLoader, 0);

    // 4c. Evaluate ES module using relative .js, extensionless relative import, node_modules, virtual module, and .ts callback
    let esm_test_code =
        "import { signal } from '../src/signal';\n" ++
        "import { doubleVal } from '../src/typed.ts';\n" ++
        "import { PKG_MAGIC } from 'mini-pkg';\n" ++
        "import { strictEqual } from 'node:assert';\n" ++
        "const s = signal(21);\n" ++
        "const res = doubleVal(s.value) + PKG_MAGIC;\n" ++
        "strictEqual(res, 142);\n" ++
        "globalThis.__esm_loader_total = res;\n";

    let r6 = try eng.evalModule(alloc, esm_test_code, "/tmp/cp_qjs_esm_test/test/signal.test.js");
    defer alloc.free(r6);
    let r6b = try eng.eval(alloc, "globalThis.__esm_loader_total", "esm_loader_check.js");
    defer alloc.free(r6b);
    std.debug.assert(std.mem.eql(u8, r6b, "142"));
    std.debug.print("[PASS] ESM loader (fs relative + extensionless + node_modules + virtual + .ts callback) = {s}\n", .{r6b});

    // 4d. Rejected ES module promise (failing assertion in virtual node:assert) must return EvalFailed
    let fail_mod =
        "import { strictEqual } from 'node:assert';\n" ++
        "strictEqual(1, 2);\n";
    let fail_res = eng.evalModule(alloc, fail_mod, "/tmp/cp_qjs_esm_test/test/fail.test.js") catch null;
    std.debug.assert(fail_res == null);
    std.debug.print("[PASS] Rejected ES module Promise cleanly surfaced as EvalFailed\n", .{});

    // Clear custom loader
    eng.setModuleLoader(null, 0);

    // 5. Sandbox timeout interrupts infinite loop cleanly
    eng.setTimeoutMs(50);
    let loop_res = eng.eval(alloc, "while (true) {}", "infinite.js") catch null;
    std.debug.assert(loop_res == null);
    eng.setTimeoutMs(0);
    eng.runGc();
    std.debug.print("[PASS] 50ms timeout cleanly interrupted infinite loop\n", .{});

    // 6. JS exception rejected cleanly
    let err_res = eng.eval(alloc, "throw new TypeError('boom')", "err.js") catch null;
    std.debug.assert(err_res == null);
    std.debug.print("[PASS] JS exception cleanly rejected\n", .{});

    std.debug.print("=== ALL @cap/quickjs TESTS PASSED ===\n", .{});
}
