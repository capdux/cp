// uds_windows::stdnet::ext — Windows Overlapped I/O, AcceptEx/ConnectEx/GetAcceptExSockaddrs, UnixStreamExt/UnixListenerExt
const std = @import("std");
import { AF_UNIX, SOCKADDR_UN_SIZE, SockAddrUn, SocketAddr, UdsError } from "./addr.cp";
import { WSA_IO_PENDING } from "./socket.cp";
import { UnixListener, UnixStream } from "./net.cp";

/// Win32 `GUID` layout used to query Winsock2 extension function pointers via `WSAIoctl`.
pub const Guid = extern struct {
    data1: u32,
    data2: u16,
    data3: u16,
    data4: [8]u8,

    pub fn eql(other: Guid): bool {
        if (_.data1 != other.data1 or _.data2 != other.data2 or _.data3 != other.data3) return false;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.data4[i] != other.data4[i]) return false;
        }
        return true;
    }
};

/// `WSAID_ACCEPTEX` `{b5367df1-cbac-11cf-95ca-00805f48a192}`.
pub const WSAID_ACCEPTEX = Guid{
    .data1 = 0xb5367df1,
    .data2 = 0xcbac,
    .data3 = 0x11cf,
    .data4 = .{ 0x95, 0xca, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92 },
};

/// `WSAID_CONNECTEX` `{25a207b9-ddf3-4660-8ee9-76e58c74063e}`.
pub const WSAID_CONNECTEX = Guid{
    .data1 = 0x25a207b9,
    .data2 = 0xddf3,
    .data3 = 0x4660,
    .data4 = .{ 0x8e, 0xe9, 0x76, 0xe5, 0x8c, 0x74, 0x06, 0x3e },
};

/// `WSAID_GETACCEPTEXSOCKADDRS` `{b5367df2-cbac-11cf-95ca-00805f48a192}`.
pub const WSAID_GETACCEPTEXSOCKADDRS = Guid{
    .data1 = 0xb5367df2,
    .data2 = 0xcbac,
    .data3 = 0x11cf,
    .data4 = .{ 0x95, 0xca, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92 },
};

/// Size of each address slot in `AcceptAddrsBuf`: `SOCKADDR_UN_SIZE + 16` per Win32 AcceptEx spec.
pub const ACCEPT_ADDR_SLOT_SIZE: usize = SOCKADDR_UN_SIZE + 16;
pub const ACCEPT_ADDRS_TOTAL_SIZE: usize = 2 * ACCEPT_ADDR_SLOT_SIZE;

/// Win32 `OVERLAPPED` structure used for asynchronous IOCP / overlapped I/O.
pub struct Overlapped {
    pub internal: usize = 0,
    pub internal_high: usize = 0,
    pub offset: u32 = 0,
    pub offset_high: u32 = 0,
    pub h_event: usize = 0,
    pub completed: bool = false,
    pub bytes_transferred: usize = 0,
    pub status_code: u32 = 0,

    pub static fn zeroed(): Overlapped {
        return .{};
    }

    pub fn markCompleted(*_, bytes: usize) {
        _.completed = true;
        _.bytes_transferred = bytes;
        _.status_code = 0;
    }

    pub fn markPending(*_) {
        _.completed = false;
        _.bytes_transferred = 0;
        _.status_code = WSA_IO_PENDING;
    }

    pub fn isPending(): bool {
        return !_.completed and _.status_code == WSA_IO_PENDING;
    }
}

/// Win32 `WSABUF` scatter/gather buffer descriptor.
pub struct WsaBuf {
    pub len: u32,
    pub data: []const u8,

    pub static fn fromSlice(slice: []const u8): WsaBuf {
        return .{
            .len = @intCast(slice.len),
            .data = slice,
        };
    }
}

/// Result of an overlapped I/O operation (`Ok(Some(n))` = immediate completion, `Ok(None)` = `WSA_IO_PENDING`).
pub struct OverlappedResult {
    pub immediate_bytes: usize?,

    pub static fn completed(n: usize): OverlappedResult {
        return .{ .immediate_bytes = n };
    }

    pub static fn pending(): OverlappedResult {
        return .{ .immediate_bytes = null };
    }

    pub fn isImmediate(): bool {
        return _.immediate_bytes != null;
    }

    pub fn isPending(): bool {
        return _.immediate_bytes == null;
    }
}

/// Parsed local and remote `SocketAddr` pair extracted from an `AcceptAddrsBuf`
/// (`uds_windows::AcceptAddrs`).
pub struct AcceptAddrs {
    pub local_addr: SocketAddr,
    pub remote_addr: SocketAddr,

    pub fn local(): SocketAddr {
        return _.local_addr;
    }

    pub fn remote(): SocketAddr {
        return _.remote_addr;
    }
}

/// Buffer holding the local and remote `SOCKADDR_UN` addresses populated by `AcceptEx`
/// (`uds_windows::AcceptAddrsBuf`).
pub struct AcceptAddrsBuf {
    pub storage: [ACCEPT_ADDRS_TOTAL_SIZE]u8,
    pub local_len: usize,
    pub remote_len: usize,
    pub populated: bool,

    pub static fn new(): AcceptAddrsBuf {
        return .{
            .storage = std.mem.zeroes([ACCEPT_ADDRS_TOTAL_SIZE]u8),
            .local_len = 0,
            .remote_len = 0,
            .populated = false,
        };
    }

    /// Populate this buffer with serialized local and remote `SocketAddr` entries.
    pub fn writeAddrs(*_, local: SocketAddr, remote: SocketAddr) {
        const local_bytes = local.toBytes();
        const remote_bytes = remote.toBytes();
        @memcpy(_.storage[0..local_bytes.len], &local_bytes);
        @memcpy(_.storage[ACCEPT_ADDR_SLOT_SIZE .. ACCEPT_ADDR_SLOT_SIZE + remote_bytes.len], &remote_bytes);
        _.local_len = local.len;
        _.remote_len = remote.len;
        _.populated = true;
    }

    /// Parse the local and remote `SocketAddr` pair from this buffer (`AcceptAddrsBuf::parse`).
    pub fn parse(): !AcceptAddrs {
        if (!_.populated) return UdsError.InvalidAddressLength;
        const sz = @sizeOf(SockAddrUn);
        const local_raw: SockAddrUn = std.mem.bytesToValue(SockAddrUn, _.storage[0..sz]);
        const remote_raw: SockAddrUn = std.mem.bytesToValue(SockAddrUn, _.storage[ACCEPT_ADDR_SLOT_SIZE .. ACCEPT_ADDR_SLOT_SIZE + sz]);

        const local = try SocketAddr.fromSockaddrUn(local_raw, _.local_len);
        const remote = try SocketAddr.fromSockaddrUn(remote_raw, _.remote_len);
        return .{
            .local_addr = local,
            .remote_addr = remote,
        };
    }

    pub fn totalCapacity(): usize {
        return 2 * ACCEPT_ADDR_SLOT_SIZE;
    }
}

/// Cached Winsock2 extension function state (`AcceptEx`, `ConnectEx`, `GetAcceptExSockaddrs`).
pub struct WsaExtensionTable {
    pub has_accept_ex: bool = true,
    pub has_connect_ex: bool = true,
    pub has_get_accept_ex_sockaddrs: bool = true,

    pub static fn resolve(): WsaExtensionTable {
        return .{
            .has_accept_ex = true,
            .has_connect_ex = true,
            .has_get_accept_ex_sockaddrs = true,
        };
    }

    pub fn supportsGuid(guid: Guid): bool {
        if (guid.eql(WSAID_ACCEPTEX)) return _.has_accept_ex;
        if (guid.eql(WSAID_CONNECTEX)) return _.has_connect_ex;
        if (guid.eql(WSAID_GETACCEPTEXSOCKADDRS)) return _.has_get_accept_ex_sockaddrs;
        return false;
    }
}

/// Extension methods for `UnixStream` supporting Windows overlapped I/O (`uds_windows::UnixStreamExt`).
pub fn readOverlapped(stream: *UnixStream, buf: []u8, overlapped: *Overlapped): !OverlappedResult {
    if (stream.inner.is_closed) return UdsError.AlreadyClosed;
    if (stream.inner.rx.available() == 0) {
        overlapped.markPending();
        return OverlappedResult.pending();
    }
    const n = try stream.read(buf);
    overlapped.markCompleted(n);
    return OverlappedResult.completed(n);
}

pub fn writeOverlapped(stream: *UnixStream, allocator: std.mem.Allocator, data: []const u8, overlapped: *Overlapped): !OverlappedResult {
    if (stream.inner.is_closed) return UdsError.AlreadyClosed;
    const n = try stream.write(allocator, data);
    overlapped.markCompleted(n);
    return OverlappedResult.completed(n);
}

pub fn connectOverlapped(stream: *UnixStream, addr: SocketAddr, initial_data: []const u8, allocator: std.mem.Allocator, overlapped: *Overlapped): !OverlappedResult {
    if (stream.inner.is_closed) return UdsError.AlreadyClosed;
    try stream.inner.connect(addr);
    let written: usize = 0;
    if (initial_data.len > 0) {
        written = try stream.write(allocator, initial_data);
    }
    overlapped.markCompleted(written);
    return OverlappedResult.completed(written);
}

pub fn connectComplete(stream: *UnixStream): !void {
    if (stream.inner.is_closed) return UdsError.AlreadyClosed;
    if (!stream.inner.is_connected) return UdsError.NotConnected;
}

/// Extension methods for `UnixListener` supporting Windows `AcceptEx` overlapped accept (`uds_windows::UnixListenerExt`).
pub fn acceptOverlapped(listener: *UnixListener, accept_socket: *UnixStream, addrs_buf: *AcceptAddrsBuf, overlapped: *Overlapped): !bool {
    if (listener.inner.is_closed) return UdsError.AlreadyClosed;
    if (listener.pendingCount() == 0) {
        overlapped.markPending();
        return false;
    }
    const conn = try listener.accept();
    accept_socket.inner.local_addr = listener.inner.local_addr;
    accept_socket.inner.peer_addr = conn.peer_addr;
    accept_socket.inner.is_connected = true;
    addrs_buf.writeAddrs(listener.inner.local_addr, conn.peer_addr);
    overlapped.markCompleted(0);
    return true;
}

pub fn acceptComplete(listener: *UnixListener, accept_socket: *UnixStream): !void {
    if (listener.inner.is_closed or accept_socket.inner.is_closed) return UdsError.AlreadyClosed;
    accept_socket.inner.local_addr = listener.inner.local_addr;
    accept_socket.inner.is_connected = true;
}

/// Convert a `WSARecv`/`WSASend` result code + byte count into an `OverlappedResult`.
pub fn cvtOverlapped(rc: c_int, bytes_transferred: u32, last_wsa_err: u32): !OverlappedResult {
    if (rc == 0) {
        return OverlappedResult.completed(@as(usize, bytes_transferred));
    }
    if (last_wsa_err == WSA_IO_PENDING) {
        return OverlappedResult.pending();
    }
    return UdsError.SystemError;
}

/// Check if an `AcceptAddrsBuf` has enough space for AF_UNIX local+remote address pairs.
pub fn validateAcceptBufSize(buf_len: usize): !void {
    if (buf_len < 2 * ACCEPT_ADDR_SLOT_SIZE) {
        return UdsError.OverlappedBufferTooSmall;
    }
}
