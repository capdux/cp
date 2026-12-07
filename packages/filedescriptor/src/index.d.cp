// Type definitions for CP

import { FD } from "cap:sys";
import { RawFileDescriptor, SocketDescriptor, STDIN_FILENO, STDOUT_FILENO, STDERR_FILENO, POLLIN, POLLPRI, POLLOUT, POLLERR, POLLHUP, POLLNVAL, POLLRDNORM, POLLWRNORM, FdError, PollFd, OwnedHandle, RawFdPair, mapErrno, unixPipe, unixSocketpair, unixRedirectStdio, unixPoll, unsetCloexec, FD_SETSIZE, FdSet, PollSet } from "./unix";
import { WinHandleType, WinHandleDesc, WinPipeConfig, WinPollFd, WinLoopbackSocketPairConfig, WinDupOptions, WIN_INVALID_HANDLE_VALUE, WIN_INVALID_SOCKET, WIN_DUPLICATE_SAME_ACCESS, WIN_HANDLE_FLAG_INHERIT, WIN_STD_INPUT_HANDLE, WIN_STD_OUTPUT_HANDLE, WIN_STD_ERROR_HANDLE, WSA_POLLRDNORM, WSA_POLLRDBAND, WSA_POLLIN, WSA_POLLPRI, WSA_POLLWRNORM, WSA_POLLOUT, WSA_POLLERR, WSA_POLLHUP, WSA_POLLNVAL, posixEventsToWsa, wsaReventsToPosix, mapWinErrorToFdError } from "./windows";
export enum StdioDescriptor {
    Stdin,
    Stdout,
    Stderr
}

export class FileDescriptor {
    handle: OwnedHandle,
    fn fromHandle(h: OwnedHandle): FileDescriptor;
    fn fromRawFd(raw_fd: RawFileDescriptor): FileDescriptor;
    fn fromFd(fd: FD): FileDescriptor;
    fn dup(raw_fd: RawFileDescriptor): FileDescriptor ! FdError;
    fn dup2(raw_fd: RawFileDescriptor, dest_fd: RawFileDescriptor): FileDescriptor ! FdError;
    fn redirectStdio(source_fd: RawFileDescriptor, stdio: StdioDescriptor): FileDescriptor ! FdError;
    fn tryClone(): FileDescriptor ! FdError;
    fn isValid(): bool;
    fn asRawFd(): RawFileDescriptor;
    fn asFd(): FD;
    fn intoRawFd(_: auto): RawFileDescriptor;
    fn setNonBlocking(non_blocking: bool): void ! FdError;
    fn isNonBlocking(): bool ! FdError;
    fn setCloexec(enabled: bool): void ! FdError;
    fn isCloexec(): bool ! FdError;
    fn read(buf: []u8): usize ! FdError;
    fn readAll(buf: []u8): usize ! FdError;
    fn readToEnd(alloc: std.mem.Allocator, max_bytes: usize): []u8 ! FdError;
    fn write(data: &[]u8): usize ! FdError;
    fn writeAll(data: &[]u8): void ! FdError;
    fn readExact(buf: []u8): void ! FdError;
    fn copyTo(dest: &FileDescriptor): usize ! FdError;
    fn pollFd(events: i16): PollFd;
    fn pollEvents(events: i16, timeout_ms: i32?): i16 ! FdError;
    fn isReadableNow(): bool ! FdError;
    fn isWritableNow(): bool ! FdError;
    fn close(_: auto);
    fn deinit(_: auto);
}

export class Pipe {
    read: FileDescriptor,
    write: FileDescriptor,
    fn init(): Pipe ! FdError;
    fn new(): Pipe ! FdError;
    fn initNonBlocking(): Pipe ! FdError;
    fn closeWrite(_: auto);
    fn closeRead(_: auto);
    fn deinit(_: auto);
}

export class SocketPair {
    first: FileDescriptor,
    second: FileDescriptor,
    fn init(): SocketPair ! FdError;
    fn initNonBlocking(): SocketPair ! FdError;
    fn deinit(_: auto);
}

export fn pipe(): Pipe ! FdError;
export fn socketpair(): SocketPair ! FdError;
export fn poll(pfds: []PollFd, timeout_ms: i32?): usize ! FdError;
export fn pollDurationNs(pfds: []PollFd, duration_ns: u64?): usize ! FdError;
