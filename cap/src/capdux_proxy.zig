const std = @import("std");
const builtin = @import("builtin");
const main_mod = @import("main.zig");
const manifest = @import("project/manifest.zig");

const capdux_bin_name = if (builtin.os.tag == .windows) "capdux.exe" else "capdux";

fn isUsableBinaryFile(path: []const u8) bool {
    if (path.len == 0) return false;
    if (path[0] == '/') {
        var f = std.Io.Dir.openFileAbsolute(main_mod.global_io, path, .{}) catch return false;
        defer f.close(main_mod.global_io);
        const st = f.stat(main_mod.global_io) catch return false;
        return st.kind != .directory;
    }
    const st = main_mod.fs_shim.cwd().statFile(path) catch return false;
    return st.kind != .directory;
}

fn findInPath(allocator: std.mem.Allocator, bin_name: []const u8) !?[]const u8 {
    const path_env = main_mod.global_env.get("PATH") orelse return null;
    const sep: u8 = if (builtin.os.tag == .windows) ';' else ':';
    var it = std.mem.splitScalar(u8, path_env, sep);
    while (it.next()) |dir| {
        if (dir.len == 0) continue;
        const cand = try std.Io.Dir.path.join(allocator, &[_][]const u8{ dir, bin_name });
        if (isUsableBinaryFile(cand)) {
            return cand;
        }
        allocator.free(cand);
    }
    return null;
}

/// Returns true if ./cap.json exists and declares `"type": "cap"` or `"type": "capdux"`.
pub fn isCapduxManifestInCwd(allocator: std.mem.Allocator) bool {
    const content = main_mod.fs_shim.cwd().readFileAlloc(allocator, "cap.json", 1024 * 1024) catch return false;
    defer allocator.free(content);
    var mf = manifest.Manifest.parse(allocator, content) catch return false;
    defer mf.deinit(allocator);
    return mf.effectiveProjectType().isCapdux();
}

/// Returns true if any non-option argument ends with `.cap`.
pub fn hasCapFileArg(args: []const []const u8) bool {
    for (args) |arg| {
        if (std.mem.startsWith(u8, arg, "-")) continue;
        if (std.mem.endsWith(u8, arg, ".cap")) return true;
    }
    return false;
}

/// Returns true if `-c`, `--cap`, or `--capdux` is present in build args.
pub fn hasCapBuildFlag(args: []const []const u8) bool {
    for (args) |arg| {
        if (std.mem.eql(u8, arg, "-c") or
            std.mem.eql(u8, arg, "--cap") or
            std.mem.eql(u8, arg, "--capdux"))
        {
            return true;
        }
    }
    return false;
}

/// Locate external `capdux` container runtime binary:
/// 1. CAPDUX_BIN environment variable
/// 2. Sibling `capdux` next to current `cap` binary (e.g. ~/.cap/bin/capdux)
/// 3. ~/.cap/bin/capdux
/// 4. PATH lookup
pub fn resolveCapduxBinary(allocator: std.mem.Allocator) !?[]const u8 {
    // 1. Environment variable override: CAPDUX_BIN
    if (main_mod.global_env.get("CAPDUX_BIN")) |custom_bin| {
        const trimmed = std.mem.trim(u8, custom_bin, " \t\r\n");
        if (trimmed.len > 0) {
            if (std.mem.indexOfScalar(u8, trimmed, '/') != null or std.mem.indexOfScalar(u8, trimmed, '\\') != null) {
                if (isUsableBinaryFile(trimmed)) {
                    return try allocator.dupe(u8, trimmed);
                }
                return null;
            }
            return try findInPath(allocator, trimmed);
        }
    }

    // 2. Sibling `capdux` in the same directory as current `cap` executable
    if (std.process.executableDirPathAlloc(main_mod.global_io, allocator)) |exe_dir| {
        defer allocator.free(exe_dir);
        const sibling = try std.Io.Dir.path.join(allocator, &[_][]const u8{ exe_dir, capdux_bin_name });
        if (isUsableBinaryFile(sibling)) {
            return sibling;
        }
        allocator.free(sibling);
    } else |_| {}

    // 3. Explicit ~/.cap/bin/capdux fallback
    if (main_mod.global_env.get("HOME")) |home_dir| {
        const trimmed_home = std.mem.trim(u8, home_dir, " \t\r\n");
        if (trimmed_home.len > 0) {
            const home_bin = try std.Io.Dir.path.join(allocator, &[_][]const u8{ trimmed_home, ".cap", "bin", capdux_bin_name });
            if (isUsableBinaryFile(home_bin)) {
                return home_bin;
            }
            allocator.free(home_bin);
        }
    }

    // 4. PATH lookup
    return try findInPath(allocator, capdux_bin_name);
}

fn printNotFoundAndExit() noreturn {
    std.debug.print(
        "Error: capdux container runtime not found. Install 'capdux' into ~/.cap/bin/capdux or ensure it is on your PATH.\n",
        .{},
    );
    std.process.exit(1);
}

/// Transparently proxy `cap <subcmd> <args...>` to external `capdux <subcmd> <args...>`.
pub fn proxy(allocator: std.mem.Allocator, subcmd: []const u8, args: []const []const u8) !void {
    const capdux_bin = (try resolveCapduxBinary(allocator)) orelse printNotFoundAndExit();
    defer allocator.free(capdux_bin);

    var argv: std.ArrayList([]const u8) = .empty;
    defer argv.deinit(allocator);
    try argv.append(allocator, capdux_bin);
    try argv.append(allocator, subcmd);
    for (args) |arg| {
        try argv.append(allocator, arg);
    }

    var child = std.process.spawn(main_mod.global_io, .{ .argv = argv.items }) catch |err| switch (err) {
        error.FileNotFound => printNotFoundAndExit(),
        else => return err,
    };
    const term = try child.wait(main_mod.global_io);
    switch (term) {
        .exited => |code| {
            if (code != 0) std.process.exit(code);
        },
        else => std.process.exit(1),
    }
}
