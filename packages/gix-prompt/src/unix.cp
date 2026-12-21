// Unix TTY prompting and termios echo-suppression for gix-prompt
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Mode, Options, PromptError } from "./types.cp";

pub const TTY_PATH: []const u8 = "/dev/tty";

@c {
    fn open(path: [*:0]const u8, flags: c_int, ...): c_int;
    fn close(fd: c_int): c_int;
    fn read(fd: c_int, buf: [*]u8, count: usize): isize;
    fn write(fd: c_int, buf: [*]const u8, count: usize): isize;
}

const O_RDWR: c_int = 2;

/// RAII guard that restores saved terminal `termios` state on drop or explicit restore.
pub struct RestoreTerminalStateOnDrop {
    fd: std.posix.fd_t,
    saved: (std.posix.termios)? = null,

    pub fn restoreTermState(*_): PromptError!void {
        if (prev := _.saved) {
            _.saved = null;
            std.posix.tcsetattr(_.fd, .FLUSH, prev) catch return PromptError.TerminalConfigurationFailed;
        }
    }

    pub fn deinit(*_) {
        if (prev := _.saved) {
            _.saved = null;
            std.posix.tcsetattr(_.fd, .FLUSH, prev) catch {};
        }
        * = close(_.fd);
    }
}

fn saveTermStateAndDisableEcho(fd: std.posix.fd_t): PromptError!RestoreTerminalStateOnDrop {
    const prev = std.posix.tcgetattr(fd) catch return PromptError.TerminalConfigurationFailed;
    let next = prev;
    next.lflag.ECHO = false;
    next.lflag.ECHONL = true;
    std.posix.tcsetattr(fd, .FLUSH, next) catch return PromptError.TerminalConfigurationFailed;
    return RestoreTerminalStateOnDrop { fd: fd, saved: prev };
}

fn writeAllFd(fd: c_int, data: []const u8): PromptError!void {
    let written: usize = 0;
    while (written < data.len) {
        const n = write(fd, data.ptr + written, data.len - written);
        if (n <= 0) return PromptError.TtyIoFailed;
        written += @as(usize, @intCast(n));
    }
}

/// Read a single line from `fd` up to and including `\n` (or EOF).
pub fn readLineFromFd(allocator: std.mem.Allocator, fd: c_int): PromptError![]u8 {
    let buf = OwnedBytes.init(allocator);
    let byte: [1]u8 = undefined;
    while (true) {
        const n = read(fd, &byte, 1);
        if (n < 0) return PromptError.TtyIoFailed;
        if (n == 0) break;
        buf.appendByte(byte[0]) catch return PromptError.OutOfMemory;
        if (byte[0] == '\n') break;
    }
    return buf.toOwnedSlice() catch return PromptError.OutOfMemory;
}

/// Trim trailing line endings according to the prompt `Mode`.
pub fn trimPromptOutput(allocator: std.mem.Allocator, raw: []const u8, mode: Mode): PromptError![]u8 {
    if (mode == .visible) {
        return unsafe { allocator.dupe(u8, std.mem.trimEnd(u8, raw, " \t\r\n")) } catch return PromptError.OutOfMemory;
    }
    let end = raw.len;
    if (end > 0 && raw[end - 1] == '\n') end -= 1;
    if (end > 0 && raw[end - 1] == '\r') end -= 1;
    return unsafe { allocator.dupe(u8, raw[0..end]) } catch return PromptError.OutOfMemory;
}

/// Prompt using explicit read/write file descriptors (useful for testing without `/dev/tty`).
pub fn askWithFds(allocator: std.mem.Allocator, prompt: []const u8, opts: Options, read_fd: c_int, write_fd: c_int): PromptError![]u8 {
    if (opts.mode == .disable) return PromptError.TerminalPromptsDisabled;
    try writeAllFd(write_fd, prompt);
    const raw = try readLineFromFd(allocator, read_fd);
    defer { unsafe { allocator.free(raw); } }
    return try trimPromptOutput(allocator, raw, opts.mode);
}

/// Ask the user given a `prompt` on the Unix controlling terminal (`/dev/tty`).
pub fn ask(allocator: std.mem.Allocator, prompt: []const u8, opts: Options): PromptError![]u8 {
    if (opts.mode == .disable) return PromptError.TerminalPromptsDisabled;
    const fd = open("/dev/tty", O_RDWR);
    if (fd < 0) return PromptError.TtyIoFailed;

    if (opts.mode == .hidden) {
        let guard = saveTermStateAndDisableEcho(fd) catch |e| {
            * = close(fd);
            return e;
        };
        defer guard.deinit();
        try writeAllFd(fd, prompt);
        const raw = try readLineFromFd(allocator, fd);
        defer { unsafe { allocator.free(raw); } }
        try guard.restoreTermState();
        return try trimPromptOutput(allocator, raw, .hidden);
    }

    defer {
        * = close(fd);
    }
    try writeAllFd(fd, prompt);
    const raw = try readLineFromFd(allocator, fd);
    defer { unsafe { allocator.free(raw); } }
    return try trimPromptOutput(allocator, raw, .visible);
}
