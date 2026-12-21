// Source: crates.io/scratch@1.0.9 (https://github.com/dtolnay/scratch, MIT OR Apache-2.0) | Upstream LOC: 123 -> CP LOC: 130 (105.7%)
//
// scratch — Build-time shared temporary scratch directory manager.
//
// Exposes a compile-time / build-time temporary directory shareable by multiple
// packages in a build graph and erased on clean.
// Ported 1:1 from `scratch` v1.0.9 (`src/lib.rs`).

const std = @import("std");
import { joinPosix } from "cap:path";

/// Default fallback base directory when `OUT_DIR`, `CAP_SCRATCH_DIR`, and `TMPDIR` are unset.
pub const DEFAULT_BASE_DIR: string = "/tmp/cap-scratch";

/// Default advisory lock file name recommended by upstream `scratch` docs.
pub const LOCK_FILE_NAME: string = ".lock";

/// Error set for scratch directory path construction.
pub enum ScratchError {
    BufferTooSmall,
    InvalidPath,
}

/// Read an environment variable as a CP slice, returning `null` if unset or empty.
fn getEnvSlice(key: [:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    if (s.len == 0) {
        return null;
    }
    return s;
}

/// Resolve the base directory used by `scratch::path`.
///
/// Resolution order:
/// 1. `OUT_DIR` (matches upstream `env!("OUT_DIR")`)
/// 2. `CAP_SCRATCH_DIR` (CP build-graph override)
/// 3. `TMPDIR` (POSIX temporary directory)
/// 4. `DEFAULT_BASE_DIR` (`"/tmp/cap-scratch"`)
pub fn resolveBaseDir(): string {
    if (v := getEnvSlice("OUT_DIR")) {
        return v;
    }
    if (v := getEnvSlice("CAP_SCRATCH_DIR")) {
        return v;
    }
    if (v := getEnvSlice("TMPDIR")) {
        return v;
    }
    return DEFAULT_BASE_DIR;
}

/// Best-effort single-directory creation matching upstream `let _ = fs::create_dir(&p);`.
fn createDirBestEffort(dir_path: string) {
    if (dir_path.len == 0 || dir_path.len >= 4095) {
        return;
    }
    let zbuf: [4096]u8 = undefined;
    @memcpy(zbuf[0..dir_path.len], dir_path);
    zbuf[dir_path.len] = 0;
    unsafe {
        const path_z: [*:0]const u8 = @ptrCast(&zbuf[0]);
        * = std.c.mkdir(path_z, 0o755);
    }
}

/// Ensure parent prefixes and target directory exist (best-effort `mkdir -p`).
fn ensureDirTree(dir_path: string) {
    if (dir_path.len == 0) {
        return;
    }
    let i: usize = 1;
    while (i < dir_path.len) {
        if (dir_path[i] == '/') {
            createDirBestEffort(dir_path[0..i]);
        }
        i += 1;
    }
    createDirBestEffort(dir_path);
}

/// Check whether `dir_path` currently exists on the filesystem.
pub fn dirExists(dir_path: string): bool {
    if (dir_path.len == 0 || dir_path.len >= 4095) {
        return false;
    }
    let zbuf: [4096]u8 = undefined;
    @memcpy(zbuf[0..dir_path.len], dir_path);
    zbuf[dir_path.len] = 0;
    return unsafe {
        const path_z: [*:0]const u8 = @ptrCast(&zbuf[0]);
        std.c.access(path_z, 0) == 0
    };
}

/// Join `base` and `suffix`, create the scratch directory if needed, and return an owned path.
pub fn pathWithBase(alloc: std.mem.Allocator, base: string, suffix: string): ![]u8 {
    let parts: [2][]const u8 = [base, suffix];
    let buf: [4096]u8 = undefined;
    const joined = joinPosix(&parts, &buf);
    ensureDirTree(joined);
    return try unsafe { alloc.dupe(u8, joined) };
}

/// Primary upstream API: `scratch::path(suffix)`.
///
/// Joins the resolved base directory (`OUT_DIR` / `CAP_SCRATCH_DIR` / `TMPDIR`) with
/// `suffix`, creates the directory if it does not yet exist, and returns the owned path.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn path(alloc: std.mem.Allocator, suffix: string): ![]u8 {
    const base = resolveBaseDir();
    return try pathWithBase(alloc, base, suffix);
}

/// Return the path to the `.lock` advisory lock file inside `scratch::pathWithBase(base, suffix)`.
pub fn lockFilePathWithBase(alloc: std.mem.Allocator, base: string, suffix: string): ![]u8 {
    const dir = try pathWithBase(alloc, base, suffix);
    defer { unsafe { alloc.free(dir); } }
    let parts: [2][]const u8 = [dir, LOCK_FILE_NAME];
    let buf: [4096]u8 = undefined;
    const joined = joinPosix(&parts, &buf);
    return try unsafe { alloc.dupe(u8, joined) };
}

/// Return the path to the `.lock` advisory lock file inside `scratch::path(suffix)`.
pub fn lockFilePath(alloc: std.mem.Allocator, suffix: string): ![]u8 {
    const base = resolveBaseDir();
    return try lockFilePathWithBase(alloc, base, suffix);
}
