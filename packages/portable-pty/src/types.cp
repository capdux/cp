// portable_pty::types — PtySize, ExitStatus, PtyError, and cross-platform PTY metadata
const std = @import("std");

/// Error set for cross-platform PTY operations (`portable_pty`).
pub const PtyError = error{
    OpenFailed,
    ResizeFailed,
    InvalidSize,
    SpawnFailed,
    AlreadyClosed,
    WriterAlreadyTaken,
    NotRunning,
    AlreadyExited,
    WouldBlock,
    BrokenPipe,
    InvalidCommand,
    InvalidBaudRate,
    SerialNotOpen,
    UnsupportedPlatform,
    OutOfMemory,
};

/// Terminal window dimensions in character cells and optional pixels (`portable_pty::PtySize`).
pub struct PtySize {
    pub rows: u16 = 24,
    pub cols: u16 = 80,
    pub pixel_width: u16 = 0,
    pub pixel_height: u16 = 0,

    pub static fn defaultSize(): PtySize {
        return .{
            .rows = 24,
            .cols = 80,
            .pixel_width = 0,
            .pixel_height = 0,
        };
    }

    pub static fn init(rows: u16, cols: u16): !PtySize {
        if (rows == 0 or cols == 0) return PtyError.InvalidSize;
        return .{
            .rows = rows,
            .cols = cols,
            .pixel_width = 0,
            .pixel_height = 0,
        };
    }

    pub static fn withPixels(rows: u16, cols: u16, pixel_width: u16, pixel_height: u16): !PtySize {
        if (rows == 0 or cols == 0) return PtyError.InvalidSize;
        return .{
            .rows = rows,
            .cols = cols,
            .pixel_width = pixel_width,
            .pixel_height = pixel_height,
        };
    }

    pub fn cellCount(): u32 {
        return @as(u32, _.rows) * @as(u32, _.cols);
    }

    pub fn cellWidthPx(): u16 {
        if (_.cols == 0 or _.pixel_width == 0) return 0;
        return _.pixel_width / _.cols;
    }

    pub fn cellHeightPx(): u16 {
        if (_.rows == 0 or _.pixel_height == 0) return 0;
        return _.pixel_height / _.rows;
    }

    pub fn eql(other: PtySize): bool {
        return _.rows == other.rows and
            _.cols == other.cols and
            _.pixel_width == other.pixel_width and
            _.pixel_height == other.pixel_height;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "{d}x{d} ({d}x{d}px)",
            .{ _.cols, _.rows, _.pixel_width, _.pixel_height },
        );
    }
}

/// Process exit status returned by `Child::wait` / `Child::try_wait` (`portable_pty::ExitStatus`).
pub struct ExitStatus {
    pub exit_code: u32,
    pub signal: ([]u8)?,

    pub static fn withExitCode(code: u32): ExitStatus {
        return .{
            .exit_code = code,
            .signal = null,
        };
    }

    pub static fn withSignal(allocator: std.mem.Allocator, sig_name: []const u8): !ExitStatus {
        return .{
            .exit_code = 1,
            .signal = try unsafe { allocator.dupe(u8, sig_name) },
        };
    }

    pub fn success(): bool {
        return _.exit_code == 0 and _.signal == null;
    }

    pub fn exitCode(): u32 {
        return _.exit_code;
    }

    pub fn signalName(): ([]const u8)? {
        return _.signal;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        if (sig := _.signal) {
            return try std.fmt.allocPrint(allocator, "Terminated by signal {s}", .{sig});
        }
        return try std.fmt.allocPrint(allocator, "Exit code: {d}", .{_.exit_code});
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (sig := _.signal) {
            unsafe { allocator.free(sig); }
            _.signal = null;
        }
    }
}

/// PTY backend family (`portable_pty::native_pty_system`).
pub const PtyBackend = enum {
    UnixPty,
    WinConPty,
    SerialTty,

    pub fn name(): []const u8 {
        return switch (_) {
            .UnixPty => "unix_pty",
            .WinConPty => "win_conpty",
            .SerialTty => "serial_tty",
        };
    }
};

/// In-memory byte pipe used to back portable PTY master/slave streams.
pub struct PtyBytePipe {
    pub buf: std.ArrayList(u8),
    pub read_offset: usize = 0,
    pub eof: bool = false,

    pub static fn init(): PtyBytePipe {
        return .{ .buf = .empty, .read_offset = 0, .eof = false };
    }

    pub fn write(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        if (_.eof) return PtyError.BrokenPipe;
        try _.buf.appendSlice(allocator, data);
        return data.len;
    }

    pub fn available(): usize {
        return _.buf.items.len - _.read_offset;
    }

    pub fn read(*_, dst: []u8): usize {
        const avail = _.available();
        const n = if (dst.len < avail) dst.len else avail;
        if (n > 0) {
            @memcpy(dst[0..n], _.buf.items[_.read_offset .. _.read_offset + n]);
            _.read_offset += n;
            if (_.read_offset == _.buf.items.len) {
                _.buf.clearRetainingCapacity();
                _.read_offset = 0;
            }
        }
        return n;
    }

    pub fn closeWrite(*_) {
        _.eof = true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buf.deinit(allocator);
    }
}
