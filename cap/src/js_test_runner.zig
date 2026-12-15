const std = @import("std");
const main_mod = @import("main.zig");
const native = @import("project/native.zig");

pub const JsTestError = error{
    QuickJsNotFound,
    QuickJsInitFailed,
    SwcNotFound,
    SwcTransformFailed,
    TestExecutionFailed,
    ReadFailed,
    OutOfMemory,
};

pub fn isFrontendExtension(path: []const u8) bool {
    const exts = [_][]const u8{ ".js", ".mjs", ".cjs", ".ts", ".mts", ".cts", ".jsx", ".tsx" };
    for (exts) |ext| {
        if (std.mem.endsWith(u8, path, ext)) return true;
    }
    return false;
}

pub fn isFrontendTestFileName(name: []const u8) bool {
    if (!isFrontendExtension(name)) return false;
    if (std.mem.endsWith(u8, name, ".d.ts")) return false;
    const dot_idx = std.mem.lastIndexOfScalar(u8, name, '.') orelse return false;
    const stem = name[0..dot_idx];
    return std.mem.endsWith(u8, stem, ".test") or
        std.mem.endsWith(u8, stem, ".spec") or
        std.mem.endsWith(u8, stem, "_test") or
        std.mem.startsWith(u8, stem, "test_");
}

fn needsSwcTranspile(path: []const u8) bool {
    return std.mem.endsWith(u8, path, ".ts") or
        std.mem.endsWith(u8, path, ".mts") or
        std.mem.endsWith(u8, path, ".cts") or
        std.mem.endsWith(u8, path, ".tsx") or
        std.mem.endsWith(u8, path, ".jsx");
}

fn isCommonJsFile(path: []const u8) bool {
    return std.mem.endsWith(u8, path, ".cjs") or std.mem.endsWith(u8, path, ".cts");
}

fn swcOptsForPath(path: []const u8) []const u8 {
    if (std.mem.endsWith(u8, path, ".tsx")) {
        return "{\"jsc\":{\"parser\":{\"syntax\":\"typescript\",\"tsx\":true},\"target\":\"es2022\"},\"sourceMaps\":false}";
    }
    if (std.mem.endsWith(u8, path, ".jsx")) {
        return "{\"jsc\":{\"parser\":{\"syntax\":\"ecmascript\",\"jsx\":true},\"target\":\"es2022\"},\"sourceMaps\":false}";
    }
    return "{\"jsc\":{\"parser\":{\"syntax\":\"typescript\",\"tsx\":false},\"target\":\"es2022\"},\"sourceMaps\":false}";
}

// ---------------------------------------------------------------------------
// Dynamic bindings to libcp_quickjs.so and libcp_swc.so (zero link-time bloat)
// ---------------------------------------------------------------------------

const ModuleLoaderFn = *const fn (
    userdata: usize,
    name: [*]const u8,
    name_len: usize,
    out_code: *?[*]u8,
    out_len: *usize,
) callconv(.c) i32;

const QjsApi = struct {
    lib: std.DynLib,
    cp_qjs_alloc: *const fn (usize) callconv(.c) ?[*]u8,
    cp_qjs_free_str: *const fn (usize) callconv(.c) void,
    cp_qjs_new: *const fn (usize, usize) callconv(.c) usize,
    cp_qjs_free: *const fn (usize) callconv(.c) void,
    cp_qjs_set_timeout_ms: *const fn (usize, u64) callconv(.c) void,
    cp_qjs_add_virtual_module: *const fn (usize, [*:0]const u8, [*]const u8, usize) callconv(.c) i32,
    cp_qjs_set_module_loader: *const fn (usize, ?ModuleLoaderFn, usize) callconv(.c) void,
    cp_qjs_eval: *const fn (
        usize,
        [*]const u8,
        usize,
        [*:0]const u8,
        i32,
        i32,
        *?[*]u8,
        *usize,
        *?[*]u8,
        *usize,
    ) callconv(.c) i32,
};

const SwcApi = struct {
    lib: std.DynLib,
    cp_swc_transform: *const fn (
        [*]const u8,
        usize,
        [*]const u8,
        usize,
        [*]const u8,
        usize,
        *?[*]u8,
        *usize,
        *?[*]u8,
        *usize,
        *?[*]u8,
        *usize,
    ) callconv(.c) i32,
    cp_swc_free: *const fn (?[*]u8, usize) callconv(.c) void,
};

var g_qjs: ?QjsApi = null;
var g_swc: ?SwcApi = null;

fn openSharedLib(allocator: std.mem.Allocator, pkg_name: []const u8, so_name: []const u8) ?std.DynLib {
    const target_key = native.hostTargetKey();
    const candidates = [_][]const u8{
        "cap_modules/@cap",
        "/data/dev/cp/packages/@cap",
        "/root/.cap/global/cap_modules/@cap",
    };
    for (candidates) |root| {
        const p = std.fmt.allocPrint(allocator, "{s}/{s}/prebuilt/{s}/{s}", .{ root, pkg_name, target_key, so_name }) catch continue;
        defer allocator.free(p);
        if (std.DynLib.open(p)) |dl| {
            return dl;
        } else |_| {}
    }
    return std.DynLib.open(so_name) catch null;
}

fn ensureQjs(allocator: std.mem.Allocator) JsTestError!*QjsApi {
    if (g_qjs != null) return &g_qjs.?;
    var lib = openSharedLib(allocator, "quickjs", "libcp_quickjs.so") orelse {
        std.debug.print("\n[cap test] error: libcp_quickjs.so not found (install @cap/quickjs or ensure /data/dev/cp/packages/@cap/quickjs exists)\n", .{});
        return JsTestError.QuickJsNotFound;
    };
    const api = QjsApi{
        .lib = lib,
        .cp_qjs_alloc = lib.lookup(*const fn (usize) callconv(.c) ?[*]u8, "cp_qjs_alloc") orelse return JsTestError.QuickJsNotFound,
        .cp_qjs_free_str = lib.lookup(*const fn (usize) callconv(.c) void, "cp_qjs_free_str") orelse return JsTestError.QuickJsNotFound,
        .cp_qjs_new = lib.lookup(*const fn (usize, usize) callconv(.c) usize, "cp_qjs_new") orelse return JsTestError.QuickJsNotFound,
        .cp_qjs_free = lib.lookup(*const fn (usize) callconv(.c) void, "cp_qjs_free") orelse return JsTestError.QuickJsNotFound,
        .cp_qjs_set_timeout_ms = lib.lookup(*const fn (usize, u64) callconv(.c) void, "cp_qjs_set_timeout_ms") orelse return JsTestError.QuickJsNotFound,
        .cp_qjs_add_virtual_module = lib.lookup(*const fn (usize, [*:0]const u8, [*]const u8, usize) callconv(.c) i32, "cp_qjs_add_virtual_module") orelse return JsTestError.QuickJsNotFound,
        .cp_qjs_set_module_loader = lib.lookup(*const fn (usize, ?ModuleLoaderFn, usize) callconv(.c) void, "cp_qjs_set_module_loader") orelse return JsTestError.QuickJsNotFound,
        .cp_qjs_eval = lib.lookup(*const fn (usize, [*]const u8, usize, [*:0]const u8, i32, i32, *?[*]u8, *usize, *?[*]u8, *usize) callconv(.c) i32, "cp_qjs_eval") orelse return JsTestError.QuickJsNotFound,
    };
    g_qjs = api;
    return &g_qjs.?;
}

fn ensureSwc(allocator: std.mem.Allocator) JsTestError!*SwcApi {
    if (g_swc != null) return &g_swc.?;
    var lib = openSharedLib(allocator, "swc", "libcp_swc.so") orelse {
        std.debug.print("\n[cap test] error: libcp_swc.so not found (needed to transpile .ts/.tsx/.jsx)\n", .{});
        return JsTestError.SwcNotFound;
    };
    const api = SwcApi{
        .lib = lib,
        .cp_swc_transform = lib.lookup(*const fn ([*]const u8, usize, [*]const u8, usize, [*]const u8, usize, *?[*]u8, *usize, *?[*]u8, *usize, *?[*]u8, *usize) callconv(.c) i32, "cp_swc_transform") orelse return JsTestError.SwcNotFound,
        .cp_swc_free = lib.lookup(*const fn (?[*]u8, usize) callconv(.c) void, "cp_swc_free") orelse return JsTestError.SwcNotFound,
    };
    g_swc = api;
    return &g_swc.?;
}

// ---------------------------------------------------------------------------
// SWC Transpile + .cap/js-cache/ content-hash incremental cache
// ---------------------------------------------------------------------------

fn transpileWithSwcCached(allocator: std.mem.Allocator, filename: []const u8, source: []const u8) JsTestError![]u8 {
    // 1. Check .cap/js-cache/<hash>.js
    var hasher = std.hash.Wyhash.init(0x517cc1b727220a95);
    hasher.update(filename);
    hasher.update("\x00");
    hasher.update(source);
    const hash = hasher.final();

    const cache_path = std.fmt.allocPrint(allocator, ".cap/js-cache/{x:0>16}.js", .{hash}) catch return JsTestError.OutOfMemory;
    defer allocator.free(cache_path);

    if (main_mod.fs_shim.cwd().readFileAlloc(allocator, cache_path, 16 * 1024 * 1024)) |cached| {
        return cached;
    } else |_| {}

    // 2. Transpile via libcp_swc.so
    const swc = try ensureSwc(allocator);
    const opts = swcOptsForPath(filename);

    var out_code: ?[*]u8 = null;
    var out_code_len: usize = 0;
    var out_map: ?[*]u8 = null;
    var out_map_len: usize = 0;
    var out_err: ?[*]u8 = null;
    var out_err_len: usize = 0;

    const rc = swc.cp_swc_transform(
        source.ptr,
        source.len,
        filename.ptr,
        filename.len,
        opts.ptr,
        opts.len,
        &out_code,
        &out_code_len,
        &out_map,
        &out_map_len,
        &out_err,
        &out_err_len,
    );
    defer {
        if (out_code) |p| swc.cp_swc_free(p, out_code_len);
        if (out_map) |p| swc.cp_swc_free(p, out_map_len);
        if (out_err) |p| swc.cp_swc_free(p, out_err_len);
    }

    if (rc != 0) {
        if (out_err) |ep| {
            std.debug.print("\n[cap test][swc] {s}: {s}\n", .{ filename, ep[0..out_err_len] });
        }
        return JsTestError.SwcTransformFailed;
    }

    const code_slice = if (out_code) |p| p[0..out_code_len] else "";
    const duped = allocator.dupe(u8, code_slice) catch return JsTestError.OutOfMemory;

    // 3. Best-effort write to .cap/js-cache/
    main_mod.fs_shim.cwd().createDirPath(main_mod.global_io, ".cap/js-cache") catch {};
    if (main_mod.fs_shim.cwd().createFile(cache_path, .{})) |f| {
        defer f.close(main_mod.global_io);
        f.writeStreamingAll(main_mod.global_io, duped) catch {};
    } else |_| {}

    return duped;
}

// Custom QuickJS ESM module loader callback: intercepts .ts/.tsx/.jsx/.mts/.cts imports
// and transpiles them via SWC + cache; returns -1 for plain .js/.mjs to fallback to filesystem.
fn swcModuleLoaderCb(
    userdata: usize,
    name_ptr: [*]const u8,
    name_len: usize,
    out_code: *?[*]u8,
    out_len: *usize,
) callconv(.c) i32 {
    _ = userdata;
    const path = name_ptr[0..name_len];
    if (!needsSwcTranspile(path)) return -1;

    const alloc = std.heap.page_allocator;
    const src = main_mod.fs_shim.cwd().readFileAlloc(alloc, path, 16 * 1024 * 1024) catch return -1;
    defer alloc.free(src);

    const js = transpileWithSwcCached(alloc, path, src) catch return -1;
    defer alloc.free(js);

    const qjs = g_qjs orelse return -1;
    const buf = qjs.cp_qjs_alloc(js.len) orelse return -1;
    if (js.len > 0) @memcpy(buf[0..js.len], js);
    out_code.* = buf;
    out_len.* = js.len;
    return 0;
}

// ---------------------------------------------------------------------------
// Built-in Virtual Shims: node:assert, node:assert/strict, node:test, CJS require
// ---------------------------------------------------------------------------

const ASSERT_SHIM_JS =
    \\function deepEq(a, b) {
    \\  if (Object.is(a, b)) return true;
    \\  if (typeof a !== 'object' || typeof b !== 'object' || a === null || b === null) return false;
    \\  if (Array.isArray(a) !== Array.isArray(b)) return false;
    \\  if (Array.isArray(a)) {
    \\    if (a.length !== b.length) return false;
    \\    for (let i = 0; i < a.length; i++) if (!deepEq(a[i], b[i])) return false;
    \\    return true;
    \\  }
    \\  const ka = Object.keys(a), kb = Object.keys(b);
    \\  if (ka.length !== kb.length) return false;
    \\  for (const k of ka) {
    \\    if (!Object.prototype.hasOwnProperty.call(b, k) || !deepEq(a[k], b[k])) return false;
    \\  }
    \\  return true;
    \\}
    \\function fmt(v) {
    \\  try { return typeof v === 'string' ? JSON.stringify(v) : String(v); } catch { return String(v); }
    \\}
    \\export function ok(val, msg) {
    \\  if (!val) throw new Error(msg || ('AssertionError: expected truthy, got ' + fmt(val)));
    \\}
    \\export function strictEqual(actual, expected, msg) {
    \\  if (!Object.is(actual, expected)) throw new Error(msg || ('AssertionError: ' + fmt(actual) + ' !== ' + fmt(expected)));
    \\}
    \\export function notStrictEqual(actual, expected, msg) {
    \\  if (Object.is(actual, expected)) throw new Error(msg || ('AssertionError: expected ' + fmt(actual) + ' !== ' + fmt(expected)));
    \\}
    \\export function equal(actual, expected, msg) {
    \\  if (actual != expected) throw new Error(msg || ('AssertionError: ' + fmt(actual) + ' != ' + fmt(expected)));
    \\}
    \\export function notEqual(actual, expected, msg) {
    \\  if (actual == expected) throw new Error(msg || ('AssertionError: expected ' + fmt(actual) + ' != ' + fmt(expected)));
    \\}
    \\export function deepStrictEqual(actual, expected, msg) {
    \\  if (!deepEq(actual, expected)) throw new Error(msg || ('AssertionError: deepStrictEqual failed\n  actual:   ' + JSON.stringify(actual) + '\n  expected: ' + JSON.stringify(expected)));
    \\}
    \\export function notDeepStrictEqual(actual, expected, msg) {
    \\  if (deepEq(actual, expected)) throw new Error(msg || 'AssertionError: notDeepStrictEqual failed');
    \\}
    \\export const deepEqual = deepStrictEqual;
    \\export function throws(fn, expected, msg) {
    \\  let threw = false;
    \\  try { fn(); } catch (e) {
    \\    threw = true;
    \\    if (expected instanceof RegExp && !expected.test(String(e && e.message || e))) {
    \\      throw new Error(msg || ('AssertionError: thrown error did not match ' + expected + ': ' + e));
    \\    }
    \\  }
    \\  if (!threw) throw new Error(msg || 'AssertionError: Missing expected exception');
    \\}
    \\export function doesNotThrow(fn, msg) {
    \\  try { fn(); } catch (e) { throw new Error(msg || ('AssertionError: Got unwanted exception: ' + e)); }
    \\}
    \\export async function rejects(fnOrPromise, expected, msg) {
    \\  let threw = false;
    \\  try { await (typeof fnOrPromise === 'function' ? fnOrPromise() : fnOrPromise); } catch (e) {
    \\    threw = true;
    \\    if (expected instanceof RegExp && !expected.test(String(e && e.message || e))) {
    \\      throw new Error(msg || ('AssertionError: rejection did not match ' + expected + ': ' + e));
    \\    }
    \\  }
    \\  if (!threw) throw new Error(msg || 'AssertionError: Missing expected rejection');
    \\}
    \\export async function doesNotReject(fnOrPromise, msg) {
    \\  try { await (typeof fnOrPromise === 'function' ? fnOrPromise() : fnOrPromise); } catch (e) {
    \\    throw new Error(msg || ('AssertionError: Got unwanted rejection: ' + e));
    \\  }
    \\}
    \\export function match(str, regex, msg) {
    \\  if (!regex.test(String(str))) throw new Error(msg || ('AssertionError: ' + fmt(str) + ' did not match ' + regex));
    \\}
    \\export function fail(msg) { throw new Error(msg || 'AssertionError: Failed'); }
    \\const assertFn = Object.assign(ok, {
    \\  ok, strictEqual, notStrictEqual, equal, notEqual, deepStrictEqual, notDeepStrictEqual,
    \\  deepEqual, throws, doesNotThrow, rejects, doesNotReject, match, fail,
    \\});
    \\globalThis.__cap_assert = assertFn;
    \\export default assertFn;
;

const NODE_TEST_SHIM_JS =
    \\const queue = globalThis.__cap_test_queue || (globalThis.__cap_test_queue = []);
    \\let currentPrefix = '';
    \\function makeCtx(prefix) {
    \\  return {
    \\    name: prefix,
    \\    async test(subName, fn) {
    \\      if (typeof fn !== 'function') return;
    \\      await fn(makeCtx(prefix + ' > ' + subName));
    \\    },
    \\  };
    \\}
    \\export function test(name, optsOrFn, maybeFn) {
    \\  const fn = typeof optsOrFn === 'function' ? optsOrFn : maybeFn;
    \\  const opts = typeof optsOrFn === 'object' && optsOrFn ? optsOrFn : {};
    \\  if (opts.skip || typeof fn !== 'function') return;
    \\  const fullName = currentPrefix ? (currentPrefix + ' > ' + name) : name;
    \\  queue.push({ name: fullName, fn });
    \\}
    \\test.skip = function() {};
    \\test.only = test;
    \\export const it = test;
    \\export function describe(name, fn) {
    \\  const prev = currentPrefix;
    \\  currentPrefix = prev ? (prev + ' > ' + name) : name;
    \\  try { if (typeof fn === 'function') fn(); } finally { currentPrefix = prev; }
    \\}
    \\describe.skip = function() {};
    \\export function before(fn) { if (typeof fn === 'function') queue.push({ name: '__before', fn }); }
    \\export function after(fn) { if (typeof fn === 'function') queue.push({ name: '__after', fn }); }
    \\export function beforeEach(fn) { (globalThis.__cap_before_each ||= []).push(fn); }
    \\export function afterEach(fn) { (globalThis.__cap_after_each ||= []).push(fn); }
    \\globalThis.__cap_run_tests = async function() {
    \\  const be = globalThis.__cap_before_each || [];
    \\  const ae = globalThis.__cap_after_each || [];
    \\  for (const item of queue) {
    \\    if (item.name !== '__before' && item.name !== '__after') {
    \\      for (const h of be) await h();
    \\    }
    \\    try {
    \\      await item.fn(makeCtx(item.name));
    \\    } catch (err) {
    \\      const msg = (err && err.stack) ? (err.message + '\n' + err.stack) : String(err);
    \\      throw new Error('[' + item.name + '] ' + msg);
    \\    }
    \\    if (item.name !== '__before' && item.name !== '__after') {
    \\      for (const h of ae) await h();
    \\    }
    \\  }
    \\  return queue.length;
    \\};
    \\export default test;
;

const DRAIN_TESTS_MODULE_JS =
    \\if (typeof globalThis.__cap_run_tests === 'function') {
    \\  await globalThis.__cap_run_tests();
    \\}
;

fn parseTimeoutMs(timeout_opt: ?[]const u8) u64 {
    const raw = timeout_opt orelse return 30_000;
    if (raw.len == 0) return 30_000;
    if (std.mem.endsWith(u8, raw, "ms")) {
        return std.fmt.parseInt(u64, raw[0 .. raw.len - 2], 10) catch 30_000;
    }
    if (std.mem.endsWith(u8, raw, "s")) {
        const secs = std.fmt.parseInt(u64, raw[0 .. raw.len - 1], 10) catch 30;
        return secs * 1000;
    }
    return std.fmt.parseInt(u64, raw, 10) catch 30_000;
}

fn evalQjs(
    allocator: std.mem.Allocator,
    qjs: *QjsApi,
    handle: usize,
    code: []const u8,
    filename: []const u8,
    is_module: i32,
) JsTestError!void {
    const cfname = allocator.allocSentinel(u8, filename.len, 0) catch return JsTestError.OutOfMemory;
    defer allocator.free(cfname);
    @memcpy(cfname[0..filename.len], filename);

    var val_ptr: ?[*]u8 = null;
    var val_len: usize = 0;
    var err_ptr: ?[*]u8 = null;
    var err_len: usize = 0;

    const rc = qjs.cp_qjs_eval(
        handle,
        code.ptr,
        code.len,
        cfname.ptr,
        is_module,
        0,
        &val_ptr,
        &val_len,
        &err_ptr,
        &err_len,
    );
    defer {
        if (val_ptr) |vp| qjs.cp_qjs_free_str(@intFromPtr(vp));
        if (err_ptr) |ep| qjs.cp_qjs_free_str(@intFromPtr(ep));
    }

    if (rc != 0) {
        if (err_ptr) |ep| {
            std.debug.print("\n[cap test][js] {s}\n", .{ep[0..err_len]});
        }
        return JsTestError.TestExecutionFailed;
    }
}

pub fn runFrontendTestSingleFile(
    allocator: std.mem.Allocator,
    filename: []const u8,
    timeout_opt: ?[]const u8,
) JsTestError!void {
    const qjs = try ensureQjs(allocator);

    const raw_src = main_mod.fs_shim.cwd().readFileAlloc(allocator, filename, 16 * 1024 * 1024) catch {
        std.debug.print("\n[cap test] error: failed to read {s}\n", .{filename});
        return JsTestError.ReadFailed;
    };
    defer allocator.free(raw_src);

    // Transpile entry if .ts/.mts/.cts/.tsx/.jsx
    var transpiled_opt: ?[]u8 = null;
    defer if (transpiled_opt) |t| allocator.free(t);
    const exec_src: []const u8 = if (needsSwcTranspile(filename)) blk: {
        const js = try transpileWithSwcCached(allocator, filename, raw_src);
        transpiled_opt = js;
        break :blk js;
    } else raw_src;

    // Spin up isolated 128 MB QuickJS-NG engine for this test file
    const handle = qjs.cp_qjs_new(128 * 1024 * 1024, 2 * 1024 * 1024);
    if (handle == 0) return JsTestError.QuickJsInitFailed;
    defer qjs.cp_qjs_free(handle);

    qjs.cp_qjs_set_timeout_ms(handle, parseTimeoutMs(timeout_opt));

    // Register virtual shims
    _ = qjs.cp_qjs_add_virtual_module(handle, "node:assert", ASSERT_SHIM_JS.ptr, ASSERT_SHIM_JS.len);
    _ = qjs.cp_qjs_add_virtual_module(handle, "node:assert/strict", ASSERT_SHIM_JS.ptr, ASSERT_SHIM_JS.len);
    _ = qjs.cp_qjs_add_virtual_module(handle, "assert", ASSERT_SHIM_JS.ptr, ASSERT_SHIM_JS.len);
    _ = qjs.cp_qjs_add_virtual_module(handle, "node:test", NODE_TEST_SHIM_JS.ptr, NODE_TEST_SHIM_JS.len);

    // Register SWC custom loader callback for transitive .ts/.tsx/.jsx imports
    qjs.cp_qjs_set_module_loader(handle, &swcModuleLoaderCb, 0);

    if (isCommonJsFile(filename)) {
        // Preload assert & node:test into globalThis so CJS require('node:assert') / require('node:test') work
        const preload_js =
            \\import assert from 'node:assert';
            \\import test, { describe, it, before, after, beforeEach, afterEach } from 'node:test';
            \\globalThis.__cap_cjs_modules = {
            \\  'node:assert': assert,
            \\  'node:assert/strict': assert,
            \\  'assert': assert,
            \\  'node:test': Object.assign(test, { test, describe, it, before, after, beforeEach, afterEach, default: test }),
            \\};
        ;
        try evalQjs(allocator, qjs, handle, preload_js, "<cap_cjs_preload>", 1);

        const wrapped = std.fmt.allocPrint(
            allocator,
            \\(function() {{
            \\  const module = {{ exports: {{}} }};
            \\  const exports = module.exports;
            \\  const __filename = {f};
            \\  const require = function(id) {{
            \\    if (globalThis.__cap_cjs_modules && Object.prototype.hasOwnProperty.call(globalThis.__cap_cjs_modules, id)) {{
            \\      return globalThis.__cap_cjs_modules[id];
            \\    }}
            \\    throw new Error('cap test CJS require() does not yet support module: ' + id + ' (use ESM import or .mjs/.ts)');
            \\  }};
            \\{s}
            \\}})();
        ,
            .{ std.json.fmt(filename, .{}), exec_src },
        ) catch return JsTestError.OutOfMemory;
        defer allocator.free(wrapped);

        try evalQjs(allocator, qjs, handle, wrapped, filename, 0);
    } else {
        try evalQjs(allocator, qjs, handle, exec_src, filename, 1);
    }

    // Drain any queued `node:test` test()/it()/describe() callbacks
    try evalQjs(allocator, qjs, handle, DRAIN_TESTS_MODULE_JS, "<cap_test_drain>", 1);
}
