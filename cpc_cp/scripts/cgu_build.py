#!/usr/bin/env python3
"""
cpc_cp/scripts/cgu_build.py
Multi-CGU Parallel Object Builder & Content-Hash Cache for Self-Hosted `cpc_cp`.

Splits `cpc_cp` into 5 independent Zig compilation units (`.o`) along clean CLI
subcommand boundaries, compiles changed units in parallel with CPU-affinity
pinning (safe under systemd TasksMax=128), caches unchanged `.o` files by
transitive `@import` SHA-256, and links them with a thin `cgu_main.zig` driver.
"""

import concurrent.futures
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time

IMPORT_RE = re.compile(r'@import\("([^"]+)"\)')

COMMON_HELPERS = """
const std = @import("std");
const __cp_rt = @import("__cp_runtime.zig");
const cli = @import("src/cli.zig");
const cli_ext = @import("src/cli_ext.zig");
const col = @import("_lib/col/index.zig");

fn initIo(io_ptr: *const anyopaque) void {
    __cp_rt.global_io = @as(*const std.Io, @ptrCast(@alignCast(io_ptr))).*;
}

fn makeCursor(raw_ptr: [*]const u8, raw_len: usize, pos: usize) cli.ArgsCursor {
    const alloc = std.heap.c_allocator;
    var ob = col.OwnedBytes.init(alloc);
    ob.appendSlice(raw_ptr[0..raw_len]) catch {};
    return cli.ArgsCursor{ .raw = ob, .pos = pos };
}

fn collectRest(alloc: std.mem.Allocator, args: *cli.ArgsCursor) col.ManagedVec([]const u8) {
    var rest = col.ManagedVec([]const u8).init(alloc);
    while (args.next()) |tok| {
        rest.push(tok) catch break;
    }
    return rest;
}
"""

CLI_ONLY_HELPER = """
const std = @import("std");
const __cp_rt = @import("__cp_runtime.zig");
const cli = @import("src/cli.zig");
const col = @import("_lib/col/index.zig");

fn initIo(io_ptr: *const anyopaque) void {
    __cp_rt.global_io = @as(*const std.Io, @ptrCast(@alignCast(io_ptr))).*;
}

fn makeCursor(raw_ptr: [*]const u8, raw_len: usize, pos: usize) cli.ArgsCursor {
    const alloc = std.heap.c_allocator;
    var ob = col.OwnedBytes.init(alloc);
    ob.appendSlice(raw_ptr[0..raw_len]) catch {};
    return cli.ArgsCursor{ .raw = ob, .pos = pos };
}
"""

CGU_SOURCES = {
    "cgu_compile": CLI_ONLY_HELPER + """
export fn cpc_cgu_compile(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdCompile(alloc, &args);
}
""",
    "cgu_migrate": COMMON_HELPERS + """
export fn cpc_cgu_migrate(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    var rest = collectRest(alloc, &args);
    defer rest.deinit();
    const rc = cli_ext.cmdMigrate(alloc, rest.asSlice()) catch 1;
    return @intCast(rc);
}
""",
    "cgu_server": COMMON_HELPERS + """
export fn cpc_cgu_lsp(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    var rest = collectRest(alloc, &args);
    defer rest.deinit();
    const rc = cli_ext.cmdLsp(alloc, rest.asSlice()) catch 1;
    return @intCast(rc);
}
export fn cpc_cgu_mcp(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    var rest = collectRest(alloc, &args);
    defer rest.deinit();
    const rc = cli_ext.cmdMcp(alloc, rest.asSlice()) catch 1;
    return @intCast(rc);
}
export fn cpc_cgu_map(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdMap(alloc, &args);
}
export fn cpc_cgu_show(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdShow(alloc, &args);
}
export fn cpc_cgu_affected(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdAffected(alloc, &args);
}
export fn cpc_cgu_daemon(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdDaemon(alloc, &args);
}
""",
    "cgu_check": CLI_ONLY_HELPER + """
export fn cpc_cgu_check(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdCheck(alloc, &args);
}
export fn cpc_cgu_fix(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdFix(alloc, &args);
}
export fn cpc_cgu_batch_check(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdBatchCheck(alloc, &args);
}
""",
    "cgu_tools": CLI_ONLY_HELPER + """
export fn cpc_cgu_brief(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdBrief(alloc, &args);
}
export fn cpc_cgu_fmt(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdFmt(alloc, &args);
}
export fn cpc_cgu_dcp(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdDcp(alloc, &args);
}
export fn cpc_cgu_deadcode(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdDeadcode(alloc, &args);
}
export fn cpc_cgu_demangle(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdDemangle(alloc, &args);
}
export fn cpc_cgu_dump(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdDump(alloc, &args);
}
export fn cpc_cgu_lex(io_ptr: *const anyopaque, raw_ptr: [*]const u8, raw_len: usize, pos: usize) callconv(.c) c_int {
    initIo(io_ptr);
    const alloc = std.heap.c_allocator;
    var args = makeCursor(raw_ptr, raw_len, pos);
    defer args.raw.deinit();
    return cli.cmdLex(alloc, &args);
}
""",
}

# Explicit file-set filters for accurate per-CGU content hashing (in addition to
# shared root files) so editing e.g. `src/codegen/*` does NOT invalidate `cgu_migrate`.
CGU_EXCLUDE_PREFIXES = {
    "cgu_compile": ("src/migrate/", "src/lsp.zig", "src/mcp.zig", "src/symgraph", "src/daemon.zig", "src/formatter.zig", "src/brief.zig"),
    "cgu_migrate": ("src/codegen/", "src/lsp.zig", "src/mcp.zig", "src/symgraph", "src/daemon.zig", "src/modular"),
    "cgu_server": ("src/codegen/", "src/migrate/", "src/modular"),
    "cgu_check": ("src/codegen/", "src/migrate/", "src/lsp.zig", "src/mcp.zig", "src/symgraph", "src/modular"),
    "cgu_tools": ("src/codegen/", "src/migrate/", "src/lsp.zig", "src/mcp.zig", "src/symgraph", "src/daemon.zig", "src/modular"),
}

MAIN_ZIG = """
const std = @import("std");
const __cp_rt = @import("__cp_runtime.zig");
const cli = @import("src/cli.zig");
const cli_ext = @import("src/cli_ext.zig");
const col = @import("_lib/col/index.zig");

pub const CPC_CP_VERSION = "1.0.0-selfhost";

extern "c" fn exit(status: c_int) callconv(.c) noreturn;
extern fn cpc_cgu_compile(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_migrate(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_lsp(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_mcp(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_map(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_show(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_affected(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_daemon(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_check(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_fix(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_batch_check(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_brief(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_fmt(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_dcp(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_deadcode(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_demangle(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_dump(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;
extern fn cpc_cgu_lex(*const anyopaque, [*]const u8, usize, usize) callconv(.c) c_int;

fn printUsage() void {
    cli.printlnOut("cpc_cp v" ++ CPC_CP_VERSION ++ " — Self-Hosted Pure-CP Compiler (100% Parity: Lexer + Parser + Sema + Codegen + Modular + LSP/MCP + Migrate)");
    cli.printlnOut("Usage:");
    cli.printlnOut("  cpc_cp [compile] [--lib] [-o out.zig] [--emit-dir dir] [--force] [-I inc]");
    cli.printlnOut("         [--beam|--nest] [--fuzz] [--fuzz-target name] [--workers spec] [--profile name] <input.cp>");
    cli.printlnOut("  cpc_cp check [--brief] [--json] [--max N] [--strict] [--strict-raii] [--fix]");
    cli.printlnOut("               [--caps csv] [--deny-ffi] [--deny-unsafe] [--no-manifest-caps] [--inc] <file.cp>");
    cli.printlnOut("  cpc_cp fix [--brief] [--json] <file.cp>");
    cli.printlnOut("  cpc_cp brief [-n N] [--zig path] [--require-backup] [--keep-zig] [--dead] [--strict-raii] <files...>");
    cli.printlnOut("  cpc_cp fmt [--check] [--stdout] <files...>");
    cli.printlnOut("  cpc_cp dcp|emit-types [-o out.d.cp] <file.cp>");
    cli.printlnOut("  cpc_cp map [--docs] [--sig pat] [--json] [path]");
    cli.printlnOut("  cpc_cp show [--root dir] [--callers] [--docs] [--expanded] [--json] <symbol>");
    cli.printlnOut("  cpc_cp affected [--root dir] --changed <csv> [--tests <csv>] [--json]");
    cli.printlnOut("  cpc_cp daemon [--socket path] [--idle-timeout N] [--status] [--stop]");
    cli.printlnOut("  cpc_cp deadcode [paths...]");
    cli.printlnOut("  cpc_cp demangle [-m map.zig.map] [trace_file]");
    cli_ext.printExtendedHelp();
    cli.printlnOut("  cpc_cp dump <file.cp> | lex [-v] <file.cp> | batch-check [--strict] [--strict-raii] <files...>");
    cli.printlnOut("  cpc_cp version | help");
}

fn resolveMainStackSize() usize {
    const default_mb: usize = 256;
    if (std.c.getenv("CPC_STACK_MB")) |cstr| {
        const s = std.mem.span(cstr);
        if (std.fmt.parseInt(usize, s, 10) catch null) |mb| {
            if (mb >= 8 and mb <= 1024) return mb * 1024 * 1024;
        }
    }
    return default_mb * 1024 * 1024;
}

fn runMainDispatch(io_ptr: *const anyopaque, out_exit_code: *c_int) void {
    const alloc = std.heap.c_allocator;
    var exit_code: c_int = 0;

    const cmdline_raw = cli.readProcCmdline(alloc);
    var args = cli.ArgsCursor{ .raw = cmdline_raw, .pos = 0 };
    defer args.raw.deinit();
    _ = args.next();
    const after_prog_pos = args.pos;
    const cmd_opt = args.next();
    const raw_slice = args.raw.asSlice();
    const raw_ptr = raw_slice.ptr;
    const raw_len = raw_slice.len;

    if (cmd_opt == null) {
        printUsage();
    } else {
        const cmd = cmd_opt.?;
        if (std.mem.eql(u8, cmd, "version") or std.mem.eql(u8, cmd, "--version") or std.mem.eql(u8, cmd, "-V")) {
            cli.printlnOut("cpc_cp " ++ CPC_CP_VERSION);
        } else if (std.mem.eql(u8, cmd, "help") or std.mem.eql(u8, cmd, "--help") or std.mem.eql(u8, cmd, "-h")) {
            printUsage();
        } else if (std.mem.eql(u8, cmd, "compile")) {
            exit_code = cpc_cgu_compile(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "check")) {
            exit_code = cpc_cgu_check(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "fix")) {
            exit_code = cpc_cgu_fix(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "brief")) {
            exit_code = cpc_cgu_brief(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "fmt")) {
            exit_code = cpc_cgu_fmt(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "dcp") or std.mem.eql(u8, cmd, "emit-types")) {
            exit_code = cpc_cgu_dcp(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "map")) {
            exit_code = cpc_cgu_map(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "show")) {
            exit_code = cpc_cgu_show(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "affected")) {
            exit_code = cpc_cgu_affected(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "daemon")) {
            exit_code = cpc_cgu_daemon(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "deadcode")) {
            exit_code = cpc_cgu_deadcode(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "demangle")) {
            exit_code = cpc_cgu_demangle(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "lsp")) {
            exit_code = cpc_cgu_lsp(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "mcp")) {
            exit_code = cpc_cgu_mcp(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "migrate") or std.mem.eql(u8, cmd, "from")) {
            exit_code = cpc_cgu_migrate(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "dump")) {
            exit_code = cpc_cgu_dump(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "lex")) {
            exit_code = cpc_cgu_lex(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.eql(u8, cmd, "batch-check")) {
            exit_code = cpc_cgu_batch_check(io_ptr, raw_ptr, raw_len, args.pos);
        } else if (std.mem.startsWith(u8, cmd, "-") or std.mem.endsWith(u8, cmd, ".cp")) {
            exit_code = cpc_cgu_compile(io_ptr, raw_ptr, raw_len, after_prog_pos);
        } else {
            var msg = col.OwnedBytes.init(alloc);
            defer msg.deinit();
            msg.appendFmt("error: unknown subcommand '{s}' (run 'cpc_cp help')", .{cmd}) catch {};
            cli.printlnErr(msg.asSlice());
            exit_code = 2;
        }
    }

    out_exit_code.* = exit_code;
}

pub fn main(init: std.process.Init) !void {
    __cp_rt.global_io = init.io;
    const io_copy: std.Io = init.io;
    const io_ptr: *const anyopaque = @ptrCast(&io_copy);
    var exit_code: c_int = 0;
    const stack_size = resolveMainStackSize();
    if (std.Thread.spawn(.{ .stack_size = stack_size }, runMainDispatch, .{ io_ptr, &exit_code }) catch null) |th| {
        th.join();
    } else {
        runMainDispatch(io_ptr, &exit_code);
    }
    if (exit_code != 0) exit(exit_code);
}
"""


def write_if_changed(path: str, content: str) -> None:
    if os.path.exists(path):
        with open(path, "r") as f:
            if f.read() == content:
                return
    with open(path, "w") as f:
        f.write(content)


def compute_cgu_hash(emit_dir: str, name: str, wrapper_src: str, opt_mode: str, zig_ver: str) -> str:
    h = hashlib.sha256()
    h.update(f"cgu={name};opt={opt_mode};zig={zig_ver}\n".encode())
    h.update(wrapper_src.encode())
    excludes = CGU_EXCLUDE_PREFIXES.get(name, ())
    zig_files = []
    for root, _, files in os.walk(emit_dir):
        for fn in files:
            if not fn.endswith(".zig"):
                continue
            full = os.path.join(root, fn)
            rel = os.path.relpath(full, emit_dir)
            if rel.startswith("__cgu_") or rel == "__cp_entry.zig":
                continue
            if any(rel.startswith(p) for p in excludes):
                continue
            zig_files.append((rel, full))
    zig_files.sort()
    for rel, full in zig_files:
        h.update(rel.encode())
        h.update(b"\0")
        with open(full, "rb") as f:
            h.update(f.read())
        h.update(b"\0")
    return h.hexdigest()[:24]


def main() -> int:
    if len(sys.argv) != 6:
        print("Usage: cgu_build.py <zig_bin> <emit_dir> <opt_mode> <out_bin> <zig_cache_dir>", file=sys.stderr)
        return 2

    zig_bin, emit_dir, opt_mode, out_bin, zig_cache_dir = sys.argv[1:6]
    zig_ver = subprocess.check_output([zig_bin, "version"], text=True).strip()
    cgu_obj_dir = os.path.join(emit_dir, ".cgu-obj", opt_mode)
    os.makedirs(cgu_obj_dir, exist_ok=True)

    has_taskset = shutil.which("taskset") is not None
    ncpu = os.cpu_count() or 4

    for name, src in CGU_SOURCES.items():
        write_if_changed(os.path.join(emit_dir, f"__cgu_{name}.zig"), src)
    write_if_changed(os.path.join(emit_dir, "__cgu_main.zig"), MAIN_ZIG)

    def build_one(idx: int, name: str):
        t0 = time.time()
        digest = compute_cgu_hash(emit_dir, name, CGU_SOURCES[name], opt_mode, zig_ver)
        obj_path = os.path.join(cgu_obj_dir, f"{name}_{digest}.o")
        if os.path.exists(obj_path) and os.path.getsize(obj_path) > 0:
            return name, 0.0, os.path.getsize(obj_path), obj_path, True

        # Clean stale objects for this CGU
        for old in os.listdir(cgu_obj_dir):
            if old.startswith(f"{name}_") and old.endswith(".o"):
                try:
                    os.remove(os.path.join(cgu_obj_dir, old))
                except OSError:
                    pass

        tmp_obj = f"{obj_path}.tmp.{os.getpid()}"
        local_cache = os.path.join(cgu_obj_dir, f"cache_{name}")
        cmd = [
            zig_bin, "build-obj",
            os.path.join(emit_dir, f"__cgu_{name}.zig"),
            "-lc", "-O", opt_mode, "-fstrip",
            f"-femit-bin={tmp_obj}",
            "--cache-dir", local_cache,
            "--global-cache-dir", zig_cache_dir,
        ]
        if has_taskset and ncpu >= 4:
            stride = max(2, min(4, ncpu // max(1, len(CGU_SOURCES))))
            start = (idx * stride) % ncpu
            end = min(ncpu - 1, start + stride - 1)
            cmd = ["taskset", "-c", f"{start}-{end}"] + cmd

        r = subprocess.run(cmd, capture_output=True, text=True)
        dt = time.time() - t0
        if r.returncode != 0:
            if os.path.exists(tmp_obj):
                os.remove(tmp_obj)
            raise RuntimeError(f"CGU {name} failed ({dt:.1f}s):\n{r.stderr[:2000]}")
        os.replace(tmp_obj, obj_path)
        return name, dt, os.path.getsize(obj_path), obj_path, False

    t_all = time.time()
    objs = []
    cached_cnt = 0
    rebuilt_cnt = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=len(CGU_SOURCES)) as ex:
        futs = [ex.submit(build_one, i, n) for i, n in enumerate(CGU_SOURCES.keys())]
        for f in concurrent.futures.as_completed(futs):
            name, dt, sz, obj_path, cached = f.result()
            if cached:
                cached_cnt += 1
                print(f"      [CGU] {name:<12} CACHED ({sz/1024/1024:.2f} MB)", flush=True)
            else:
                rebuilt_cnt += 1
                print(f"      [CGU] {name:<12} {dt:5.1f}s ({sz/1024/1024:.2f} MB)", flush=True)
            objs.append(obj_path)

    t_link0 = time.time()
    tmp_bin = f"{out_bin}.tmp.{os.getpid()}"
    link_cmd = [
        zig_bin, "build-exe",
        os.path.join(emit_dir, "__cgu_main.zig"),
        *sorted(objs),
        "-lc", "-O", opt_mode, "-fstrip",
        f"-femit-bin={tmp_bin}",
        "--cache-dir", os.path.join(cgu_obj_dir, "cache_main"),
        "--global-cache-dir", zig_cache_dir,
    ]
    if has_taskset and ncpu >= 8:
        link_cmd = ["taskset", "-c", "0-7"] + link_cmd

    r = subprocess.run(link_cmd, capture_output=True, text=True)
    t_link = time.time() - t_link0
    if r.returncode != 0:
        if os.path.exists(tmp_bin):
            os.remove(tmp_bin)
        print(f"[ERROR] CGU link failed ({t_link:.1f}s):\n{r.stderr[:2000]}", file=sys.stderr)
        return 1

    os.replace(tmp_bin, out_bin)
    t_total = time.time() - t_all
    print(
        f"      [CGU] link={t_link:.1f}s total={t_total:.1f}s "
        f"(rebuilt={rebuilt_cnt}, cached={cached_cnt}, bin={os.path.getsize(out_bin)/1024/1024:.2f} MB)",
        flush=True,
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
