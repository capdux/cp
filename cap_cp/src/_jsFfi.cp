// cap_cp/src/_jsFfi.cp
// Dynamic dlopen/dlsym FFI bridge for @cap/quickjs (libcp_quickjs.so) and @cap/swc (libcp_swc.so).
// Keeps the `cap` binary tiny (< 1.5 MB) with zero static linking of QuickJS or SWC,
// zero hardcoded dev paths, and full Strict-RAII compliance (usize handles, OwnedBytes buffers).

import std from "std";
import { OwnedBytes } from "cap:col";
import { exists } from "cap:fs";
import { joinPath2, resolveCapHome, resolveCapRoot, resolveEcosystemDir } from "./fastfs.cp";

pub type QjsModuleLoaderFn = *const fn (
    userdata: usize,
    name: [*]const u8,
    name_len: usize,
    out_code: *([*]u8)?,
    out_len: *usize,
) callconv(.c) i32;

@c {
    fn dlopen(filename: [*:0]const u8, flags: c_int): usize;
    fn dlsym(handle: usize, symbol: [*:0]const u8): usize;
    fn readlink(pathname: [*:0]const u8, buf: [*]u8, bufsiz: usize): isize;
}

const RTLD_NOW: c_int = 2;
const RTLD_LAZY: c_int = 1;

type FnQjsNew = *const fn (usize, usize) callconv(.c) usize;
type FnQjsFree = *const fn (usize) callconv(.c) void;
type FnQjsSetTimeoutMs = *const fn (usize, u64) callconv(.c) void;
type FnQjsAlloc = *const fn (usize) callconv(.c) ([*]u8)?;
type FnQjsFreeStr = *const fn (usize) callconv(.c) void;
type FnQjsAddVirtualModule = *const fn (usize, [*:0]const u8, [*]const u8, usize) callconv(.c) i32;
type FnQjsSetModuleLoader = *const fn (usize, QjsModuleLoaderFn?, usize) callconv(.c) void;
type FnQjsEnableFsRead = *const fn (usize) callconv(.c) i32;
type FnQjsEval = *const fn (
    usize,
    [*]const u8,
    usize,
    [*:0]const u8,
    i32,
    i32,
    *([*]u8)?,
    *usize,
    *([*]u8)?,
    *usize,
) callconv(.c) i32;

type FnSwcTransform = *const fn (
    [*]const u8,
    usize,
    [*]const u8,
    usize,
    [*]const u8,
    usize,
    *([*]u8)?,
    *usize,
    *([*]u8)?,
    *usize,
    *([*]u8)?,
    *usize,
) callconv(.c) i32;
type FnSwcFree = *const fn (([*]u8)?, usize) callconv(.c) void;

struct QjsApi {
    loaded: bool = false,
    handle: usize = 0,
    qjs_new: usize = 0,
    qjs_free: usize = 0,
    qjs_set_timeout_ms: usize = 0,
    qjs_alloc: usize = 0,
    qjs_free_str: usize = 0,
    qjs_add_virtual_module: usize = 0,
    qjs_set_module_loader: usize = 0,
    qjs_enable_fs_read: usize = 0,
    qjs_eval: usize = 0,
}

struct SwcApi {
    loaded: bool = false,
    handle: usize = 0,
    swc_transform: usize = 0,
    swc_free: usize = 0,
}

let g_ffi_lock: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);
let g_qjs: QjsApi = .{};
let g_swc: SwcApi = .{};

fn ffiLock() {
    while (g_ffi_lock.cmpxchgWeak(0, 1, .acquire, .monotonic) != null) {
        std.atomic.spinLoopHint();
    }
}

fn ffiUnlock() {
    g_ffi_lock.store(0, .release);
}

fn makeCString(alloc: std.mem.Allocator, s: []const u8): OwnedBytes? {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return null;
    out.appendByte(0) catch return null;
    return out;
}

fn tryDlopenPath(alloc: std.mem.Allocator, path: []const u8): usize {
    if (path.len == 0 || !exists(path)) return 0;
    let cpath = makeCString(alloc, path) ?? return 0;
    return unsafe { dlopen(@ptrCast(cpath.asSlice().ptr), RTLD_NOW) };
}

fn resolveSelfExeParentDir(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let buf: [1024]u8 = [0; 1024];
    const n = unsafe { readlink("/proc/self/exe", &buf, buf.len) };
    if (n <= 0) return out;
    const exe_path = buf[0..@as(usize, @intCast(n))];
    const bin_slash = std.mem.lastIndexOfScalar(u8, exe_path, '/') ?? return out;
    const bin_dir = exe_path[0..bin_slash];
    const parent_slash = std.mem.lastIndexOfScalar(u8, bin_dir, '/') ?? return out;
    if (parent_slash == 0) {
        out.appendSlice("/") catch {};
        return out;
    }
    out.appendSlice(bin_dir[0..parent_slash]) catch {};
    return out;
}

fn tryOpenNativeLib(
    alloc: std.mem.Allocator,
    lib_name: []const u8,
    pkg_rel_prebuilt: []const u8,
): usize {
    // 1. $CAP_HOME/runtime/<lib> and $CAP_HOME/lib/<lib>
    const cap_home = resolveCapHome(alloc);
    if (cap_home.asSlice().len > 0) {
        if (p := joinPath2(alloc, cap_home.asSlice(), "runtime") catch null) {
            if (cand := joinPath2(alloc, p.asSlice(), lib_name) catch null) {
                const h = tryDlopenPath(alloc, cand.asSlice());
                if (h != 0) return h;
            }
        }
        if (p := joinPath2(alloc, cap_home.asSlice(), "lib") catch null) {
            if (cand := joinPath2(alloc, p.asSlice(), lib_name) catch null) {
                const h = tryDlopenPath(alloc, cand.asSlice());
                if (h != 0) return h;
            }
        }
        if (p := joinPath2(alloc, cap_home.asSlice(), "lib/native") catch null) {
            if (cand := joinPath2(alloc, p.asSlice(), lib_name) catch null) {
                const h = tryDlopenPath(alloc, cand.asSlice());
                if (h != 0) return h;
            }
        }
    }

    // 2. Relative to current executable: <exe_parent>/runtime/<lib> and <exe_parent>/lib/<lib>
    const exe_parent = resolveSelfExeParentDir(alloc);
    if (exe_parent.asSlice().len > 0) {
        if (p := joinPath2(alloc, exe_parent.asSlice(), "runtime") catch null) {
            if (cand := joinPath2(alloc, p.asSlice(), lib_name) catch null) {
                const h = tryDlopenPath(alloc, cand.asSlice());
                if (h != 0) return h;
            }
        }
        if (p := joinPath2(alloc, exe_parent.asSlice(), "lib") catch null) {
            if (cand := joinPath2(alloc, p.asSlice(), lib_name) catch null) {
                const h = tryDlopenPath(alloc, cand.asSlice());
                if (h != 0) return h;
            }
        }
    }

    // 3. $CAP_ECOSYSTEM_DIR/<pkg_rel_prebuilt>/<lib>
    const eco_dir = resolveEcosystemDir(alloc);
    if (eco_dir.asSlice().len > 0) {
        if (p := joinPath2(alloc, eco_dir.asSlice(), pkg_rel_prebuilt) catch null) {
            if (cand := joinPath2(alloc, p.asSlice(), lib_name) catch null) {
                const h = tryDlopenPath(alloc, cand.asSlice());
                if (h != 0) return h;
            }
        }
    }

    // 4. $CAP_ROOT/<pkg_rel_prebuilt>/<lib>
    const cap_root = resolveCapRoot(alloc);
    if (cap_root.asSlice().len > 0) {
        if (p := joinPath2(alloc, cap_root.asSlice(), pkg_rel_prebuilt) catch null) {
            if (cand := joinPath2(alloc, p.asSlice(), lib_name) catch null) {
                const h = tryDlopenPath(alloc, cand.asSlice());
                if (h != 0) return h;
            }
        }
    }

    // 5. System library loader fallback (LD_LIBRARY_PATH / standard lib dirs)
    let clib = makeCString(alloc, lib_name) ?? return 0;
    return unsafe { dlopen(@ptrCast(clib.asSlice().ptr), RTLD_LAZY) };
}

pub fn ensureQuickJsLoaded(alloc: std.mem.Allocator): bool {
    ffiLock();
    defer ffiUnlock();

    if (g_qjs.loaded) return g_qjs.handle != 0;
    g_qjs.loaded = true;

    const h = tryOpenNativeLib(
        alloc,
        "libcp_quickjs.so",
        "packages/@cap/quickjs/prebuilt/linux-x86_64",
    );
    if (h == 0) return false;

    const sym_new = unsafe { dlsym(h, "cp_qjs_new") };
    const sym_free = unsafe { dlsym(h, "cp_qjs_free") };
    const sym_timeout = unsafe { dlsym(h, "cp_qjs_set_timeout_ms") };
    const sym_alloc = unsafe { dlsym(h, "cp_qjs_alloc") };
    const sym_free_str = unsafe { dlsym(h, "cp_qjs_free_str") };
    const sym_vmod = unsafe { dlsym(h, "cp_qjs_add_virtual_module") };
    const sym_loader = unsafe { dlsym(h, "cp_qjs_set_module_loader") };
    const sym_fs_read = unsafe { dlsym(h, "cp_qjs_enable_fs_read") };
    const sym_eval = unsafe { dlsym(h, "cp_qjs_eval") };

    if (sym_new == 0 || sym_free == 0 || sym_eval == 0 || sym_vmod == 0 || sym_free_str == 0) {
        return false;
    }

    g_qjs.handle = h;
    g_qjs.qjs_new = sym_new;
    g_qjs.qjs_free = sym_free;
    g_qjs.qjs_set_timeout_ms = sym_timeout;
    g_qjs.qjs_alloc = sym_alloc;
    g_qjs.qjs_free_str = sym_free_str;
    g_qjs.qjs_add_virtual_module = sym_vmod;
    g_qjs.qjs_set_module_loader = sym_loader;
    g_qjs.qjs_enable_fs_read = sym_fs_read;
    g_qjs.qjs_eval = sym_eval;
    return true;
}

pub fn ensureSwcLoaded(alloc: std.mem.Allocator): bool {
    ffiLock();
    defer ffiUnlock();

    if (g_swc.loaded) return g_swc.handle != 0;
    g_swc.loaded = true;

    const h = tryOpenNativeLib(
        alloc,
        "libcp_swc.so",
        "packages/@cap/swc/prebuilt/linux-x86_64",
    );
    if (h == 0) return false;

    const sym_transform = unsafe { dlsym(h, "cp_swc_transform") };
    const sym_free = unsafe { dlsym(h, "cp_swc_free") };
    if (sym_transform == 0 || sym_free == 0) return false;

    g_swc.handle = h;
    g_swc.swc_transform = sym_transform;
    g_swc.swc_free = sym_free;
    return true;
}

pub fn qjsNew(mem_limit: usize, stack_limit: usize): usize {
    if (g_qjs.qjs_new == 0) return 0;
    const f: FnQjsNew = unsafe { @ptrFromInt(g_qjs.qjs_new) };
    return unsafe { f(mem_limit, stack_limit) };
}

pub fn qjsFree(handle: usize) {
    if (handle == 0 || g_qjs.qjs_free == 0) return;
    const f: FnQjsFree = unsafe { @ptrFromInt(g_qjs.qjs_free) };
    unsafe { f(handle); }
}

pub fn qjsSetTimeoutMs(handle: usize, timeout_ms: u64) {
    if (handle == 0 || g_qjs.qjs_set_timeout_ms == 0) return;
    const f: FnQjsSetTimeoutMs = unsafe { @ptrFromInt(g_qjs.qjs_set_timeout_ms) };
    unsafe { f(handle, timeout_ms); }
}

pub fn qjsAllocModuleBuffer(src: []const u8): ([*]u8)? {
    if (g_qjs.qjs_alloc == 0) return null;
    const f: FnQjsAlloc = unsafe { @ptrFromInt(g_qjs.qjs_alloc) };
    const ptr = unsafe { f(src.len) };
    if (p := ptr) {
        if (src.len > 0) {
            unsafe { @memcpy(p[0..src.len], src); }
        }
        return p;
    }
    return null;
}

pub fn qjsAddVirtualModule(alloc: std.mem.Allocator, handle: usize, name: []const u8, code: []const u8): bool {
    if (handle == 0 || g_qjs.qjs_add_virtual_module == 0) return false;
    let cname = makeCString(alloc, name) ?? return false;
    const f: FnQjsAddVirtualModule = unsafe { @ptrFromInt(g_qjs.qjs_add_virtual_module) };
    const rc = unsafe { f(handle, @ptrCast(cname.asSlice().ptr), code.ptr, code.len) };
    return rc == 0;
}

pub fn qjsSetModuleLoader(handle: usize, cb: QjsModuleLoaderFn?, userdata: usize) {
    if (handle == 0 || g_qjs.qjs_set_module_loader == 0) return;
    const f: FnQjsSetModuleLoader = unsafe { @ptrFromInt(g_qjs.qjs_set_module_loader) };
    unsafe { f(handle, cb, userdata); }
}

pub fn qjsEnableFsRead(handle: usize): bool {
    if (handle == 0 || g_qjs.qjs_enable_fs_read == 0) return false;
    const f: FnQjsEnableFsRead = unsafe { @ptrFromInt(g_qjs.qjs_enable_fs_read) };
    return unsafe { f(handle) } == 0;
}

pub fn qjsEval(
    alloc: std.mem.Allocator,
    handle: usize,
    code: []const u8,
    filename: []const u8,
    is_module: bool,
    as_json: bool,
    out_val: *OwnedBytes,
    out_err: *OwnedBytes,
): bool {
    if (handle == 0 || g_qjs.qjs_eval == 0 || g_qjs.qjs_free_str == 0) return false;
    let cfname = makeCString(alloc, filename) ?? return false;

    let val_ptr: ([*]u8)? = null;
    let val_len: usize = 0;
    let err_ptr: ([*]u8)? = null;
    let err_len: usize = 0;

    const f_eval: FnQjsEval = unsafe { @ptrFromInt(g_qjs.qjs_eval) };
    const f_free: FnQjsFreeStr = unsafe { @ptrFromInt(g_qjs.qjs_free_str) };

    const rc = unsafe {
        f_eval(
            handle,
            code.ptr,
            code.len,
            @ptrCast(cfname.asSlice().ptr),
            if (is_module) 1 else 0,
            if (as_json) 1 else 0,
            &val_ptr,
            &val_len,
            &err_ptr,
            &err_len,
        )
    };
    defer {
        if (vp := val_ptr) {
            unsafe { f_free(@intFromPtr(vp)); }
        }
        if (ep := err_ptr) {
            unsafe { f_free(@intFromPtr(ep)); }
        }
    }

    if (rc != 0) {
        if (ep := err_ptr) {
            out_err.appendSlice(ep[0..err_len]) catch {};
        }
        return false;
    }
    if (vp := val_ptr) {
        out_val.appendSlice(vp[0..val_len]) catch {};
    }
    return true;
}

const SWC_TS_OPTS: []const u8 =
    "{\"jsc\":{\"parser\":{\"syntax\":\"typescript\",\"tsx\":false},\"target\":\"es2022\"},\"sourceMaps\":false}";
const SWC_TSX_OPTS: []const u8 =
    "{\"jsc\":{\"parser\":{\"syntax\":\"typescript\",\"tsx\":true},\"target\":\"es2022\"},\"sourceMaps\":false}";
const SWC_JSX_OPTS: []const u8 =
    "{\"jsc\":{\"parser\":{\"syntax\":\"ecmascript\",\"jsx\":true},\"target\":\"es2022\"},\"sourceMaps\":false}";

pub fn swcTransform(
    alloc: std.mem.Allocator,
    code: []const u8,
    filename: []const u8,
    is_ts: bool,
    is_jsx: bool,
    out_code: *OwnedBytes,
    out_err: *OwnedBytes,
): bool {
    if (!ensureSwcLoaded(alloc)) {
        out_err.appendSlice("libcp_swc.so not available") catch {};
        return false;
    }
    const opts = if (is_ts && is_jsx) SWC_TSX_OPTS else if (is_ts) SWC_TS_OPTS else SWC_JSX_OPTS;

    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_map_ptr: ([*]u8)? = null;
    let out_map_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    const f_transform: FnSwcTransform = unsafe { @ptrFromInt(g_swc.swc_transform) };
    const f_free: FnSwcFree = unsafe { @ptrFromInt(g_swc.swc_free) };

    const rc = unsafe {
        f_transform(
            code.ptr,
            code.len,
            filename.ptr,
            filename.len,
            opts.ptr,
            opts.len,
            &out_code_ptr,
            &out_code_len,
            &out_map_ptr,
            &out_map_len,
            &out_err_ptr,
            &out_err_len,
        )
    };
    defer {
        unsafe {
            f_free(out_code_ptr, out_code_len);
            f_free(out_map_ptr, out_map_len);
            f_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            out_err.appendSlice(ep[0..out_err_len]) catch {};
        }
        return false;
    }
    if (cp := out_code_ptr) {
        out_code.appendSlice(cp[0..out_code_len]) catch return false;
    }
    return true;
}
