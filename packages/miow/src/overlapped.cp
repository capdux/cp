// Overlapped I/O tracking state and WSABUF descriptor
// mirroring `crates.io/miow@0.6.1/src/overlapped.rs` and Win32 `OVERLAPPED` / `WSABUF`.

const std = @import("std");
import {
    MiowError,
    ERROR_SUCCESS,
    ERROR_OPERATION_ABORTED,
    ERROR_IO_INCOMPLETE,
} from "./constants.cp";

let g_next_event_handle: usize = 0x2000_0001;

fn allocEventHandle(): usize {
    const h = g_next_event_handle;
    g_next_event_handle += 1;
    return h;
}

/// C-ABI layout compatible representation of Win32 `OVERLAPPED`.
pub struct RawOverlapped {
    pub internal: usize,
    pub internal_high: usize,
    pub offset: u32,
    pub offset_high: u32,
    pub h_event: usize,

    pub static fn zero(): RawOverlapped {
        return RawOverlapped { internal: 0, internal_high: 0, offset: 0, offset_high: 0, h_event: 0 };
    }

    pub fn offset64(): u64 {
        return (_.offset as u64) | ((_.offset_high as u64) << 32);
    }

    pub fn setOffset64(*_, value: u64) {
        _.offset = (value & 0xFFFF_FFFF) as u32;
        _.offset_high = ((value >> 32) & 0xFFFF_FFFF) as u32;
    }
}

/// Lifecycle state of an `Overlapped` I/O tracking structure.
pub enum OverlappedState {
    Idle,
    Pending,
    Completed,
    Failed,
    Cancelled,
}

/// A wrapper around `OVERLAPPED` providing safe accessors, offset packing,
/// auto-reset event management, and portable completion state tracking.
pub struct Overlapped {
    pub raw_data: RawOverlapped,
    pub state: OverlappedState,
    pub bytes_transferred: usize,
    pub flags: u32,
    pub error_code: i32,
    pub auto_reset_event: bool,
    pub event_signaled: bool,

    /// Creates a new zeroed out instance of an overlapped I/O tracking state.
    pub static fn zero(): Overlapped {
        return Overlapped {
            raw_data: RawOverlapped.zero(),
            state: OverlappedState.Idle,
            bytes_transferred: 0,
            flags: 0,
            error_code: ERROR_SUCCESS,
            auto_reset_event: false,
            event_signaled: false,
        };
    }

    /// Creates a new `Overlapped` with an initialized non-null auto-reset `hEvent`.
    pub static fn initializeWithAutoresetEvent(): Overlapped {
        let ov = Overlapped.zero();
        ov.raw_data.h_event = allocEventHandle();
        ov.auto_reset_event = true;
        return ov;
    }

    /// Returns a stable opaque pointer address identifying this `Overlapped` instance.
    pub fn raw(): usize {
        unsafe { return @intFromPtr(&_.raw_data); }
    }

    pub fn rawStruct(): RawOverlapped { return _.raw_data; }
    pub fn setOffset(*_, offset_val: u64) { _.raw_data.setOffset64(offset_val); }
    pub fn offset(): u64 { return _.raw_data.offset64(); }
    pub fn setEvent(*_, event_handle: usize) { _.raw_data.h_event = event_handle; }
    pub fn event(): usize { return _.raw_data.h_event; }
    pub fn internal(): usize { return _.raw_data.internal; }
    pub fn internalHigh(): usize { return _.raw_data.internal_high; }

    /// Transitions this overlapped operation into the `Pending` state.
    pub fn markPending(*_) {
        _.state = OverlappedState.Pending;
        _.bytes_transferred = 0;
        _.flags = 0;
        _.error_code = ERROR_IO_INCOMPLETE;
        _.raw_data.internal = ERROR_IO_INCOMPLETE as usize;
        _.raw_data.internal_high = 0;
        _.event_signaled = false;
    }

    /// Marks this overlapped operation as successfully completed with `bytes` and `flags`.
    pub fn markCompleted(*_, bytes: usize, op_flags: u32) {
        _.state = OverlappedState.Completed;
        _.bytes_transferred = bytes;
        _.flags = op_flags;
        _.error_code = ERROR_SUCCESS;
        _.raw_data.internal = ERROR_SUCCESS as usize;
        _.raw_data.internal_high = bytes;
        if (_.raw_data.h_event != 0) _.event_signaled = true;
    }

    /// Marks this overlapped operation as failed with Win32/WinSock error `code`.
    pub fn markFailed(*_, code: i32) {
        _.state = OverlappedState.Failed;
        _.bytes_transferred = 0;
        _.flags = 0;
        _.error_code = code;
        _.raw_data.internal = (if (code >= 0) code else 1) as usize;
        _.raw_data.internal_high = 0;
        if (_.raw_data.h_event != 0) _.event_signaled = true;
    }

    /// Marks this overlapped operation as cancelled (`ERROR_OPERATION_ABORTED`).
    pub fn markCancelled(*_) {
        _.state = OverlappedState.Cancelled;
        _.bytes_transferred = 0;
        _.flags = 0;
        _.error_code = ERROR_OPERATION_ABORTED;
        _.raw_data.internal = ERROR_OPERATION_ABORTED as usize;
        _.raw_data.internal_high = 0;
        if (_.raw_data.h_event != 0) _.event_signaled = true;
    }

    /// Consumes the event signal if auto-reset is enabled (mirroring `WaitForSingleObject`).
    pub fn consumeEventSignal(*_): bool {
        if (!_.event_signaled) return false;
        if (_.auto_reset_event) _.event_signaled = false;
        return true;
    }

    /// Resets the overlapped state back to `Idle` while preserving `hEvent` and offset.
    pub fn resetState(*_) {
        _.state = OverlappedState.Idle;
        _.bytes_transferred = 0;
        _.flags = 0;
        _.error_code = ERROR_SUCCESS;
        _.raw_data.internal = 0;
        _.raw_data.internal_high = 0;
        _.event_signaled = false;
    }

    pub fn isIdle(): bool { return _.state == OverlappedState.Idle; }
    pub fn isPending(): bool { return _.state == OverlappedState.Pending; }
    pub fn isCompleted(): bool { return _.state == OverlappedState.Completed; }
    pub fn isFailed(): bool { return _.state == OverlappedState.Failed or _.state == OverlappedState.Cancelled; }
    pub fn lastError(): MiowError { return MiowError.fromOsError(_.error_code); }
}

/// WinSock `WSABUF` buffer descriptor clamping slice length to `u32::MAX`.
pub struct WsaBuf {
    pub len: u32,
    pub buf_ptr: usize,

    pub static fn fromSlice(slice: []const u8): WsaBuf {
        const clamped: u32 = if (slice.len > 0xFFFF_FFFF) 0xFFFF_FFFF else (slice.len as u32);
        let ptr_addr: usize = 0;
        if (slice.len > 0) {
            unsafe { ptr_addr = @intFromPtr(slice.ptr); }
        }
        return WsaBuf { len: clamped, buf_ptr: ptr_addr };
    }

    pub static fn fromMutSlice(slice: []u8): WsaBuf {
        const clamped: u32 = if (slice.len > 0xFFFF_FFFF) 0xFFFF_FFFF else (slice.len as u32);
        let ptr_addr: usize = 0;
        if (slice.len > 0) {
            unsafe { ptr_addr = @intFromPtr(slice.ptr); }
        }
        return WsaBuf { len: clamped, buf_ptr: ptr_addr };
    }

    pub fn isEmpty(): bool { return _.len == 0; }
}
