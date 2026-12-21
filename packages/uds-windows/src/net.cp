// uds_windows::stdnet::net — UnixStream, UnixListener, Incoming iterator, and loopback broker
const std = @import("std");
import { Shutdown, SocketAddr, UdsError } from "./addr.cp";
import { Duration, Socket, initWsa } from "./socket.cp";

let next_synthetic_fd: isize = 1000;

fn allocSyntheticFd(): isize {
    const fd = next_synthetic_fd;
    next_synthetic_fd += 1;
    return fd;
}

/// A Unix domain stream socket (`uds_windows::UnixStream`).
pub struct UnixStream {
    pub inner: Socket,

    /// Connect to a Unix domain socket at the specified filesystem path.
    pub static fn connect(path: []const u8): !UnixStream {
        const addr = try SocketAddr.fromPath(path);
        return try UnixStream.connectAddr(addr);
    }

    /// Connect to a Unix domain socket at the given `SocketAddr`.
    pub static fn connectAddr(addr: SocketAddr): !UnixStream {
        initWsa();
        let sock = Socket.new(allocSyntheticFd());
        try sock.connect(addr);
        return .{ .inner = sock };
    }

    /// Create an unnamed connected pair of `UnixStream` endpoints.
    pub static fn pair(): ![2]UnixStream {
        initWsa();
        let s1 = Socket.new(allocSyntheticFd());
        let s2 = Socket.new(allocSyntheticFd());
        s1.is_connected = true;
        s2.is_connected = true;
        s1.peer_addr = SocketAddr.unnamed();
        s2.peer_addr = SocketAddr.unnamed();
        return .{
            .{ .inner = s1 },
            .{ .inner = s2 },
        };
    }

    /// Wrap an existing low-level `Socket`.
    pub static fn fromSocket(sock: Socket): UnixStream {
        return .{ .inner = sock };
    }

    /// Clone this stream handle preserving options and endpoint metadata.
    pub fn tryClone(): !UnixStream {
        const dup = try _.inner.duplicate(allocSyntheticFd());
        return .{ .inner = dup };
    }

    /// Return the local `SocketAddr` of this stream.
    pub fn localAddr(): !SocketAddr {
        if (_.inner.is_closed) return UdsError.AlreadyClosed;
        return _.inner.local_addr;
    }

    /// Return the remote peer `SocketAddr` of this stream.
    pub fn peerAddr(): !SocketAddr {
        if (_.inner.is_closed) return UdsError.AlreadyClosed;
        return _.inner.peer_addr orelse UdsError.NotConnected;
    }

    /// Set the read timeout on this stream.
    pub fn setReadTimeout(*_, timeout: Duration?): !void {
        try _.inner.setReadTimeout(timeout);
    }

    /// Set the write timeout on this stream.
    pub fn setWriteTimeout(*_, timeout: Duration?): !void {
        try _.inner.setWriteTimeout(timeout);
    }

    /// Query the configured read timeout.
    pub fn readTimeout(): !((Duration)?) {
        return try _.inner.readTimeout();
    }

    /// Query the configured write timeout.
    pub fn writeTimeout(): !((Duration)?) {
        return try _.inner.writeTimeout();
    }

    /// Enable or disable non-blocking mode.
    pub fn setNonblocking(*_, nonblocking: bool): !void {
        try _.inner.setNonblocking(nonblocking);
    }

    /// Retrieve and clear any pending `SO_ERROR` on this stream.
    pub fn takeError(*_): !((UdsError)?) {
        return try _.inner.takeError();
    }

    /// Shut down the read, write, or both halves of this connection.
    pub fn shutdown(*_, how: Shutdown): !void {
        try _.inner.shutdown(how);
    }

    /// Read bytes from this stream into `buf`.
    pub fn read(*_, buf: []u8): !usize {
        return try _.inner.recv(buf);
    }

    /// Read exact `buf.len` bytes or return `UdsError.WouldBlock` / `UdsError.BrokenPipe`.
    pub fn readExact(*_, buf: []u8): !void {
        let off: usize = 0;
        while (off < buf.len) {
            const n = try _.inner.recv(buf[off..]);
            if (n == 0) return UdsError.BrokenPipe;
            off += n;
        }
    }

    /// Peek at incoming bytes without consuming them from the receive buffer.
    pub fn peek(buf: []u8): !usize {
        return try _.inner.peek(buf);
    }

    /// Write bytes to this stream.
    pub fn write(*_, allocator: std.mem.Allocator, data: []const u8): !usize {
        return try _.inner.write(allocator, data);
    }

    /// Write all bytes in `data` to this stream.
    pub fn writeAll(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        let off: usize = 0;
        while (off < data.len) {
            const n = try _.inner.write(allocator, data[off..]);
            if (n == 0) return UdsError.BrokenPipe;
            off += n;
        }
    }

    /// Flush buffered output (no-op for unbuffered stream socket).
    pub fn flush(*_): !void {
        if (_.inner.is_closed) return UdsError.AlreadyClosed;
    }

    /// Return the underlying raw socket descriptor.
    pub fn asRawSocket(): isize {
        return _.inner.asRawSocket();
    }

    /// Close this stream and release internal buffers.
    pub fn close(*_, allocator: std.mem.Allocator) {
        _.inner.close(allocator);
    }
}

/// Transfer all pending outgoing bytes from `src` into `dst`'s incoming buffer (loopback bridge).
pub fn pumpPair(allocator: std.mem.Allocator, src: *UnixStream, dst: *UnixStream): !usize {
    let tmp: [4096]u8 = std.mem.zeroes([4096]u8);
    let total: usize = 0;
    while (true) {
        const n = src.inner.drainOutgoing(&tmp);
        if (n == 0) break;
        try dst.inner.injectIncoming(allocator, tmp[0..n]);
        total += n;
    }
    return total;
}

/// A pending accepted connection entry queued in `UnixListener`.
pub struct PendingConnection {
    pub stream: UnixStream,
    pub peer_addr: SocketAddr,
}

/// A Unix domain socket server listening for incoming connections (`uds_windows::UnixListener`).
pub struct UnixListener {
    pub inner: Socket,
    pub backlog: std.ArrayList(PendingConnection),

    /// Bind and listen on the given filesystem path.
    pub static fn bind(path: []const u8): !UnixListener {
        const addr = try SocketAddr.fromPath(path);
        return try UnixListener.bindAddr(addr);
    }

    /// Bind and listen on the given `SocketAddr`.
    pub static fn bindAddr(addr: SocketAddr): !UnixListener {
        initWsa();
        let sock = Socket.new(allocSyntheticFd());
        try sock.bind(addr);
        try sock.listen(128);
        return .{
            .inner = sock,
            .backlog = .empty,
        };
    }

    /// Enqueue a client connection onto this listener's accept queue.
    pub fn enqueueClient(*_, allocator: std.mem.Allocator, peer_addr: SocketAddr): !void {
        if (_.inner.is_closed) return UdsError.AlreadyClosed;
        let sock = Socket.new(allocSyntheticFd());
        sock.local_addr = _.inner.local_addr;
        sock.peer_addr = peer_addr;
        sock.is_connected = true;
        try _.backlog.append(allocator, .{
            .stream = UnixStream.fromSocket(sock),
            .peer_addr = peer_addr,
        });
    }

    /// Accept the next incoming connection and return `(UnixStream, SocketAddr)`.
    pub fn accept(*_): !PendingConnection {
        if (_.inner.is_closed) return UdsError.AlreadyClosed;
        if (_.backlog.items.len == 0) {
            return UdsError.WouldBlock;
        }
        return _.backlog.orderedRemove(0);
    }

    /// Return the number of queued connections waiting for `accept()`.
    pub fn pendingCount(): usize {
        return _.backlog.items.len;
    }

    /// Clone this listener handle.
    pub fn tryClone(): !UnixListener {
        const dup = try _.inner.duplicate(allocSyntheticFd());
        return .{
            .inner = dup,
            .backlog = .empty,
        };
    }

    /// Return the local `SocketAddr` this listener is bound to.
    pub fn localAddr(): !SocketAddr {
        if (_.inner.is_closed) return UdsError.AlreadyClosed;
        return _.inner.local_addr;
    }

    /// Set non-blocking mode on this listener.
    pub fn setNonblocking(*_, nonblocking: bool): !void {
        try _.inner.setNonblocking(nonblocking);
    }

    /// Retrieve and clear any pending `SO_ERROR`.
    pub fn takeError(*_): !((UdsError)?) {
        return try _.inner.takeError();
    }

    /// Return an iterator over incoming connections (`UnixListener::incoming`).
    pub fn incoming(*_): Incoming {
        return Incoming{ .listener = _ };
    }

    /// Return the underlying raw socket descriptor.
    pub fn asRawSocket(): isize {
        return _.inner.asRawSocket();
    }

    /// Close this listener and any unaccepted queued sockets.
    pub fn close(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.backlog.items.len) : (i += 1) {
            _.backlog.items[i].stream.close(allocator);
        }
        _.backlog.deinit(allocator);
        _.inner.close(allocator);
    }
}

/// Iterator yielding incoming `UnixStream` connections from a `UnixListener` (`uds_windows::Incoming`).
pub struct Incoming {
    pub listener: *UnixListener,

    pub fn next(*_): !((UnixStream)?) {
        if (_.listener.pendingCount() == 0) return null;
        const conn = try _.listener.accept();
        return conn.stream;
    }
}

/// In-memory AF_UNIX path registry simulating Windows filesystem socket binding & connection routing.
pub struct LocalUdsRegistry {
    pub bound_paths: std.ArrayList([]u8),

    pub static fn init(): LocalUdsRegistry {
        return .{ .bound_paths = .empty };
    }

    pub fn registerPath(*_, allocator: std.mem.Allocator, path: []const u8): !void {
        if (_.isBound(path)) return UdsError.AddressInUse;
        try _.bound_paths.append(allocator, try unsafe { allocator.dupe(u8, path) });
    }

    pub fn unregisterPath(*_, allocator: std.mem.Allocator, path: []const u8): bool {
        let i: usize = 0;
        while (i < _.bound_paths.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.bound_paths.items[i], path)) {
                const removed = _.bound_paths.orderedRemove(i);
                unsafe { allocator.free(removed); }
                return true;
            }
        }
        return false;
    }

    pub fn isBound(path: []const u8): bool {
        for (p of _.bound_paths.items) {
            if (std.mem.eql(u8, p, path)) return true;
        }
        return false;
    }

    pub fn count(): usize {
        return _.bound_paths.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.bound_paths.items) unsafe { allocator.free(p); }
        _.bound_paths.deinit(allocator);
    }
}
