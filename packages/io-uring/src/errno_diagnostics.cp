// packages/io-uring/src/errno_diagnostics.cp — Linux errno decoder & io_uring opcode metadata registry
// Decodes negative CQE `res` values and provides human-readable opcode diagnostics

/// Decoded Linux errno descriptor for negative `io_uring_cqe.res` values.
pub struct ErrnoInfo {
    pub code: i32;
    pub name: string;
    pub message: string;
}

/// Decodes a negative CQE result (e.g. `-125` -> `ECANCELED`) or positive errno code.
pub fn decodeCqeErrno(res: i32): ErrnoInfo? {
    let code = res;
    if (code < 0) { code = 0 - code; }
    if (code == 1) { return ErrnoInfo { code: 1, name: "EPERM", message: "Operation not permitted" }; }
    if (code == 2) { return ErrnoInfo { code: 2, name: "ENOENT", message: "No such file or directory" }; }
    if (code == 3) { return ErrnoInfo { code: 3, name: "ESRCH", message: "No such process" }; }
    if (code == 4) { return ErrnoInfo { code: 4, name: "EINTR", message: "Interrupted system call" }; }
    if (code == 5) { return ErrnoInfo { code: 5, name: "EIO", message: "I/O error" }; }
    if (code == 6) { return ErrnoInfo { code: 6, name: "ENXIO", message: "No such device or address" }; }
    if (code == 7) { return ErrnoInfo { code: 7, name: "E2BIG", message: "Argument list too long" }; }
    if (code == 9) { return ErrnoInfo { code: 9, name: "EBADF", message: "Bad file descriptor" }; }
    if (code == 11) { return ErrnoInfo { code: 11, name: "EAGAIN", message: "Resource temporarily unavailable" }; }
    if (code == 12) { return ErrnoInfo { code: 12, name: "ENOMEM", message: "Out of memory" }; }
    if (code == 13) { return ErrnoInfo { code: 13, name: "EACCES", message: "Permission denied" }; }
    if (code == 14) { return ErrnoInfo { code: 14, name: "EFAULT", message: "Bad address" }; }
    if (code == 16) { return ErrnoInfo { code: 16, name: "EBUSY", message: "Device or resource busy" }; }
    if (code == 17) { return ErrnoInfo { code: 17, name: "EEXIST", message: "File exists" }; }
    if (code == 19) { return ErrnoInfo { code: 19, name: "ENODEV", message: "No such device" }; }
    if (code == 20) { return ErrnoInfo { code: 20, name: "ENOTDIR", message: "Not a directory" }; }
    if (code == 21) { return ErrnoInfo { code: 21, name: "EISDIR", message: "Is a directory" }; }
    if (code == 22) { return ErrnoInfo { code: 22, name: "EINVAL", message: "Invalid argument" }; }
    if (code == 23) { return ErrnoInfo { code: 23, name: "ENFILE", message: "File table overflow" }; }
    if (code == 24) { return ErrnoInfo { code: 24, name: "EMFILE", message: "Too many open files" }; }
    if (code == 27) { return ErrnoInfo { code: 27, name: "EFBIG", message: "File too large" }; }
    if (code == 28) { return ErrnoInfo { code: 28, name: "ENOSPC", message: "No space left on device" }; }
    if (code == 29) { return ErrnoInfo { code: 29, name: "ESPIPE", message: "Illegal seek" }; }
    if (code == 30) { return ErrnoInfo { code: 30, name: "EROFS", message: "Read-only file system" }; }
    if (code == 32) { return ErrnoInfo { code: 32, name: "EPIPE", message: "Broken pipe" }; }
    if (code == 38) { return ErrnoInfo { code: 38, name: "ENOSYS", message: "Function not implemented" }; }
    if (code == 62) { return ErrnoInfo { code: 62, name: "ETIME", message: "Timer expired" }; }
    if (code == 75) { return ErrnoInfo { code: 75, name: "EOVERFLOW", message: "Value too large for defined data type" }; }
    if (code == 88) { return ErrnoInfo { code: 88, name: "ENOTSOCK", message: "Socket operation on non-socket" }; }
    if (code == 90) { return ErrnoInfo { code: 90, name: "EMSGSIZE", message: "Message too long" }; }
    if (code == 95) { return ErrnoInfo { code: 95, name: "EOPNOTSUPP", message: "Operation not supported" }; }
    if (code == 98) { return ErrnoInfo { code: 98, name: "EADDRINUSE", message: "Address already in use" }; }
    if (code == 99) { return ErrnoInfo { code: 99, name: "EADDRNOTAVAIL", message: "Cannot assign requested address" }; }
    if (code == 100) { return ErrnoInfo { code: 100, name: "ENETDOWN", message: "Network is down" }; }
    if (code == 101) { return ErrnoInfo { code: 101, name: "ENETUNREACH", message: "Network is unreachable" }; }
    if (code == 103) { return ErrnoInfo { code: 103, name: "ECONNABORTED", message: "Software caused connection abort" }; }
    if (code == 104) { return ErrnoInfo { code: 104, name: "ECONNRESET", message: "Connection reset by peer" }; }
    if (code == 105) { return ErrnoInfo { code: 105, name: "ENOBUFS", message: "No buffer space available" }; }
    if (code == 106) { return ErrnoInfo { code: 106, name: "EISCONN", message: "Transport endpoint is already connected" }; }
    if (code == 107) { return ErrnoInfo { code: 107, name: "ENOTCONN", message: "Transport endpoint is not connected" }; }
    if (code == 110) { return ErrnoInfo { code: 110, name: "ETIMEDOUT", message: "Connection timed out" }; }
    if (code == 111) { return ErrnoInfo { code: 111, name: "ECONNREFUSED", message: "Connection refused" }; }
    if (code == 113) { return ErrnoInfo { code: 113, name: "EHOSTUNREACH", message: "No route to host" }; }
    if (code == 114) { return ErrnoInfo { code: 114, name: "EALREADY", message: "Operation already in progress" }; }
    if (code == 115) { return ErrnoInfo { code: 115, name: "EINPROGRESS", message: "Operation now in progress" }; }
    if (code == 125) { return ErrnoInfo { code: 125, name: "ECANCELED", message: "Operation canceled" }; }
    return null;
}

/// Returns true if a CQE result indicates a kernel error (`res < 0`).
pub fn cqeIsError(res: i32): bool { return res < 0; }

/// Returns the canonical `IORING_OP_*` name for a numeric opcode (0..57).
pub fn opcodeNameById(op: u8): string {
    if (op == 0) { return "IORING_OP_NOP"; }
    if (op == 1) { return "IORING_OP_READV"; }
    if (op == 2) { return "IORING_OP_WRITEV"; }
    if (op == 3) { return "IORING_OP_FSYNC"; }
    if (op == 4) { return "IORING_OP_READ_FIXED"; }
    if (op == 5) { return "IORING_OP_WRITE_FIXED"; }
    if (op == 8) { return "IORING_OP_SYNC_FILE_RANGE"; }
    if (op == 17) { return "IORING_OP_FALLOCATE"; }
    if (op == 22) { return "IORING_OP_READ"; }
    if (op == 23) { return "IORING_OP_WRITE"; }
    if (op == 24) { return "IORING_OP_FADVISE"; }
    if (op == 25) { return "IORING_OP_MADVISE"; }
    if (op == 30) { return "IORING_OP_SPLICE"; }
    if (op == 31) { return "IORING_OP_PROVIDE_BUFFERS"; }
    if (op == 32) { return "IORING_OP_REMOVE_BUFFERS"; }
    if (op == 33) { return "IORING_OP_TEE"; }
    if (op == 49) { return "IORING_OP_READ_MULTISHOT"; }
    if (op == 55) { return "IORING_OP_FTRUNCATE"; }
    if (op == 6) { return "IORING_OP_POLL_ADD"; }
    if (op == 7) { return "IORING_OP_POLL_REMOVE"; }
    if (op == 9) { return "IORING_OP_SENDMSG"; }
    if (op == 10) { return "IORING_OP_RECVMSG"; }
    if (op == 13) { return "IORING_OP_ACCEPT"; }
    if (op == 16) { return "IORING_OP_CONNECT"; }
    if (op == 26) { return "IORING_OP_SEND"; }
    if (op == 27) { return "IORING_OP_RECV"; }
    if (op == 29) { return "IORING_OP_EPOLL_CTL"; }
    if (op == 34) { return "IORING_OP_SHUTDOWN"; }
    if (op == 45) { return "IORING_OP_SOCKET"; }
    if (op == 47) { return "IORING_OP_SEND_ZC"; }
    if (op == 48) { return "IORING_OP_SENDMSG_ZC"; }
    if (op == 56) { return "IORING_OP_BIND"; }
    if (op == 57) { return "IORING_OP_LISTEN"; }
    if (op == 18) { return "IORING_OP_OPENAT"; }
    if (op == 19) { return "IORING_OP_CLOSE"; }
    if (op == 20) { return "IORING_OP_FILES_UPDATE"; }
    if (op == 21) { return "IORING_OP_STATX"; }
    if (op == 28) { return "IORING_OP_OPENAT2"; }
    if (op == 35) { return "IORING_OP_RENAMEAT"; }
    if (op == 36) { return "IORING_OP_UNLINKAT"; }
    if (op == 37) { return "IORING_OP_MKDIRAT"; }
    if (op == 38) { return "IORING_OP_SYMLINKAT"; }
    if (op == 39) { return "IORING_OP_LINKAT"; }
    if (op == 41) { return "IORING_OP_FSETXATTR"; }
    if (op == 42) { return "IORING_OP_SETXATTR"; }
    if (op == 43) { return "IORING_OP_FGETXATTR"; }
    if (op == 44) { return "IORING_OP_GETXATTR"; }
    if (op == 54) { return "IORING_OP_FIXED_FD_INSTALL"; }
    if (op == 11) { return "IORING_OP_TIMEOUT"; }
    if (op == 12) { return "IORING_OP_TIMEOUT_REMOVE"; }
    if (op == 14) { return "IORING_OP_ASYNC_CANCEL"; }
    if (op == 15) { return "IORING_OP_LINK_TIMEOUT"; }
    if (op == 40) { return "IORING_OP_MSG_RING"; }
    if (op == 46) { return "IORING_OP_URING_CMD"; }
    if (op == 50) { return "IORING_OP_WAITID"; }
    if (op == 51) { return "IORING_OP_FUTEX_WAIT"; }
    if (op == 52) { return "IORING_OP_FUTEX_WAKE"; }
    if (op == 53) { return "IORING_OP_FUTEX_WAITV"; }
    return "IORING_OP_UNKNOWN";
}
