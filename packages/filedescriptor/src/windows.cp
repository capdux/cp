// Windows handle-type descriptors, WSAPoll event bitmasks, and cross-platform
// translation utilities mirroring upstream filedescriptor-0.8.3/src/windows.rs.

const std = @import("std");
import {
    POLLIN,
    POLLPRI,
    POLLOUT,
    POLLERR,
    POLLHUP,
    POLLNVAL,
    POLLRDNORM,
    POLLWRNORM,
    FdError,
} from "./unix";

/// Windows handle classification (mirrors upstream `HandleType` in `windows.rs`).
pub enum WinHandleType {
    File,
    Socket,
    Pipe,
    Console,
    Unknown,

    /// Returns true if this handle type can be passed to `WSAPoll`.
    pub fn supportsWsaPoll(): bool {
        return _ == .Socket;
    }

    /// Returns true if this handle type is closed via `CloseHandle` (vs `closesocket`).
    pub fn usesCloseHandle(): bool {
        return _ != .Socket;
    }
}

/// Win32 handle & Winsock constants matching `windows-sys` / `winapi`.
pub const WIN_INVALID_HANDLE_VALUE: usize = @bitCast(@as(isize, -1));
pub const WIN_INVALID_SOCKET: usize = @bitCast(@as(isize, -1));
pub const WIN_DUPLICATE_SAME_ACCESS: u32 = 0x0000_0002;
pub const WIN_HANDLE_FLAG_INHERIT: u32 = 0x0000_0001;
pub const WIN_STD_INPUT_HANDLE: i32 = -10;
pub const WIN_STD_OUTPUT_HANDLE: i32 = -11;
pub const WIN_STD_ERROR_HANDLE: i32 = -12;

/// Winsock2 `WSAPoll` event bitmasks.
pub const WSA_POLLRDNORM: i16 = 0x0100;
pub const WSA_POLLRDBAND: i16 = 0x0200;
pub const WSA_POLLIN: i16 = WSA_POLLRDNORM | WSA_POLLRDBAND;
pub const WSA_POLLPRI: i16 = 0x0400;
pub const WSA_POLLWRNORM: i16 = 0x0010;
pub const WSA_POLLOUT: i16 = WSA_POLLWRNORM;
pub const WSA_POLLERR: i16 = 0x0001;
pub const WSA_POLLHUP: i16 = 0x0002;
pub const WSA_POLLNVAL: i16 = 0x0004;

/// Portable representation of a Windows handle and its type tag.
pub struct WinHandleDesc {
    raw_handle: usize = WIN_INVALID_HANDLE_VALUE,
    handle_type: WinHandleType = .Unknown,
    inheritable: bool = false,

    pub static fn init(raw: usize, kind: WinHandleType): WinHandleDesc {
        return WinHandleDesc{
            raw_handle: raw,
            handle_type: kind,
            inheritable: false,
        };
    }

    pub fn isValid(): bool {
        if (_.handle_type == .Socket) {
            return _.raw_handle != WIN_INVALID_SOCKET;
        }
        return _.raw_handle != WIN_INVALID_HANDLE_VALUE && _.raw_handle != 0;
    }

    pub fn setInheritable(*_, inherit: bool) {
        _.inheritable = inherit;
    }
}

/// Configuration for Windows anonymous pipe creation (`CreatePipe`).
pub struct WinPipeConfig {
    buffer_size: u32 = 0,
    inherit_handle: bool = false,

    pub static fn default(): WinPipeConfig {
        return WinPipeConfig{
            buffer_size: 0,
            inherit_handle: false,
        };
    }

    pub static fn withBufferSize(size: u32): WinPipeConfig {
        return WinPipeConfig{
            buffer_size: size,
            inherit_handle: false,
        };
    }
}

/// Translates POSIX `poll(2)` event bits to Windows `WSAPoll` event bits.
pub fn posixEventsToWsa(posix_events: i16): i16 {
    let out: i16 = 0;
    if ((posix_events & POLLIN) != 0 || (posix_events & POLLRDNORM) != 0) {
        out |= WSA_POLLIN;
    }
    if ((posix_events & POLLPRI) != 0) {
        out |= WSA_POLLPRI;
    }
    if ((posix_events & POLLOUT) != 0 || (posix_events & POLLWRNORM) != 0) {
        out |= WSA_POLLOUT;
    }
    if ((posix_events & POLLERR) != 0) {
        out |= WSA_POLLERR;
    }
    if ((posix_events & POLLHUP) != 0) {
        out |= WSA_POLLHUP;
    }
    if ((posix_events & POLLNVAL) != 0) {
        out |= WSA_POLLNVAL;
    }
    return out;
}

/// Translates Windows `WSAPoll` returned `revents` bits back to POSIX `poll(2)` bits.
pub fn wsaReventsToPosix(wsa_revents: i16): i16 {
    let out: i16 = 0;
    if ((wsa_revents & WSA_POLLIN) != 0) {
        out |= POLLIN;
    }
    if ((wsa_revents & WSA_POLLPRI) != 0) {
        out |= POLLPRI;
    }
    if ((wsa_revents & WSA_POLLOUT) != 0) {
        out |= POLLOUT;
    }
    if ((wsa_revents & WSA_POLLERR) != 0) {
        out |= POLLERR;
    }
    if ((wsa_revents & WSA_POLLHUP) != 0) {
        out |= POLLHUP;
    }
    if ((wsa_revents & WSA_POLLNVAL) != 0) {
        out |= POLLNVAL;
    }
    return out;
}

/// Win32 / Winsock2 error codes mapped to portable `FdError`.
pub const WIN_ERROR_INVALID_HANDLE: u32 = 6;
pub const WIN_ERROR_BROKEN_PIPE: u32 = 109;
pub const WIN_ERROR_NO_DATA: u32 = 232;
pub const WSA_EINTR: u32 = 10004;
pub const WSA_EBADF: u32 = 10009;
pub const WSA_EINVAL: u32 = 10022;
pub const WSA_EMFILE: u32 = 10024;
pub const WSA_EWOULDBLOCK: u32 = 10035;

/// Portable `WSAPOLLFD` descriptor layout mirroring Windows `WSAPoll`.
pub struct WinPollFd {
    socket: usize,
    events: i16,
    revents: i16 = 0,

    pub static fn init(sock: usize, posix_events: i16): WinPollFd {
        return WinPollFd{
            socket: sock,
            events: posixEventsToWsa(posix_events),
            revents: 0,
        };
    }

    /// Converts received `WSAPoll` revents back to POSIX `POLL*` bitmask.
    pub fn posixRevents(): i16 {
        return wsaReventsToPosix(_.revents);
    }

    pub fn isReadable(): bool {
        return (_.revents & WSA_POLLIN) != 0;
    }

    pub fn isWritable(): bool {
        return (_.revents & WSA_POLLOUT) != 0;
    }

    pub fn hasError(): bool {
        return (_.revents & WSA_POLLERR) != 0;
    }

    pub fn isHangup(): bool {
        return (_.revents & WSA_POLLHUP) != 0;
    }

    pub fn isInvalid(): bool {
        return (_.revents & WSA_POLLNVAL) != 0;
    }
}

/// Configuration for Windows loopback TCP socketpair emulation
/// (mirrors upstream `filedescriptor-0.8.3/src/windows.rs:486-554`, which binds
/// `127.0.0.1:0` with `AF_INET`/`SOCK_STREAM` and connects a peer socket).
pub struct WinLoopbackSocketPairConfig {
    bind_ipv4: [4]u8 = [127, 0, 0, 1],
    backlog: i32 = 1,
    tcp_nodelay: bool = true,
    inheritable: bool = false,

    pub static fn default(): WinLoopbackSocketPairConfig {
        return WinLoopbackSocketPairConfig{};
    }

    /// Encodes the IPv4 bind address in network byte order (big-endian u32).
    pub fn ipv4NetworkOrder(): u32 {
        return (@as(u32, _.bind_ipv4[0]) << 24) |
            (@as(u32, _.bind_ipv4[1]) << 16) |
            (@as(u32, _.bind_ipv4[2]) << 8) |
            @as(u32, _.bind_ipv4[3]);
    }
}

/// Options for Win32 `DuplicateHandle`.
pub struct WinDupOptions {
    desired_access: u32 = 0,
    inherit_handle: bool = false,
    options: u32 = WIN_DUPLICATE_SAME_ACCESS,

    pub static fn sameAccess(): WinDupOptions {
        return WinDupOptions{
            desired_access: 0,
            inherit_handle: false,
            options: WIN_DUPLICATE_SAME_ACCESS,
        };
    }

    pub static fn inheritableSameAccess(): WinDupOptions {
        return WinDupOptions{
            desired_access: 0,
            inherit_handle: true,
            options: WIN_DUPLICATE_SAME_ACCESS,
        };
    }
}

/// Maps a Win32 / Winsock2 error code to portable `FdError`.
pub fn mapWinErrorToFdError(win_err: u32): FdError {
    if (win_err == WIN_ERROR_INVALID_HANDLE || win_err == WSA_EBADF) return FdError.BadFileDescriptor;
    if (win_err == WSA_EWOULDBLOCK || win_err == WIN_ERROR_NO_DATA) return FdError.WouldBlock;
    if (win_err == WSA_EINTR) return FdError.Interrupted;
    if (win_err == WSA_EINVAL) return FdError.InvalidArgument;
    if (win_err == WSA_EMFILE) return FdError.TooManyOpenFiles;
    if (win_err == WIN_ERROR_BROKEN_PIPE) return FdError.BrokenPipe;
    return FdError.Io;
}
