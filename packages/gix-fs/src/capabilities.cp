// packages/gix-fs/src/capabilities.cp — Filesystem capability probing (mirrors gix_fs::Capabilities)

const std = @import("std");
const builtin = @import("builtin");
import { exists, remove } from "cap:fs";
import { fstat, FD } from "cap:sys";
import { nextU64 } from "gix-utils";
import { FsErrorKind, mapErrno, joinPath } from "./permissions.cp";
import { symlinkCreate, symlinkRemove, isSymlink, lstatExists } from "./symlink.cp";

enum ProbeMode {
    IsGit,
    IsArbitrary,
}

/// Common knowledge about the worktree filesystem (`gix_fs::Capabilities`).
pub struct Capabilities {
    pub precompose_unicode: bool = false;
    pub ignore_case: bool = false;
    pub executable_bit: bool = true;
    pub symlink: bool = true;

    /// Platform default capabilities matching upstream `Default for Capabilities`.
    pub static fn default(): Capabilities {
        if (builtin.os.tag == .windows) {
            return Capabilities {
                precompose_unicode: false,
                ignore_case: true,
                executable_bit: false,
                symlink: false,
            };
        }
        if (builtin.os.tag == .macos) {
            return Capabilities {
                precompose_unicode: true,
                ignore_case: true,
                executable_bit: true,
                symlink: true,
            };
        }
        if (builtin.os.tag == .wasi) {
            return Capabilities {
                precompose_unicode: false,
                ignore_case: false,
                executable_bit: false,
                symlink: true,
            };
        }
        return Capabilities {
            precompose_unicode: false,
            ignore_case: false,
            executable_bit: true,
            symlink: true,
        };
    }

    /// Probe capabilities in a Git directory (expected to contain `HEAD`/`config`).
    pub static fn probe(alloc: std.mem.Allocator, git_dir: string): Capabilities {
        return probeInner(alloc, git_dir, ProbeMode.IsGit);
    }

    /// Probe capabilities in an arbitrary directory without expecting Git files.
    pub static fn probeDir(alloc: std.mem.Allocator, dir: string): Capabilities {
        return probeInner(alloc, dir, ProbeMode.IsArbitrary);
    }

    /// Probe symlink support by creating and removing a temporary dangling symlink in `root`.
    pub static fn probeSymlink(alloc: std.mem.Allocator, root: string): bool? {
        const rand = nextU64();
        const name = std.fmt.allocPrint(alloc, "__file_link{d}", .{ rand }) catch return null;
        defer { unsafe { alloc.free(name); } }
        const link_path = joinPath(alloc, root, name);
        defer { unsafe { alloc.free(link_path); } }

        if (symlinkCreate(alloc, "dangling", link_path) != FsErrorKind.None) {
            return false;
        }
        const is_link = isSymlink(alloc, link_path);
        * = symlinkRemove(alloc, link_path);
        return is_link;
    }

    pub fn eql(other: Capabilities): bool {
        return _.precompose_unicode == other.precompose_unicode and
            _.ignore_case == other.ignore_case and
            _.executable_bit == other.executable_bit and
            _.symlink == other.symlink;
    }
}

fn probeInner(alloc: std.mem.Allocator, dir: string, mode: ProbeMode): Capabilities {
    const defaults = Capabilities.default();
    return Capabilities {
        symlink: Capabilities.probeSymlink(alloc, dir) orelse defaults.symlink,
        ignore_case: probeIgnoreCase(alloc, dir, mode) orelse defaults.ignore_case,
        precompose_unicode: probePrecomposeUnicode(alloc, dir) orelse defaults.precompose_unicode,
        executable_bit: probeFileMode(alloc, dir) orelse defaults.executable_bit,
    };
}

fn probeFileMode(alloc: std.mem.Allocator, root: string): bool? {
    if (builtin.os.tag == .windows) return false;
    const rand = nextU64();
    const name = std.fmt.allocPrint(alloc, "_test_executable_bit{d}", .{ rand }) catch return null;
    defer { unsafe { alloc.free(name); } }
    const test_path = joinPath(alloc, root, name);
    defer { unsafe { alloc.free(test_path); } }

    const zpath = alloc.dupeSentinel(u8, test_path, 0) catch return null;
    defer { unsafe { alloc.free(zpath); } }

    const fd = std.c.open(
        zpath.ptr,
        .{ .ACCMODE = .WRONLY, .CREAT = true, .EXCL = true },
        @as(std.c.mode_t, 0o777),
    );
    if (fd < 0) return null;
    defer {
        * = std.c.close(fd);
        if (exists(test_path)) remove(test_path);
    }

    const st1 = fstat(FD { raw: fd }) catch return null;
    const old_mode: u32 = st1.mode;
    const is_exec = (old_mode & 0o100) == 0o100;
    const toggled: u32 = old_mode ^ 0o100;

    const rc = std.posix.system.fchmod(fd, @intCast(toggled & 0o7777));
    if (rc != 0) return false;
    const st2 = fstat(FD { raw: fd }) catch return null;
    const flipped = (st2.mode & 0o7777) == (toggled & 0o7777);
    return is_exec and flipped;
}

fn probeIgnoreCase(alloc: std.mem.Allocator, dir: string, mode: ProbeMode): bool? {
    if (mode == ProbeMode.IsGit) {
        const p1 = joinPath(alloc, dir, "hEaD");
        defer { unsafe { alloc.free(p1); } }
        if (exists(p1)) return true;
        const c1 = joinPath(alloc, dir, "HEAD");
        defer { unsafe { alloc.free(c1); } }
        if (exists(c1)) return false;

        const p2 = joinPath(alloc, dir, "cOnFiG");
        defer { unsafe { alloc.free(p2); } }
        if (exists(p2)) return true;
        const c2 = joinPath(alloc, dir, "config");
        defer { unsafe { alloc.free(c2); } }
        if (exists(c2)) return false;
        return false;
    }

    const mixed_existing = joinPath(alloc, dir, "cOnFiG");
    defer { unsafe { alloc.free(mixed_existing); } }
    if (exists(mixed_existing)) return true;
    const lower_existing = joinPath(alloc, dir, "config");
    defer { unsafe { alloc.free(lower_existing); } }
    if (exists(lower_existing)) return false;

    const zfirst = alloc.dupeSentinel(u8, lower_existing, 0) catch return null;
    defer { unsafe { alloc.free(zfirst); } }
    const fd1 = std.c.open(zfirst.ptr, .{ .ACCMODE = .WRONLY, .CREAT = true, .EXCL = true }, @as(std.c.mode_t, 0o666));
    if (fd1 < 0) return null;
    * = std.c.close(fd1);
    defer {
        if (exists(lower_existing)) remove(lower_existing);
    }

    const zsecond = alloc.dupeSentinel(u8, mixed_existing, 0) catch return null;
    defer { unsafe { alloc.free(zsecond); } }
    const rc2 = std.c.open(zsecond.ptr, .{ .ACCMODE = .WRONLY, .CREAT = true, .EXCL = true }, @as(std.c.mode_t, 0o666));
    if (rc2 < 0) {
        const e = std.posix.errno(rc2);
        if (e == .EXIST) return true;
        return null;
    }
    * = std.c.close(rc2);
    if (exists(mixed_existing)) remove(mixed_existing);
    return false;
}

fn probePrecomposeUnicode(alloc: std.mem.Allocator, root: string): bool? {
    const rand = nextU64();
    const pre_name = std.fmt.allocPrint(alloc, "\u{00e4}{d}", .{ rand }) catch return null;
    defer { unsafe { alloc.free(pre_name); } }
    const dec_name = std.fmt.allocPrint(alloc, "a\u{0308}{d}", .{ rand }) catch return null;
    defer { unsafe { alloc.free(dec_name); } }

    const pre_path = joinPath(alloc, root, pre_name);
    defer { unsafe { alloc.free(pre_path); } }
    const dec_path = joinPath(alloc, root, dec_name);
    defer { unsafe { alloc.free(dec_path); } }

    const zpre = alloc.dupeSentinel(u8, pre_path, 0) catch return null;
    defer { unsafe { alloc.free(zpre); } }
    const fd = std.c.open(zpre.ptr, .{ .ACCMODE = .WRONLY, .CREAT = true, .EXCL = true }, @as(std.c.mode_t, 0o666));
    if (fd < 0) return null;
    * = std.c.close(fd);
    defer {
        if (exists(pre_path)) remove(pre_path);
    }

    return lstatExists(alloc, dec_path);
}
