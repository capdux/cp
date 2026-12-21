// packages/open/src/windows.cp — Windows, macOS, Haiku, Redox, and iOS command builders

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import {
    OpenError,
    OpenCommand,
    CommandList,
    ExitStatusPolicy,
    isRunningUnderWine,
} from "./command.cp";
import { POWERSHELL_SCRIPT } from "./wsl.cp";

pub const CREATE_NEW_PROCESS_GROUP: u32 = 0x00000200;
pub const CREATE_NO_WINDOW: u32 = 0x08000000;

/// Return true if `path` would be interpreted as an `explorer.exe` command-line option:
/// `/e`, `/n`, `/separate`, `/root,<path>`, `/select,<path>` (case-insensitive).
pub fn isExplorerOption(path: []const u8): bool {
    if (eqIgnoreCase(path, "/e") or eqIgnoreCase(path, "/n") or eqIgnoreCase(path, "/separate")) {
        return true;
    }
    if (path.len >= 6 and eqIgnoreCase(path[0..6], "/root,")) {
        return true;
    }
    if (path.len >= 8 and eqIgnoreCase(path[0..8], "/select,")) {
        return true;
    }
    return false;
}

/// Prefix dash-leading paths (and optionally `explorer.exe` options) with `.\` on Windows.
pub fn windowsOptionSafePath(
    alloc: std.mem.Allocator,
    path: []const u8,
    protect_explorer_options: bool,
): ![]u8 {
    const starts_dash = path.len > 0 and path[0] == '-';
    const explorer_opt = protect_explorer_options and isExplorerOption(path);
    if (starts_dash or explorer_opt) {
        let out = unsafe { alloc.alloc(u8, path.len + 2) } catch return OpenError.OutOfMemory;
        out[0] = '.';
        out[1] = '\\';
        @memcpy(out[2..], path);
        return out;
    }
    return unsafe { alloc.dupe(u8, path) } catch return OpenError.OutOfMemory;
}

/// Wrap `value` in double quotes for legacy `cmd /c start` compatibility.
pub fn wrapInQuotes(alloc: std.mem.Allocator, value: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, value.len + 2) } catch return OpenError.OutOfMemory;
    out[0] = '"';
    @memcpy(out[1..(1 + value.len)], value);
    out[1 + value.len] = '"';
    return out;
}

/// Build Wine's `winebrowser` command.
pub fn winebrowserCommand(alloc: std.mem.Allocator, path: []const u8): !OpenCommand {
    const safe = try windowsOptionSafePath(alloc, path, false);
    defer { unsafe { alloc.free(safe); } }
    let cmd = try OpenCommand.init(alloc, "winebrowser");
    errdefer cmd.deinit();
    try cmd.addArg(safe);
    cmd.setCreationFlags(CREATE_NO_WINDOW);
    cmd.setExitPolicy(ExitStatusPolicy.StopOnFailure);
    return cmd;
}

/// Build ordered Windows launcher commands (`[winebrowser if Wine]`, `powershell.exe`, `explorer.exe`).
pub fn windowsCommandsEx(alloc: std.mem.Allocator, path: []const u8, under_wine: bool): !CommandList {
    let list = CommandList.init();
    errdefer list.deinit();

    if (under_wine) {
        const wcmd = try winebrowserCommand(alloc, path);
        try list.push(wcmd);
    }

    // PowerShell command reading target from OPEN_RS_TARGET env var (prevents code injection)
    let ps = try OpenCommand.init(alloc, "powershell.exe");
    errdefer ps.deinit();
    try ps.addArg("-NoProfile");
    try ps.addArg("-NonInteractive");
    try ps.addArg("-Command");
    try ps.addArg(POWERSHELL_SCRIPT);
    try ps.addEnv("OPEN_RS_TARGET", path);
    ps.setCreationFlags(CREATE_NO_WINDOW);
    ps.setExitPolicy(ExitStatusPolicy.StopOnFailure);
    try list.push(ps);

    // Explorer fallback with Explorer-option protection
    const safe_exp = try windowsOptionSafePath(alloc, path, true);
    defer { unsafe { alloc.free(safe_exp); } }
    let exp = try OpenCommand.init(alloc, "explorer.exe");
    errdefer exp.deinit();
    try exp.addArg(safe_exp);
    exp.setCreationFlags(CREATE_NO_WINDOW);
    exp.setExitPolicy(ExitStatusPolicy.StopOnFailure);
    try list.push(exp);

    return list;
}

/// Build Windows launcher commands using runtime Wine detection.
pub fn windowsCommands(alloc: std.mem.Allocator, path: []const u8): !CommandList {
    return windowsCommandsEx(alloc, path, isRunningUnderWine());
}

/// Build Windows command for opening `path` with explicit `app`.
pub fn windowsWithCommand(alloc: std.mem.Allocator, path: []const u8, app: []const u8): !OpenCommand {
    let cmd = try OpenCommand.init(alloc, app);
    errdefer cmd.deinit();
    try cmd.addArg(path);
    cmd.setCreationFlags(CREATE_NO_WINDOW);
    cmd.setExitPolicy(ExitStatusPolicy.StopOnFailure);
    return cmd;
}

/// Legacy `cmd /c start "" [app] path` command (mirrors `feature = "insecure"`).
pub fn legacyCmdCommand(alloc: std.mem.Allocator, path: []const u8, app: ([]const u8)?): !OpenCommand {
    let cmd = try OpenCommand.init(alloc, "cmd");
    errdefer cmd.deinit();
    try cmd.addArg("/c");
    try cmd.addArg("start");
    try cmd.addArg("\"\"");
    if (a := app) {
        const qa = try wrapInQuotes(alloc, a);
        defer { unsafe { alloc.free(qa); } }
        try cmd.addArg(qa);
    }
    const qp = try wrapInQuotes(alloc, path);
    defer { unsafe { alloc.free(qp); } }
    try cmd.addArg(qp);
    cmd.setCreationFlags(CREATE_NO_WINDOW);
    cmd.setExitPolicy(ExitStatusPolicy.StopOnFailure);
    return cmd;
}

/// Build macOS `/usr/bin/open -- <path>` command list.
pub fn macosCommands(alloc: std.mem.Allocator, path: []const u8): !CommandList {
    let list = CommandList.init();
    errdefer list.deinit();
    let cmd = try OpenCommand.init(alloc, "/usr/bin/open");
    errdefer cmd.deinit();
    try cmd.addArg("--");
    try cmd.addArg(path);
    cmd.setExitPolicy(ExitStatusPolicy.StopOnFailure);
    try list.push(cmd);
    return list;
}

/// Build macOS `/usr/bin/open -a <app> -- <path>` command.
pub fn macosWithCommand(alloc: std.mem.Allocator, path: []const u8, app: []const u8): !OpenCommand {
    let cmd = try OpenCommand.init(alloc, "/usr/bin/open");
    errdefer cmd.deinit();
    try cmd.addArg("-a");
    try cmd.addArg(app);
    try cmd.addArg("--");
    try cmd.addArg(path);
    cmd.setExitPolicy(ExitStatusPolicy.StopOnFailure);
    return cmd;
}

/// Build Haiku `open <path>` command list.
pub fn haikuCommands(alloc: std.mem.Allocator, path: []const u8): !CommandList {
    let list = CommandList.init();
    errdefer list.deinit();
    let cmd = try OpenCommand.init(alloc, "open");
    errdefer cmd.deinit();
    try cmd.addArg(path);
    try list.push(cmd);
    return list;
}

/// Build Haiku `open -a <app> <path>` command.
pub fn haikuWithCommand(alloc: std.mem.Allocator, path: []const u8, app: []const u8): !OpenCommand {
    let cmd = try OpenCommand.init(alloc, "open");
    errdefer cmd.deinit();
    try cmd.addArg("-a");
    try cmd.addArg(app);
    try cmd.addArg(path);
    return cmd;
}

/// Build Redox OS `launcher <path>` command list.
pub fn redoxCommands(alloc: std.mem.Allocator, path: []const u8): !CommandList {
    let list = CommandList.init();
    errdefer list.deinit();
    let cmd = try OpenCommand.init(alloc, "launcher");
    errdefer cmd.deinit();
    try cmd.addArg(path);
    try list.push(cmd);
    return list;
}

/// Build Redox OS `<app> <path>` command.
pub fn redoxWithCommand(alloc: std.mem.Allocator, path: []const u8, app: []const u8): !OpenCommand {
    let cmd = try OpenCommand.init(alloc, app);
    errdefer cmd.deinit();
    try cmd.addArg(path);
    return cmd;
}

/// Build iOS/visionOS `uiopen --url <path>` command list.
pub fn iosCommands(alloc: std.mem.Allocator, path: []const u8): !CommandList {
    let list = CommandList.init();
    errdefer list.deinit();
    let cmd = try OpenCommand.init(alloc, "uiopen");
    errdefer cmd.deinit();
    try cmd.addArg("--url");
    try cmd.addArg(path);
    try list.push(cmd);
    return list;
}
