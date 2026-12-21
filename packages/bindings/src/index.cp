// Source: npm/bindings@1.5.0 (https://github.com/TooTallNate/node-bindings, MIT) | Upstream LOC: 221 -> CP LOC: 223 (100.9%)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { endsWith, startsWith } from "cap:ascii";

pub const BindingsError = error{ BindingsNotFound, ModuleRootNotFound, FileNameNotFound, InvalidFileUri, MalformedUri, OutOfMemory };

const TRY_0: [3][]const u8 = ["module_root", "build", "bindings"];
const TRY_1: [4][]const u8 = ["module_root", "build", "Debug", "bindings"];
const TRY_2: [4][]const u8 = ["module_root", "build", "Release", "bindings"];
const TRY_3: [4][]const u8 = ["module_root", "out", "Debug", "bindings"];
const TRY_4: [3][]const u8 = ["module_root", "Debug", "bindings"];
const TRY_5: [4][]const u8 = ["module_root", "out", "Release", "bindings"];
const TRY_6: [3][]const u8 = ["module_root", "Release", "bindings"];
const TRY_7: [4][]const u8 = ["module_root", "build", "default", "bindings"];
const TRY_8: [6][]const u8 = ["module_root", "compiled", "version", "platform", "arch", "bindings"];
const TRY_9: [5][]const u8 = ["module_root", "addon-build", "release", "install-root", "bindings"];
const TRY_10: [5][]const u8 = ["module_root", "addon-build", "debug", "install-root", "bindings"];
const TRY_11: [5][]const u8 = ["module_root", "addon-build", "default", "install-root", "bindings"];
const TRY_12: [5][]const u8 = ["module_root", "lib", "binding", "nodePreGyp", "bindings"];

pub const DEFAULT_TRY_PATHS: [13][]const []const u8 = [
    &TRY_0, &TRY_1, &TRY_2, &TRY_3, &TRY_4, &TRY_5, &TRY_6,
    &TRY_7, &TRY_8, &TRY_9, &TRY_10, &TRY_11, &TRY_12,
];

pub struct BindingsOptions {
    pub bindings: []const u8 = "bindings.node",
    pub module_root: ([]const u8)? = null,
    pub arrow: ([]const u8)? = null,
    pub compiled: ([]const u8)? = null,
    pub platform: []const u8 = "linux",
    pub arch: []const u8 = "x64",
    pub node_abi: []const u8 = "115",
    pub node_pre_gyp: ([]const u8)? = null,
    pub version: []const u8 = "20.0.0",
    pub path_only: bool = false,
    pub tries: ([]const []const []const u8)? = null,

    pub static fn fromName(name: []const u8): BindingsOptions {
        return BindingsOptions{ .bindings = name };
    }
}

pub struct BindingsResult {
    pub resolved_path: ([]u8)? = null,
    pub tries: [][]u8,
    pub arrow: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.resolved_path) unsafe { alloc.free(p); }
        for (t of _.tries) unsafe { alloc.free(t); }
        unsafe { alloc.free(_.tries); }
        unsafe { alloc.free(_.arrow); }
    }

    pub fn formatError(alloc: std.mem.Allocator): BindingsError![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("Could not locate the bindings file. Tried:\n") catch return BindingsError.OutOfMemory;
        for (i of 0.._.tries.len) {
            if (i > 0) out.appendByte('\n') catch return BindingsError.OutOfMemory;
            out.appendSlice(_.arrow) catch return BindingsError.OutOfMemory;
            out.appendSlice(_.tries[i]) catch return BindingsError.OutOfMemory;
        }
        return out.toOwnedSlice() catch return BindingsError.OutOfMemory;
    }
}

fn getEnv(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    return if (s.len > 0) s else null;
}

fn pathExists(p: []const u8): bool {
    const io = std.Io.Threaded.global_single_threaded.io();
    std.Io.Dir.cwd().access(io, p, .{}) catch return false;
    return true;
}

fn join2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): BindingsError![]u8 {
    const parts: [2][]const u8 = [a, b];
    return std.fs.path.join(alloc, &parts) catch return BindingsError.OutOfMemory;
}

pub fn ensureNodeExtension(alloc: std.mem.Allocator, name: []const u8): BindingsError![]u8 {
    if (endsWith(name, ".node")) return unsafe { alloc.dupe(u8, name) } catch return BindingsError.OutOfMemory;
    return std.fmt.allocPrint(alloc, "{s}.node", .{name}) catch return BindingsError.OutOfMemory;
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn decodeFileUri(alloc: std.mem.Allocator, uri: []const u8): BindingsError![]u8 {
    if (uri.len <= 7 || !startsWith(uri, "file://")) return BindingsError.InvalidFileUri;
    let rest = uri[7..];
    if (startsWith(rest, "localhost/")) rest = rest[9..];
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < rest.len) {
        if (rest[i] == '%') {
            if (i + 2 >= rest.len) return BindingsError.MalformedUri;
            const hi = hexVal(rest[i + 1]) ?? return BindingsError.MalformedUri;
            const lo = hexVal(rest[i + 2]) ?? return BindingsError.MalformedUri;
            out.appendByte((hi << 4) | lo) catch return BindingsError.OutOfMemory;
            i += 3;
        } else {
            out.appendByte(rest[i]) catch return BindingsError.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice() catch return BindingsError.OutOfMemory;
}

pub fn getFileName(alloc: std.mem.Allocator, stack_frames: []const []const u8, current_file: []const u8, calling_file: ([]const u8)?): BindingsError![]u8 {
    let found: ([]const u8)? = null;
    for (frame of stack_frames) {
        if (!std.mem.eql(u8, frame, current_file)) {
            if (cf := calling_file) {
                if (!std.mem.eql(u8, frame, cf)) { found = frame; break; }
            } else { found = frame; break; }
        }
    }
    const raw = found ?? return BindingsError.FileNameNotFound;
    if (startsWith(raw, "file://")) return decodeFileUri(alloc, raw);
    return unsafe { alloc.dupe(u8, raw) } catch return BindingsError.OutOfMemory;
}

pub fn getRoot(alloc: std.mem.Allocator, file: []const u8): BindingsError![]u8 {
    let dir = unsafe { alloc.dupe(u8, std.fs.path.dirname(file) orelse ".") } catch return BindingsError.OutOfMemory;
    errdefer { unsafe { alloc.free(dir); } }
    while (true) {
        if (std.mem.eql(u8, dir, ".")) {
            const io = std.Io.Threaded.global_single_threaded.io();
            const cwd_z = std.Io.Dir.cwd().realPathFileAlloc(io, ".", alloc) catch return BindingsError.ModuleRootNotFound;
            defer { unsafe { alloc.free(cwd_z); } }
            const cwd = unsafe { alloc.dupe(u8, cwd_z) } catch return BindingsError.OutOfMemory;
            unsafe { alloc.free(dir); }
            dir = cwd;
        }
        const pkg = try join2(alloc, dir, "package.json");
        const has_pkg = pathExists(pkg);
        unsafe { alloc.free(pkg); }
        if (has_pkg) return dir;
        const nm = try join2(alloc, dir, "node_modules");
        const has_nm = pathExists(nm);
        unsafe { alloc.free(nm); }
        if (has_nm) return dir;
        const parent = std.fs.path.dirname(dir) orelse return BindingsError.ModuleRootNotFound;
        if (std.mem.eql(u8, parent, dir)) return BindingsError.ModuleRootNotFound;
        const next_dir = unsafe { alloc.dupe(u8, parent) } catch return BindingsError.OutOfMemory;
        unsafe { alloc.free(dir); }
        dir = next_dir;
    }
}

fn substituteSegment(seg: []const u8, module_root: []const u8, bindings_name: []const u8, compiled: []const u8, version: []const u8, platform: []const u8, arch: []const u8, node_pre_gyp: []const u8): []const u8 {
    if (std.mem.eql(u8, seg, "module_root")) return module_root;
    if (std.mem.eql(u8, seg, "bindings")) return bindings_name;
    if (std.mem.eql(u8, seg, "compiled")) return compiled;
    if (std.mem.eql(u8, seg, "version")) return version;
    if (std.mem.eql(u8, seg, "platform")) return platform;
    if (std.mem.eql(u8, seg, "arch")) return arch;
    if (std.mem.eql(u8, seg, "nodePreGyp")) return node_pre_gyp;
    return seg;
}

pub fn resolveBindings(alloc: std.mem.Allocator, opts: BindingsOptions): BindingsError!BindingsResult {
    const root_str = opts.module_root ?? return BindingsError.ModuleRootNotFound;
    const arrow_src = opts.arrow ?? getEnv("NODE_BINDINGS_ARROW") ?? " → ";
    const compiled_src = opts.compiled ?? getEnv("NODE_BINDINGS_COMPILED_DIR") ?? "compiled";
    const bindings_name = try ensureNodeExtension(alloc, opts.bindings);
    defer { unsafe { alloc.free(bindings_name); } }
    const npg_owned = if (opts.node_pre_gyp == null) (std.fmt.allocPrint(alloc, "node-v{s}-{s}-{s}", .{ opts.node_abi, opts.platform, opts.arch }) catch return BindingsError.OutOfMemory) else null;
    defer if (npg := npg_owned) unsafe { alloc.free(npg); }
    const node_pre_gyp = opts.node_pre_gyp ?? npg_owned.?;

    const templates = opts.tries ?? &DEFAULT_TRY_PATHS;
    let tried: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (t of tried.items) unsafe { alloc.free(t); }
        tried.deinit(alloc);
    }

    let resolved: ([]u8)? = null;
    for (tpl of templates) {
        let segs = ManagedVec<[]const u8>.init(alloc);
        for (seg of tpl) {
            const sub = substituteSegment(seg, root_str, bindings_name, compiled_src, opts.version, opts.platform, opts.arch, node_pre_gyp);
            segs.push(sub) catch return BindingsError.OutOfMemory;
        }
        const candidate = std.fs.path.join(alloc, segs.items) catch return BindingsError.OutOfMemory;
        tried.append(alloc, candidate) catch { unsafe { alloc.free(candidate); } return BindingsError.OutOfMemory; };
        if (pathExists(candidate)) {
            resolved = unsafe { alloc.dupe(u8, candidate) } catch return BindingsError.OutOfMemory;
            break;
        }
    }

    const arrow_copy = unsafe { alloc.dupe(u8, arrow_src) } catch {
        if (r := resolved) unsafe { alloc.free(r); }
        return BindingsError.OutOfMemory;
    };
    const tries_slice = tried.toOwnedSlice(alloc) catch {
        if (r := resolved) unsafe { alloc.free(r); }
        unsafe { alloc.free(arrow_copy); }
        return BindingsError.OutOfMemory;
    };
    return BindingsResult{ .resolved_path = resolved, .tries = tries_slice, .arrow = arrow_copy };
}

pub fn bindings(alloc: std.mem.Allocator, opts: BindingsOptions): BindingsError![]u8 {
    let res = try resolveBindings(alloc, opts);
    defer res.deinit(alloc);
    const found = res.resolved_path ?? return BindingsError.BindingsNotFound;
    return unsafe { alloc.dupe(u8, found) } catch return BindingsError.OutOfMemory;
}
