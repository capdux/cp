// Cargo / Cap binary discovery helpers for CLI integration testing.
// Mirrors crates.io/assert_cmd/src/cargo.rs.

const std = @import("std");
import { exists, isDirectory } from "cap:fs";
import { Command } from "./cmd.cp";

/// Error kinds returned when locating a compiled workspace/package binary.
pub enum CargoErrorKind: u8 {
    binary_not_found,
    env_not_set,
    invalid_path,
    build_failed,
    io_error,
}

/// Error returned when a binary cannot be located or prepared.
pub struct CargoError {
    kind: CargoErrorKind,
    binary_name: []u8,
    message: []u8,

    pub static fn init(alloc: std.mem.Allocator, kind: CargoErrorKind, binary_name: []const u8, message: []const u8): !CargoError {
        const name_copy = try alloc.dupe(u8, binary_name);
        errdefer alloc.free(name_copy);
        const msg_copy = try alloc.dupe(u8, message);
        return CargoError {
            kind: kind,
            binary_name: name_copy,
            message: msg_copy,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.binary_name.len > 0) {
            alloc.free(_.binary_name);
            _.binary_name = &.{};
        }
        if (_.message.len > 0) {
            alloc.free(_.message);
            _.message = &.{};
        }
    }

    pub fn errorKind(): CargoErrorKind {
        return _.kind;
    }

    pub fn name(): []const u8 {
        return _.binary_name;
    }

    pub fn detail(): []const u8 {
        return _.message;
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "CargoError(");
        try out.appendSlice(alloc, _.binary_name);
        try out.appendSlice(alloc, "): ");
        try out.appendSlice(alloc, _.message);
        return try out.toOwnedSlice(alloc);
    }
}

/// Executable suffix for the current target platform (".exe" on Windows, "" elsewhere).
pub fn exeSuffix(): []const u8 {
    return "";
}

/// Check `CARGO_BIN_EXE_<name>` environment variable first (standard Cargo test convention).
pub fn envBinExe(alloc: std.mem.Allocator, bin_name: []const u8): !([]u8)? {
    let key_buf = std.ArrayListUnmanaged(u8).empty;
    defer key_buf.deinit(alloc);
    try key_buf.appendSlice(alloc, "CARGO_BIN_EXE_");
    try key_buf.appendSlice(alloc, bin_name);
    try key_buf.append(alloc, 0);
    const key_z: [:0]const u8 = key_buf.items[0..key_buf.items.len - 1 :0];
    if (p := std.c.getenv(key_z.ptr)) {
        const val = std.mem.span(p);
        if (val.len > 0) {
            return try alloc.dupe(u8, val);
        }
    }
    return null;
}

/// Resolve the target directory from `CARGO_TARGET_DIR` or default `"target"`.
pub fn targetDir(alloc: std.mem.Allocator): ![]u8 {
    if (p := std.c.getenv("CARGO_TARGET_DIR")) {
        const val = std.mem.span(p);
        if (val.len > 0) {
            return try alloc.dupe(u8, val);
        }
    }
    return try alloc.dupe(u8, "target");
}

/// Join two path segments cleanly with '/'.
pub fn joinPath2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    if (a.len == 0) {
        return try alloc.dupe(u8, b);
    }
    if (b.len == 0) {
        return try alloc.dupe(u8, a);
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, a);
    if (a[a.len - 1] != '/' and b[0] != '/') {
        try out.append(alloc, '/');
    } else if (a[a.len - 1] == '/' and b[0] == '/') {
        try out.appendSlice(alloc, b[1..]);
        return try out.toOwnedSlice(alloc);
    }
    try out.appendSlice(alloc, b);
    return try out.toOwnedSlice(alloc);
}

/// Join three path segments cleanly with '/'.
pub fn joinPath3(alloc: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): ![]u8 {
    const ab = try joinPath2(alloc, a, b);
    defer alloc.free(ab);
    return try joinPath2(alloc, ab, c);
}

/// Return the parent directory of a path, or null if at root.
pub fn parentDir(path: []const u8): ([]const u8)? {
    if (path.len == 0) {
        return null;
    }
    let end = path.len;
    while (end > 1 and path[end - 1] == '/') {
        end -= 1;
    }
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') {
            if (i == 0) {
                return "/";
            }
            return path[0..i];
        }
    }
    return null;
}

/// Extract the file name (basename) from a path.
pub fn fileName(path: []const u8): []const u8 {
    if (path.len == 0) {
        return "";
    }
    let end = path.len;
    while (end > 1 and path[end - 1] == '/') {
        end -= 1;
    }
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') {
            return path[i + 1..end];
        }
    }
    return path[0..end];
}

/// Build the full binary filename with platform executable suffix.
pub fn binFileName(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
    const suffix = exeSuffix();
    if (suffix.len == 0) {
        return try alloc.dupe(u8, name);
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, name);
    try out.appendSlice(alloc, suffix);
    return try out.toOwnedSlice(alloc);
}

/// Locate a compiled binary by name:
/// 1. Check `CARGO_BIN_EXE_<name>` environment variable.
/// 2. Search `<target_dir>/debug/<name>` and `<target_dir>/release/<name>`.
/// 3. Search `bin/<name>` (Cap package layout).
/// 4. Fallback to `<target_dir>/debug/<name>` even if not yet built (mirrors `assert_cmd::cargo::cargo_bin`).
pub fn cargoBin(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
    if (env_path := try envBinExe(alloc, name)) {
        return env_path;
    }

    const bin_file = try binFileName(alloc, name);
    defer alloc.free(bin_file);

    const tdir = try targetDir(alloc);
    defer alloc.free(tdir);

    const debug_path = try joinPath3(alloc, tdir, "debug", bin_file);
    if (exists(debug_path) and !isDirectory(debug_path)) {
        return debug_path;
    }

    const release_path = try joinPath3(alloc, tdir, "release", bin_file);
    if (exists(release_path) and !isDirectory(release_path)) {
        alloc.free(debug_path);
        return release_path;
    }
    alloc.free(release_path);

    const cap_bin_path = try joinPath2(alloc, "bin", bin_file);
    if (exists(cap_bin_path) and !isDirectory(cap_bin_path)) {
        alloc.free(debug_path);
        return cap_bin_path;
    }
    alloc.free(cap_bin_path);

    return debug_path;
}

/// Result wrapper for `cargoBinChecked` returning either a path or a `CargoError`.
pub struct CargoBinResult {
    path: ([]u8)?,
    err: CargoError?,

    pub fn isOk(): bool {
        return _.path != null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }

    pub fn unwrapPath(): ([]const u8)? {
        if (p := _.path) {
            return p;
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.path) {
            alloc.free(p);
            _.path = null;
        }
        if (_.err != null) {
            _.err.?.deinit(alloc);
            _.err = null;
        }
    }
}

/// Locate a binary and verify it exists on disk, returning a CargoError if missing.
pub fn cargoBinChecked(alloc: std.mem.Allocator, name: []const u8): !CargoBinResult {
    if (name.len == 0) {
        const e = try CargoError.init(alloc, CargoErrorKind.invalid_path, name, "binary name must not be empty");
        return CargoBinResult { path: null, err: e };
    }
    const candidate = try cargoBin(alloc, name);
    if (exists(candidate) and !isDirectory(candidate)) {
        return CargoBinResult { path: candidate, err: null };
    }
    alloc.free(candidate);

    const e = try CargoError.init(alloc, CargoErrorKind.binary_not_found, name, "compiled binary not found in CARGO_BIN_EXE, target/debug, target/release, or bin/");
    return CargoBinResult { path: null, err: e };
}

/// Locate a binary in a specific search directory list.
pub fn resolveBinaryInDirs(alloc: std.mem.Allocator, name: []const u8, dirs: []const []const u8): !([]u8)? {
    const bin_file = try binFileName(alloc, name);
    defer alloc.free(bin_file);

    let i: usize = 0;
    while (i < dirs.len) {
        const candidate = try joinPath2(alloc, dirs[i], bin_file);
        if (exists(candidate) and !isDirectory(candidate)) {
            return candidate;
        }
        alloc.free(candidate);
        i += 1;
    }
    return null;
}

/// Create a `Command` configured to execute the named Cargo/Cap binary.
pub fn cargoBinCmd(alloc: std.mem.Allocator, name: []const u8): !Command {
    const path = try cargoBin(alloc, name);
    defer alloc.free(path);
    return try Command.init(alloc, path);
}

/// Search upward from `start_dir` for a workspace manifest (`Cargo.toml` or `cap.json`).
pub fn findManifestDir(alloc: std.mem.Allocator, start_dir: []const u8): !([]u8)? {
    let cur = start_dir;
    let depth: usize = 0;
    while (depth < 64) {
        const cap_manifest = try joinPath2(alloc, cur, "cap.json");
        const has_cap = exists(cap_manifest);
        alloc.free(cap_manifest);
        if (has_cap) {
            return try alloc.dupe(u8, cur);
        }

        const cargo_manifest = try joinPath2(alloc, cur, "Cargo.toml");
        const has_cargo = exists(cargo_manifest);
        alloc.free(cargo_manifest);
        if (has_cargo) {
            return try alloc.dupe(u8, cur);
        }

        if (p := parentDir(cur)) {
            if (std.mem.eql(u8, p, cur)) {
                break;
            }
            cur = p;
        } else {
            break;
        }
        depth += 1;
    }
    return null;
}
