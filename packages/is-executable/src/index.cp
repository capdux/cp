// Source: crates.io/is_executable@1.0.6 (https://github.com/fitzgen/is_executable, MIT OR Apache-2.0) | Upstream LOC: 136 -> CP LOC: 137 (100.7%)
const std = @import("std");
const builtin = @import("builtin");
import { eqIgnoreCase, rfindByte } from "cap:ascii";
import { exists } from "cap:fs";

/// Returns `true` if there is a regular file at the given path and it is
/// executable. Returns `false` otherwise.
pub fn is_executable(path: []const u8): bool {
    const ext = PathRef.new(path);
    return ext.is_executable();
}

/// CamelCase alias for `is_executable`.
pub fn isExecutable(path: []const u8): bool {
    return is_executable(path);
}

/// An extension trait for path types providing an `is_executable` method.
pub trait IsExecutable {
    fn is_executable(): bool;
}

/// Lightweight path wrapper implementing `IsExecutable`.
pub struct PathRef {
    pub path: []const u8,

    pub static fn new(path: []const u8): PathRef {
        return PathRef { path: path };
    }

    pub fn is_executable(): bool {
        if (builtin.os.tag == .wasi or builtin.cpu.arch.isWasm()) {
            return wasmIsExecutable(_.path);
        }
        if (builtin.os.tag == .windows) {
            return windowsIsExecutable(_.path);
        }
        return unixIsExecutable(_.path);
    }
}

/// Unix implementation: checks that the path refers to a regular file
/// and has at least one execute permission bit (`0o111`) set.
pub fn unixIsExecutable(path: []const u8): bool {
    if (path.len == 0 || path.len >= 4096) return false;
    let buf: [4096]u8 = undefined;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    let st: std.os.linux.Statx = undefined;
    const rc = unsafe { std.os.linux.statx(std.os.linux.AT.FDCWD, @ptrCast(&buf), 0, .{ .MODE = true, .TYPE = true }, &st) };
    if (rc != 0) return false;
    if ((st.mode & std.os.linux.S.IFMT) != std.os.linux.S.IFREG) return false;
    return (st.mode & 0o111) != 0;
}

/// Helper: extract the file extension (without leading '.') from a path,
/// matching `std::path::Path::extension()` semantics.
pub fn pathExtension(path: []const u8): ([]const u8)? {
    if (path.len == 0) return null;
    // Find last path separator ('/' or '\\')
    let file_start: usize = 0;
    let i: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' or path[i] == '\\') {
            file_start = i + 1;
            break;
        }
    }
    const file_name = path[file_start..path.len];
    if (file_name.len == 0) return null;
    const dot_pos = rfindByte(file_name, '.') ?? return null;
    // Leading dot (e.g. ".bashrc") is not an extension
    if (dot_pos == 0) return null;
    if (dot_pos + 1 >= file_name.len) return "";
    return file_name[dot_pos + 1..file_name.len];
}

/// Windows PATHEXT matching helper (case-insensitive, semicolon-separated).
/// Matches upstream nushell-derived logic: filters tokens with `len > 1`,
/// strips the leading '.', and compares ASCII case-insensitively.
pub fn matchesPathext(path: []const u8, pathext: []const u8): bool {
    const extension = pathExtension(path) ?? return false;
    let it = std.mem.splitScalar(u8, pathext, ';');
    while (tok := it.next()) {
        if (tok.len > 1) {
            const ext = tok[1..tok.len];
            if (eqIgnoreCase(extension, ext)) {
                return true;
            }
        }
    }
    return false;
}

/// Valid Windows `GetBinaryTypeW` binary type codes (0..=6):
/// 0: 32-bit Windows, 1: MS-DOS, 2: 16-bit Windows, 3: PIF,
/// 4: POSIX, 5: 16-bit OS/2, 6: 64-bit Windows.
pub fn isValidWindowsBinaryType(binary_type: u32): bool {
    return match (binary_type) {
        0 => true,
        1 => true,
        2 => true,
        3 => true,
        4 => true,
        5 => true,
        6 => true,
        _ => false,
    };
}

/// Windows implementation: checks file existence, `PATHEXT` extension match,
/// and falls back to binary type check when no extension or `PATHEXT` is absent.
pub fn windowsIsExecutable(path: []const u8): bool {
    if (path.len == 0) return false;
    if (!exists(path)) return false;

    const raw_pe = std.c.getenv("PATHEXT");
    if (raw_pe != null) {
        const pe_slice = std.mem.span(raw_pe.?);
        if (pathExtension(path) != null) {
            return matchesPathext(path, pe_slice);
        }
    }

    // Fallback when running on non-Windows host or no PATHEXT/extension:
    // check regular file and header signature (MZ) if readable.
    if (path.len == 0 || path.len >= 4096) return false;
    let pbuf: [4096]u8 = undefined;
    @memcpy(pbuf[0..path.len], path);
    pbuf[path.len] = 0;
    const fd = unsafe { std.c.open(@ptrCast(&pbuf), .{}, @as(std.c.mode_t, 0)) };
    if (fd < 0) return false;
    defer { * = std.c.close(fd); }
    let magic: [2]u8 = [0, 0];
    const n = std.c.read(fd, &magic, 2);
    if (n == 2 and magic[0] == 'M' and magic[1] == 'Z') {
        return true;
    }
    return false;
}

/// WASI / WASM implementation: files are never considered executable.
pub fn wasmIsExecutable(_path: []const u8): bool {
    return false;
}
