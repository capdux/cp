// Type definitions for CP

export fn mapErrno(err: std.posix.E): CloseError?;
export fn closeRawFd(fd: std.posix.fd_t): void ! CloseError;
export fn closeWriter(writer: auto): !void;
export class ClosableFile {
    fd: std.posix.fd_t,
    closed: bool,
    fn fromRawFd(fd: std.posix.fd_t): ClosableFile;
    fn create(path: &[]u8): !ClosableFile;
    fn isClosed(): bool;
    fn rawFd(): std.posix.fd_t;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn flush(_: auto): !void;
    fn close(_: auto): void ! CloseError;
}

export fn ClosableBufWriter(comptime Inner: type, comptime BUF_SIZE: usize): type;
export fn ClosableLineWriter(comptime Inner: type, comptime BUF_SIZE: usize): type;
export class SinkCloser {
    bytes_written: usize,
    closed: bool,
    fn init(): SinkCloser;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn flush(_: auto): !void;
    fn close(_: auto): !void;
}

