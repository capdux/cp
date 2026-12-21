// portable_pty::pty_system — Unified NativePtySystem facade, PtySessionManager & VT escape helpers
const std = @import("std");
import { CommandBuilder } from "./cmdbuilder.cp";
import { ExitStatus, PtyBackend, PtyError, PtySize } from "./types.cp";
import { UnixChild, UnixPtyState, UnixPtySystem, masterRead, masterWrite, slaveRead, slaveWrite } from "./unix.cp";
import { ConPtySystem, PseudoConsole, WinChild } from "./win_conpty.cp";

/// POSIX / terminal signal constants dispatched via PTY control channels.
pub const PtySignal = enum(u8) {
    SigHup = 1,
    SigInt = 2,
    SigQuit = 3,
    SigKill = 9,
    SigTerm = 15,
    SigWinch = 28,

    pub fn name(): []const u8 {
        return switch (_) {
            .SigHup => "SIGHUP",
            .SigInt => "SIGINT",
            .SigQuit => "SIGQUIT",
            .SigKill => "SIGKILL",
            .SigTerm => "SIGTERM",
            .SigWinch => "SIGWINCH",
        };
    }

    pub fn controlByte(): u8? {
        return switch (_) {
            .SigInt => 0x03, // Ctrl-C
            .SigQuit => 0x1C, // Ctrl-\
            else => null,
        };
    }
};

/// Unified `NativePtySystem` facade mirroring `portable_pty::native_pty_system()`.
pub struct NativePtySystem {
    pub backend: PtyBackend,
    pub unix_sys: UnixPtySystem,
    pub win_sys: ConPtySystem,

    pub static fn initNative(): NativePtySystem {
        return .{
            .backend = .UnixPty,
            .unix_sys = UnixPtySystem.init(),
            .win_sys = ConPtySystem.init(),
        };
    }

    pub static fn initWithBackend(backend: PtyBackend): NativePtySystem {
        return .{
            .backend = backend,
            .unix_sys = UnixPtySystem.init(),
            .win_sys = ConPtySystem.init(),
        };
    }

    pub fn openUnixPty(*_, allocator: std.mem.Allocator, size: PtySize): !UnixPtyState {
        return try _.unix_sys.openPty(allocator, size);
    }

    pub fn openWinConPty(*_, size: PtySize, inherit_cursor: bool): !PseudoConsole {
        return try _.win_sys.openConPty(size, inherit_cursor);
    }

    pub fn backendName(): []const u8 {
        return _.backend.name();
    }
}

/// Tracked PTY session entry inside a `PtySessionManager`.
pub struct ManagedSession {
    pub id: u64,
    pub label: []u8,
    pub pty: UnixPtyState,
    pub child: UnixChild?,
    pub resize_count: u32,
    pub signal_count: u32,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.label); }
        if (_.child != null) _.child.?.deinit(allocator);
        _.pty.deinit(allocator);
    }
}

/// Multi-session PTY coordinator supporting resize broadcasts, signal forwarding & lifecycle tracking.
pub struct PtySessionManager {
    pub system: NativePtySystem,
    pub sessions: std.ArrayList(ManagedSession),
    pub next_id: u64,

    pub static fn init(): PtySessionManager {
        return .{
            .system = NativePtySystem.initNative(),
            .sessions = .empty,
            .next_id = 1,
        };
    }

    pub fn createSession(*_, allocator: std.mem.Allocator, label: []const u8, size: PtySize): !u64 {
        const id = _.next_id;
        _.next_id += 1;
        let pty = try _.system.openUnixPty(allocator, size);
        errdefer pty.deinit(allocator);
        const dup_label = try unsafe { allocator.dupe(u8, label) };
        errdefer { unsafe { allocator.free(dup_label); } }

        try _.sessions.append(allocator, .{
            .id = id,
            .label = dup_label,
            .pty = pty,
            .child = null,
            .resize_count = 0,
            .signal_count = 0,
        });
        return id;
    }

    fn findIndex(id: u64): usize? {
        let i: usize = 0;
        while (i < _.sessions.items.len) : (i += 1) {
            if (_.sessions.items[i].id == id) return i;
        }
        return null;
    }

    pub fn spawnInSession(*_, allocator: std.mem.Allocator, id: u64, cmd: *const CommandBuilder): !u32 {
        const idx = _.findIndex(id) orelse return PtyError.NotRunning;
        const child = try _.system.unix_sys.spawnChild(allocator, cmd, &_.sessions.items[idx].pty);
        if (_.sessions.items[idx].child != null) _.sessions.items[idx].child.?.deinit(allocator);
        _.sessions.items[idx].child = child;
        return child.processId();
    }

    pub fn resizeSession(*_, id: u64, size: PtySize): !void {
        const idx = _.findIndex(id) orelse return PtyError.NotRunning;
        try _.sessions.items[idx].pty.resize(size);
        _.sessions.items[idx].resize_count += 1;
    }

    pub fn resizeAll(*_, size: PtySize): !usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.sessions.items.len) : (i += 1) {
            if (!_.sessions.items[i].pty.closed) {
                try _.sessions.items[i].pty.resize(size);
                _.sessions.items[i].resize_count += 1;
                count += 1;
            }
        }
        return count;
    }

    pub fn sendSignal(*_, allocator: std.mem.Allocator, id: u64, sig: PtySignal): !void {
        const idx = _.findIndex(id) orelse return PtyError.NotRunning;
        _.sessions.items[idx].signal_count += 1;
        if (ctrl := sig.controlByte()) {
            const b: [1]u8 = .{ctrl};
            * = try masterWrite(allocator, &_.sessions.items[idx].pty, &b);
        }
        if (sig == .SigKill or sig == .SigTerm) {
            if (_.sessions.items[idx].child != null) {
                try _.sessions.items[idx].child.?.kill(allocator);
            }
        }
    }

    pub fn writeInput(*_, allocator: std.mem.Allocator, id: u64, data: []const u8): !usize {
        const idx = _.findIndex(id) orelse return PtyError.NotRunning;
        return try masterWrite(allocator, &_.sessions.items[idx].pty, data);
    }

    pub fn readOutput(*_, id: u64, dst: []u8): !usize {
        const idx = _.findIndex(id) orelse return PtyError.NotRunning;
        return try masterRead(&_.sessions.items[idx].pty, dst);
    }

    pub fn writeSlaveOutput(*_, allocator: std.mem.Allocator, id: u64, data: []const u8): !usize {
        const idx = _.findIndex(id) orelse return PtyError.NotRunning;
        return try slaveWrite(allocator, &_.sessions.items[idx].pty, data);
    }

    pub fn readSlaveInput(*_, id: u64, dst: []u8): !usize {
        const idx = _.findIndex(id) orelse return PtyError.NotRunning;
        return try slaveRead(&_.sessions.items[idx].pty, dst);
    }

    pub fn sessionCount(): usize {
        return _.sessions.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.sessions.items.len) : (i += 1) _.sessions.items[i].deinit(allocator);
        _.sessions.deinit(allocator);
    }
}

/// Format an ANSI CSI window-resize sequence (`ESC [ 8 ; rows ; cols t`).
pub fn formatCsiResizeSequence(allocator: std.mem.Allocator, size: PtySize): ![]u8 {
    return try std.fmt.allocPrint(allocator, "\x1b[8;{d};{d}t", .{ size.rows, size.cols });
}

/// Format an OSC 0 window title escape sequence (`ESC ] 0 ; title BEL`).
pub fn formatOscTitleSequence(allocator: std.mem.Allocator, title: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "\x1b]0;{s}\x07", .{title});
}
