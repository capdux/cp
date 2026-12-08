// Windows-compatible constants, types, error mapping, and duration helpers
// mirroring `crates.io/miow@0.6.1/src/lib.rs` and `windows-sys` Win32/WinSock definitions.

const std = @import("std");

pub type WinBool = i32;
pub type Dword = u32;
pub type RawHandle = usize;
pub type RawSocket = usize;

pub const WIN_TRUE: WinBool = 1;
pub const WIN_FALSE: WinBool = 0;
pub const INFINITE: u32 = 0xFFFF_FFFF;
pub const INVALID_HANDLE_VALUE: RawHandle = @as(usize, @bitCast(@as(isize, -1)));
pub const INVALID_SOCKET: RawSocket = @as(usize, @bitCast(@as(isize, -1)));
pub const SOCKET_ERROR: i32 = -1;

// Win32 & WinSock Error Codes
pub const ERROR_SUCCESS: i32 = 0;
pub const ERROR_FILE_NOT_FOUND: i32 = 2;
pub const ERROR_ACCESS_DENIED: i32 = 5;
pub const ERROR_INVALID_HANDLE: i32 = 6;
pub const ERROR_NOT_ENOUGH_MEMORY: i32 = 8;
pub const ERROR_INVALID_PARAMETER: i32 = 87;
pub const ERROR_BROKEN_PIPE: i32 = 109;
pub const ERROR_PIPE_BUSY: i32 = 231;
pub const ERROR_NO_DATA: i32 = 232;
pub const ERROR_PIPE_NOT_CONNECTED: i32 = 233;
pub const ERROR_MORE_DATA: i32 = 234;
pub const WAIT_TIMEOUT: i32 = 258;
pub const ERROR_PIPE_CONNECTED: i32 = 535;
pub const ERROR_OPERATION_ABORTED: i32 = 995;
pub const ERROR_IO_INCOMPLETE: i32 = 996;
pub const ERROR_IO_PENDING: i32 = 997;

pub const WSA_IO_PENDING: i32 = 997;
pub const WSAEWOULDBLOCK: i32 = 10035;
pub const WSAEINPROGRESS: i32 = 10036;
pub const WSAEAFNOSUPPORT: i32 = 10047;
pub const WSAEADDRINUSE: i32 = 10048;
pub const WSAECONNRESET: i32 = 10054;
pub const WSAENOTCONN: i32 = 10057;
pub const WSAETIMEDOUT: i32 = 10060;
pub const WSAECONNREFUSED: i32 = 10061;

// WinSock Address Family & Option Constants
pub const AF_UNSPEC: u16 = 0;
pub const AF_INET: u16 = 2;
pub const AF_INET6: u16 = 23;
pub const SOL_SOCKET: i32 = 0xFFFF;
pub const SO_UPDATE_ACCEPT_CONTEXT: i32 = 0x700B;
pub const SO_UPDATE_CONNECT_CONTEXT: i32 = 0x7010;
pub const SIO_GET_EXTENSION_FUNCTION_POINTER: u32 = 33_5544_3206;

// Named Pipe Open Mode & Pipe Mode Flags
pub const PIPE_ACCESS_INBOUND: u32 = 0x0000_0001;
pub const PIPE_ACCESS_OUTBOUND: u32 = 0x0000_0002;
pub const PIPE_ACCESS_DUPLEX: u32 = 0x0000_0003;
pub const FILE_FLAG_FIRST_PIPE_INSTANCE: u32 = 0x0008_0000;
pub const FILE_FLAG_OVERLAPPED: u32 = 0x4000_0000;
pub const PIPE_TYPE_BYTE: u32 = 0x0000_0000;
pub const PIPE_TYPE_MESSAGE: u32 = 0x0000_0004;
pub const PIPE_READMODE_BYTE: u32 = 0x0000_0000;
pub const PIPE_READMODE_MESSAGE: u32 = 0x0000_0002;
pub const PIPE_WAIT: u32 = 0x0000_0000;
pub const PIPE_NOWAIT: u32 = 0x0000_0001;
pub const PIPE_ACCEPT_REMOTE_CLIENTS: u32 = 0x0000_0000;
pub const PIPE_REJECT_REMOTE_CLIENTS: u32 = 0x0000_0008;
pub const PIPE_UNLIMITED_INSTANCES: u32 = 255;

/// Windows COM/WinSock GUID structure (`windows_sys::core::GUID`).
pub struct Guid {
    pub data1: u32,
    pub data2: u16,
    pub data3: u16,
    pub data4: [8]u8,

    pub fn eql(other: Guid): bool {
        if (_.data1 != other.data1 or _.data2 != other.data2 or _.data3 != other.data3) return false;
        let i: usize = 0;
        while (i < 8) {
            if (_.data4[i] != other.data4[i]) return false;
            i += 1;
        }
        return true;
    }
}

pub const WSAID_CONNECTEX: Guid = Guid {
    data1: 0x25a207b9, data2: 0xddf3, data3: 0x4660,
    data4: [0x8e, 0xe9, 0x76, 0xe5, 0x8c, 0x74, 0x06, 0x3e],
};

pub const WSAID_ACCEPTEX: Guid = Guid {
    data1: 0xb5367df1, data2: 0xcbac, data3: 0x11cf,
    data4: [0x95, 0xca, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92],
};

pub const WSAID_GETACCEPTEXSOCKADDRS: Guid = Guid {
    data1: 0xb5367df2, data2: 0xcbac, data3: 0x11cf,
    data4: [0x95, 0xca, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92],
};

/// Error categories mirroring `std::io::ErrorKind` for `miow` operations.
pub enum MiowErrorKind {
    None, NotFound, PermissionDenied, ConnectionRefused, ConnectionReset,
    NotConnected, AddrInUse, BrokenPipe, AlreadyExists, WouldBlock,
    InvalidInput, TimedOut, Interrupted, OutOfMemory, Other,
}

/// Structured I/O error preserving the raw Win32/WinSock OS error code.
pub struct MiowError {
    pub kind: MiowErrorKind,
    pub os_code: i32,
    pub message: []const u8,

    pub static fn ok(): MiowError {
        return MiowError { kind: MiowErrorKind.None, os_code: ERROR_SUCCESS, message: "" };
    }

    pub static fn fromOsError(code: i32): MiowError {
        if (code == ERROR_SUCCESS) return MiowError.ok();
        if (code == ERROR_FILE_NOT_FOUND) return MiowError { kind: MiowErrorKind.NotFound, os_code: code, message: "not found" };
        if (code == ERROR_ACCESS_DENIED) return MiowError { kind: MiowErrorKind.PermissionDenied, os_code: code, message: "access denied" };
        if (code == ERROR_INVALID_HANDLE) return MiowError { kind: MiowErrorKind.InvalidInput, os_code: code, message: "invalid handle" };
        if (code == ERROR_NOT_ENOUGH_MEMORY) return MiowError { kind: MiowErrorKind.OutOfMemory, os_code: code, message: "out of memory" };
        if (code == ERROR_INVALID_PARAMETER) return MiowError { kind: MiowErrorKind.InvalidInput, os_code: code, message: "invalid parameter" };
        if (code == ERROR_BROKEN_PIPE or code == ERROR_NO_DATA) return MiowError { kind: MiowErrorKind.BrokenPipe, os_code: code, message: "broken pipe" };
        if (code == ERROR_PIPE_BUSY) return MiowError { kind: MiowErrorKind.WouldBlock, os_code: code, message: "pipe busy" };
        if (code == ERROR_PIPE_NOT_CONNECTED or code == WSAENOTCONN) return MiowError { kind: MiowErrorKind.NotConnected, os_code: code, message: "not connected" };
        if (code == WAIT_TIMEOUT or code == WSAETIMEDOUT) return MiowError { kind: MiowErrorKind.TimedOut, os_code: code, message: "timed out" };
        if (code == ERROR_OPERATION_ABORTED) return MiowError { kind: MiowErrorKind.Interrupted, os_code: code, message: "aborted" };
        if (code == ERROR_IO_INCOMPLETE or code == ERROR_IO_PENDING or code == WSAEWOULDBLOCK or code == WSAEINPROGRESS) {
            return MiowError { kind: MiowErrorKind.WouldBlock, os_code: code, message: "io pending" };
        }
        if (code == WSAECONNRESET) return MiowError { kind: MiowErrorKind.ConnectionReset, os_code: code, message: "connection reset" };
        if (code == WSAECONNREFUSED) return MiowError { kind: MiowErrorKind.ConnectionRefused, os_code: code, message: "connection refused" };
        if (code == WSAEADDRINUSE) return MiowError { kind: MiowErrorKind.AddrInUse, os_code: code, message: "address in use" };
        return MiowError { kind: MiowErrorKind.Other, os_code: code, message: "OS I/O error" };
    }

    pub static fn invalidInput(msg: []const u8): MiowError {
        return MiowError { kind: MiowErrorKind.InvalidInput, os_code: ERROR_INVALID_PARAMETER, message: msg };
    }

    pub fn isOk(): bool { return _.kind == MiowErrorKind.None and _.os_code == ERROR_SUCCESS; }
    pub fn isErr(): bool { return !_.isOk(); }
    pub fn rawOsError(): i32? { return if (_.isOk()) null else _.os_code; }
    pub fn isPending(): bool { return _.os_code == ERROR_IO_PENDING or _.os_code == WSA_IO_PENDING; }
    pub fn isTimeout(): bool { return _.os_code == WAIT_TIMEOUT or _.os_code == WSAETIMEDOUT; }
}

/// Duration value matching `std::time::Duration` (seconds + subsec nanoseconds).
pub struct DurationSpec {
    pub secs: u64,
    pub nanos: u32,

    pub static fn fromSecs(s: u64): DurationSpec { return DurationSpec { secs: s, nanos: 0 }; }
    pub static fn fromMillis(ms: u64): DurationSpec {
        return DurationSpec { secs: ms / 1000, nanos: ((ms % 1000) * 1_000_000) as u32 };
    }
    pub static fn new(secs: u64, nanos: u32): DurationSpec { return DurationSpec { secs: secs, nanos: nanos }; }
    pub fn subsecMillis(): u32 { return _.nanos / 1_000_000; }
}

/// Converts an optional `DurationSpec` into a Win32 millisecond timeout,
/// matching `miow::dur2ms` overflow and `INFINITE` clamping semantics.
pub fn dur2ms(dur_opt: DurationSpec?): u32 {
    const dur = dur_opt ?? return INFINITE;
    if (dur.secs > 18_446_744_073_709_551) return INFINITE - 1;
    const ms_base: u64 = dur.secs * 1_000;
    const ms_extra: u64 = dur.subsecMillis() as u64;
    if (ms_base > 0xFFFF_FFFF_FFFF_FFFF - ms_extra) return INFINITE - 1;
    const total_ms: u64 = ms_base + ms_extra;
    if (total_ms >= (INFINITE as u64)) return INFINITE;
    return total_ms as u32;
}

/// Converts a Win32 `BOOL` return value into a `MiowError` (mirroring `miow::cvt`).
pub fn cvtBool(ret: WinBool, last_err: i32): MiowError {
    if (ret == WIN_FALSE) {
        return MiowError.fromOsError(if (last_err != 0) last_err else ERROR_INVALID_PARAMETER);
    }
    return MiowError.ok();
}

/// Result of an overlapped I/O operation that may complete immediately or remain pending.
pub struct OverlappedCountResult {
    pub err: MiowError,
    pub bytes: usize?,

    pub static fn immediate(n: usize): OverlappedCountResult { return OverlappedCountResult { err: MiowError.ok(), bytes: n }; }
    pub static fn pending(): OverlappedCountResult { return OverlappedCountResult { err: MiowError.ok(), bytes: null }; }
    pub static fn failed(e: MiowError): OverlappedCountResult { return OverlappedCountResult { err: e, bytes: null }; }
    pub fn isOk(): bool { return _.err.isOk(); }
    pub fn isPending(): bool { return _.err.isOk() and _.bytes == null; }
}

/// Result of a blocking/waiting I/O operation returning an exact byte count.
pub struct IoCountResult {
    pub err: MiowError,
    pub bytes: usize,

    pub static fn ok(n: usize): IoCountResult { return IoCountResult { err: MiowError.ok(), bytes: n }; }
    pub static fn failed(e: MiowError): IoCountResult { return IoCountResult { err: e, bytes: 0 }; }
    pub fn isOk(): bool { return _.err.isOk(); }
}

/// Converts a WinSock return code + byte count into `OverlappedCountResult` (mirroring `net::cvt`).
pub fn cvtSocket(ret: i32, size: u32, last_err: i32): OverlappedCountResult {
    if (ret == SOCKET_ERROR) {
        if (last_err == WSA_IO_PENDING) return OverlappedCountResult.pending();
        return OverlappedCountResult.failed(MiowError.fromOsError(last_err));
    }
    return OverlappedCountResult.immediate(size as usize);
}

/// Updates a bitmask flag slot (mirroring `pipe::flag`).
pub fn setFlagBits(slot: *u32, on: bool, val: u32) {
    if (on) {
        slot.* = slot.* | val;
    } else {
        slot.* = slot.* & (~val);
    }
}
