// uds_windows::stdnet::socket — Low-level AF_UNIX Socket, Winsock2 options, timeouts, and POSIX bridge
const std = @import("std");
import { AF_UNIX, Shutdown, SockAddrUn, SocketAddr, UNIX_PATH_MAX, UdsError } from "./addr.cp";

/// Win32 handle inheritance flag (`HANDLE_FLAG_INHERIT`).
pub const HANDLE_FLAG_INHERIT: u32 = 0x01;

/// Winsock2 / POSIX socket constants.
pub const SOCK_STREAM: c_int = 1;
pub const SOCK_DGRAM: c_int = 2;
pub const SOL_SOCKET: c_int = 0xFFFF;
pub const SO_ERROR: c_int = 0x1007;
pub const SO_RCVTIMEO: c_int = 0x1006;
pub const SO_SNDTIMEO: c_int = 0x1005;
pub const SO_RCVBUF: c_int = 0x1002;
pub const SO_SNDBUF: c_int = 0x1001;
pub const SO_LINGER: c_int = 0x0080;
pub const MSG_PEEK: c_int = 0x02;
pub const FIONBIO: u32 = 0x8004667E;

/// Winsock2 error codes (`WSA*`) mapped to `UdsError`.
pub const WSAEWOULDBLOCK: u32 = 10035;
pub const WSAEINPROGRESS: u32 = 10036;
pub const WSAEALREADY: u32 = 10037;
pub const WSAEMSGSIZE: u32 = 10040;
pub const WSAEADDRINUSE: u32 = 10048;
pub const WSAEADDRNOTAVAIL: u32 = 10049;
pub const WSAECONNABORTED: u32 = 10053;
pub const WSAECONNRESET: u32 = 10054;
pub const WSAEISCONN: u32 = 10056;
pub const WSAENOTCONN: u32 = 10057;
pub const WSAESHUTDOWN: u32 = 10058;
pub const WSAETIMEDOUT: u32 = 10060;
pub const WSAECONNREFUSED: u32 = 10061;
pub const WSANOTINITIALISED: u32 = 10093;
pub const WSA_IO_PENDING: u32 = 997;

/// Map a Winsock2 error code to `UdsError`.
pub fn mapWsaError(code: u32): UdsError {
    return switch (code) {
        WSAEWOULDBLOCK => UdsError.WouldBlock,
        WSAEADDRINUSE => UdsError.AddressInUse,
        WSAEADDRNOTAVAIL => UdsError.AddressNotAvailable,
        WSAECONNRESET, WSAECONNABORTED => UdsError.ConnectionReset,
        WSAEISCONN => UdsError.AlreadyConnected,
        WSAENOTCONN => UdsError.NotConnected,
        WSAESHUTDOWN => UdsError.BrokenPipe,
        WSAETIMEDOUT => UdsError.TimedOut,
        WSAECONNREFUSED => UdsError.ConnectionRefused,
        WSANOTINITIALISED => UdsError.WsaNotInitialized,
        WSA_IO_PENDING => UdsError.OverlappedPending,
        else => UdsError.SystemError,
    };
}

/// Duration representation in seconds + nanoseconds for socket timeouts.
pub struct Duration {
    pub secs: u64,
    pub nanos: u32,

    pub static fn fromSecs(s: u64): Duration {
        return .{ .secs = s, .nanos = 0 };
    }

    pub static fn fromMillis(ms: u64): Duration {
        return .{
            .secs = ms / 1000,
            .nanos = @intCast((ms % 1000) * 1_000_000),
        };
    }

    pub static fn zero(): Duration {
        return .{ .secs = 0, .nanos = 0 };
    }

    pub fn isZero(): bool {
        return _.secs == 0 and _.nanos == 0;
    }

    pub fn asMillis(): u64 {
        return _.secs * 1000 + (@as(u64, _.nanos) / 1_000_000);
    }

    pub fn eql(other: Duration): bool {
        return _.secs == other.secs and _.nanos == other.nanos;
    }
}

/// Convert a `Duration` into a WinSock `u32` millisecond timeout (`dur2timeout`).
/// Saturates at `std.math.maxInt(u32)` and rounds sub-millisecond non-zero values up to `1`.
pub fn dur2timeout(dur: Duration): u32 {
    if (dur.isZero()) return 0;
    const ms_u64 = dur.secs *| 1000 +| (@as(u64, dur.nanos) / 1_000_000);
    const has_sub_ms = (dur.nanos % 1_000_000) != 0;
    const total = if (ms_u64 == 0 and has_sub_ms) 1 else ms_u64;
    if (total > std.math.maxInt(u32)) return std.math.maxInt(u32);
    return @intCast(total);
}

/// Convert a WinSock `u32` millisecond timeout back into an optional `Duration`.
pub fn timeout2dur(ms: u32): Duration? {
    if (ms == 0) return null;
    return Duration.fromMillis(@as(u64, ms));
}

/// Process-wide Winsock2 initialization tracker (`uds_windows::stdnet::socket::init`).
pub struct WsaSubsystem {
    pub initialized: bool = false,
    pub major_version: u8 = 2,
    pub minor_version: u8 = 2,
    pub active_sockets: usize = 0,

    pub static fn init(): WsaSubsystem {
        return .{
            .initialized = true,
            .major_version = 2,
            .minor_version = 2,
            .active_sockets = 0,
        };
    }

    pub fn startup(*_) {
        _.initialized = true;
    }

    pub fn registerSocket(*_): !void {
        if (!_.initialized) return UdsError.WsaNotInitialized;
        _.active_sockets += 1;
    }

    pub fn unregisterSocket(*_) {
        if (_.active_sockets > 0) _.active_sockets -= 1;
    }

    pub fn cleanup(*_) {
        _.initialized = false;
        _.active_sockets = 0;
    }
}

/// Global lazy Winsock2 subsystem initializer (`uds_windows::stdnet::socket::init()`).
let global_wsa_ready: bool = false;

pub fn initWsa() {
    global_wsa_ready = true;
}

pub fn isWsaInitialized(): bool {
    return global_wsa_ready;
}

/// Socket option snapshot mirroring `setsockopt` / `getsockopt` state.
pub struct SocketOptions {
    pub read_timeout_ms: u32 = 0,
    pub write_timeout_ms: u32 = 0,
    pub nonblocking: bool = false,
    pub recv_buf_size: u32 = 65536,
    pub send_buf_size: u32 = 65536,
    pub linger_enabled: bool = false,
    pub linger_secs: u16 = 0,
    pub inherit_handle: bool = false,
    pub pending_error: u32 = 0,

    pub static fn defaults(): SocketOptions {
        return .{};
    }

    pub fn setReadTimeout(*_, dur: Duration?): !void {
        if (d := dur) {
            if (d.isZero()) return UdsError.InvalidInput;
            _.read_timeout_ms = dur2timeout(d);
        } else {
            _.read_timeout_ms = 0;
        }
    }

    pub fn setWriteTimeout(*_, dur: Duration?): !void {
        if (d := dur) {
            if (d.isZero()) return UdsError.InvalidInput;
            _.write_timeout_ms = dur2timeout(d);
        } else {
            _.write_timeout_ms = 0;
        }
    }

    pub fn readTimeout(): Duration? {
        return timeout2dur(_.read_timeout_ms);
    }

    pub fn writeTimeout(): Duration? {
        return timeout2dur(_.write_timeout_ms);
    }

    pub fn takeError(*_): u32 {
        const err = _.pending_error;
        _.pending_error = 0;
        return err;
    }
}

/// Ring-buffered in-memory stream channel used to back portable AF_UNIX stream pairs
/// when running on non-Windows hosts or deterministic unit tests.
pub struct StreamChannel {
    pub buf: std.ArrayList(u8),
    pub read_pos: usize = 0,
    pub closed_write: bool = false,
    pub closed_read: bool = false,

    pub static fn init(): StreamChannel {
        return .{
            .buf = .empty,
            .read_pos = 0,
            .closed_write = false,
            .closed_read = false,
        };
    }

    pub fn write(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        if (_.closed_write or _.closed_read) return UdsError.BrokenPipe;
        try _.buf.appendSlice(allocator, data);
        return data.len;
    }

    pub fn available(): usize {
        return _.buf.items.len - _.read_pos;
    }

    pub fn peek(dst: []u8): usize {
        const avail = _.available();
        const n = if (dst.len < avail) dst.len else avail;
        if (n > 0) {
            @memcpy(dst[0..n], _.buf.items[_.read_pos .. _.read_pos + n]);
        }
        return n;
    }

    pub fn read(*_, dst: []u8): usize {
        const n = _.peek(dst);
        _.read_pos += n;
        if (_.read_pos == _.buf.items.len and _.read_pos > 0) {
            _.buf.clearRetainingCapacity();
            _.read_pos = 0;
        }
        return n;
    }

    pub fn shutdownWrite(*_) {
        _.closed_write = true;
    }

    pub fn shutdownRead(*_) {
        _.closed_read = true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buf.deinit(allocator);
    }
}

/// Low-level AF_UNIX `Socket` handle (`uds_windows::stdnet::socket::Socket`).
pub struct Socket {
    pub raw_fd: isize,
    pub local_addr: SocketAddr,
    pub peer_addr: SocketAddr?,
    pub options: SocketOptions,
    pub is_listening: bool,
    pub is_connected: bool,
    pub is_closed: bool,
    pub shutdown_read: bool,
    pub shutdown_write: bool,
    pub rx: StreamChannel,
    pub tx: StreamChannel,

    pub static fn new(raw_fd: isize): Socket {
        initWsa();
        return .{
            .raw_fd = raw_fd,
            .local_addr = SocketAddr.unnamed(),
            .peer_addr = null,
            .options = SocketOptions.defaults(),
            .is_listening = false,
            .is_connected = false,
            .is_closed = false,
            .shutdown_read = false,
            .shutdown_write = false,
            .rx = StreamChannel.init(),
            .tx = StreamChannel.init(),
        };
    }

    pub fn asRawSocket(): isize {
        return _.raw_fd;
    }

    pub fn bind(*_, addr: SocketAddr): !void {
        if (_.is_closed) return UdsError.AlreadyClosed;
        _.local_addr = addr;
    }

    pub fn listen(*_, backlog: c_int): !void {
        if (_.is_closed) return UdsError.AlreadyClosed;
        if (backlog < 0) return UdsError.InvalidInput;
        _.is_listening = true;
    }

    pub fn connect(*_, addr: SocketAddr): !void {
        if (_.is_closed) return UdsError.AlreadyClosed;
        if (_.is_connected) return UdsError.AlreadyConnected;
        _.peer_addr = addr;
        _.is_connected = true;
    }

    pub fn setReadTimeout(*_, dur: Duration?): !void {
        if (_.is_closed) return UdsError.AlreadyClosed;
        try _.options.setReadTimeout(dur);
    }

    pub fn setWriteTimeout(*_, dur: Duration?): !void {
        if (_.is_closed) return UdsError.AlreadyClosed;
        try _.options.setWriteTimeout(dur);
    }

    pub fn readTimeout(): !((Duration)?) {
        if (_.is_closed) return UdsError.AlreadyClosed;
        return _.options.readTimeout();
    }

    pub fn writeTimeout(): !((Duration)?) {
        if (_.is_closed) return UdsError.AlreadyClosed;
        return _.options.writeTimeout();
    }

    pub fn setNonblocking(*_, nonblocking: bool): !void {
        if (_.is_closed) return UdsError.AlreadyClosed;
        _.options.nonblocking = nonblocking;
    }

    pub fn isNonblocking(): bool {
        return _.options.nonblocking;
    }

    pub fn takeError(*_): !((UdsError)?) {
        if (_.is_closed) return UdsError.AlreadyClosed;
        const code = _.options.takeError();
        if (code == 0) return null;
        return mapWsaError(code);
    }

    pub fn setSockOptInt(*_, level: c_int, optname: c_int, val: u32): !void {
        if (_.is_closed) return UdsError.AlreadyClosed;
        if (level != SOL_SOCKET) return UdsError.UnsupportedOperation;
        if (optname == SO_RCVTIMEO) {
            _.options.read_timeout_ms = val;
        } else if (optname == SO_SNDTIMEO) {
            _.options.write_timeout_ms = val;
        } else if (optname == SO_RCVBUF) {
            _.options.recv_buf_size = val;
        } else if (optname == SO_SNDBUF) {
            _.options.send_buf_size = val;
        } else {
            return UdsError.UnsupportedOperation;
        }
    }

    pub fn getSockOptInt(level: c_int, optname: c_int): !u32 {
        if (_.is_closed) return UdsError.AlreadyClosed;
        if (level != SOL_SOCKET) return UdsError.UnsupportedOperation;
        if (optname == SO_RCVTIMEO) return _.options.read_timeout_ms;
        if (optname == SO_SNDTIMEO) return _.options.write_timeout_ms;
        if (optname == SO_RCVBUF) return _.options.recv_buf_size;
        if (optname == SO_SNDBUF) return _.options.send_buf_size;
        if (optname == SO_ERROR) return _.options.pending_error;
        return UdsError.UnsupportedOperation;
    }

    pub fn shutdown(*_, how: Shutdown): !void {
        if (_.is_closed) return UdsError.AlreadyClosed;
        switch (how) {
            .Read => {
                _.shutdown_read = true;
                _.rx.shutdownRead();
            },
            .Write => {
                _.shutdown_write = true;
                _.tx.shutdownWrite();
            },
            .Both => {
                _.shutdown_read = true;
                _.shutdown_write = true;
                _.rx.shutdownRead();
                _.tx.shutdownWrite();
            },
        }
    }

    pub fn write(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        if (_.is_closed) return UdsError.AlreadyClosed;
        if (_.shutdown_write) return UdsError.BrokenPipe;
        return try _.tx.write(allocator, data);
    }

    pub fn recv(*_, dst: []u8): !usize {
        if (_.is_closed) return UdsError.AlreadyClosed;
        if (_.shutdown_read) return 0;
        if (_.rx.available() == 0 and _.options.nonblocking) {
            return UdsError.WouldBlock;
        }
        return _.rx.read(dst);
    }

    pub fn peek(dst: []u8): !usize {
        if (_.is_closed) return UdsError.AlreadyClosed;
        if (_.shutdown_read) return 0;
        if (_.rx.available() == 0 and _.options.nonblocking) {
            return UdsError.WouldBlock;
        }
        return _.rx.peek(dst);
    }

    pub fn injectIncoming(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        * = try _.rx.write(allocator, data);
    }

    pub fn drainOutgoing(*_, dst: []u8): usize {
        return _.tx.read(dst);
    }

    pub fn duplicate(new_fd: isize): !Socket {
        if (_.is_closed) return UdsError.AlreadyClosed;
        let dup = Socket.new(new_fd);
        dup.local_addr = _.local_addr;
        dup.peer_addr = _.peer_addr;
        dup.options = _.options;
        dup.is_listening = _.is_listening;
        dup.is_connected = _.is_connected;
        dup.shutdown_read = _.shutdown_read;
        dup.shutdown_write = _.shutdown_write;
        return dup;
    }

    pub fn close(*_, allocator: std.mem.Allocator) {
        if (!_.is_closed) {
            _.is_closed = true;
            _.rx.deinit(allocator);
            _.tx.deinit(allocator);
        }
    }
}
