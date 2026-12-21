// clipboard_win::win32_ffi — Win32 GlobalAlloc/GlobalLock/MessageWindow/Listener ABI layer (src/sys.rs & src/monitor.rs)
const std = @import("std");
import { ClipboardError } from "./types.cp";

/// Win32 Global Memory flags (`<minwinbase.h>`).
pub const GMEM_FIXED: u32 = 0x0000;
pub const GMEM_MOVEABLE: u32 = 0x0002;
pub const GMEM_ZEROINIT: u32 = 0x0040;
pub const GHND: u32 = GMEM_MOVEABLE | GMEM_ZEROINIT;
pub const GPTR: u32 = GMEM_FIXED | GMEM_ZEROINIT;

/// Win32 Window Messages for clipboard monitoring (`<winuser.h>`).
pub const WM_DESTROY: u32 = 0x0002;
pub const WM_QUIT: u32 = 0x0012;
pub const WM_CLIPBOARDUPDATE: u32 = 0x031D;
pub const WM_DRAWCLIPBOARD: u32 = 0x0308;
pub const WM_CHANGECBCHAIN: u32 = 0x030D;
pub const WM_RENDERFORMAT: u32 = 0x0305;
pub const WM_RENDERALLFORMATS: u32 = 0x0306;
pub const WM_DESTROYCLIPBOARD: u32 = 0x0307;

/// Sentinel parent HWND for message-only windows (`HWND_MESSAGE = (HWND)-3`).
pub const HWND_MESSAGE: isize = -3;

/// Simulated Win32 `HGLOBAL` movable memory block (`GlobalAlloc` / `GlobalLock` / `GlobalUnlock` / `GlobalFree`).
pub struct GlobalMemBlock {
    pub flags: u32,
    pub bytes: []u8,
    pub lock_count: u32,
    pub owned_by_system: bool,

    pub static fn alloc(allocator: std.mem.Allocator, flags: u32, byte_len: usize): !GlobalMemBlock {
        const buf = try unsafe { allocator.alloc(u8, byte_len) };
        if ((flags & GMEM_ZEROINIT) != 0) {
            @memset(buf, 0);
        }
        return .{
            .flags = flags,
            .bytes = buf,
            .lock_count = 0,
            .owned_by_system = false,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, data: []const u8): !GlobalMemBlock {
        let blk = try GlobalMemBlock.alloc(allocator, GMEM_MOVEABLE, data.len);
        @memcpy(blk.bytes, data);
        return blk;
    }

    pub fn lock(*_): ![]u8 {
        if (_.owned_by_system) return ClipboardError.AccessDenied;
        _.lock_count += 1;
        return _.bytes;
    }

    pub fn unlock(*_): !void {
        if (_.lock_count == 0) return ClipboardError.InvalidData;
        _.lock_count -= 1;
    }

    pub fn isLocked(): bool {
        return _.lock_count > 0;
    }

    pub fn size(): usize {
        return _.bytes.len;
    }

    /// Transfer ownership to the Win32 clipboard subsystem (`SetClipboardData` takes ownership of `HGLOBAL`).
    pub fn transferToSystem(*_) {
        _.owned_by_system = true;
    }

    pub fn free(*_, allocator: std.mem.Allocator) {
        if (!_.owned_by_system and _.bytes.len > 0) {
            unsafe { allocator.free(_.bytes); }
            _.bytes = &.{};
        }
    }
}

/// Win32 message queue entry (`MSG` struct equivalent).
pub struct WinMessage {
    pub hwnd: usize,
    pub message: u32,
    pub wparam: usize,
    pub lparam: isize,
    pub time_ms: u32,

    pub static fn clipboardUpdate(hwnd: usize, time_ms: u32): WinMessage {
        return .{
            .hwnd = hwnd,
            .message = WM_CLIPBOARDUPDATE,
            .wparam = 0,
            .lparam = 0,
            .time_ms = time_ms,
        };
    }

    pub static fn quit(hwnd: usize): WinMessage {
        return .{
            .hwnd = hwnd,
            .message = WM_QUIT,
            .wparam = 0,
            .lparam = 0,
            .time_ms = 0,
        };
    }

    pub fn isClipboardUpdate(): bool {
        return _.message == WM_CLIPBOARDUPDATE;
    }

    pub fn isQuit(): bool {
        return _.message == WM_QUIT or _.message == WM_DESTROY;
    }
}

/// Portable simulation of a Win32 message-only window (`CreateWindowExW` + `AddClipboardFormatListener`)
/// used by `clipboard_win::Monitor` to receive `WM_CLIPBOARDUPDATE` notifications.
pub struct MessageOnlyWindow {
    pub hwnd: usize,
    pub class_name: []u8,
    pub listener_registered: bool,
    pub destroyed: bool,
    pub queue: std.ArrayList(WinMessage),

    pub static fn create(allocator: std.mem.Allocator, hwnd: usize, class_name: []const u8): !MessageOnlyWindow {
        return .{
            .hwnd = hwnd,
            .class_name = try unsafe { allocator.dupe(u8, class_name) },
            .listener_registered = false,
            .destroyed = false,
            .queue = .empty,
        };
    }

    pub fn addClipboardFormatListener(*_): !void {
        if (_.destroyed) return ClipboardError.MonitorShutdown;
        _.listener_registered = true;
    }

    pub fn removeClipboardFormatListener(*_): !void {
        if (_.destroyed) return ClipboardError.MonitorShutdown;
        _.listener_registered = false;
    }

    pub fn postMessage(*_, allocator: std.mem.Allocator, msg: WinMessage): !void {
        if (_.destroyed) return ClipboardError.MonitorShutdown;
        try _.queue.append(allocator, msg);
    }

    pub fn postClipboardUpdate(*_, allocator: std.mem.Allocator, time_ms: u32): !void {
        if (!_.listener_registered) return;
        try _.postMessage(allocator, WinMessage.clipboardUpdate(_.hwnd, time_ms));
    }

    pub fn postQuit(*_, allocator: std.mem.Allocator): !void {
        try _.postMessage(allocator, WinMessage.quit(_.hwnd));
    }

    pub fn peekMessage(*_): WinMessage? {
        if (_.queue.items.len == 0) return null;
        return _.queue.orderedRemove(0);
    }

    pub fn pendingMessages(): usize {
        return _.queue.items.len;
    }

    pub fn destroy(*_, allocator: std.mem.Allocator) {
        _.listener_registered = false;
        _.destroyed = true;
        _.queue.deinit(allocator);
        unsafe { allocator.free(_.class_name); }
    }
}

/// Retry policy helper mirroring `clipboard_win::open_clipboard_attempts` with exponential or fixed backoff.
pub struct RetryPolicy {
    pub max_attempts: u32,
    pub base_delay_ms: u32,
    pub exponential: bool,

    pub static fn fixed(max_attempts: u32, delay_ms: u32): RetryPolicy {
        return .{ .max_attempts = max_attempts, .base_delay_ms = delay_ms, .exponential = false };
    }

    pub static fn backoff(max_attempts: u32, base_delay_ms: u32): RetryPolicy {
        return .{ .max_attempts = max_attempts, .base_delay_ms = base_delay_ms, .exponential = true };
    }

    pub fn delayForAttempt(attempt: u32): u32 {
        if (!_.exponential) return _.base_delay_ms;
        const shift: u5 = if (attempt > 10) 10 else @intCast(attempt);
        return _.base_delay_ms *| (@as(u32, 1) << shift);
    }

    pub fn totalMaxWaitMs(): u64 {
        let total: u64 = 0;
        let i: u32 = 0;
        while (i < _.max_attempts) : (i += 1) {
            total += @as(u64, _.delayForAttempt(i));
        }
        return total;
    }
}
