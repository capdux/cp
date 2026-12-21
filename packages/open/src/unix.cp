// packages/open/src/unix.cp — Unix desktop launcher ordering and option-injection protection

const std = @import("std");
import {
    OpenError,
    OpenCommand,
    CommandList,
    ExitStatusPolicy,
    detectIsWsl,
    getEnvVar,
} from "./command.cp";
import { wslCommandWithDistro } from "./wsl.cp";

/// Static specification of a Unix desktop launcher candidate.
pub struct LauncherSpec {
    pub program: []const u8;
    pub subcommand: ([]const u8)?;
    pub supports_separator: bool;
    pub exit_status: ExitStatusPolicy;
}

/// Ordered Unix desktop launchers matching upstream `open-rs`:
/// 1. `xdg-open` (no `--` support)
/// 2. `gio open` (no `--` support)
/// 3. `gnome-open` (no `--` support)
/// 4. `kde-open6 --`
/// 5. `kde-open5 --`
/// 6. `kde-open --`
pub const DESKTOP_LAUNCHERS: [6]LauncherSpec = [
    LauncherSpec {
        program: "xdg-open",
        subcommand: null,
        supports_separator: false,
        exit_status: ExitStatusPolicy.RetryOnFailure,
    },
    LauncherSpec {
        program: "gio",
        subcommand: "open",
        supports_separator: false,
        exit_status: ExitStatusPolicy.RetryOnFailure,
    },
    LauncherSpec {
        program: "gnome-open",
        subcommand: null,
        supports_separator: false,
        exit_status: ExitStatusPolicy.RetryOnFailure,
    },
    LauncherSpec {
        program: "kde-open6",
        subcommand: null,
        supports_separator: true,
        exit_status: ExitStatusPolicy.RetryOnFailure,
    },
    LauncherSpec {
        program: "kde-open5",
        subcommand: null,
        supports_separator: true,
        exit_status: ExitStatusPolicy.RetryOnFailure,
    },
    LauncherSpec {
        program: "kde-open",
        subcommand: null,
        supports_separator: true,
        exit_status: ExitStatusPolicy.RetryOnFailure,
    },
];

/// Prevent launchers without `--` from interpreting a dash-leading path as a CLI flag
/// by prefixing `-...` with `./`.
pub fn unixOptionSafePath(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    if (path.len > 0 and path[0] == '-') {
        let out = unsafe { alloc.alloc(u8, path.len + 2) } catch return OpenError.OutOfMemory;
        out[0] = '.';
        out[1] = '/';
        @memcpy(out[2..], path);
        return out;
    }
    return unsafe { alloc.dupe(u8, path) } catch return OpenError.OutOfMemory;
}

/// Build the full ordered list of Unix/WSL candidate commands for `path`.
pub fn unixCommandsEx(
    alloc: std.mem.Allocator,
    path: []const u8,
    include_wsl: bool,
    wsl_distro: ([]const u8)?,
    existing_wslenv: ([]const u8)?,
): !CommandList {
    let list = CommandList.init();
    errdefer list.deinit();

    if (include_wsl) {
        const wcmd = try wslCommandWithDistro(alloc, path, wsl_distro, existing_wslenv);
        try list.push(wcmd);
    }

    const safe_path = try unixOptionSafePath(alloc, path);
    defer { unsafe { alloc.free(safe_path); } }

    for (i of 0..DESKTOP_LAUNCHERS.len) {
        const spec = DESKTOP_LAUNCHERS[i];
        let cmd = try OpenCommand.init(alloc, spec.program);
        errdefer cmd.deinit();
        if (sub := spec.subcommand) {
            try cmd.addArg(sub);
        }
        if (spec.supports_separator) {
            try cmd.addArg("--");
            try cmd.addArg(path);
        } else {
            try cmd.addArg(safe_path);
        }
        cmd.setExitPolicy(spec.exit_status);
        try list.push(cmd);
    }

    return list;
}

/// Build the ordered Unix candidate commands using runtime WSL detection.
pub fn unixCommands(alloc: std.mem.Allocator, path: []const u8): !CommandList {
    return unixCommandsEx(
        alloc,
        path,
        detectIsWsl(),
        getEnvVar("WSL_DISTRO_NAME"),
        getEnvVar("WSLENV"),
    );
}

/// Build a command to open `path` with explicit Unix application `app`.
pub fn unixWithCommand(alloc: std.mem.Allocator, path: []const u8, app: []const u8): !OpenCommand {
    let cmd = try OpenCommand.init(alloc, app);
    errdefer cmd.deinit();
    try cmd.addArg(path);
    cmd.setExitPolicy(ExitStatusPolicy.StopOnFailure);
    return cmd;
}
