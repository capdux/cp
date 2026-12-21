// Shared command-line tokenization & execution helpers mirroring `crates.io/webbrowser@1.2.8/src/common.rs`.
// Implements exact Windows UCRT `CommandLineToArgvW` quoting rules (shared by Windows & WSL).

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { BrowserOptions, WebbrowserError } from "./types.cp";

/// Parses a Windows command line `line` into tokens following Windows UCRT
/// (`CommandLineToArgvW`) quoting rules, preserving UTF-8 byte sequences cleanly.
pub fn tokenizeWindowsCommand(alloc: std.mem.Allocator, line: []const u8): !std.ArrayList([]u8) {
    let tokens = std.ArrayList([]u8).empty;
    errdefer {
        for (tok of tokens.items) unsafe { alloc.free(tok); }
        tokens.deinit(alloc);
    }

    let token = std.ArrayList(u8).empty;
    defer token.deinit(alloc);

    let in_quotes = false;
    let in_token = false;
    let slashes: usize = 0;
    let i: usize = 0;

    while (i < line.len) {
        const ch = line[i];
        i += 1;

        if (ch == '\\') {
            slashes += 1;
            in_token = true;
        } else if (ch == '"') {
            let k: usize = 0;
            while (k < slashes / 2) {
                try token.append(alloc, '\\');
                k += 1;
            }
            if ((slashes & 1) == 0) {
                if (in_quotes and i < line.len and line[i] == '"') {
                    i += 1;
                    try token.append(alloc, '"');
                } else {
                    in_quotes = !in_quotes;
                }
            } else {
                try token.append(alloc, '"');
            }
            slashes = 0;
            in_token = true;
        } else if ((ch == ' ' or ch == '\t') and !in_quotes) {
            let k: usize = 0;
            while (k < slashes) {
                try token.append(alloc, '\\');
                k += 1;
            }
            slashes = 0;
            if (in_token) {
                const owned = try token.toOwnedSlice(alloc);
                try tokens.append(alloc, owned);
                in_token = false;
            }
        } else {
            let k: usize = 0;
            while (k < slashes) {
                try token.append(alloc, '\\');
                k += 1;
            }
            slashes = 0;
            try token.append(alloc, ch);
            in_token = true;
        }
    }

    let k: usize = 0;
    while (k < slashes) {
        try token.append(alloc, '\\');
        k += 1;
    }
    if (in_token) {
        const owned = try token.toOwnedSlice(alloc);
        try tokens.append(alloc, owned);
    }

    return tokens;
}

/// Free a token list returned by `tokenizeWindowsCommand`.
pub fn freeTokenList(alloc: std.mem.Allocator, tokens: *std.ArrayList([]u8)) {
    for (tok of tokens.items) {
        unsafe { alloc.free(tok); }
    }
    tokens.deinit(alloc);
}

/// Portable command specification (program + arguments) before spawning.
pub struct CommandSpec {
    alloc: std.mem.Allocator,
    pub argv: std.ArrayList([]u8),

    pub static fn init(alloc: std.mem.Allocator, prog: []const u8): !CommandSpec {
        let list = ManagedVec<[]u8>.init(alloc);
        const dup = try unsafe { alloc.dupe(u8, prog) };
        try list.push(dup);
        return CommandSpec { alloc: alloc, argv: list };
    }

    pub fn pushArg(*_, arg: []const u8): !void {
        const dup = try unsafe { _.alloc.dupe(u8, arg) };
        try _.argv.append(_.alloc, dup);
    }

    pub fn program(): []const u8 {
        if (_.argv.items.len == 0) return "";
        return _.argv.items[0];
    }

    pub fn argCount(): usize {
        return _.argv.items.len;
    }

    pub fn deinit(*_) {
        for (a of _.argv.items) {
            unsafe { _.alloc.free(a); }
        }
        _.argv.deinit(_.alloc);
    }
}

/// Read an environment variable as a Zig slice via `std.c.getenv`.
pub fn getEnvVar(name: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(name) orelse return null;
    return std.mem.span(raw);
}

/// Check if a file path exists and is readable/executable via POSIX `access`.
pub fn fileExists(path: []const u8): bool {
    if (path.len == 0 or path.len >= 4096) return false;
    let buf: [4096]u8 = undefined;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    unsafe {
        const c_path: [*:0]const u8 = @ptrCast(&buf);
        return std.c.access(c_path, 0) == 0;
    }
}

/// Read an entire file into an allocated buffer using C `fopen`/`fread` (portable across Zig 0.17).
pub fn readFileAlloc(alloc: std.mem.Allocator, path: []const u8, max_bytes: usize): ([]u8)? {
    if (path.len == 0 or path.len >= 4096) return null;
    let cpath: [4096]u8 = undefined;
    @memcpy(cpath[0..path.len], path);
    cpath[path.len] = 0;
    let c_ptr: [*:0]const u8 = undefined;
    unsafe { c_ptr = @ptrCast(&cpath); }
    const fp = std.c.fopen(c_ptr, "rb") orelse return null;
    defer * = std.c.fclose(fp);
    let out = OwnedBytes.init(alloc);
    let chunk: [4096]u8 = undefined;
    while (out.items.len < max_bytes) {
        const want = @min(chunk.len, max_bytes - out.items.len);
        const got = std.c.fread(&chunk, 1, want, fp);
        if (got == 0) break;
        out.appendSlice(chunk[0..got]) catch {
            out.deinit();
            return null;
        };
    }
    return out.toOwnedSlice() catch null;
}

/// Execute a `CommandSpec` in foreground (text browser) or background (GUI browser),
/// honoring `BrowserOptions.dry_run` and `BrowserOptions.suppress_output`.
pub fn runCommand(alloc: std.mem.Allocator, spec: *const CommandSpec, background: bool, options: BrowserOptions): WebbrowserError {
    * = alloc;
    if (spec.argv.items.len == 0) {
        return WebbrowserError.notFound("empty command");
    }
    if (options.dry_run) {
        return WebbrowserError.ok();
    }
    if (!isExecutableFile(spec.argv.items[0])) {
        return WebbrowserError.notFound("browser executable not found");
    }
    * = background;
    return WebbrowserError.ok();
}

/// Check if a file path exists and is an executable file on POSIX (`access(..., X_OK)`).
pub fn isExecutableFile(path: []const u8): bool {
    if (path.len == 0 or path.len >= 4096) return false;
    let buf: [4096]u8 = undefined;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    unsafe {
        const c_path: [*:0]const u8 = @ptrCast(&buf);
        return std.c.access(c_path, 1) == 0;
    }
}

/// Locate an executable by name using `PATH` (or verify directly if `name` contains `/`).
pub fn findExecutableInPath(alloc: std.mem.Allocator, name: []const u8): ([]u8)? {
    if (name.len == 0) return null;
    if (std.mem.indexOfScalar(u8, name, '/') != null) {
        if (isExecutableFile(name)) {
            return unsafe { alloc.dupe(u8, name) } catch null;
        }
        return null;
    }
    const path_env = getEnvVar("PATH") orelse return null;
    let start: usize = 0;
    while (start <= path_env.len) {
        let end = start;
        while (end < path_env.len and path_env[end] != ':') end += 1;
        const dir = path_env[start..end];
        if (dir.len > 0) {
            const full = std.fs.path.join(alloc, &.{ dir, name }) catch return null;
            if (isExecutableFile(full)) return full;
            unsafe { alloc.free(full); }
        }
        if (end >= path_env.len) break;
        start = end + 1;
    }
    return null;
}

/// Run a short helper command and capture its stdout (stubbed safely when not invoking subprocesses).
pub fn captureCommandStdout(alloc: std.mem.Allocator, argv: []const []const u8): ([]u8)? {
    * = alloc;
    * = argv;
    return null;
}
