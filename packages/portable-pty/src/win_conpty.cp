// portable_pty::win_conpty — Windows ConPTY (CreatePseudoConsole, ProcThreadAttributeList, ConPtySystem)
const std = @import("std");
import { CommandBuilder } from "./cmdbuilder.cp";
import { ExitStatus, PtyBytePipe, PtyError, PtySize } from "./types.cp";

/// Win32 `COORD` structure (`<wincontypes.h>`).
pub const Coord = extern struct {
    x: i16,
    y: i16,

    pub static fn fromPtySize(sz: PtySize): Coord {
        return .{
            .x = @intCast(sz.cols),
            .y = @intCast(sz.rows),
        };
    }

    pub fn toPtySize(): PtySize {
        return .{
            .rows = @intCast(_.y),
            .cols = @intCast(_.x),
            .pixel_width = 0,
            .pixel_height = 0,
        };
    }
};

/// Win32 ConPTY creation flags & process thread attribute constants.
pub const PSEUDOCONSOLE_INHERIT_CURSOR: u32 = 0x1;
pub const PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE: usize = 0x00020016;
pub const EXTENDED_STARTUPINFO_PRESENT: u32 = 0x00080000;
pub const CREATE_UNICODE_ENVIRONMENT: u32 = 0x00000400;

/// Win32 `LPPROC_THREAD_ATTRIBUTE_LIST` builder (`src/win/procthreadattr.rs`).
pub struct ProcThreadAttributeList {
    pub max_attributes: u32,
    pub count: u32,
    pub pseudoconsole_handle: usize?,
    pub initialized: bool,

    pub static fn withCapacity(max_attributes: u32): !ProcThreadAttributeList {
        if (max_attributes == 0) return PtyError.InvalidSize;
        return .{
            .max_attributes = max_attributes,
            .count = 0,
            .pseudoconsole_handle = null,
            .initialized = true,
        };
    }

    pub fn setPseudoConsole(*_, hpc: usize): !void {
        if (!_.initialized or _.count >= _.max_attributes) return PtyError.SpawnFailed;
        _.pseudoconsole_handle = hpc;
        _.count += 1;
    }

    pub fn hasPseudoConsole(): bool {
        return _.pseudoconsole_handle != null;
    }

    pub fn deinit(*_) {
        _.initialized = false;
        _.pseudoconsole_handle = null;
        _.count = 0;
    }
}

/// Windows PseudoConsole handle (`HPCON`, `src/win/psuedocon.rs`).
pub struct PseudoConsole {
    pub handle_id: usize,
    pub size: Coord,
    pub flags: u32,
    pub input_pipe: PtyBytePipe,
    pub output_pipe: PtyBytePipe,
    pub closed: bool,

    pub static fn create(handle_id: usize, size: PtySize, inherit_cursor: bool): !PseudoConsole {
        if (size.rows == 0 or size.cols == 0) return PtyError.InvalidSize;
        return .{
            .handle_id = handle_id,
            .size = Coord.fromPtySize(size),
            .flags = if (inherit_cursor) PSEUDOCONSOLE_INHERIT_CURSOR else 0,
            .input_pipe = PtyBytePipe.init(),
            .output_pipe = PtyBytePipe.init(),
            .closed = false,
        };
    }

    pub fn resize(*_, size: PtySize): !void {
        if (_.closed) return PtyError.AlreadyClosed;
        if (size.rows == 0 or size.cols == 0) return PtyError.InvalidSize;
        _.size = Coord.fromPtySize(size);
    }

    pub fn currentSize(): PtySize {
        return _.size.toPtySize();
    }

    pub fn writeInput(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        if (_.closed) return PtyError.AlreadyClosed;
        return try _.input_pipe.write(allocator, data);
    }

    pub fn readOutput(*_, dst: []u8): !usize {
        if (_.closed) return PtyError.AlreadyClosed;
        return _.output_pipe.read(dst);
    }

    pub fn injectOutput(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        if (_.closed) return PtyError.AlreadyClosed;
        return try _.output_pipe.write(allocator, data);
    }

    pub fn close(*_, allocator: std.mem.Allocator) {
        if (!_.closed) {
            _.closed = true;
            _.input_pipe.deinit(allocator);
            _.output_pipe.deinit(allocator);
        }
    }
}

/// Windows ConPTY child process handle (`src/win/mod.rs`).
pub struct WinChild {
    pub pid: u32,
    pub command_line: []u8,
    pub creation_flags: u32,
    pub status: ExitStatus?,

    pub static fn spawn(allocator: std.mem.Allocator, pid: u32, cmd: *const CommandBuilder, con: *const PseudoConsole): !WinChild {
        if (con.closed) return PtyError.AlreadyClosed;
        const cmdline = if (cmd.is_default_prog)
            try unsafe { allocator.dupe(u8, "cmd.exe") }
        else
            try cmd.buildWindowsCommandLine(allocator);
        return .{
            .pid = pid,
            .command_line = cmdline,
            .creation_flags = EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT,
            .status = null,
        };
    }

    pub fn processId(): u32 {
        return _.pid;
    }

    pub fn terminate(*_, exit_code: u32) {
        if (_.status == null) {
            _.status = ExitStatus.withExitCode(exit_code);
        }
    }

    pub fn tryWait(): ExitStatus? {
        return _.status;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.command_line); }
        if (_.status != null) _.status.?.deinit(allocator);
    }
}

/// Windows ConPTY system factory (`portable_pty::ConPtySystem`).
pub struct ConPtySystem {
    pub next_hpc: usize = 0x1000,
    pub next_pid: u32 = 4000,

    pub static fn init(): ConPtySystem {
        return .{ .next_hpc = 0x1000, .next_pid = 4000 };
    }

    pub fn openConPty(*_, size: PtySize, inherit_cursor: bool): !PseudoConsole {
        const hpc = _.next_hpc;
        _.next_hpc += 16;
        return try PseudoConsole.create(hpc, size, inherit_cursor);
    }

    pub fn spawnChild(*_, allocator: std.mem.Allocator, cmd: *const CommandBuilder, con: *const PseudoConsole): !WinChild {
        const pid = _.next_pid;
        _.next_pid += 1;
        return try WinChild.spawn(allocator, pid, cmd, con);
    }
}
