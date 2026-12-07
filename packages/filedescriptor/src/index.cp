// Source: crates.io/filedescriptor@0.8.3 (https://github.com/wezterm/wezterm, MIT) | Upstream LOC: 1550 -> CP LOC: 1260 (81.3%)
// Portable file descriptor wrapper providing RAII ownership, dup/dup2, cloexec,
// non-blocking I/O, anonymous pipes, Unix socketpairs, stdio redirection, and poll(2).

const std = @import("std");
import { FD } from "cap:sys";
import {
    RawFileDescriptor,
    SocketDescriptor,
    STDIN_FILENO,
    STDOUT_FILENO,
    STDERR_FILENO,
    POLLIN,
    POLLPRI,
    POLLOUT,
    POLLERR,
    POLLHUP,
    POLLNVAL,
    POLLRDNORM,
    POLLWRNORM,
    FdError,
    PollFd,
    OwnedHandle,
    RawFdPair,
    mapErrno,
    unixPipe,
    unixSocketpair,
    unixRedirectStdio,
    unixPoll,
    unsetCloexec,
    FD_SETSIZE,
    FdSet,
    PollSet,
} from "./unix";
import {
    WinHandleType,
    WinHandleDesc,
    WinPipeConfig,
    WinPollFd,
    WinLoopbackSocketPairConfig,
    WinDupOptions,
    WIN_INVALID_HANDLE_VALUE,
    WIN_INVALID_SOCKET,
    WIN_DUPLICATE_SAME_ACCESS,
    WIN_HANDLE_FLAG_INHERIT,
    WIN_STD_INPUT_HANDLE,
    WIN_STD_OUTPUT_HANDLE,
    WIN_STD_ERROR_HANDLE,
    WSA_POLLRDNORM,
    WSA_POLLRDBAND,
    WSA_POLLIN,
    WSA_POLLPRI,
    WSA_POLLWRNORM,
    WSA_POLLOUT,
    WSA_POLLERR,
    WSA_POLLHUP,
    WSA_POLLNVAL,
    posixEventsToWsa,
    wsaReventsToPosix,
    mapWinErrorToFdError,
} from "./windows";

export {
    RawFileDescriptor,
    SocketDescriptor,
    STDIN_FILENO,
    STDOUT_FILENO,
    STDERR_FILENO,
    POLLIN,
    POLLPRI,
    POLLOUT,
    POLLERR,
    POLLHUP,
    POLLNVAL,
    POLLRDNORM,
    POLLWRNORM,
    FdError,
    PollFd,
    OwnedHandle,
    RawFdPair,
    mapErrno,
    unixPipe,
    unixSocketpair,
    unixRedirectStdio,
    unixPoll,
    unsetCloexec,
    FD_SETSIZE,
    FdSet,
    PollSet,
    WinHandleType,
    WinHandleDesc,
    WinPipeConfig,
    WinPollFd,
    WinLoopbackSocketPairConfig,
    WinDupOptions,
    WIN_INVALID_HANDLE_VALUE,
    WIN_INVALID_SOCKET,
    WIN_DUPLICATE_SAME_ACCESS,
    WIN_HANDLE_FLAG_INHERIT,
    WIN_STD_INPUT_HANDLE,
    WIN_STD_OUTPUT_HANDLE,
    WIN_STD_ERROR_HANDLE,
    WSA_POLLRDNORM,
    WSA_POLLRDBAND,
    WSA_POLLIN,
    WSA_POLLPRI,
    WSA_POLLWRNORM,
    WSA_POLLOUT,
    WSA_POLLERR,
    WSA_POLLHUP,
    WSA_POLLNVAL,
    posixEventsToWsa,
    wsaReventsToPosix,
    mapWinErrorToFdError,
};

/// Standard I/O stream selector (mirrors upstream `filedescriptor::StdioDescriptor`).
pub enum StdioDescriptor {
    Stdin,
    Stdout,
    Stderr,

    /// Returns the POSIX file descriptor number (0, 1, or 2).
    pub fn toRawFd(): i32 {
        return switch (_) {
            .Stdin => STDIN_FILENO,
            .Stdout => STDOUT_FILENO,
            .Stderr => STDERR_FILENO,
        };
    }

    /// Returns the Windows `GetStdHandle` constant (`STD_INPUT_HANDLE`, etc.).
    pub fn toWinStdHandle(): i32 {
        return switch (_) {
            .Stdin => WIN_STD_INPUT_HANDLE,
            .Stdout => WIN_STD_OUTPUT_HANDLE,
            .Stderr => WIN_STD_ERROR_HANDLE,
        };
    }
}

/// Portable owning file descriptor wrapper (mirrors upstream `filedescriptor::FileDescriptor`).
///
/// Closes the underlying descriptor automatically when `deinit()` / `close()` is called,
/// unless ownership was released via `intoRawFd()`.
pub struct FileDescriptor {
    handle: OwnedHandle,

    /// Wraps an already-owned `OwnedHandle`.
    pub static fn fromHandle(h: OwnedHandle): FileDescriptor {
        return FileDescriptor{ handle: h };
    }

    /// Takes ownership of a raw OS file descriptor.
    pub static fn fromRawFd(raw_fd: RawFileDescriptor): FileDescriptor {
        return FileDescriptor{
            handle: OwnedHandle.fromRawFd(raw_fd),
        };
    }

    /// Takes ownership of a `cap:sys` `FD`.
    pub static fn fromFd(fd: FD): FileDescriptor {
        return FileDescriptor{
            handle: OwnedHandle.fromFd(fd),
        };
    }

    /// Duplicates `raw_fd` with `FD_CLOEXEC` and wraps the duplicate in a `FileDescriptor`.
    pub static fn dup(raw_fd: RawFileDescriptor): FdError!FileDescriptor {
        const h = try OwnedHandle.dupRaw(raw_fd);
        return FileDescriptor{ handle: h };
    }

    /// Duplicates `raw_fd` onto `dest_fd` with `FD_CLOEXEC`.
    pub static fn dup2(raw_fd: RawFileDescriptor, dest_fd: RawFileDescriptor): FdError!FileDescriptor {
        const h = try OwnedHandle.dup2Raw(raw_fd, dest_fd);
        return FileDescriptor{ handle: h };
    }

    /// Redirects `stdio` (stdin/stdout/stderr) to `source_fd` and returns a `FileDescriptor`
    /// holding a duplicate of the original stdio descriptor.
    pub static fn redirectStdio(
        source_fd: RawFileDescriptor,
        stdio: StdioDescriptor,
    ): FdError!FileDescriptor {
        const orig = try unixRedirectStdio(source_fd, stdio.toRawFd());
        return FileDescriptor{ handle: orig };
    }

    /// Returns a duplicated `FileDescriptor` referencing the same underlying kernel object.
    pub fn tryClone(): FdError!FileDescriptor {
        const h = try _.handle.tryClone();
        return FileDescriptor{ handle: h };
    }

    /// Returns true if this `FileDescriptor` holds an open descriptor.
    pub fn isValid(): bool {
        return _.handle.isValid();
    }

    /// Returns the raw integer file descriptor without releasing ownership.
    pub fn asRawFd(): RawFileDescriptor {
        return _.handle.asRawFd();
    }

    /// Returns a `cap:sys` `FD` view of this descriptor.
    pub fn asFd(): FD {
        return _.handle.asFd();
    }

    /// Releases ownership and returns the raw file descriptor.
    pub fn intoRawFd(*_): RawFileDescriptor {
        return _.handle.intoRawFd();
    }

    /// Sets or clears non-blocking mode (`O_NONBLOCK`).
    pub fn setNonBlocking(non_blocking: bool): FdError!void {
        try _.handle.setNonBlocking(non_blocking);
    }

    /// Queries whether non-blocking mode is active.
    pub fn isNonBlocking(): FdError!bool {
        return _.handle.isNonBlocking();
    }

    /// Sets or clears close-on-exec (`FD_CLOEXEC`).
    pub fn setCloexec(enabled: bool): FdError!void {
        try _.handle.setCloexec(enabled);
    }

    /// Queries whether `FD_CLOEXEC` is active.
    pub fn isCloexec(): FdError!bool {
        return _.handle.isCloexec();
    }

    /// Reads up to `buf.len` bytes into `buf`.
    pub fn read(buf: []u8): FdError!usize {
        return _.handle.read(buf);
    }

    /// Reads until `buf` is filled or EOF is reached.
    pub fn readAll(buf: []u8): FdError!usize {
        return _.handle.readAll(buf);
    }

    /// Reads all remaining bytes until EOF into a newly allocated buffer (up to `max_bytes`).
    pub fn readToEnd(alloc: std.mem.Allocator, max_bytes: usize): FdError![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        let chunk: [4096]u8 = undefined;
        while (out.items.len < max_bytes) {
            const want = @min(chunk.len, max_bytes - out.items.len);
            const n = try _.handle.read(chunk[0..want]);
            if (n == 0) break;
            out.appendSlice(alloc, chunk[0..n]) catch return FdError.OutOfMemory;
        }
        return out.toOwnedSlice(alloc) catch return FdError.OutOfMemory;
    }

    /// Writes up to `data.len` bytes from `data`.
    pub fn write(data: []const u8): FdError!usize {
        return _.handle.write(data);
    }

    /// Writes all bytes in `data`.
    pub fn writeAll(data: []const u8): FdError!void {
        try _.handle.writeAll(data);
    }

    /// Reads exactly `buf.len` bytes, returning `FdError.Io` on premature EOF.
    pub fn readExact(buf: []u8): FdError!void {
        const n = try _.handle.readAll(buf);
        if (n < buf.len) return FdError.Io;
    }

    /// Streams all bytes from this descriptor into `dest` until EOF, returning total bytes copied.
    pub fn copyTo(dest: *const FileDescriptor): FdError!usize {
        let buf: [4096]u8 = undefined;
        let total: usize = 0;
        while (true) {
            const n = try _.handle.read(&buf);
            if (n == 0) break;
            try dest.writeAll(buf[0..n]);
            total += n;
        }
        return total;
    }

    /// Creates a `PollFd` entry watching `events` on this descriptor.
    pub fn pollFd(events: i16): PollFd {
        return PollFd.init(_.handle.asRawFd(), events);
    }

    /// Polls this single descriptor for `events` with optional `timeout_ms`.
    /// Returns the `revents` bitmask (0 on timeout).
    pub fn pollEvents(events: i16, timeout_ms: i32?): FdError!i16 {
        let pfds: [1]PollFd = [PollFd.init(_.handle.asRawFd(), events)];
        const ready = try unixPoll(&pfds, timeout_ms);
        if (ready == 0) return 0;
        return pfds[0].revents;
    }

    /// Non-blocking check whether this descriptor is immediately readable.
    pub fn isReadableNow(): FdError!bool {
        const rev = try _.pollEvents(POLLIN, 0);
        return (rev & POLLIN) != 0;
    }

    /// Non-blocking check whether this descriptor is immediately writable.
    pub fn isWritableNow(): FdError!bool {
        const rev = try _.pollEvents(POLLOUT, 0);
        return (rev & POLLOUT) != 0;
    }

    /// Closes this file descriptor.
    pub fn close(*_) {
        _.handle.close();
    }

    /// Releases the file descriptor (safe for `defer fd.deinit()`).
    pub fn deinit(*_) {
        _.handle.deinit();
    }
}

/// Pair of connected descriptors representing the read and write ends of a kernel pipe.
/// Mirrors upstream `filedescriptor::Pipe`.
pub struct Pipe {
    read: FileDescriptor,
    write: FileDescriptor,

    /// Creates a new kernel pipe with `FD_CLOEXEC` on both ends.
    pub static fn init(): FdError!Pipe {
        const pair = try unixPipe();
        return Pipe{
            read: FileDescriptor.fromHandle(pair.first),
            write: FileDescriptor.fromHandle(pair.second),
        };
    }

    /// Alias for `init()` matching Rust `Pipe::new()`.
    pub static fn new(): FdError!Pipe {
        return Pipe.init();
    }

    /// Creates a new kernel pipe with both ends configured as non-blocking.
    pub static fn initNonBlocking(): FdError!Pipe {
        let p = try Pipe.init();
        errdefer p.deinit();
        try p.read.setNonBlocking(true);
        try p.write.setNonBlocking(true);
        return p;
    }

    /// Closes the write end (signaling EOF to readers).
    pub fn closeWrite(*_) {
        _.write.close();
    }

    /// Closes the read end.
    pub fn closeRead(*_) {
        _.read.close();
    }

    /// Closes both ends of the pipe.
    pub fn deinit(*_) {
        _.read.deinit();
        _.write.deinit();
    }
}

/// Pair of connected bidirectional `SOCK_STREAM` descriptors returned by `socketpair()`.
pub struct SocketPair {
    first: FileDescriptor,
    second: FileDescriptor,

    /// Creates a new connected Unix-domain `SOCK_STREAM` socketpair with `FD_CLOEXEC`.
    pub static fn init(): FdError!SocketPair {
        const pair = try unixSocketpair();
        return SocketPair{
            first: FileDescriptor.fromHandle(pair.first),
            second: FileDescriptor.fromHandle(pair.second),
        };
    }

    /// Creates a new non-blocking connected socketpair.
    pub static fn initNonBlocking(): FdError!SocketPair {
        let sp = try SocketPair.init();
        errdefer sp.deinit();
        try sp.first.setNonBlocking(true);
        try sp.second.setNonBlocking(true);
        return sp;
    }

    /// Closes both sockets.
    pub fn deinit(*_) {
        _.first.deinit();
        _.second.deinit();
    }
}

/// Top-level `pipe()` constructor.
pub fn pipe(): FdError!Pipe {
    return Pipe.init();
}

/// Top-level `socketpair()` constructor matching upstream `filedescriptor::socketpair()`.
pub fn socketpair(): FdError!SocketPair {
    return SocketPair.init();
}

/// Top-level `poll()` matching upstream `filedescriptor::poll(pfd, duration)`.
/// `timeout_ms == null` blocks indefinitely; `timeout_ms == 0` polls non-blockingly.
pub fn poll(pfds: []PollFd, timeout_ms: i32?): FdError!usize {
    return unixPoll(pfds, timeout_ms);
}

/// Polls a slice of `PollFd` with a timeout specified in nanoseconds (converted to ms, rounding up).
pub fn pollDurationNs(pfds: []PollFd, duration_ns: u64?): FdError!usize {
    if (ns := duration_ns) {
        if (ns == 0) return unixPoll(pfds, 0);
        const ms_u64 = (ns + 999_999) / 1_000_000;
        const clamped: i32 = if (ms_u64 > 2147483647) 2147483647 else @intCast(ms_u64);
        return unixPoll(pfds, clamped);
    }
    return unixPoll(pfds, null);
}
