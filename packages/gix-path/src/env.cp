// packages/gix-path/src/env.cp — Environment paths, XDG config, shell, home_dir, and tilde interpolation (mirrors gix_path::env)

const std = @import("std");
const builtin = @import("builtin");
import { exists, isDirectory } from "cap:fs";
import { CpVec } from "cap:col";
import { envHomeDir } from "env-home";
import { isBareProgramName } from "./util.cp";
import { CowPath, PathErrorKind, joinBstrUnixPathsep } from "./convert.cp";
import {
    UNIX_EXE_NAME,
    UNIX_SYSTEM_CONFIG,
    UNIX_SYSTEM_PREFIX,
    UNIX_SHELL_PROGRAM,
    ConfigPaths,
    configPathsWithoutGitUnix,
    configToBasePath,
} from "./env_git.cp";

/// Shell configuration (`gix_path::env::Shell`).
pub struct ShellConfig {
    pub program: string = UNIX_SHELL_PROGRAM;
    pub needs_posix_mode: bool = false;
}

/// Return the shell that Git would use (`/bin/sh` on Unix, `sh.exe` on Windows).
pub fn shellConfig(): ShellConfig {
    if (builtin.os.tag == .windows) {
        return ShellConfig { program: "sh.exe", needs_posix_mode: false };
    }
    return ShellConfig { program: UNIX_SHELL_PROGRAM, needs_posix_mode: false };
}

/// Return the shell program name (`gix_path::env::shell`).
pub fn shell(): string {
    return shellConfig().program;
}

/// Return the Git executable name (`gix_path::env::exe_invocation`).
pub fn exeInvocation(): string {
    if (builtin.os.tag == .windows) return "git.exe";
    return UNIX_EXE_NAME;
}

/// Return the platform-dependent system prefix (`/` on Unix).
pub fn systemPrefix(): ([]const u8)? {
    if (builtin.os.tag == .windows) return null;
    return UNIX_SYSTEM_PREFIX;
}

/// Return the unoverridden location of the system-wide Git configuration file (`/etc/gitconfig` on Unix).
pub fn systemConfig(): ([]const u8)? {
    if (builtin.os.tag == .windows) return null;
    return UNIX_SYSTEM_CONFIG;
}

/// Read an environment variable from the current process.
pub fn rawEnvVar(alloc: std.mem.Allocator, name: string): ([]const u8)? {
    if (name.len == 0) return null;
    const zname = alloc.dupeSentinel(u8, name, 0) catch return null;
    defer { unsafe { alloc.free(zname); } }
    const raw = std.c.getenv(zname) orelse return null;
    return std.mem.span(raw);
}

/// Return `$HOME` first, falling back to platform `env-home` (`gix_path::env::home_dir`).
pub fn homeDir(alloc: std.mem.Allocator): ([]const u8)? {
    if (h := rawEnvVar(alloc, "HOME")) {
        if (h.len > 0) return unsafe { alloc.dupe(u8, h) } catch null;
    }
    if (eh := envHomeDir()) {
        return unsafe { alloc.dupe(u8, eh) } catch null;
    }
    return null;
}

/// Read environment variable `name`, with `HOME` resolved via `homeDir()` (`gix_path::env::var`).
pub fn envVar(alloc: std.mem.Allocator, name: string): ([]const u8)? {
    if (std.mem.eql(u8, name, "HOME")) {
        return homeDir(alloc);
    }
    if (v := rawEnvVar(alloc, name)) {
        return unsafe { alloc.dupe(u8, v) } catch null;
    }
    return null;
}

/// Compute the XDG Git configuration path for `file` given explicit `xdg_config_home` and `home` values.
/// Mirrors `gix_path::env::xdg_config`.
pub fn xdgConfigWith(
    alloc: std.mem.Allocator,
    file: string,
    xdg_config_home: ([]const u8)?,
    home: ([]const u8)?,
): ([]const u8)? {
    if (xdg := xdg_config_home) {
        if (xdg.len > 0) {
            let p1 = joinBstrUnixPathsep(alloc, xdg, "git");
            defer p1.deinit();
            if (!p1.isOk()) return null;
            let p2 = joinBstrUnixPathsep(alloc, p1.bytes, file);
            if (!p2.isOk()) return null;
            return p2.bytes;
        }
    }
    if (h := home) {
        if (h.len > 0) {
            let p1 = joinBstrUnixPathsep(alloc, h, ".config/git");
            defer p1.deinit();
            if (!p1.isOk()) return null;
            let p2 = joinBstrUnixPathsep(alloc, p1.bytes, file);
            if (!p2.isOk()) return null;
            return p2.bytes;
        }
    }
    return null;
}

/// Compute the XDG Git configuration path for `file` using the current process environment.
pub fn xdgConfig(alloc: std.mem.Allocator, file: string): ([]const u8)? {
    const xdg = rawEnvVar(alloc, "XDG_CONFIG_HOME");
    const home = homeDir(alloc);
    defer if (h := home) unsafe { alloc.free(h); }
    return xdgConfigWith(alloc, file, xdg, home);
}

/// Discover installation config paths via `PATH` layout shortcuts (without spawning Git).
pub fn discoverInstallationConfig(alloc: std.mem.Allocator): ConfigPaths {
    if (path_env := rawEnvVar(alloc, "PATH")) {
        if (cfg := configPathsWithoutGitUnix(alloc, path_env)) {
            return cfg;
        }
    }
    return ConfigPaths {};
}

/// Return the installation config prefix directory if `installation_config` is known.
pub fn installationConfigPrefixFrom(config_path: ([]const u8)?): ([]const u8)? {
    const p = config_path orelse return null;
    return configToBasePath(p);
}

/// Look up a bare program `name` inside `core_dir_path` (`gix_path::env::core_dir_program`).
pub fn coreDirProgramIn(alloc: std.mem.Allocator, core_dir_path: string, name: string): ([]const u8)? {
    if (!isBareProgramName(name)) return null;
    const suffix = if (builtin.os.tag == .windows) ".exe" else "";
    const full_name = std.fmt.allocPrint(alloc, "{s}{s}", .{ name, suffix }) catch return null;
    defer { unsafe { alloc.free(full_name); } }
    let cand = joinBstrUnixPathsep(alloc, core_dir_path, full_name);
    if (!cand.isOk()) return null;
    if (exists(cand.bytes) and !isDirectory(cand.bytes)) {
        return cand.bytes;
    }
    cand.deinit();
    return null;
}

/// Interpolate a Git-style path beginning with `~/` or `~` using `home` (and optional `git_prefix` for `%(prefix)/`).
pub fn interpolatePath(
    alloc: std.mem.Allocator,
    input: []const u8,
    home: ([]const u8)?,
    git_prefix: ([]const u8)?,
): CowPath {
    if (std.mem.startsWith(u8, input, "%(prefix)/")) {
        const prefix = git_prefix orelse return CowPath.fail(PathErrorKind.Validation);
        return joinBstrUnixPathsep(alloc, prefix, input[10..]);
    }
    if (input.len == 1 and input[0] == '~') {
        const h = home orelse return CowPath.fail(PathErrorKind.Validation);
        const dup = unsafe { alloc.dupe(u8, h) } catch return CowPath.fail(PathErrorKind.Io);
        return CowPath.fromOwned(alloc, dup);
    }
    if (std.mem.startsWith(u8, input, "~/")) {
        const h = home orelse return CowPath.fail(PathErrorKind.Validation);
        return joinBstrUnixPathsep(alloc, h, input[2..]);
    }
    return CowPath.borrowed(input);
}
