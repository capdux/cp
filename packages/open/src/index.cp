// Source: crates.io/open@5.4.5 (https://github.com/Byron/open-rs, MIT) | Upstream LOC: 1439 -> CP LOC: 1189 (82.6%)
// Cross-platform opener for files and URLs using OS desktop launchers with option-injection protection.

const std = @import("std");
const builtin = @import("builtin");

export {
    DETACHED_FAILURE_CHECK_TIMEOUT_MS,
    MAX_CMD_ARGS,
    MAX_CMD_ENVS,
    MAX_LAUNCHERS,
    OpenError,
    PlatformKind,
    ExitStatusPolicy,
    LauncherStatusKind,
    LauncherStatus,
    EnvPair,
    OpenCommand,
    CommandList,
    getEnvVar,
    detectIsWsl,
    isRunningUnderWine,
    containsIgnoreCase,
} from "./command.cp";

export {
    POWERSHELL_SCRIPT,
    drvfsPath,
    interopPath,
    wslenvWithTarget,
    wslCommandWithDistro,
    wslCommand,
} from "./wsl.cp";

export {
    LauncherSpec,
    DESKTOP_LAUNCHERS,
    unixOptionSafePath,
    unixCommandsEx,
    unixCommands,
    unixWithCommand,
} from "./unix.cp";

export {
    CREATE_NEW_PROCESS_GROUP,
    CREATE_NO_WINDOW,
    isExplorerOption,
    windowsOptionSafePath,
    wrapInQuotes,
    winebrowserCommand,
    windowsCommandsEx,
    windowsCommands,
    windowsWithCommand,
    legacyCmdCommand,
    macosCommands,
    macosWithCommand,
    haikuCommands,
    haikuWithCommand,
    redoxCommands,
    redoxWithCommand,
    iosCommands,
} from "./windows.cp";

export {
    decodeWaitStatus,
    runCommandStatus,
    runCommandDetachedWithTimeout,
    spawnDetached,
    tryLaunchers,
} from "./runner.cp";

import {
    DETACHED_FAILURE_CHECK_TIMEOUT_MS,
    OpenError,
    OpenCommand,
    CommandList,
    PlatformKind,
    LauncherStatusKind,
} from "./command.cp";
import { unixCommands, unixCommandsEx, unixWithCommand } from "./unix.cp";
import {
    windowsCommands,
    windowsWithCommand,
    macosCommands,
    macosWithCommand,
    haikuCommands,
    haikuWithCommand,
    redoxCommands,
    redoxWithCommand,
    iosCommands,
} from "./windows.cp";
import { runCommandStatus, spawnDetached, tryLaunchers } from "./runner.cp";

/// Build the ordered launcher commands for an explicit `PlatformKind`.
pub fn commandsForPlatform(
    alloc: std.mem.Allocator,
    platform: PlatformKind,
    path: []const u8,
): !CommandList {
    return switch (platform) {
        .Unix => unixCommandsEx(alloc, path, false, null, null),
        .Wsl => unixCommandsEx(alloc, path, true, null, null),
        .MacOS => macosCommands(alloc, path),
        .Windows => windowsCommands(alloc, path),
        .Haiku => haikuCommands(alloc, path),
        .Redox => redoxCommands(alloc, path),
        .Ios => iosCommands(alloc, path),
    };
}

/// Get multiple commands that open `path` with the default application on the current platform.
pub fn commands(alloc: std.mem.Allocator, path: []const u8): !CommandList {
    return switch (PlatformKind.current()) {
        .Unix, .Wsl => unixCommands(alloc, path),
        .MacOS => macosCommands(alloc, path),
        .Windows => windowsCommands(alloc, path),
        .Haiku => haikuCommands(alloc, path),
        .Redox => redoxCommands(alloc, path),
        .Ios => iosCommands(alloc, path),
    };
}

/// Get a command that opens `path` with `app` for an explicit `PlatformKind`.
pub fn withCommandForPlatform(
    alloc: std.mem.Allocator,
    platform: PlatformKind,
    path: []const u8,
    app: []const u8,
): !OpenCommand {
    return switch (platform) {
        .Unix, .Wsl => unixWithCommand(alloc, path, app),
        .MacOS => macosWithCommand(alloc, path, app),
        .Windows => windowsWithCommand(alloc, path, app),
        .Haiku => haikuWithCommand(alloc, path, app),
        .Redox => redoxWithCommand(alloc, path, app),
        .Ios => unixWithCommand(alloc, path, app),
    };
}

/// Get a command that uses `app` to open `path` on the current platform.
pub fn withCommand(alloc: std.mem.Allocator, path: []const u8, app: []const u8): !OpenCommand {
    return withCommandForPlatform(alloc, PlatformKind.current(), path, app);
}

/// Open `path` with the default system application.
pub fn that(alloc: std.mem.Allocator, path: []const u8): !void {
    let list = try commands(alloc, path);
    defer list.deinit();
    try tryLaunchers(alloc, &list, false, 0);
}

/// Open `path` with the given `app`.
pub fn with(alloc: std.mem.Allocator, path: []const u8, app: []const u8): !void {
    let cmd = try withCommand(alloc, path, app);
    defer cmd.deinit();
    const st = try runCommandStatus(alloc, &cmd);
    if (st.kind == LauncherStatusKind.Exited and st.exit_code == 0) return;
    return OpenError.LauncherFailed;
}

/// Open `path` with the default application in a detached process, observing each launcher
/// for up to `timeout_ms` milliseconds for immediate failures before treating it as handed off.
pub fn thatDetachedWithTimeout(
    alloc: std.mem.Allocator,
    path: []const u8,
    timeout_ms: u64,
): !void {
    let list = try commands(alloc, path);
    defer list.deinit();
    try tryLaunchers(alloc, &list, true, timeout_ms);
}

/// Open `path` with the default application using a detached process (default 250ms failure check).
pub fn thatDetached(alloc: std.mem.Allocator, path: []const u8): !void {
    if (builtin.os.tag == .macos) {
        return that(alloc, path);
    }
    return thatDetachedWithTimeout(alloc, path, DETACHED_FAILURE_CHECK_TIMEOUT_MS);
}

/// Open `path` with `app` using a detached process (double-fork + setsid on Unix).
pub fn withDetached(alloc: std.mem.Allocator, path: []const u8, app: []const u8): !void {
    let cmd = try withCommand(alloc, path, app);
    defer cmd.deinit();
    if (builtin.os.tag == .macos) {
        const st = try runCommandStatus(alloc, &cmd);
        if (st.kind == LauncherStatusKind.Exited and st.exit_code == 0) return;
        return OpenError.LauncherFailed;
    }
    try spawnDetached(alloc, &cmd);
}
