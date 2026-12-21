// WebView2 COM HRESULT, Error types, and UI thread message pump
const std = @import("std");

pub const S_OK: i32 = 0;
pub const S_FALSE: i32 = 1;
pub const E_NOTIMPL: i32 = -2147467263;
pub const E_NOINTERFACE: i32 = -2147467262;
pub const E_POINTER: i32 = -2147467261;
pub const E_ABORT: i32 = -2147467260;
pub const E_FAIL: i32 = -2147467259;
pub const E_UNEXPECTED: i32 = -2147418113;
pub const E_ACCESSDENIED: i32 = -2147024891;
pub const E_HANDLE: i32 = -2147024890;
pub const E_OUTOFMEMORY: i32 = -2147024882;
pub const E_INVALIDARG: i32 = -2147024809;
pub const E_PENDING: i32 = -2147483638;
pub const CO_E_NOTINITIALIZED: i32 = -2147221008;
pub const REGDB_E_CLASSNOTREG: i32 = -2147221164;
pub const ERROR_FILE_NOT_FOUND_HR: i32 = -2147024894;

pub const WM_NULL: u32 = 0x0000;
pub const WM_QUIT: u32 = 0x0012;
pub const WM_USER: u32 = 0x0400;
pub const WM_APP: u32 = 0x8000;

pub const WebView2Error = error{
    WindowsError,
    CallbackError,
    TaskCanceled,
    SendError,
    NullPointer,
    InvalidArgument,
    OutOfMemory,
    InvalidUtf16,
    InvalidState,
    NotFound,
    AlreadyCompleted,
    QueueEmpty,
};

pub struct HResult {
    pub code: i32,

    pub static fn ok(): HResult {
        return HResult { code: S_OK };
    }

    pub static fn fromCode(code: i32): HResult {
        return HResult { code: code };
    }

    pub fn isOk(): bool {
        return _.code >= 0;
    }

    pub fn isErr(): bool {
        return _.code < 0;
    }

    pub fn toError(): !void {
        if (_.code >= 0) return;
        if (_.code == E_POINTER) return WebView2Error.NullPointer;
        if (_.code == E_INVALIDARG) return WebView2Error.InvalidArgument;
        if (_.code == E_OUTOFMEMORY) return WebView2Error.OutOfMemory;
        return WebView2Error.WindowsError;
    }

    pub fn facility(): u16 {
        const raw: u32 = @bitCast(_.code);
        return @truncate((raw >> 16) & 0x1FFF);
    }

    pub fn statusCode(): u16 {
        const raw: u32 = @bitCast(_.code);
        return @truncate(raw & 0xFFFF);
    }

    pub fn severity(): u1 {
        const raw: u32 = @bitCast(_.code);
        return @truncate(raw >> 31);
    }

    pub fn description(): []const u8 {
        if (_.code == S_OK) return "S_OK";
        if (_.code == S_FALSE) return "S_FALSE";
        if (_.code == E_POINTER) return "E_POINTER";
        if (_.code == E_INVALIDARG) return "E_INVALIDARG";
        if (_.code == E_OUTOFMEMORY) return "E_OUTOFMEMORY";
        if (_.code == E_UNEXPECTED) return "E_UNEXPECTED";
        if (_.code == E_FAIL) return "E_FAIL";
        if (_.code == E_NOTIMPL) return "E_NOTIMPL";
        if (_.code == E_NOINTERFACE) return "E_NOINTERFACE";
        if (_.code == E_ABORT) return "E_ABORT";
        if (_.code == E_ACCESSDENIED) return "E_ACCESSDENIED";
        if (_.code == E_PENDING) return "E_PENDING";
        if (_.code == CO_E_NOTINITIALIZED) return "CO_E_NOTINITIALIZED";
        if (_.code == REGDB_E_CLASSNOTREG) return "REGDB_E_CLASSNOTREG";
        if (_.code == ERROR_FILE_NOT_FOUND_HR) return "HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)";
        return "HRESULT_UNKNOWN";
    }
}

pub struct WinMsg {
    pub hwnd: usize,
    pub message: u32,
    pub wparam: usize,
    pub lparam: isize,
    pub time: u32,
    pub pt_x: i32,
    pub pt_y: i32,

    pub static fn empty(): WinMsg {
        return WinMsg {
            hwnd: 0,
            message: WM_NULL,
            wparam: 0,
            lparam: 0,
            time: 0,
            pt_x: 0,
            pt_y: 0,
        };
    }

    pub static fn appWakeup(): WinMsg {
        return WinMsg {
            hwnd: 0,
            message: WM_APP,
            wparam: 0,
            lparam: 0,
            time: 0,
            pt_x: 0,
            pt_y: 0,
        };
    }

    pub static fn quit(exit_code: usize): WinMsg {
        return WinMsg {
            hwnd: 0,
            message: WM_QUIT,
            wparam: exit_code,
            lparam: 0,
            time: 0,
            pt_x: 0,
            pt_y: 0,
        };
    }
}

pub struct OneshotSlot {
    pub has_value: bool,
    pub result_code: i32,
    pub payload: ([]u8)?,
    pub canceled: bool,

    pub static fn init(): OneshotSlot {
        return OneshotSlot {
            has_value: false,
            result_code: S_OK,
            payload: null,
            canceled: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (buf := _.payload) {
            unsafe { allocator.free(buf); }
            _.payload = null;
        }
    }

    pub fn send(*_, allocator: std.mem.Allocator, hr: i32, text: ([]const u8)?): !void {
        if (_.has_value) return WebView2Error.AlreadyCompleted;
        _.result_code = hr;
        if (s := text) {
            const copy = try unsafe { allocator.dupe(u8, s) };
            _.payload = copy;
        }
        _.has_value = true;
    }

    pub fn cancel(*_) {
        _.canceled = true;
    }

    pub fn tryRecv(): i32? {
        if (_.has_value) return _.result_code;
        return null;
    }
}

pub struct MessagePump {
    pub queue: std.ArrayList(WinMsg),
    pub dispatched_count: usize,
    pub translated_count: usize,
    pub quit_received: bool,

    pub static fn init(): MessagePump {
        return MessagePump {
            queue: .empty,
            dispatched_count: 0,
            translated_count: 0,
            quit_received: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.queue.deinit(allocator);
    }

    pub fn postMessage(*_, allocator: std.mem.Allocator, msg: WinMsg): !void {
        try _.queue.append(allocator, msg);
    }

    pub fn postThreadAppKick(*_, allocator: std.mem.Allocator): !void {
        try _.queue.append(allocator, WinMsg.appWakeup());
    }

    pub fn postQuit(*_, allocator: std.mem.Allocator, exit_code: usize): !void {
        try _.queue.append(allocator, WinMsg.quit(exit_code));
    }

    pub fn pendingCount(): usize {
        return _.queue.items.len;
    }

    pub fn pumpOnce(*_): !bool {
        if (_.queue.items.len == 0) return false;
        const msg = _.queue.orderedRemove(0);
        if (msg.message == WM_QUIT) {
            _.quit_received = true;
            return WebView2Error.TaskCanceled;
        }
        _.translated_count += 1;
        _.dispatched_count += 1;
        return true;
    }

    pub fn waitWithPump(*_, slot: *OneshotSlot, max_iterations: usize): !HResult {
        let iter: usize = 0;
        while (iter < max_iterations) {
            if (slot.has_value) {
                const hr = HResult.fromCode(slot.result_code);
                try hr.toError();
                return hr;
            }
            if (slot.canceled) {
                return WebView2Error.TaskCanceled;
            }
            const pumped = try _.pumpOnce();
            if (!pumped) {
                if (slot.has_value) {
                    const hr = HResult.fromCode(slot.result_code);
                    try hr.toError();
                    return hr;
                }
                return WebView2Error.TaskCanceled;
            }
            iter += 1;
        }
        return WebView2Error.TaskCanceled;
    }
}
