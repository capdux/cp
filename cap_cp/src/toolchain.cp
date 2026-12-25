// cap_cp/src/toolchain.cp
// Stage 4 toolchain bridge for `cap_cp`: `brief` (cpc --strict-raii), `build`, `test`, and `deploy`.
// 100% Strict-RAII (zero raw manual heap).

import std from "std";
import { OwnedBytes } from "cap:col";

pub err ToolchainError {
    OutOfMemory,
    CommandFailed,
}

@c {
    fn system(command: [*c]const u8): c_int;
}

fn execShell(alloc: std.mem.Allocator, cmd: []const u8): i32!ToolchainError {
    let buf = OwnedBytes.init(alloc);
    buf.appendSlice(cmd) catch return ToolchainError.OutOfMemory;
    buf.appendByte(0) catch return ToolchainError.OutOfMemory;
    const rc = unsafe { system(@ptrCast(buf.asSlice().ptr)) };
    return rc;
}

/// Runs `/root/.cap/bin/cpc brief --strict-raii <target>`.
pub fn runStrictBrief(alloc: std.mem.Allocator, target: []const u8): bool!ToolchainError {
    let cmd = OwnedBytes.init(alloc);
    cmd.appendFmt("/root/.cap/bin/cpc brief --strict-raii '{s}'", .{target}) catch return ToolchainError.OutOfMemory;
    const rc = execShell(alloc, cmd.asSlice())?;
    return rc == 0;
}

/// Runs modular parallel CP tests (`cap test -m --jobs 4 [target]`).
pub fn runProjectTests(alloc: std.mem.Allocator, target: []const u8): bool!ToolchainError {
    let cmd = OwnedBytes.init(alloc);
    if (target.len > 0) {
        cmd.appendFmt("/root/.cap/bin/cap test -m '{s}'", .{target}) catch return ToolchainError.OutOfMemory;
    } else {
        cmd.appendSlice("/root/.cap/bin/cap test -m --jobs 4") catch return ToolchainError.OutOfMemory;
    }
    const rc = execShell(alloc, cmd.asSlice())?;
    return rc == 0;
}

/// Runs native build (`cap build [flags]`).
pub fn runProjectBuild(alloc: std.mem.Allocator, release: bool): bool!ToolchainError {
    const cmd: []const u8 = if (release) "/root/.cap/bin/cap build -r -f" else "/root/.cap/bin/cap build";
    const rc = execShell(alloc, cmd)?;
    return rc == 0;
}
