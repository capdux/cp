// portable_pty::serial — Serial port PTY adapter (SerialTty, baud rates, data bits, parity, flow control)
const std = @import("std");
import { PtyBytePipe, PtyError, PtySize } from "./types.cp";

/// Serial character data bits (`serial2::CharSize`).
pub const DataBits = enum(u8) {
    Five = 5,
    Six = 6,
    Seven = 7,
    Eight = 8,
};

/// Serial parity mode.
pub const Parity = enum {
    None,
    Odd,
    Even,

    pub fn label(): []const u8 {
        return switch (_) {
            .None => "N",
            .Odd => "O",
            .Even => "E",
        };
    }
};

/// Serial stop bits.
pub const StopBits = enum(u8) {
    One = 1,
    Two = 2,
};

/// Serial flow control mode.
pub const FlowControl = enum {
    None,
    Software,
    Hardware,

    pub fn label(): []const u8 {
        return switch (_) {
            .None => "none",
            .Software => "xon/xoff",
            .Hardware => "rts/cts",
        };
    }
};

/// Serial port configuration (`8N1` @ 9600/115200 baud default).
pub struct SerialConfig {
    pub baud_rate: u32 = 9600,
    pub data_bits: DataBits = .Eight,
    pub parity: Parity = .None,
    pub stop_bits: StopBits = .One,
    pub flow_control: FlowControl = .None,
    pub timeout_ms: u32 = 1000,

    pub static fn defaults(): SerialConfig {
        return .{};
    }

    pub static fn highSpeed115200(): SerialConfig {
        return .{ .baud_rate = 115200 };
    }

    pub fn validate(): !void {
        if (_.baud_rate == 0) return PtyError.InvalidBaudRate;
    }

    pub fn formatShort(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "{d} {d}{s}{d} ({s})",
            .{ _.baud_rate, @intFromEnum(_.data_bits), _.parity.label(), @intFromEnum(_.stop_bits), _.flow_control.label() },
        );
    }
}

/// Serial port PTY implementation (`portable_pty::serial::SerialTty`).
pub struct SerialTty {
    pub port_name: []u8,
    pub config: SerialConfig,
    pub size: PtySize,
    pub is_open: bool,
    pub rx: PtyBytePipe,
    pub tx: PtyBytePipe,

    pub static fn new(allocator: std.mem.Allocator, port_name: []const u8): !SerialTty {
        return .{
            .port_name = try unsafe { allocator.dupe(u8, port_name) },
            .config = SerialConfig.defaults(),
            .size = PtySize.defaultSize(),
            .is_open = false,
            .rx = PtyBytePipe.init(),
            .tx = PtyBytePipe.init(),
        };
    }

    pub fn setBaudRate(*_, baud: u32): !void {
        if (baud == 0) return PtyError.InvalidBaudRate;
        _.config.baud_rate = baud;
    }

    pub fn setDataBits(*_, bits: DataBits) {
        _.config.data_bits = bits;
    }

    pub fn setParity(*_, parity: Parity) {
        _.config.parity = parity;
    }

    pub fn setStopBits(*_, stop: StopBits) {
        _.config.stop_bits = stop;
    }

    pub fn setFlowControl(*_, flow: FlowControl) {
        _.config.flow_control = flow;
    }

    pub fn open(*_, size: PtySize): !void {
        try _.config.validate();
        if (size.rows == 0 or size.cols == 0) return PtyError.InvalidSize;
        _.size = size;
        _.is_open = true;
    }

    pub fn resize(*_, size: PtySize): !void {
        if (!_.is_open) return PtyError.SerialNotOpen;
        if (size.rows == 0 or size.cols == 0) return PtyError.InvalidSize;
        _.size = size;
    }

    pub fn write(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        if (!_.is_open) return PtyError.SerialNotOpen;
        return try _.tx.write(allocator, data);
    }

    pub fn read(*_, dst: []u8): !usize {
        if (!_.is_open) return PtyError.SerialNotOpen;
        return _.rx.read(dst);
    }

    pub fn loopbackFlush(*_, allocator: std.mem.Allocator): !usize {
        if (!_.is_open) return PtyError.SerialNotOpen;
        let tmp: [512]u8 = std.mem.zeroes([512]u8);
        let total: usize = 0;
        while (true) {
            const n = _.tx.read(&tmp);
            if (n == 0) break;
            * = try _.rx.write(allocator, tmp[0..n]);
            total += n;
        }
        return total;
    }

    pub fn close(*_, allocator: std.mem.Allocator) {
        _.is_open = false;
        unsafe { allocator.free(_.port_name); }
        _.rx.deinit(allocator);
        _.tx.deinit(allocator);
    }
}

/// Validate whether a baud rate is one of the standard POSIX/Win32 serial baud rates.
pub fn isStandardBaudRate(baud: u32): bool {
    return switch (baud) {
        300, 600, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600 => true,
        else => false,
    };
}
