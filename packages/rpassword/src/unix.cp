// packages/rpassword/src/unix.cp — Raw TTY configuration (termios), cross-platform descriptors, and I/O driver

const std = @import("std");
const builtin = @import("builtin");
import {
    Config,
    InputTargetKind,
    OutputTargetKind,
} from "./config.cp";
import {
    RpasswordError,
    SafeBuffer,
    readCharFromSlice,
    readCharFromFd,
} from "./utf8.cp";

/// Platform backend classification (Unix termios, Windows Console API, or WASM fallback).
pub enum PlatformBackend {
    UnixTermios,
    WindowsConsole,
    WasmFallback,

    pub static fn current(): PlatformBackend {
        if (builtin.os.tag == .windows) return PlatformBackend.WindowsConsole;
        if (builtin.cpu.arch == .wasm32 or builtin.cpu.arch == .wasm64) return PlatformBackend.WasmFallback;
        return PlatformBackend.UnixTermios;
    }
}

/// Allocate a NUL-terminated path for `std.c.open`.
fn allocPathZ(alloc: std.mem.Allocator, s: []const u8): ![*:0]u8 {
    let buf = alloc.alloc(u8, s.len + 1) catch return RpasswordError.OutOfMemory;
    if (s.len > 0) @memcpy(buf[0..s.len], s);
    buf[s.len] = 0;
    return unsafe { @ptrCast(buf.ptr) };
}

fn freePathZ(alloc: std.mem.Allocator, z: [*:0]u8, orig_len: usize) {
    const raw: [*]u8 = unsafe { @ptrCast(z) };
    alloc.free(unsafe { raw[0..(orig_len + 1)] });
}

fn mapOpenErrno(err_no: c_int): RpasswordError {
    if (err_no == @intFromEnum(std.c.E.NOENT) or err_no == @intFromEnum(std.c.E.NOTDIR)) {
        return RpasswordError.NotFound;
    }
    if (err_no == @intFromEnum(std.c.E.ACCES) or err_no == @intFromEnum(std.c.E.PERM)) {
        return RpasswordError.PermissionDenied;
    }
    return RpasswordError.IoError;
}

/// Return true if `fd` refers to an interactive terminal (`isatty(fd) != 0`).
pub fn isInteractiveTerminal(fd: c_int): bool {
    if (fd < 0) return false;
    if (builtin.os.tag == .windows) return false;
    return std.c.isatty(fd) != 0;
}

/// Safely fetch POSIX `termios` state for `fd`.
pub fn safeTcgetattr(fd: c_int): !std.posix.termios {
    let term: std.posix.termios = undefined;
    if (std.c.tcgetattr(fd, &term) != 0) {
        return RpasswordError.NotATty;
    }
    return term;
}

/// Safely apply POSIX `termios` state to `fd` immediately (`TCSANOW`).
pub fn safeTcsetattr(fd: c_int, term: *const std.posix.termios): !void {
    if (std.c.tcsetattr(fd, .NOW, term) != 0) {
        return RpasswordError.IoError;
    }
}

/// Configure a `termios` struct in-place for raw password entry (disable ECHO, ICANON, ECHONL, ISIG; VMIN=1, VTIME=0).
pub fn makeRawPasswordTermios(term: *std.posix.termios) {
    term.lflag.ECHO = false;
    term.lflag.ICANON = false;
    term.lflag.ECHONL = false;
    term.lflag.ISIG = false;
    term.cc[@intFromEnum(std.posix.V.MIN)] = 1;
    term.cc[@intFromEnum(std.posix.V.TIME)] = 0;
}

/// Write all bytes to a POSIX file descriptor.
pub fn writeAllFd(fd: c_int, bytes: []const u8): !void {
    let off: usize = 0;
    while (off < bytes.len) {
        const n = std.c.write(fd, bytes[off..].ptr, bytes.len - off);
        if (n < 0) return RpasswordError.IoError;
        if (n == 0) return RpasswordError.IoError;
        off += @as(usize, @intCast(n));
    }
}

/// RAII raw-mode input/output driver supporting TTYs, regular files, file descriptors, and in-memory buffers.
pub struct RawModeInput {
    pub alloc: std.mem.Allocator;
    pub input_kind: InputTargetKind;
    pub input_data: []const u8 = "";
    pub input_pos: usize = 0;
    pub input_fd: c_int = -1;
    pub owns_input_fd: bool = false;
    pub input_is_tty: bool = false;
    pub input_term_orig: std.posix.termios? = null;

    pub output_kind: OutputTargetKind;
    pub output_buf: (*SafeBuffer)? = null;
    pub output_fd: c_int = -1;
    pub owns_output_fd: bool = false;
    pub output_is_tty: bool = false;
    pub output_term_orig: std.posix.termios? = null;

    pub force_terminal_feedback: bool = false;
    pub emit_sigint_on_ctrl_c: bool = true;

    /// Open input/output targets described by `config` and snapshot original TTY termios state.
    pub static fn init(alloc: std.mem.Allocator, config: Config): !RawModeInput {
        let self = RawModeInput {
            alloc: alloc,
            input_kind: config.input.kind,
            input_data: config.input.data,
            output_kind: config.output.kind,
            output_buf: config.output.buffer,
            force_terminal_feedback: config.force_terminal_feedback,
            emit_sigint_on_ctrl_c: config.emit_sigint_on_ctrl_c,
        };

        switch (config.input.kind) {
            .FilePath => {
                const z = try allocPathZ(alloc, config.input.file_path);
                defer freePathZ(alloc, z, config.input.file_path.len);
                const fd = std.c.open(z, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
                if (fd < 0) return mapOpenErrno(std.c._errno().*);
                self.input_fd = fd;
                self.owns_input_fd = true;
            },
            .Fd => {
                self.input_fd = config.input.fd;
                self.owns_input_fd = false;
            },
            .Data => {},
        }

        if (self.input_fd >= 0 and isInteractiveTerminal(self.input_fd)) {
            self.input_is_tty = true;
            self.input_term_orig = safeTcgetattr(self.input_fd) catch (e) {
                self.deinit();
                return e;
            };
        }

        switch (config.output.kind) {
            .FilePath => {
                const z = allocPathZ(alloc, config.output.file_path) catch (e) {
                    self.deinit();
                    return e;
                };
                defer freePathZ(alloc, z, config.output.file_path.len);
                const fd = std.c.open(z, .{ .ACCMODE = .WRONLY }, @as(std.c.mode_t, 0));
                if (fd < 0) {
                    const err_no = std.c._errno().*;
                    self.deinit();
                    return mapOpenErrno(err_no);
                }
                self.output_fd = fd;
                self.owns_output_fd = true;
            },
            .Fd => {
                self.output_fd = config.output.fd;
                self.owns_output_fd = false;
            },
            .Buffer, .Void => {},
        }

        if (self.output_fd >= 0 and isInteractiveTerminal(self.output_fd)) {
            self.output_is_tty = true;
            self.output_term_orig = safeTcgetattr(self.output_fd) catch (e) {
                self.deinit();
                return e;
            };
        }

        return self;
    }

    /// Return true if visual terminal feedback should be active.
    pub fn needsTerminalConfiguration(): bool {
        return _.input_is_tty or _.force_terminal_feedback;
    }

    /// Switch attached TTY descriptors into raw password mode.
    pub fn applyTerminalConfiguration(*_): !void {
        if (_.input_is_tty and _.input_fd >= 0) {
            let term = try safeTcgetattr(_.input_fd);
            makeRawPasswordTermios(&term);
            try safeTcsetattr(_.input_fd, &term);
        }
        if (_.output_is_tty and _.output_fd >= 0) {
            let term = try safeTcgetattr(_.output_fd);
            makeRawPasswordTermios(&term);
            try safeTcsetattr(_.output_fd, &term);
        }
    }

    /// Restore original TTY `termios` configuration if it was modified.
    pub fn restoreTerminalConfiguration(*_) {
        if (orig := _.input_term_orig) {
            if (_.input_fd >= 0) {
                * = std.c.tcsetattr(_.input_fd, .NOW, &orig);
            }
        }
        if (orig := _.output_term_orig) {
            if (_.output_fd >= 0) {
                * = std.c.tcsetattr(_.output_fd, .NOW, &orig);
            }
        }
    }

    /// Read one UTF-8 character from the configured input source.
    pub fn readChar(*_): !u21 {
        if (_.input_kind == InputTargetKind.Data) {
            return readCharFromSlice(_.input_data, &_.input_pos);
        }
        return readCharFromFd(_.input_fd);
    }

    /// Write prompt or feedback text to the configured output target.
    pub fn writeOutput(*_, text: []const u8): !void {
        if (text.len == 0) return;
        switch (_.output_kind) {
            .Void => {},
            .Buffer => {
                if (buf := _.output_buf) {
                    try buf.appendSlice(text);
                }
            },
            .FilePath, .Fd => {
                if (_.output_fd >= 0) {
                    try writeAllFd(_.output_fd, text);
                }
            },
        }
    }

    /// Restore terminal settings and optionally raise SIGINT on Ctrl-C.
    pub fn sendSignalSigint(*_): !void {
        _.restoreTerminalConfiguration();
        if (_.emit_sigint_on_ctrl_c and builtin.os.tag != .windows) {
            if (std.c.raise(std.posix.SIG.INT) != 0) {
                return RpasswordError.IoError;
            }
        }
    }

    /// Restore terminal settings and close any owned file descriptors.
    pub fn deinit(*_) {
        _.restoreTerminalConfiguration();
        if (_.owns_input_fd and _.input_fd >= 0) {
            * = std.c.close(_.input_fd);
            _.input_fd = -1;
        }
        if (_.owns_output_fd and _.output_fd >= 0) {
            * = std.c.close(_.output_fd);
            _.output_fd = -1;
        }
    }
}
