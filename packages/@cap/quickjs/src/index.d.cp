// Type definitions for CP

import { cp_qjs_version, cp_qjs_free_str, cp_qjs_new, cp_qjs_free, cp_qjs_set_timeout_ms, cp_qjs_run_gc, cp_qjs_set_global_str, cp_qjs_eval } from "./_quickjs.cp";
export error QuickJsError { InitFailed, EvalFailed, InvalidHandle, SetGlobalFailed, OutOfMemory }

export fn toCString(alloc: std.mem.Allocator, s: &[]u8): ![:0]u8;
export fn version(): &[]u8;
export class JsEngine {
    handle: usize,
    fn init(memory_limit_bytes: usize, max_stack_bytes: usize): !JsEngine;
    fn setTimeoutMs(timeout_ms: u64);
    fn runGc();
    fn setGlobalString(alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn evalInternal(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, is_module: i32, as_json: i32): ![]u8;
    fn eval(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8): ![]u8;
    fn evalModule(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8): ![]u8;
    fn evalJson(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8): ![]u8;
    fn deinit(_: auto);
}

export fn evalOnce(alloc: std.mem.Allocator, code: &[]u8): ![]u8;
