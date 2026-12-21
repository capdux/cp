// packages/open/src/wsl.cp — WSL PowerShell interop command builder and path translation

const std = @import("std");
import { isAlpha } from "cap:ascii";
import {
    OpenError,
    OpenCommand,
    ExitStatusPolicy,
    getEnvVar,
} from "./command.cp";

/// Embedded PowerShell script that opens `$env:OPEN_RS_TARGET` safely as data (never shell code).
pub const POWERSHELL_SCRIPT: []const u8 =
    "# Start-Process resolves wildcard patterns in parent directories. Invoke-Item\n" ++
    "# accepts literal paths; retain Start-Process for URLs and application names.\n" ++
    "$ErrorActionPreference = 'Stop'\n" ++
    "if (Test-Path -LiteralPath $env:OPEN_RS_TARGET) {\n" ++
    "    Invoke-Item -LiteralPath $env:OPEN_RS_TARGET\n" ++
    "} else {\n" ++
    "    Start-Process -FilePath $env:OPEN_RS_TARGET\n" ++
    "}\n";

/// Convert a WSL drvfs mount path into a Windows drive path:
/// - `/mnt/c` -> `C:\`
/// - `/mnt/c/Users/alice/doc.pdf` -> `C:\Users\alice\doc.pdf`
/// - `/home/alice/doc.pdf` -> `null`
pub fn drvfsPath(alloc: std.mem.Allocator, path: []const u8): !(([]u8)?) {
    if (!std.mem.startsWith(u8, path, "/mnt/")) return null;
    const rest = path[5..];
    if (rest.len == 0) return null;
    const drive = rest[0];
    if (!isAlpha(drive)) return null;

    const upper_drive: u8 = if (drive >= 'a' and drive <= 'z') (drive - 32) else drive;
    if (rest.len == 1) {
        let out = unsafe { alloc.alloc(u8, 3) } catch return OpenError.OutOfMemory;
        out[0] = upper_drive;
        out[1] = ':';
        out[2] = '\\';
        return out;
    }
    if (rest[1] != '/') return null;

    const tail = rest[2..];
    let out = unsafe { alloc.alloc(u8, 3 + tail.len) } catch return OpenError.OutOfMemory;
    out[0] = upper_drive;
    out[1] = ':';
    out[2] = '\\';
    for (i of 0..tail.len) {
        const idx: usize = @intCast(i);
        out[3 + idx] = if (tail[idx] == '/') '\\' else tail[idx];
    }
    return out;
}

/// Convert a WSL Linux path into a Windows-accessible interop path:
/// - `https://example.com` -> `https://example.com` (unchanged)
/// - `/mnt/c/Users/alice/doc.pdf` -> `C:\Users\alice\doc.pdf`
/// - `/home/alice/doc.pdf` with distro `"Ubuntu"` -> `\\wsl$\Ubuntu\home\alice\doc.pdf`
pub fn interopPath(alloc: std.mem.Allocator, path: []const u8, distro: ([]const u8)?): ![]u8 {
    if (path.len == 0 or path[0] != '/') {
        return unsafe { alloc.dupe(u8, path) } catch return OpenError.OutOfMemory;
    }
    if (win_path := try drvfsPath(alloc, path)) {
        return win_path;
    }
    if (d := distro) {
        if (d.len > 0) {
            const prefix = "\\\\wsl$\\";
            const total = prefix.len + d.len + path.len;
            let out = unsafe { alloc.alloc(u8, total) } catch return OpenError.OutOfMemory;
            @memcpy(out[0..prefix.len], prefix);
            @memcpy(out[prefix.len..(prefix.len + d.len)], d);
            const base = prefix.len + d.len;
            for (i of 0..path.len) {
                const idx: usize = @intCast(i);
                out[base + idx] = if (path[idx] == '/') '\\' else path[idx];
            }
            return out;
        }
    }
    return unsafe { alloc.dupe(u8, path) } catch return OpenError.OutOfMemory;
}

/// Prepend `OPEN_RS_TARGET` to `WSLENV` so WSL forwards it to Windows PowerShell processes.
pub fn wslenvWithTarget(alloc: std.mem.Allocator, existing: ([]const u8)?): ![]u8 {
    const tag = "OPEN_RS_TARGET";
    if (ex := existing) {
        if (ex.len > 0) {
            let out = unsafe { alloc.alloc(u8, tag.len + 1 + ex.len) } catch return OpenError.OutOfMemory;
            @memcpy(out[0..tag.len], tag);
            out[tag.len] = ':';
            @memcpy(out[(tag.len + 1)..], ex);
            return out;
        }
    }
    return unsafe { alloc.dupe(u8, tag) } catch return OpenError.OutOfMemory;
}

/// Build the WSL PowerShell command with explicit distro and existing `WSLENV` value.
pub fn wslCommandWithDistro(
    alloc: std.mem.Allocator,
    path: []const u8,
    distro: ([]const u8)?,
    existing_wslenv: ([]const u8)?,
): !OpenCommand {
    const target = try interopPath(alloc, path, distro);
    defer { unsafe { alloc.free(target); } }
    const wslenv = try wslenvWithTarget(alloc, existing_wslenv);
    defer { unsafe { alloc.free(wslenv); } }

    let cmd = try OpenCommand.init(alloc, "powershell.exe");
    errdefer cmd.deinit();
    try cmd.addArg("-NoProfile");
    try cmd.addArg("-NonInteractive");
    try cmd.addArg("-Command");
    try cmd.addArg(POWERSHELL_SCRIPT);
    try cmd.addEnv("WSLENV", wslenv);
    try cmd.addEnv("OPEN_RS_TARGET", target);
    cmd.setExitPolicy(ExitStatusPolicy.RetryOnFailure);
    return cmd;
}

/// Build the WSL PowerShell command using the current process environment (`WSL_DISTRO_NAME`, `WSLENV`).
pub fn wslCommand(alloc: std.mem.Allocator, path: []const u8): !OpenCommand {
    return wslCommandWithDistro(
        alloc,
        path,
        getEnvVar("WSL_DISTRO_NAME"),
        getEnvVar("WSLENV"),
    );
}
