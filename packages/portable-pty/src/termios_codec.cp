// portable_pty::termios_codec — POSIX termios control chars, Win32 console mode flags & serial line signals
const std = @import("std");

/// Standard POSIX `termios.c_cc` special control character indices (Linux).
pub const VINTR: usize = 0;
pub const VQUIT: usize = 1;
pub const VERASE: usize = 2;
pub const VKILL: usize = 3;
pub const VEOF: usize = 4;
pub const VTIME: usize = 5;
pub const VMIN: usize = 6;
pub const VSTART: usize = 8;
pub const VSTOP: usize = 9;
pub const VSUSP: usize = 10;
pub const VEOL: usize = 11;

/// Win32 Console input/output mode flags (`<consoleapi.h>`).
pub const ENABLE_PROCESSED_INPUT: u32 = 0x0001;
pub const ENABLE_LINE_INPUT: u32 = 0x0002;
pub const ENABLE_ECHO_INPUT: u32 = 0x0004;
pub const ENABLE_WINDOW_INPUT: u32 = 0x0008;
pub const ENABLE_MOUSE_INPUT: u32 = 0x0010;
pub const ENABLE_EXTENDED_FLAGS: u32 = 0x0080;
pub const ENABLE_VIRTUAL_TERMINAL_INPUT: u32 = 0x0200;

pub const ENABLE_PROCESSED_OUTPUT: u32 = 0x0001;
pub const ENABLE_WRAP_AT_EOL_OUTPUT: u32 = 0x0002;
pub const ENABLE_VIRTUAL_TERMINAL_PROCESSING: u32 = 0x0004;
pub const DISABLE_NEWLINE_AUTO_RETURN: u32 = 0x0008;

/// Portable POSIX `c_cc` control-character table (`[16]u8`).
pub struct ControlChars {
    pub cc: [16]u8,

    pub static fn posixDefaults(): ControlChars {
        let cc: [16]u8 = std.mem.zeroes([16]u8);
        cc[VINTR] = 0x03; // ^C
        cc[VQUIT] = 0x1C; // ^\
        cc[VERASE] = 0x7F; // DEL
        cc[VKILL] = 0x15; // ^U
        cc[VEOF] = 0x04; // ^D
        cc[VSTART] = 0x11; // ^Q
        cc[VSTOP] = 0x13; // ^S
        cc[VSUSP] = 0x1A; // ^Z
        cc[VMIN] = 1;
        cc[VTIME] = 0;
        return .{ .cc = cc };
    }

    pub fn get(index: usize): u8 {
        if (index >= 16) return 0;
        return _.cc[index];
    }

    pub fn set(*_, index: usize, val: u8) {
        if (index < 16) _.cc[index] = val;
    }

    pub fn isInterruptByte(b: u8): bool {
        return b != 0 and b == _.cc[VINTR];
    }

    pub fn isEofByte(b: u8): bool {
        return b != 0 and b == _.cc[VEOF];
    }
}

/// Win32 console mode bitmask pair for ConPTY input & output handles.
pub struct WinConsoleMode {
    pub input_mode: u32,
    pub output_mode: u32,

    pub static fn virtualTerminalDefaults(): WinConsoleMode {
        return .{
            .input_mode = ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS,
            .output_mode = ENABLE_PROCESSED_OUTPUT | ENABLE_WRAP_AT_EOL_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING,
        };
    }

    pub static fn cookedDefaults(): WinConsoleMode {
        return .{
            .input_mode = ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT,
            .output_mode = ENABLE_PROCESSED_OUTPUT | ENABLE_WRAP_AT_EOL_OUTPUT,
        };
    }

    pub fn hasVirtualTerminalInput(): bool {
        return (_.input_mode & ENABLE_VIRTUAL_TERMINAL_INPUT) != 0;
    }

    pub fn hasVirtualTerminalOutput(): bool {
        return (_.output_mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
    }

    pub fn enableRawVt(*_) {
        _.input_mode = ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_EXTENDED_FLAGS;
        _.output_mode |= ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING | DISABLE_NEWLINE_AUTO_RETURN;
    }
}

/// RS-232 modem control & status line signals for `SerialTty`.
pub struct SerialLineSignals {
    pub dtr: bool = true,
    pub rts: bool = true,
    pub cts: bool = false,
    pub dsr: bool = false,
    pub cd: bool = false,
    pub ri: bool = false,

    pub static fn defaults(): SerialLineSignals {
        return .{};
    }

    pub fn setDtr(*_, active: bool) {
        _.dtr = active;
    }

    pub fn setRts(*_, active: bool) {
        _.rts = active;
    }

    pub fn isReadyToTransmit(): bool {
        return _.dtr and _.rts;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "DTR={} RTS={} CTS={} DSR={} CD={} RI={}",
            .{ _.dtr, _.rts, _.cts, _.dsr, _.cd, _.ri },
        );
    }
}

/// Strip basic ANSI CSI escape sequences (`ESC [ ... <final>`) from terminal output for log capture.
pub fn stripAnsiEscapes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0x1B and i + 1 < input.len and input[i + 1] == '[') {
            i += 2;
            while (i < input.len) {
                const c = input[i];
                i += 1;
                if (c >= 0x40 and c <= 0x7E) break;
            }
        } else {
            try out.append(allocator, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}
