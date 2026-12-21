// packages/gix-path/src/env_git.cp — Git configuration & exec-path discovery on Unix (mirrors gix_path::env::git + non_windows)

const std = @import("std");
const builtin = @import("builtin");
import { exists, isDirectory } from "cap:fs";
import { CpVec } from "cap:col";
import { fileName, parentDir, isAbsolute } from "./util.cp";
import { joinBstrUnixPathsep } from "./convert.cp";

pub const UNIX_EXE_NAME: string = "git";
pub const UNIX_NULL_DEVICE: string = "/dev/null";
pub const UNIX_SYSTEM_CONFIG: string = "/etc/gitconfig";
pub const UNIX_SYSTEM_PREFIX: string = "/";
pub const UNIX_SHELL_PROGRAM: string = "/bin/sh";

/// Discovered installation and system Git configuration paths (`gix_path::env::git::ConfigPaths`).
pub struct ConfigPaths {
    pub installation: ([]const u8)? = null;
    pub installation_is_system: bool = false;
    pub system: ([]const u8)? = null;
    alloc: std.mem.Allocator = std.heap.page_allocator;
    owned: bool = false;

    pub fn deinit(*_) {
        if (_.owned) {
            if (inst := _.installation) {
                if (sys := _.system) {
                    if (sys.ptr != inst.ptr) unsafe { _.alloc.free(sys); }
                }
                unsafe { _.alloc.free(inst); }
            } else if (sys := _.system) {
                unsafe { _.alloc.free(sys); }
            }
            _.installation = null;
            _.system = null;
            _.owned = false;
        }
    }
}

/// Parse the first `file:<path>\0` origin from pre-Git-2.26 `git config -lz --show-origin` output.
pub fn firstFileFromConfigWithOrigin(source: []const u8): ([]const u8)? {
    if (!std.mem.startsWith(u8, source, "file:")) return null;
    const rest = source[5..];
    for (i of 0..rest.len) {
        if (rest[i] == 0) return rest[0..i];
    }
    return null;
}

/// Result of parsing NUL-separated `scope\0origin\0key\0` records from
/// `git config -lz --show-scope --show-origin --no-includes --name-only`.
pub struct ParsedConfigOrigins {
    pub installation: ([]const u8)? = null;
    pub installation_is_system: bool = false;
    pub system: ([]const u8)? = null;
}

/// Parse NUL-separated `(scope, origin, key)` triples from `git config -lz --show-scope --show-origin`.
/// Mirrors `gix_path::env::git::config_paths_from_config_with_origin`.
pub fn configPathsFromConfigWithOrigin(source: []const u8): ParsedConfigOrigins {
    let fields: CpVec<[]const u8> = CpVec<[]const u8>.new();
    defer fields.deinit();

    let start: usize = 0;
    for (i of 0..source.len) {
        if (source[i] == 0) {
            fields.push(source[start..i]);
            start = i + 1;
        }
    }
    if (start < source.len) {
        fields.push(source[start..]);
    }

    let installation: ([]const u8)? = null;
    let installation_is_system = false;
    let system: ([]const u8)? = null;

    let idx: usize = 0;
    while (idx + 2 < fields.len) {
        const scope = fields.get(idx).?;
        const origin = fields.get(idx + 1).?;
        idx += 3;

        if (!std.mem.startsWith(u8, origin, "file:")) continue;
        const path = origin[5..];
        const is_first = (installation == null);
        if (is_first) {
            installation = path;
            installation_is_system = std.mem.eql(u8, scope, "system");
        }
        const inst_path = installation.?;
        if (std.mem.eql(u8, scope, "system")) {
            let replace_sys = false;
            if (cur := system) {
                if (std.mem.eql(u8, cur, inst_path)) replace_sys = true;
            } else {
                replace_sys = true;
            }
            if (replace_sys) system = path;
        }
    }

    return ParsedConfigOrigins {
        installation: installation,
        installation_is_system: installation_is_system,
        system: system,
    };
}

/// Given an installation config file path (e.g. `/etc/gitconfig`), return its base directory (`/etc`).
pub fn configToBasePath(config_path: []const u8): ([]const u8)? {
    return parentDir(config_path);
}

/// Result of Unix layout shortcut (`config_path_from_executable`).
pub struct LayoutConfigPath {
    pub path: string = "";
    pub is_system: bool = false;
    alloc: std.mem.Allocator = std.heap.page_allocator;
    owned: bool = false;

    pub fn deinit(*_) {
        if (_.owned and _.path.len > 0) {
            unsafe { _.alloc.free(_.path); }
            _.path = "";
            _.owned = false;
        }
    }
}

/// Recognize standard Unix Git installation layouts (Linux `/usr/bin/git`, `/bin/git`,
/// Homebrew Cellar `<prefix>/Cellar/git/<ver>/bin/git`, Apple Developer Toolchains)
/// without spawning `git`.
pub fn configPathFromUnixExecutable(alloc: std.mem.Allocator, executable: string): LayoutConfigPath? {
    if (std.mem.eql(u8, executable, "/usr/bin/git") or std.mem.eql(u8, executable, "/bin/git")) {
        return LayoutConfigPath {
            path: UNIX_SYSTEM_CONFIG,
            is_system: true,
            owned: false,
        };
    }

    const fname = fileName(executable) orelse return null;
    if (!std.mem.eql(u8, fname, UNIX_EXE_NAME)) return null;
    const bin = parentDir(executable) orelse return null;
    const bin_name = fileName(bin) orelse return null;
    if (!std.mem.eql(u8, bin_name, "bin")) return null;

    const prefix = parentDir(bin) orelse return null;
    const pkg = parentDir(prefix) orelse return null;
    const cellar = parentDir(pkg) orelse return null;

    const pkg_name = fileName(pkg) orelse "";
    const cellar_name = fileName(cellar) orelse "";
    if (std.mem.eql(u8, pkg_name, "git") and std.mem.eql(u8, cellar_name, "Cellar")) {
        const brew_root = parentDir(cellar) orelse return null;
        let joined = joinBstrUnixPathsep(alloc, brew_root, "etc/gitconfig");
        if (!joined.isOk()) return null;
        const p = joined.bytes;
        return LayoutConfigPath {
            path: p,
            is_system: true,
            alloc: alloc,
            owned: joined.owned,
        };
    }

    const prefix_name = fileName(prefix) orelse "";
    if (std.mem.eql(u8, prefix_name, "usr")) {
        const dev = parentDir(prefix) orelse return null;
        if (std.mem.endsWith(u8, dev, "Contents/Developer") or
            std.mem.endsWith(u8, dev, "Library/Developer/CommandLineTools"))
        {
            let joined = joinBstrUnixPathsep(alloc, prefix, "share/git-core/gitconfig");
            if (!joined.isOk()) return null;
            return LayoutConfigPath {
                path: joined.bytes,
                is_system: false,
                alloc: alloc,
                owned: joined.owned,
            };
        }
    }
    return null;
}

/// Evaluate discovered config path against disk presence (`config_paths_at`).
pub fn configPathsAt(alloc: std.mem.Allocator, config: string, is_system: bool, sys_cfg: string): ConfigPaths? {
    if (!exists(config) or isDirectory(config)) {
        if (std.mem.eql(u8, config, sys_cfg)) {
            return ConfigPaths {};
        }
        return null;
    }
    const dup = unsafe { alloc.dupe(u8, config) } catch return null;
    return ConfigPaths {
        installation: dup,
        installation_is_system: is_system,
        system: if (is_system) dup else null,
        alloc: alloc,
        owned: true,
    };
}

/// Strip trailing `\n` (and optional `\r`) from `git --exec-path` stdout.
pub fn parseExecPathOutput(stdout: []const u8): ([]const u8)? {
    if (stdout.len == 0) return null;
    let end = stdout.len;
    if (end > 0 and stdout[end - 1] == '\n') end -= 1;
    if (end > 0 and stdout[end - 1] == '\r') end -= 1;
    if (end == 0) return null;
    return stdout[0..end];
}

/// Scan `PATH` on Unix to locate the first executable `git` and infer config paths if its layout is known.
pub fn configPathsWithoutGitUnix(alloc: std.mem.Allocator, path_env: string): ConfigPaths? {
    let start: usize = 0;
    for (i of 0..path_env.len + 1) {
        if (i == path_env.len or path_env[i] == ':') {
            const dir = path_env[start..i];
            start = i + 1;
            if (dir.len == 0 or !isAbsolute(dir)) return null;

            let cand = joinBstrUnixPathsep(alloc, dir, UNIX_EXE_NAME);
            defer cand.deinit();
            if (!cand.isOk()) continue;

            const zpath = alloc.dupeSentinel(u8, cand.bytes, 0) catch continue;
            defer { unsafe { alloc.free(zpath); } }
            let st: std.posix.Stat = undefined;
            if (std.posix.system.stat(zpath.ptr, &st) != 0) continue;
            if ((st.mode & std.posix.S.IFMT) != std.posix.S.IFREG) continue;
            const exec_bits: u32 = @intCast(st.mode & 0o111);
            if (exec_bits == 0) continue;
            if (exec_bits != 0o111) return null;

            let layout = configPathFromUnixExecutable(alloc, cand.bytes) orelse return null;
            defer layout.deinit();
            return configPathsAt(alloc, layout.path, layout.is_system, UNIX_SYSTEM_CONFIG);
        }
    }
    return null;
}
