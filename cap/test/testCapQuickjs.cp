// End-to-end regression test for @cap/quickjs (QuickJS-NG 0.18.0 pure-C ES2023/ES2024 engine)

const std = @import("std");
import {
    version,
    JsEngine,
    evalOnce,
} from "@cap/quickjs";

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

    // ES Module eval
    let r5 = try eng.evalModule(alloc, "export const x = 7; globalThis.__esm_val = x * 6;", "mod.mjs");
    defer alloc.free(r5);
    let r5b = try eng.eval(alloc, "globalThis.__esm_val", "mod_check.js");
    defer alloc.free(r5b);
    std.debug.assert(std.mem.eql(u8, r5b, "42"));
    std.debug.print("[PASS] evalModule -> __esm_val = {s}\n", .{r5b});

    // 4. Sandbox timeout interrupts infinite loop cleanly
    eng.setTimeoutMs(50);
    let loop_res = eng.eval(alloc, "while (true) {}", "infinite.js") catch null;
    std.debug.assert(loop_res == null);
    eng.setTimeoutMs(0);
    eng.runGc();
    std.debug.print("[PASS] 50ms timeout cleanly interrupted infinite loop\n", .{});

    // 5. JS exception rejected cleanly
    let err_res = eng.eval(alloc, "throw new TypeError('boom')", "err.js") catch null;
    std.debug.assert(err_res == null);
    std.debug.print("[PASS] JS exception cleanly rejected\n", .{});

    std.debug.print("=== ALL @cap/quickjs TESTS PASSED ===\n", .{});
}
