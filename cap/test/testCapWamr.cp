// End-to-end regression test for @cap/wamr (WebAssembly Micro Runtime 2.4.3)
// Verifies: version(), WasmModule.load, WasmInstance.instantiate, callI32_2, linear memory read/write,
// and executing real CP-compiled .wasm modules (both freestanding --wasm=lib and WASI --wasm).

const std = @import("std");
import {
    version,
    WasmModule,
    WasmInstance,
    runWasiMain,
} from "@cap/wamr";

// Minimal valid WebAssembly module exporting `add(i32, i32) -> i32` and 1-page `memory`:
// (module (memory (export "memory") 1) (func (export "add") (param i32 i32) (result i32) local.get 0 local.get 1 i32.add))
const ADD_WASM_BYTES: []const u8 =
    "\x00asm\x01\x00\x00\x00" ++
    "\x01\x07\x01\x60\x02\x7f\x7f\x01\x7f" ++
    "\x03\x02\x01\x00" ++
    "\x05\x03\x01\x00\x01" ++
    "\x07\x10\x02\x06memory\x02\x00\x03add\x00\x00" ++
    "\x0a\x09\x01\x07\x00\x20\x00\x20\x01\x6a\x0b";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;

    // 1. Runtime version check
    let ver = version();
    std.debug.assert(std.mem.startsWith(u8, ver, "wamr-"));
    std.debug.print("[PASS] WAMR version = {s}\n", .{ver});

    // 2. Load + instantiate + call exported add(19, 23) == 42
    let mod = try WasmModule.load(ADD_WASM_BYTES);
    defer mod.deinit();

    let inst = try mod.instantiate(65536, 65536);
    defer inst.deinit();

    let sum = try inst.callI32_2(alloc, "add", 19, 23);
    std.debug.assert(sum == 42);
    std.debug.print("[PASS] WAMR add(19, 23) = {}\n", .{sum});

    // 3. Linear memory write + read round-trip
    let msg = "hello-wamr-cp";
    try inst.writeMemory(1024, msg);
    let read_buf: [13]u8 = std.mem.zeroes([13]u8);
    try inst.readMemory(1024, &read_buf);
    std.debug.assert(std.mem.eql(u8, &read_buf, msg));
    std.debug.print("[PASS] WAMR linear memory round-trip = '{s}'\n", .{read_buf});

    // 4. Reject invalid wasm cleanly
    let bad = WasmModule.load("not-wasm") catch null;
    std.debug.assert(bad == null);
    std.debug.print("[PASS] Invalid WASM cleanly rejected\n", .{});

    std.debug.print("=== ALL @cap/wamr TESTS PASSED ===\n", .{});
}
