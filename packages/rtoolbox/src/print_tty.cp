// packages/rtoolbox/src/print_tty.cp — Write prompts directly to TTY or writer
const std = @import("std");
const builtin = @import("builtin");

pub const PrintTtyError = error{
    OpenFailed,
    WriteFailed,
    OutOfMemory,
};

/// Simple growable byte writer compatible with `printWriter`.
pub struct BufferWriter {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator): BufferWriter {
        return BufferWriter {
            allocator: allocator,
            buf: .empty,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn writeAll(*_, data: []const u8): PrintTtyError!void {
        _.buf.appendSlice(_.allocator, data) catch return PrintTtyError.OutOfMemory;
    }

    pub fn flush(*_): PrintTtyError!void {
        return;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }
}

/// Prints a message to a `BufferWriter` and flushes it.
pub fn printWriter(writer: *BufferWriter, prompt: []const u8): PrintTtyError!void {
    try writer.writeAll(prompt);
    try writer.flush();
}

/// Displays a message directly on the controlling TTY (`/dev/tty` on Unix).
pub fn printTty(prompt: []const u8): PrintTtyError!void {
    if (builtin.os.tag == .wasi || builtin.cpu.arch == .wasm32 || builtin.cpu.arch == .wasm64) {
        return writeFd(1, prompt);
    }
    const fd = std.c.open("/dev/tty", .{ .ACCMODE = .WRONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return PrintTtyError.OpenFailed;
    defer {
        * = std.c.close(fd);
    }
    return writeFd(fd, prompt);
}

fn writeFd(fd: c_int, data: []const u8): PrintTtyError!void {
    let offset: usize = 0;
    while (offset < data.len) {
        const n = std.c.write(fd, data.ptr + offset, data.len - offset);
        if (n <= 0) return PrintTtyError.WriteFailed;
        offset += @as(usize, @intCast(n));
    }
}
