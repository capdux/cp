// End-to-end native cdylib test for @cap/wasmtime (crates.io/wasmtime@51.0.1)
const std = @import("std");
import { WasmEngine, version } from "@cap/wasmtime";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    try std.testing.expect(std.mem.startsWith(u8, version(), "wasmtime 51"));

    let engine = try WasmEngine.init();
    defer engine.deinit();

    const wat = "(module (func (export \"answer\") (result i32) i32.const 42) (func (export \"add\") (param i32 i32) (result i32) local.get 0 local.get 1 i32.add) (func (export \"square\") (param i64) (result i64) local.get 0 local.get 0 i64.mul))";

    let mod = try engine.compile(wat);
    defer mod.deinit();

    const exps = try mod.exports(allocator);
    defer allocator.free(exps);
    try std.testing.expect(std.mem.indexOf(u8, exps, "add") != null);
    try std.testing.expect(std.mem.indexOf(u8, exps, "square") != null);

    const ans = try engine.callI32(mod, "answer");
    try std.testing.expectEqual(42 as i32, ans);

    const sum = try engine.callI32_2(mod, "add", 19, 23);
    try std.testing.expectEqual(42 as i32, sum);

    const sq = try engine.callI64_1(mod, "square", 12);
    try std.testing.expectEqual(144 as i64, sq);

    std.debug.print("testCapWasmtime: PASS\n", .{});
}
