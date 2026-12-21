// portable_pty::cmd_resolve — Executable PATH resolution, default shell selection & shell argv parsing
const std = @import("std");
import { CommandBuilder } from "./cmdbuilder.cp";
import { PtyError } from "./types.cp";

/// Default login shell candidates on POSIX systems when `$SHELL` is unset.
pub const DEFAULT_POSIX_SHELLS: [4][]const u8 = .{
    "/bin/bash",
    "/bin/zsh",
    "/bin/sh",
    "/usr/bin/sh",
};

/// Default Windows executable extensions (`PATHEXT`) used during PATH lookup.
pub const DEFAULT_WIN_PATHEXT: [5][]const u8 = .{
    ".COM",
    ".EXE",
    ".BAT",
    ".CMD",
    ".PS1",
};

/// Platform-aware path separator for `$PATH` / `%PATH%`.
pub fn pathListSeparator(is_windows: bool): u8 {
    return if (is_windows) ';' else ':';
}

/// Split a `PATH` environment string into individual directory entries, skipping empties.
pub fn splitPathDirs(allocator: std.mem.Allocator, path_env: []const u8, is_windows: bool): ![][]const u8 {
    let dirs: std.ArrayList([]const u8) = .empty;
    errdefer dirs.deinit(allocator);
    const sep = pathListSeparator(is_windows);
    let it = std.mem.splitScalar(u8, path_env, sep);
    while (seg := it.next()) {
        if (seg.len > 0) try dirs.append(allocator, seg);
    }
    return try dirs.toOwnedSlice(allocator);
}

/// Check if a program string already contains a path separator (explicit path).
pub fn isExplicitExecutablePath(prog: []const u8): bool {
    return std.mem.indexOfAny(u8, prog, "/\\") != null;
}

/// Check if a Windows executable name already ends with a known `PATHEXT` suffix (case-insensitive).
pub fn hasWindowsExecutableExt(prog: []const u8): bool {
    for (ext of DEFAULT_WIN_PATHEXT) {
        if (prog.len >= ext.len and std.ascii.eqlIgnoreCase(prog[prog.len - ext.len ..], ext)) {
            return true;
        }
    }
    return false;
}

/// Build candidate full paths for resolving `program` across a list of `PATH` directories.
pub fn buildPathCandidates(
    allocator: std.mem.Allocator,
    program: []const u8,
    path_env: []const u8,
    is_windows: bool,
): ![][]u8 {
    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (item of out.items) unsafe { allocator.free(item); }
        out.deinit(allocator);
    }
    if (program.len == 0) return PtyError.InvalidCommand;
    if (isExplicitExecutablePath(program)) {
        try out.append(allocator, try unsafe { allocator.dupe(u8, program) });
        return try out.toOwnedSlice(allocator);
    }

    const dirs = try splitPathDirs(allocator, path_env, is_windows);
    defer { unsafe { allocator.free(dirs); } }
    const slash: u8 = if (is_windows) '\\' else '/';

    for (dir of dirs) {
        const clean_dir = std.mem.trimEnd(u8, dir, "/\\");
        if (is_windows and !hasWindowsExecutableExt(program)) {
            for (ext of DEFAULT_WIN_PATHEXT) {
                const cand = try std.fmt.allocPrint(allocator, "{s}{c}{s}{s}", .{ clean_dir, slash, program, ext });
                try out.append(allocator, cand);
            }
        } else {
            const cand = try std.fmt.allocPrint(allocator, "{s}{c}{s}", .{ clean_dir, slash, program });
            try out.append(allocator, cand);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Select the default shell executable given optional `$SHELL` / `%COMSPEC%` values.
pub fn resolveDefaultShell(env_shell: ([]const u8)?, comspec: ([]const u8)?, is_windows: bool): []const u8 {
    if (is_windows) {
        if (cs := comspec) {
            if (cs.len > 0) return cs;
        }
        return "cmd.exe";
    }
    if (sh := env_shell) {
        if (sh.len > 0) return sh;
    }
    return DEFAULT_POSIX_SHELLS[0];
}

/// Parse a Windows `CommandLineToArgvW`-style command line back into individual owned arguments.
pub fn parseWindowsCommandLine(allocator: std.mem.Allocator, cmdline: []const u8): ![][]u8 {
    let args: std.ArrayList([]u8) = .empty;
    errdefer {
        for (a of args.items) unsafe { allocator.free(a); }
        args.deinit(allocator);
    }

    let i: usize = 0;
    while (i < cmdline.len) {
        while (i < cmdline.len and (cmdline[i] == ' ' or cmdline[i] == '\t')) : (i += 1) {}
        if (i >= cmdline.len) break;

        let cur: std.ArrayList(u8) = .empty;
        errdefer cur.deinit(allocator);
        let in_quotes = false;

        while (i < cmdline.len) {
            const c = cmdline[i];
            if (!in_quotes and (c == ' ' or c == '\t')) break;
            if (c == '\\') {
                let bs: usize = 0;
                while (i < cmdline.len and cmdline[i] == '\\') {
                    bs += 1;
                    i += 1;
                }
                if (i < cmdline.len and cmdline[i] == '"') {
                    let k: usize = 0;
                    while (k < bs / 2) : (k += 1) try cur.append(allocator, '\\');
                    if ((bs % 2) == 1) {
                        try cur.append(allocator, '"');
                    } else {
                        in_quotes = !in_quotes;
                    }
                    i += 1;
                } else {
                    let k: usize = 0;
                    while (k < bs) : (k += 1) try cur.append(allocator, '\\');
                }
            } else if (c == '"') {
                in_quotes = !in_quotes;
                i += 1;
            } else {
                try cur.append(allocator, c);
                i += 1;
            }
        }
        try args.append(allocator, try cur.toOwnedSlice(allocator));
    }
    return try args.toOwnedSlice(allocator);
}

/// Resolved environment key-value entry produced by merging base environment with a `CommandBuilder`.
pub struct ResolvedEnvVar {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

/// Merge an inherited base environment slice (`"KEY=VALUE"`) with `CommandBuilder` overrides & removals.
pub fn resolveEnvironment(
    allocator: std.mem.Allocator,
    base_env: []const []const u8,
    cmd: *const CommandBuilder,
): ![]ResolvedEnvVar {
    let out: std.ArrayList(ResolvedEnvVar) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) out.items[i].deinit(allocator);
        out.deinit(allocator);
    }

    if (!cmd.clear_env) {
        for (pair of base_env) {
            if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
                const k = pair[0..eq];
                const v = pair[eq + 1 ..];
                if (cmd.isEnvRemoved(k)) continue;
                try out.append(allocator, .{
                    .key = try unsafe { allocator.dupe(u8, k) },
                    .value = try unsafe { allocator.dupe(u8, v) },
                });
            }
        }
    }

    for (entry of cmd.envs.items) {
        if (val := entry.value) {
            let replaced = false;
            let i: usize = 0;
            while (i < out.items.len) : (i += 1) {
                if (std.mem.eql(u8, out.items[i].key, entry.key)) {
                    unsafe { allocator.free(out.items[i].value); }
                    out.items[i].value = try unsafe { allocator.dupe(u8, val) };
                    replaced = true;
                    break;
                }
            }
            if (!replaced) {
                try out.append(allocator, .{
                    .key = try unsafe { allocator.dupe(u8, entry.key) },
                    .value = try unsafe { allocator.dupe(u8, val) },
                });
            }
        }
    }

    return try out.toOwnedSlice(allocator);
}

/// Apply standard terminal environment defaults (`TERM`, `COLORTERM`) if not already set on `cmd`.
pub fn applyDefaultTerminalEnv(allocator: std.mem.Allocator, cmd: *CommandBuilder): !void {
    if (cmd.getEnv("TERM") == null and !cmd.isEnvRemoved("TERM")) {
        try cmd.env(allocator, "TERM", "xterm-256color");
    }
    if (cmd.getEnv("COLORTERM") == null and !cmd.isEnvRemoved("COLORTERM")) {
        try cmd.env(allocator, "COLORTERM", "truecolor");
    }
}
