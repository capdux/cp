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

pub fn needsSwcTranspile(path: []const u8) bool {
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
    cp_qjs_enable_fs_read: ?*const fn (usize) callconv(.c) i32,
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
        .cp_qjs_enable_fs_read = lib.lookup(*const fn (usize) callconv(.c) i32, "cp_qjs_enable_fs_read"),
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

/// Pre-initialize QuickJS (and SWC if any test file needs transpilation) on the
/// main thread before spawning parallel worker threads so workers never race on
/// lazy global initialization.
pub fn warmUpEngines(allocator: std.mem.Allocator, has_ts: bool) JsTestError!void {
    _ = try ensureQjs(allocator);
    if (has_ts) {
        _ = try ensureSwc(allocator);
    }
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

    // 3. Best-effort atomic write to .cap/js-cache/ (safe under parallel --jobs workers)
    main_mod.fs_shim.cwd().createDirPath(main_mod.global_io, ".cap/js-cache") catch {};
    const tid = std.Thread.getCurrentId();
    const tmp_cache_path = std.fmt.allocPrint(allocator, ".cap/js-cache/{x:0>16}.tmp.{d}", .{ hash, tid }) catch null;
    if (tmp_cache_path) |tp| {
        defer allocator.free(tp);
        if (main_mod.fs_shim.cwd().createFile(tp, .{})) |f| {
            const write_ok = blk: {
                defer f.close(main_mod.global_io);
                f.writeStreamingAll(main_mod.global_io, duped) catch break :blk false;
                break :blk true;
            };
            if (write_ok) {
                main_mod.fs_shim.cwd().rename(tp, cache_path) catch {
                    main_mod.fs_shim.cwd().deleteFile(tp) catch {};
                };
            } else {
                main_mod.fs_shim.cwd().deleteFile(tp) catch {};
            }
        } else |_| {}
    }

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

const WINTERCG_GLOBALS_JS =
    \\(function(g) {
    \\  const t0 = Date.now();
    \\  if (typeof g.performance === 'undefined') {
    \\    g.performance = { timeOrigin: t0, now() { return Date.now() - t0; } };
    \\  }
    \\  if (typeof g.queueMicrotask === 'undefined') {
    \\    g.queueMicrotask = (fn) => Promise.resolve().then(fn);
    \\  }
    \\  if (typeof g.setTimeout === 'undefined') {
    \\    let nextId = 1;
    \\    let nextSeq = 1;
    \\    const timers = new Map();
    \\    function normalizeDelay(ms) {
    \\      const n = Number(ms);
    \\      if (!Number.isFinite(n) || n < 0) return 0;
    \\      return n;
    \\    }
    \\    function scheduleTimer(fn, ms, isInterval, args) {
    \\      const id = nextId++;
    \\      const delay = normalizeDelay(ms);
    \\      const now = Date.now();
    \\      timers.set(id, {
    \\        id,
    \\        seq: nextSeq++,
    \\        fn,
    \\        args,
    \\        delay,
    \\        isInterval,
    \\        due: now + delay,
    \\        cancelled: false,
    \\      });
    \\      return id;
    \\    }
    \\    g.setTimeout = function(fn, ms, ...args) {
    \\      return scheduleTimer(fn, ms, false, args);
    \\    };
    \\    g.clearTimeout = function(id) {
    \\      const e = timers.get(id);
    \\      if (e) { e.cancelled = true; timers.delete(id); }
    \\    };
    \\    g.setInterval = function(fn, ms, ...args) {
    \\      return scheduleTimer(fn, ms, true, args);
    \\    };
    \\    g.clearInterval = g.clearTimeout;
    \\    g.__cap_timers_step = function() {
    \\      const now = Date.now();
    \\      let earliest = null;
    \\      let nextDue = Infinity;
    \\      for (const entry of timers.values()) {
    \\        if (entry.cancelled) continue;
    \\        if (entry.due <= now) {
    \\          if (!earliest || entry.due < earliest.due || (entry.due === earliest.due && entry.seq < earliest.seq)) {
    \\            earliest = entry;
    \\          }
    \\        } else if (entry.due < nextDue) {
    \\          nextDue = entry.due;
    \\        }
    \\      }
    \\      if (earliest) {
    \\        if (earliest.isInterval) {
    \\          const step = earliest.delay > 0 ? earliest.delay : 1;
    \\          const rescheduled = earliest.due + step;
    \\          earliest.due = rescheduled > now ? rescheduled : now + step;
    \\          earliest.seq = nextSeq++;
    \\        } else {
    \\          timers.delete(earliest.id);
    \\        }
    \\        if (typeof earliest.fn === 'function') {
    \\          earliest.fn(...earliest.args);
    \\        }
    \\        return 0;
    \\      }
    \\      if (nextDue === Infinity) return -1;
    \\      const wait = nextDue - now;
    \\      return wait > 0 ? Math.ceil(wait) : 0;
    \\    };
    \\    g.__cap_timers_clear_all = function() {
    \\      for (const e of timers.values()) e.cancelled = true;
    \\      timers.clear();
    \\    };
    \\  }
    \\  if (typeof g.URLSearchParams === 'undefined') {
    \\    class URLSearchParams {
    \\      constructor(init) {
    \\        this._entries = [];
    \\        if (typeof init === 'string') {
    \\          const s = init.startsWith('?') ? init.slice(1) : init;
    \\          if (s) {
    \\            for (const part of s.split('&')) {
    \\              const idx = part.indexOf('=');
    \\              const k = decodeURIComponent((idx >= 0 ? part.slice(0, idx) : part).replace(/\+/g, ' '));
    \\              const v = decodeURIComponent((idx >= 0 ? part.slice(idx + 1) : '').replace(/\+/g, ' '));
    \\              this._entries.push([k, v]);
    \\            }
    \\          }
    \\        } else if (init && typeof init[Symbol.iterator] === 'function') {
    \\          for (const [k, v] of init) this._entries.push([String(k), String(v)]);
    \\        } else if (init && typeof init === 'object') {
    \\          for (const k of Object.keys(init)) this._entries.push([String(k), String(init[k])]);
    \\        }
    \\      }
    \\      append(k, v) { this._entries.push([String(k), String(v)]); }
    \\      delete(k) { this._entries = this._entries.filter(([ek]) => ek !== String(k)); }
    \\      get(k) { const f = this._entries.find(([ek]) => ek === String(k)); return f ? f[1] : null; }
    \\      getAll(k) { return this._entries.filter(([ek]) => ek === String(k)).map(([, v]) => v); }
    \\      has(k) { return this._entries.some(([ek]) => ek === String(k)); }
    \\      set(k, v) {
    \\        const ks = String(k), vs = String(v);
    \\        let replaced = false;
    \\        const out = [];
    \\        for (const pair of this._entries) {
    \\          if (pair[0] === ks) { if (!replaced) { out.push([ks, vs]); replaced = true; } }
    \\          else out.push(pair);
    \\        }
    \\        if (!replaced) out.push([ks, vs]);
    \\        this._entries = out;
    \\      }
    \\      entries() { return this._entries[Symbol.iterator](); }
    \\      keys() { return this._entries.map(([k]) => k)[Symbol.iterator](); }
    \\      values() { return this._entries.map(([, v]) => v)[Symbol.iterator](); }
    \\      forEach(cb, thisArg) { for (const [k, v] of this._entries) cb.call(thisArg, v, k, this); }
    \\      [Symbol.iterator]() { return this.entries(); }
    \\      toString() { return this._entries.map(([k, v]) => encodeURIComponent(k) + '=' + encodeURIComponent(v)).join('&'); }
    \\    }
    \\    g.URLSearchParams = URLSearchParams;
    \\  }
    \\  if (typeof g.URL === 'undefined') {
    \\    class URL {
    \\      constructor(input, base) {
    \\        let raw = String(input);
    \\        if (base !== undefined) {
    \\          const b = base instanceof URL ? base : new URL(String(base));
    \\          if (/^[a-zA-Z][a-zA-Z0-9+.-]*:/.test(raw)) {
    \\            // absolute
    \\          } else if (raw.startsWith('//')) {
    \\            raw = b.protocol + raw;
    \\          } else if (raw.startsWith('/')) {
    \\            raw = b.origin + raw;
    \\          } else if (raw.startsWith('?')) {
    \\            raw = b.origin + b.pathname + raw;
    \\          } else if (raw.startsWith('#')) {
    \\            raw = b.origin + b.pathname + b.search + raw;
    \\          } else {
    \\            const dir = b.pathname.replace(/\/[^/]*$/, '/');
    \\            raw = b.origin + dir + raw;
    \\          }
    \\        }
    \\        const m = /^([a-zA-Z][a-zA-Z0-9+.-]*:)\/\/([^\/:?#]+)(?::(\d+))?([^?#]*)(\?[^#]*)?(#.*)?$/.exec(raw);
    \\        if (!m) throw new TypeError('Invalid URL: ' + raw);
    \\        this.protocol = m[1].toLowerCase();
    \\        this.hostname = m[2];
    \\        this.port = m[3] || '';
    \\        this.host = this.port ? (this.hostname + ':' + this.port) : this.hostname;
    \\        this.origin = this.protocol + '//' + this.host;
    \\        const segs = (m[4] || '/').split('/');
    \\        const norm = [];
    \\        for (const s of segs) {
    \\          if (s === '.' || s === '') continue;
    \\          if (s === '..') norm.pop();
    \\          else norm.push(s);
    \\        }
    \\        this.pathname = '/' + norm.join('/') + ((m[4] && m[4].length > 1 && m[4].endsWith('/')) ? '/' : '');
    \\        this.search = m[5] || '';
    \\        this.hash = m[6] || '';
    \\        this.searchParams = new g.URLSearchParams(this.search);
    \\      }
    \\      get href() {
    \\        const qs = this.searchParams.toString();
    \\        const s = qs ? ('?' + qs) : '';
    \\        return this.origin + this.pathname + s + this.hash;
    \\      }
    \\      toString() { return this.href; }
    \\      toJSON() { return this.href; }
    \\    }
    \\    g.URL = URL;
    \\  }
    \\  if (typeof g.AbortSignal === 'undefined') {
    \\    class AbortSignal {
    \\      constructor() {
    \\        this.aborted = false;
    \\        this.reason = undefined;
    \\        this.onabort = null;
    \\        this._listeners = [];
    \\      }
    \\      addEventListener(type, fn) { if (type === 'abort' && typeof fn === 'function') this._listeners.push(fn); }
    \\      removeEventListener(type, fn) { if (type === 'abort') this._listeners = this._listeners.filter(f => f !== fn); }
    \\      throwIfAborted() { if (this.aborted) throw this.reason; }
    \\      _abort(reason) {
    \\        if (this.aborted) return;
    \\        this.aborted = true;
    \\        this.reason = reason !== undefined ? reason : Object.assign(new Error('The operation was aborted.'), { name: 'AbortError' });
    \\        const ev = { type: 'abort', target: this };
    \\        if (typeof this.onabort === 'function') this.onabort(ev);
    \\        for (const fn of this._listeners.slice()) fn(ev);
    \\      }
    \\      static abort(reason) { const s = new AbortSignal(); s._abort(reason); return s; }
    \\      static timeout(ms) { const s = new AbortSignal(); g.setTimeout(() => s._abort(Object.assign(new Error('TimeoutError'), { name: 'TimeoutError' })), ms); return s; }
    \\    }
    \\    class AbortController {
    \\      constructor() { this.signal = new AbortSignal(); }
    \\      abort(reason) { this.signal._abort(reason); }
    \\    }
    \\    g.AbortSignal = AbortSignal;
    \\    g.AbortController = AbortController;
    \\  }
    \\  if (typeof g.Headers === 'undefined') {
    \\    class Headers {
    \\      constructor(init) {
    \\        this._map = new Map();
    \\        if (init instanceof Headers) {
    \\          for (const [k, v] of init.entries()) this._map.set(k, v);
    \\        } else if (Array.isArray(init)) {
    \\          for (const [k, v] of init) this.append(k, v);
    \\        } else if (init && typeof init === 'object') {
    \\          for (const k of Object.keys(init)) this.set(k, init[k]);
    \\        }
    \\      }
    \\      get(k) { const v = this._map.get(String(k).toLowerCase()); return v === undefined ? null : v; }
    \\      set(k, v) { this._map.set(String(k).toLowerCase(), String(v)); }
    \\      append(k, v) {
    \\        const lk = String(k).toLowerCase(), prev = this._map.get(lk);
    \\        this._map.set(lk, prev === undefined ? String(v) : (prev + ', ' + String(v)));
    \\      }
    \\      has(k) { return this._map.has(String(k).toLowerCase()); }
    \\      delete(k) { this._map.delete(String(k).toLowerCase()); }
    \\      entries() { return this._map.entries(); }
    \\      keys() { return this._map.keys(); }
    \\      values() { return this._map.values(); }
    \\      forEach(cb, thisArg) { this._map.forEach((v, k) => cb.call(thisArg, v, k, this)); }
    \\      [Symbol.iterator]() { return this._map.entries(); }
    \\    }
    \\    g.Headers = Headers;
    \\  }
    \\  if (typeof g.TextEncoder === 'undefined') {
    \\    class TextEncoder {
    \\      encode(str = '') {
    \\        const s = String(str), out = [];
    \\        for (let i = 0; i < s.length; i++) {
    \\          let cp = s.codePointAt(i);
    \\          if (cp > 0xffff) i++;
    \\          if (cp < 0x80) out.push(cp);
    \\          else if (cp < 0x800) out.push(0xc0 | (cp >> 6), 0x80 | (cp & 0x3f));
    \\          else if (cp < 0x10000) out.push(0xe0 | (cp >> 12), 0x80 | ((cp >> 6) & 0x3f), 0x80 | (cp & 0x3f));
    \\          else out.push(0xf0 | (cp >> 18), 0x80 | ((cp >> 12) & 0x3f), 0x80 | ((cp >> 6) & 0x3f), 0x80 | (cp & 0x3f));
    \\        }
    \\        return new Uint8Array(out);
    \\      }
    \\    }
    \\    class TextDecoder {
    \\      decode(buf) {
    \\        if (!buf) return '';
    \\        const b = buf instanceof Uint8Array ? buf : new Uint8Array(buf.buffer ? buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.byteLength) : buf);
    \\        let out = '';
    \\        for (let i = 0; i < b.length; ) {
    \\          const c = b[i++];
    \\          if (c < 0x80) out += String.fromCharCode(c);
    \\          else if (c < 0xe0) out += String.fromCharCode(((c & 0x1f) << 6) | (b[i++] & 0x3f));
    \\          else if (c < 0xf0) out += String.fromCharCode(((c & 0x0f) << 12) | ((b[i++] & 0x3f) << 6) | (b[i++] & 0x3f));
    \\          else {
    \\            const cp = ((c & 0x07) << 18) | ((b[i++] & 0x3f) << 12) | ((b[i++] & 0x3f) << 6) | (b[i++] & 0x3f);
    \\            out += String.fromCodePoint(cp);
    \\          }
    \\        }
    \\        return out;
    \\      }
    \\    }
    \\    g.TextEncoder = TextEncoder;
    \\    g.TextDecoder = TextDecoder;
    \\  }
    \\  if (typeof g.Response === 'undefined') {
    \\    class Response {
    \\      constructor(body = null, init = {}) {
    \\        this._body = body;
    \\        this.status = init.status !== undefined ? Number(init.status) : 200;
    \\        this.statusText = init.statusText !== undefined ? String(init.statusText) : (this.status === 200 ? 'OK' : '');
    \\        this.ok = this.status >= 200 && this.status < 300;
    \\        this.headers = new g.Headers(init.headers);
    \\        this.url = init.url || '';
    \\        this.type = 'default';
    \\        this.redirected = false;
    \\        this.bodyUsed = false;
    \\      }
    \\      async text() {
    \\        this.bodyUsed = true;
    \\        if (this._body === null || this._body === undefined) return '';
    \\        if (typeof this._body === 'string') return this._body;
    \\        if (this._body instanceof Uint8Array || this._body instanceof ArrayBuffer) return new g.TextDecoder().decode(this._body);
    \\        return String(this._body);
    \\      }
    \\      async json() { return JSON.parse(await this.text()); }
    \\      async arrayBuffer() {
    \\        this.bodyUsed = true;
    \\        if (this._body instanceof ArrayBuffer) return this._body.slice(0);
    \\        if (this._body instanceof Uint8Array) return this._body.buffer.slice(this._body.byteOffset, this._body.byteOffset + this._body.byteLength);
    \\        return new g.TextEncoder().encode(this._body == null ? '' : String(this._body)).buffer;
    \\      }
    \\      clone() {
    \\        const r = new Response(this._body, { status: this.status, statusText: this.statusText, headers: this.headers, url: this.url });
    \\        r.type = this.type;
    \\        r.redirected = this.redirected;
    \\        return r;
    \\      }
    \\      static json(data, init = {}) {
    \\        const headers = new g.Headers(init.headers);
    \\        if (!headers.has('content-type')) headers.set('content-type', 'application/json');
    \\        return new Response(JSON.stringify(data), Object.assign({}, init, { headers }));
    \\      }
    \\      static redirect(url, status = 302) {
    \\        return new Response(null, { status, headers: { location: String(url) } });
    \\      }
    \\      static error() {
    \\        const r = new Response(null, { status: 0 });
    \\        r.type = 'error';
    \\        return r;
    \\      }
    \\    }
    \\    g.Response = Response;
    \\  }
    \\  if (typeof g.Request === 'undefined') {
    \\    class Request {
    \\      constructor(input, init = {}) {
    \\        const isReq = input instanceof Request;
    \\        this.url = isReq ? input.url : String(input);
    \\        this.method = (init.method || (isReq ? input.method : 'GET')).toUpperCase();
    \\        this.headers = new g.Headers(init.headers || (isReq ? input.headers : undefined));
    \\        this._body = init.body !== undefined ? init.body : (isReq ? input._body : null);
    \\        this.signal = init.signal || (isReq ? input.signal : new g.AbortSignal());
    \\      }
    \\      async text() { return this._body == null ? '' : String(this._body); }
    \\      async json() { return JSON.parse(await this.text()); }
    \\      clone() { return new Request(this); }
    \\    }
    \\    g.Request = Request;
    \\  }
    \\  if (typeof g.structuredClone === 'undefined') {
    \\    g.structuredClone = (v) => JSON.parse(JSON.stringify(v));
    \\  }
    \\  if (typeof g.atob === 'undefined') {
    \\    const B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
    \\    g.btoa = (s) => {
    \\      s = String(s); let out = '';
    \\      for (let i = 0; i < s.length; i += 3) {
    \\        const a = s.charCodeAt(i), b = i + 1 < s.length ? s.charCodeAt(i + 1) : 0, c = i + 2 < s.length ? s.charCodeAt(i + 2) : 0;
    \\        out += B64[a >> 2] + B64[((a & 3) << 4) | (b >> 4)] + (i + 1 < s.length ? B64[((b & 15) << 2) | (c >> 6)] : '=') + (i + 2 < s.length ? B64[c & 63] : '=');
    \\      }
    \\      return out;
    \\    };
    \\    g.atob = (s) => {
    \\      s = String(s).replace(/=+$/, ''); let out = '';
    \\      for (let i = 0; i < s.length; i += 4) {
    \\        const n = (B64.indexOf(s[i]) << 18) | (B64.indexOf(s[i + 1]) << 12) | ((i + 2 < s.length ? B64.indexOf(s[i + 2]) : 0) << 6) | (i + 3 < s.length ? B64.indexOf(s[i + 3]) : 0);
    \\        out += String.fromCharCode((n >> 16) & 255);
    \\        if (i + 2 < s.length) out += String.fromCharCode((n >> 8) & 255);
    \\        if (i + 3 < s.length) out += String.fromCharCode(n & 255);
    \\      }
    \\      return out;
    \\    };
    \\  }
    \\  if (typeof g.crypto === 'undefined') {
    \\    g.crypto = {
    \\      getRandomValues(arr) {
    \\        for (let i = 0; i < arr.length; i++) arr[i] = Math.floor(Math.random() * 256);
    \\        return arr;
    \\      },
    \\      randomUUID() {
    \\        const hex = (n) => Math.floor(Math.random() * n).toString(16);
    \\        return 'xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx'.replace(/[xy]/g, (c) => {
    \\          const r = Math.floor(Math.random() * 16);
    \\          return (c === 'x' ? r : (r & 0x3) | 0x8).toString(16);
    \\        });
    \\      },
    \\    };
    \\  }
    \\})(globalThis);
;

const CJS_REQUIRE_SHIM_JS =
    \\(function(g) {
    \\  const cache = g.__cap_cjs_cache || (g.__cap_cjs_cache = Object.create(null));
    \\  function normalizePath(p) {
    \\    const isAbs = p.startsWith('/');
    \\    const parts = p.split('/');
    \\    const stack = [];
    \\    for (let i = 0; i < parts.length; i++) {
    \\      const seg = parts[i];
    \\      if (!seg || seg === '.') continue;
    \\      if (seg === '..') {
    \\        if (stack.length > 0 && stack[stack.length - 1] !== '..') stack.pop();
    \\        else if (!isAbs) stack.push('..');
    \\      } else {
    \\        stack.push(seg);
    \\      }
    \\    }
    \\    const joined = stack.join('/');
    \\    if (isAbs) return '/' + joined;
    \\    return joined || '.';
    \\  }
    \\  function dirname(p) {
    \\    const norm = normalizePath(p);
    \\    const idx = norm.lastIndexOf('/');
    \\    if (idx < 0) return '.';
    \\    if (idx === 0) return '/';
    \\    return norm.slice(0, idx);
    \\  }
    \\  function joinPath(dir, rel) {
    \\    if (rel.startsWith('/')) return normalizePath(rel);
    \\    return normalizePath(dir + '/' + rel);
    \\  }
    \\  const PROBE_SUFFIXES = [
    \\    '', '.cjs', '.js', '.json', '.cts', '.ts',
    \\    '/index.cjs', '/index.js', '/index.json', '/index.cts', '/index.ts',
    \\  ];
    \\  function resolveFile(fromFile, id) {
    \\    const base = joinPath(dirname(fromFile), id);
    \\    const readSync = g.__cap_read_file_sync;
    \\    for (let i = 0; i < PROBE_SUFFIXES.length; i++) {
    \\      const cand = normalizePath(base + PROBE_SUFFIXES[i]);
    \\      if (Object.prototype.hasOwnProperty.call(cache, cand)) {
    \\        return { path: cand, src: null, cached: true };
    \\      }
    \\      if (typeof readSync === 'function') {
    \\        const src = readSync(cand);
    \\        if (src !== null && src !== undefined) {
    \\          return { path: cand, src, cached: false };
    \\        }
    \\      }
    \\    }
    \\    return null;
    \\  }
    \\  function makeRequire(fromFile) {
    \\    const req = function require(id) {
    \\      if (g.__cap_cjs_modules && Object.prototype.hasOwnProperty.call(g.__cap_cjs_modules, id)) {
    \\        return g.__cap_cjs_modules[id];
    \\      }
    \\      if (id.startsWith('./') || id.startsWith('../') || id.startsWith('/') || id === '.' || id === '..') {
    \\        const hit = resolveFile(fromFile, id);
    \\        if (!hit) {
    \\          throw new Error("Cannot find module '" + id + "' from '" + fromFile + "'");
    \\        }
    \\        if (hit.cached) {
    \\          return cache[hit.path].exports;
    \\        }
    \\        if (hit.path.endsWith('.json')) {
    \\          const data = JSON.parse(hit.src);
    \\          const mod = { id: hit.path, filename: hit.path, exports: data, loaded: true };
    \\          cache[hit.path] = mod;
    \\          return mod.exports;
    \\        }
    \\        const mod = { id: hit.path, filename: hit.path, exports: {}, loaded: false };
    \\        cache[hit.path] = mod;
    \\        const childRequire = makeRequire(hit.path);
    \\        const body = hit.src.startsWith('#!') ? hit.src.replace(/^#![^\n]*\n?/, '') : hit.src;
    \\        try {
    \\          const fn = new Function('exports', 'require', 'module', '__filename', '__dirname', body + '\n//# sourceURL=' + hit.path);
    \\          fn.call(mod.exports, mod.exports, childRequire, mod, hit.path, dirname(hit.path));
    \\          mod.loaded = true;
    \\        } catch (err) {
    \\          delete cache[hit.path];
    \\          throw err;
    \\        }
    \\        return mod.exports;
    \\      }
    \\      throw new Error("cap test CJS require() does not support bare module '" + id + "' (supported: node:assert, node:assert/strict, assert, node:test, and relative/absolute paths)");
    \\    };
    \\    req.cache = cache;
    \\    req.resolve = function(id) {
    \\      if (g.__cap_cjs_modules && Object.prototype.hasOwnProperty.call(g.__cap_cjs_modules, id)) {
    \\        return id;
    \\      }
    \\      if (id.startsWith('./') || id.startsWith('../') || id.startsWith('/') || id === '.' || id === '..') {
    \\        const hit = resolveFile(fromFile, id);
    \\        if (hit) return hit.path;
    \\      }
    \\      throw new Error("Cannot resolve module '" + id + "' from '" + fromFile + "'");
    \\    };
    \\    return req;
    \\  }
    \\  g.__cap_cjs_normalize = normalizePath;
    \\  g.__cap_cjs_dirname = dirname;
    \\  g.__cap_make_require = makeRequire;
    \\})(globalThis);
;

const START_TESTS_JS =
    \\(function(g) {
    \\  if (typeof g.__cap_run_tests === 'function' && g.__cap_test_queue && g.__cap_test_queue.length > 0) {
    \\    g.__cap_tests_state = 'running';
    \\    g.__cap_tests_error = null;
    \\    Promise.resolve().then(() => g.__cap_run_tests()).then(
    \\      () => { g.__cap_tests_state = 'done'; },
    \\      (err) => { g.__cap_tests_state = 'error'; g.__cap_tests_error = err; }
    \\    );
    \\  } else {
    \\    g.__cap_tests_state = 'none';
    \\  }
    \\})(globalThis);
;

const EVENT_LOOP_TICK_JS =
    \\(function(g) {
    \\  if (g.__cap_tests_state === 'error') {
    \\    if (typeof g.__cap_timers_clear_all === 'function') g.__cap_timers_clear_all();
    \\    throw g.__cap_tests_error || new Error('Test failed');
    \\  }
    \\  if (g.__cap_tests_state === 'done') {
    \\    if (typeof g.__cap_timers_clear_all === 'function') g.__cap_timers_clear_all();
    \\    return 'done';
    \\  }
    \\  const wait = typeof g.__cap_timers_step === 'function' ? g.__cap_timers_step() : -1;
    \\  if (g.__cap_tests_state === 'error') {
    \\    if (typeof g.__cap_timers_clear_all === 'function') g.__cap_timers_clear_all();
    \\    throw g.__cap_tests_error || new Error('Test failed');
    \\  }
    \\  if (g.__cap_tests_state === 'done') {
    \\    if (typeof g.__cap_timers_clear_all === 'function') g.__cap_timers_clear_all();
    \\    return 'done';
    \\  }
    \\  if (wait < 0) {
    \\    if (g.__cap_tests_state === 'running') {
    \\      throw new Error('Test runner deadlocked: async test did not settle and no pending timers remain');
    \\    }
    \\    return 'done';
    \\  }
    \\  return String(wait);
    \\})(globalThis);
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

const TickResult = union(enum) {
    done,
    wait_ms: u64,
};

fn evalQjsTick(
    qjs: *QjsApi,
    handle: usize,
) JsTestError!TickResult {
    var val_ptr: ?[*]u8 = null;
    var val_len: usize = 0;
    var err_ptr: ?[*]u8 = null;
    var err_len: usize = 0;

    const rc = qjs.cp_qjs_eval(
        handle,
        EVENT_LOOP_TICK_JS.ptr,
        EVENT_LOOP_TICK_JS.len,
        "<cap_event_loop_tick>",
        0,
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

    const res_str = if (val_ptr) |vp| vp[0..val_len] else "done";
    if (std.mem.eql(u8, res_str, "done")) return .done;
    const ms = std.fmt.parseInt(u64, res_str, 10) catch 0;
    return .{ .wait_ms = ms };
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

    const timeout_ms = parseTimeoutMs(timeout_opt);
    qjs.cp_qjs_set_timeout_ms(handle, timeout_ms);

    // Inject lightweight WinterCG globals (URL, AbortController, setTimeout, performance, Headers, Response, Request, TextEncoder/Decoder, atob/btoa, crypto, structuredClone)
    try evalQjs(allocator, qjs, handle, WINTERCG_GLOBALS_JS, "<cap_wintercg_globals>", 0);

    // Register virtual shims
    _ = qjs.cp_qjs_add_virtual_module(handle, "node:assert", ASSERT_SHIM_JS.ptr, ASSERT_SHIM_JS.len);
    _ = qjs.cp_qjs_add_virtual_module(handle, "node:assert/strict", ASSERT_SHIM_JS.ptr, ASSERT_SHIM_JS.len);
    _ = qjs.cp_qjs_add_virtual_module(handle, "assert", ASSERT_SHIM_JS.ptr, ASSERT_SHIM_JS.len);
    _ = qjs.cp_qjs_add_virtual_module(handle, "node:test", NODE_TEST_SHIM_JS.ptr, NODE_TEST_SHIM_JS.len);

    // Register SWC custom loader callback for transitive .ts/.tsx/.jsx imports
    qjs.cp_qjs_set_module_loader(handle, &swcModuleLoaderCb, 0);

    if (isCommonJsFile(filename)) {
        if (qjs.cp_qjs_enable_fs_read) |enable_fs| {
            _ = enable_fs(handle);
        }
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
        try evalQjs(allocator, qjs, handle, CJS_REQUIRE_SHIM_JS, "<cap_cjs_require>", 0);

        const wrapped = std.fmt.allocPrint(
            allocator,
            \\(function() {{
            \\  const __filename = globalThis.__cap_cjs_normalize({f});
            \\  const __dirname = globalThis.__cap_cjs_dirname(__filename);
            \\  const module = {{ id: __filename, filename: __filename, exports: {{}}, loaded: false }};
            \\  const exports = module.exports;
            \\  globalThis.__cap_cjs_cache[__filename] = module;
            \\  const require = globalThis.__cap_make_require(__filename);
            \\  (function(exports, require, module, __filename, __dirname) {{
            \\{s}
            \\  }}).call(module.exports, exports, require, module, __filename, __dirname);
            \\  module.loaded = true;
            \\}})();
        ,
            .{ std.json.fmt(filename, .{}), exec_src },
        ) catch return JsTestError.OutOfMemory;
        defer allocator.free(wrapped);

        try evalQjs(allocator, qjs, handle, wrapped, filename, 0);
    } else {
        try evalQjs(allocator, qjs, handle, exec_src, filename, 1);
    }

    // Start any queued `node:test` test()/it()/describe() callbacks and drive timer/microtask loop
    try evalQjs(allocator, qjs, handle, START_TESTS_JS, "<cap_test_start>", 0);

    const loop_start = std.Io.Timestamp.now(main_mod.global_io, .awake);
    while (true) {
        const tick = try evalQjsTick(qjs, handle);
        switch (tick) {
            .done => break,
            .wait_ms => |wait_ms| {
                const elapsed_raw = loop_start.durationTo(std.Io.Timestamp.now(main_mod.global_io, .awake)).toMilliseconds();
                const elapsed_ms: u64 = if (elapsed_raw > 0) @intCast(elapsed_raw) else 0;
                if (timeout_ms > 0 and elapsed_ms >= timeout_ms) {
                    std.debug.print("\n[cap test][js] Test timed out after {d}ms waiting for timers\n", .{timeout_ms});
                    return JsTestError.TestExecutionFailed;
                }
                if (wait_ms > 0) {
                    const remaining_ms = if (timeout_ms > 0) timeout_ms - elapsed_ms else wait_ms;
                    const sleep_ms = @min(wait_ms, @min(remaining_ms, 50));
                    if (sleep_ms > 0) {
                        std.Io.sleep(main_mod.global_io, std.Io.Duration.fromMilliseconds(@intCast(sleep_ms)), .awake) catch {};
                    }
                }
            },
        }
    }
}
