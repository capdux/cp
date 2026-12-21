// portable_pty::unix — POSIX PTY master/slave pair, winsize/termios ioctls, and UnixChild (src/unix.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { CommandBuilder } from "./cmdbuilder.cp";
import { ExitStatus, PtyBytePipe, PtyError, PtySize } from "./types.cp";

/// POSIX `ioctl` request constants for PTY control (`<sys/ioctl.h>` on Linux x86_64).
pub const TIOCGWINSZ: u32 = 0x5413;
pub const TIOCSWINSZ: u32 = 0x5414;
pub const TIOCSCTTY: u32 = 0x540E;
pub const TIOCGPGRP: u32 = 0x540F;
pub const TIOCSPGRP: u32 = 0x5410;

/// C-ABI `struct winsize` (`<sys/ioctl.h>`).
pub const Winsize = extern struct {
    ws_row: u16 = 24,
    ws_col: u16 = 80,
    ws_xpixel: u16 = 0,
    ws_ypixel: u16 = 0,

    pub static fn fromPtySize(sz: PtySize): Winsize {
        return .{
            .ws_row = sz.rows,
            .ws_col = sz.cols,
            .ws_xpixel = sz.pixel_width,
            .ws_ypixel = sz.pixel_height,
        };
    }

    pub fn toPtySize(): PtySize {
        return .{
            .rows = _.ws_row,
            .cols = _.ws_col,
            .pixel_width = _.ws_xpixel,
            .pixel_height = _.ws_ypixel,
        };
    }
};

/// POSIX termios flag configuration snapshot for a PTY slave.
pub struct TermiosConfig {
    pub echo: bool = true,
    pub canonical: bool = true,
    pub isig: bool = true,
    pub opost: bool = true,
    pub onlcr: bool = true,
    pub icrnl: bool = true,
    pub iutf8: bool = true,

    pub static fn cooked(): TermiosConfig {
        return .{};
    }

    pub static fn raw(): TermiosConfig {
        return .{
            .echo = false,
            .canonical = false,
            .isig = false,
            .opost = false,
            .onlcr = false,
            .icrnl = false,
            .iutf8 = true,
        };
    }

    pub fn isRaw(): bool {
        return !_.echo and !_.canonical and !_.isig;
    }
}

/// Shared state backing a POSIX PTY master/slave pair (`openpty(3)`).
pub struct UnixPtyState {
    pub master_fd: i32,
    pub slave_fd: i32,
    pub pts_name: []u8,
    pub winsize: Winsize,
    pub termios: TermiosConfig,
    pub master_to_slave: PtyBytePipe,
    pub slave_to_master: PtyBytePipe,
    pub writer_taken: bool = false,
    pub process_group_leader: i32? = null,
    pub closed: bool = false,

    pub static fn create(allocator: std.mem.Allocator, master_fd: i32, slave_fd: i32, pts_idx: u32, size: PtySize): !UnixPtyState {
        const name = try std.fmt.allocPrint(allocator, "/dev/pts/{d}", .{pts_idx});
        return .{
            .master_fd = master_fd,
            .slave_fd = slave_fd,
            .pts_name = name,
            .winsize = Winsize.fromPtySize(size),
            .termios = TermiosConfig.cooked(),
            .master_to_slave = PtyBytePipe.init(),
            .slave_to_master = PtyBytePipe.init(),
            .writer_taken = false,
            .process_group_leader = null,
            .closed = false,
        };
    }

    pub fn resize(*_, size: PtySize): !void {
        if (_.closed) return PtyError.AlreadyClosed;
        if (size.rows == 0 or size.cols == 0) return PtyError.InvalidSize;
        _.winsize = Winsize.fromPtySize(size);
    }

    pub fn getSize(): !PtySize {
        if (_.closed) return PtyError.AlreadyClosed;
        return _.winsize.toPtySize();
    }

    pub fn setRawMode(*_) {
        _.termios = TermiosConfig.raw();
    }

    pub fn setCookedMode(*_) {
        _.termios = TermiosConfig.cooked();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.closed = true;
        unsafe { allocator.free(_.pts_name); }
        _.master_to_slave.deinit(allocator);
        _.slave_to_master.deinit(allocator);
    }
}

/// Handle to a spawned child process attached to a `UnixPtyState` (`portable_pty::UnixChild`).
pub struct UnixChild {
    pub pid: u32,
    pub command_line: []u8,
    pub status: ExitStatus?,
    pub killed: bool,

    pub static fn spawn(allocator: std.mem.Allocator, pid: u32, cmd: *const CommandBuilder, pty: *UnixPtyState): !UnixChild {
        if (pty.closed) return PtyError.AlreadyClosed;
        const preview = if (cmd.is_default_prog)
            try unsafe { allocator.dupe(u8, "/bin/sh") }
        else
            try cmd.buildPosixShellLine(allocator);
        pty.process_group_leader = @intCast(pid);
        return .{
            .pid = pid,
            .command_line = preview,
            .status = null,
            .killed = false,
        };
    }

    pub fn processId(): u32 {
        return _.pid;
    }

    pub fn completeWithCode(*_, code: u32) {
        if (_.status == null) {
            _.status = ExitStatus.withExitCode(code);
        }
    }

    pub fn kill(*_, allocator: std.mem.Allocator): !void {
        if (_.status != null) return;
        _.killed = true;
        _.status = try ExitStatus.withSignal(allocator, "SIGKILL");
    }

    pub fn tryWait(): ExitStatus? {
        return _.status;
    }

    pub fn isRunning(): bool {
        return _.status == null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.command_line); }
        if (_.status != null) _.status.?.deinit(allocator);
    }
}

/// POSIX PTY system factory (`portable_pty::UnixPtySystem`).
pub struct UnixPtySystem {
    pub next_fd: i32 = 10,
    pub next_pts: u32 = 0,
    pub next_pid: u32 = 2000,

    pub static fn init(): UnixPtySystem {
        return .{ .next_fd = 10, .next_pts = 0, .next_pid = 2000 };
    }

    pub fn openPty(*_, allocator: std.mem.Allocator, size: PtySize): !UnixPtyState {
        if (size.rows == 0 or size.cols == 0) return PtyError.InvalidSize;
        const mfd = _.next_fd;
        const sfd = _.next_fd + 1;
        const pts = _.next_pts;
        _.next_fd += 2;
        _.next_pts += 1;
        return try UnixPtyState.create(allocator, mfd, sfd, pts, size);
    }

    pub fn spawnChild(*_, allocator: std.mem.Allocator, cmd: *const CommandBuilder, pty: *UnixPtyState): !UnixChild {
        const pid = _.next_pid;
        _.next_pid += 1;
        return try UnixChild.spawn(allocator, pid, cmd, pty);
    }
}

/// Write bytes from master side (user input) toward the slave PTY.
pub fn masterWrite(allocator: std.mem.Allocator, pty: *UnixPtyState, data: []const u8): !usize {
    if (pty.closed) return PtyError.AlreadyClosed;
    return try pty.master_to_slave.write(allocator, data);
}

/// Read bytes on master side (terminal output produced by slave process).
pub fn masterRead(pty: *UnixPtyState, dst: []u8): !usize {
    if (pty.closed) return PtyError.AlreadyClosed;
    return pty.slave_to_master.read(dst);
}

/// Write bytes from slave side (child stdout/stderr) toward the master PTY,
/// translating LF to CRLF when `termios.opost && termios.onlcr`.
pub fn slaveWrite(allocator: std.mem.Allocator, pty: *UnixPtyState, data: []const u8): !usize {
    if (pty.closed) return PtyError.AlreadyClosed;
    if (pty.termios.opost and pty.termios.onlcr) {
        let translated = OwnedBytes.init(allocator);
        for (b of data) {
            if (b == '\n') try translated.appendByte('\r');
            try translated.appendByte(b);
        }
        * = try pty.slave_to_master.write(allocator, translated.items);
        return data.len;
    }
    return try pty.slave_to_master.write(allocator, data);
}

/// Read bytes on slave side (child stdin).
pub fn slaveRead(pty: *UnixPtyState, dst: []u8): !usize {
    if (pty.closed) return PtyError.AlreadyClosed;
    return pty.master_to_slave.read(dst);
}
