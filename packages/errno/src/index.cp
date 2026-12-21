// Source: npm/errno@1.0.0 (https://github.com/rvagg/node-errno, MIT) | Upstream LOC: 392 -> CP LOC: 416 (106.1%)
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

pub struct ErrnoEntry {
    pub errno: i32,
    pub code: []const u8,
    pub description: []const u8,
}

pub const all: [60]ErrnoEntry = [
    ErrnoEntry {
        errno: -2,
        code: "ENOENT",
        description: "no such file or directory",
    },
    ErrnoEntry {
        errno: -1,
        code: "UNKNOWN",
        description: "unknown error",
    },
    ErrnoEntry {
        errno: 0,
        code: "OK",
        description: "success",
    },
    ErrnoEntry {
        errno: 1,
        code: "EOF",
        description: "end of file",
    },
    ErrnoEntry {
        errno: 2,
        code: "EADDRINFO",
        description: "getaddrinfo error",
    },
    ErrnoEntry {
        errno: 3,
        code: "EACCES",
        description: "permission denied",
    },
    ErrnoEntry {
        errno: 4,
        code: "EAGAIN",
        description: "resource temporarily unavailable",
    },
    ErrnoEntry {
        errno: 5,
        code: "EADDRINUSE",
        description: "address already in use",
    },
    ErrnoEntry {
        errno: 6,
        code: "EADDRNOTAVAIL",
        description: "address not available",
    },
    ErrnoEntry {
        errno: 7,
        code: "EAFNOSUPPORT",
        description: "address family not supported",
    },
    ErrnoEntry {
        errno: 8,
        code: "EALREADY",
        description: "connection already in progress",
    },
    ErrnoEntry {
        errno: 9,
        code: "EBADF",
        description: "bad file descriptor",
    },
    ErrnoEntry {
        errno: 10,
        code: "EBUSY",
        description: "resource busy or locked",
    },
    ErrnoEntry {
        errno: 11,
        code: "ECONNABORTED",
        description: "software caused connection abort",
    },
    ErrnoEntry {
        errno: 12,
        code: "ECONNREFUSED",
        description: "connection refused",
    },
    ErrnoEntry {
        errno: 13,
        code: "ECONNRESET",
        description: "connection reset by peer",
    },
    ErrnoEntry {
        errno: 14,
        code: "EDESTADDRREQ",
        description: "destination address required",
    },
    ErrnoEntry {
        errno: 15,
        code: "EFAULT",
        description: "bad address in system call argument",
    },
    ErrnoEntry {
        errno: 16,
        code: "EHOSTUNREACH",
        description: "host is unreachable",
    },
    ErrnoEntry {
        errno: 17,
        code: "EINTR",
        description: "interrupted system call",
    },
    ErrnoEntry {
        errno: 18,
        code: "EINVAL",
        description: "invalid argument",
    },
    ErrnoEntry {
        errno: 19,
        code: "EISCONN",
        description: "socket is already connected",
    },
    ErrnoEntry {
        errno: 20,
        code: "EMFILE",
        description: "too many open files",
    },
    ErrnoEntry {
        errno: 21,
        code: "EMSGSIZE",
        description: "message too long",
    },
    ErrnoEntry {
        errno: 22,
        code: "ENETDOWN",
        description: "network is down",
    },
    ErrnoEntry {
        errno: 23,
        code: "ENETUNREACH",
        description: "network is unreachable",
    },
    ErrnoEntry {
        errno: 24,
        code: "ENFILE",
        description: "file table overflow",
    },
    ErrnoEntry {
        errno: 25,
        code: "ENOBUFS",
        description: "no buffer space available",
    },
    ErrnoEntry {
        errno: 26,
        code: "ENOMEM",
        description: "not enough memory",
    },
    ErrnoEntry {
        errno: 27,
        code: "ENOTDIR",
        description: "not a directory",
    },
    ErrnoEntry {
        errno: 28,
        code: "EISDIR",
        description: "illegal operation on a directory",
    },
    ErrnoEntry {
        errno: 29,
        code: "ENONET",
        description: "machine is not on the network",
    },
    ErrnoEntry {
        errno: 31,
        code: "ENOTCONN",
        description: "socket is not connected",
    },
    ErrnoEntry {
        errno: 32,
        code: "ENOTSOCK",
        description: "socket operation on non-socket",
    },
    ErrnoEntry {
        errno: 33,
        code: "ENOTSUP",
        description: "operation not supported on socket",
    },
    ErrnoEntry {
        errno: 34,
        code: "ENOENT",
        description: "no such file or directory",
    },
    ErrnoEntry {
        errno: 35,
        code: "ENOSYS",
        description: "function not implemented",
    },
    ErrnoEntry {
        errno: 36,
        code: "EPIPE",
        description: "broken pipe",
    },
    ErrnoEntry {
        errno: 37,
        code: "EPROTO",
        description: "protocol error",
    },
    ErrnoEntry {
        errno: 38,
        code: "EPROTONOSUPPORT",
        description: "protocol not supported",
    },
    ErrnoEntry {
        errno: 39,
        code: "EPROTOTYPE",
        description: "protocol wrong type for socket",
    },
    ErrnoEntry {
        errno: 40,
        code: "ETIMEDOUT",
        description: "connection timed out",
    },
    ErrnoEntry {
        errno: 41,
        code: "ECHARSET",
        description: "invalid Unicode character",
    },
    ErrnoEntry {
        errno: 42,
        code: "EAIFAMNOSUPPORT",
        description: "address family for hostname not supported",
    },
    ErrnoEntry {
        errno: 44,
        code: "EAISERVICE",
        description: "servname not supported for ai_socktype",
    },
    ErrnoEntry {
        errno: 45,
        code: "EAISOCKTYPE",
        description: "ai_socktype not supported",
    },
    ErrnoEntry {
        errno: 46,
        code: "ESHUTDOWN",
        description: "cannot send after transport endpoint shutdown",
    },
    ErrnoEntry {
        errno: 47,
        code: "EEXIST",
        description: "file already exists",
    },
    ErrnoEntry {
        errno: 48,
        code: "ESRCH",
        description: "no such process",
    },
    ErrnoEntry {
        errno: 49,
        code: "ENAMETOOLONG",
        description: "name too long",
    },
    ErrnoEntry {
        errno: 50,
        code: "EPERM",
        description: "operation not permitted",
    },
    ErrnoEntry {
        errno: 51,
        code: "ELOOP",
        description: "too many symbolic links encountered",
    },
    ErrnoEntry {
        errno: 52,
        code: "EXDEV",
        description: "cross-device link not permitted",
    },
    ErrnoEntry {
        errno: 53,
        code: "ENOTEMPTY",
        description: "directory not empty",
    },
    ErrnoEntry {
        errno: 54,
        code: "ENOSPC",
        description: "no space left on device",
    },
    ErrnoEntry {
        errno: 55,
        code: "EIO",
        description: "i/o error",
    },
    ErrnoEntry {
        errno: 56,
        code: "EROFS",
        description: "read-only file system",
    },
    ErrnoEntry {
        errno: 57,
        code: "ENODEV",
        description: "no such device",
    },
    ErrnoEntry {
        errno: 58,
        code: "ESPIPE",
        description: "invalid seek",
    },
    ErrnoEntry {
        errno: 59,
        code: "ECANCELED",
        description: "operation canceled",
    },
];

pub fn byErrno(code_num: i32): ErrnoEntry? {
    let found: ErrnoEntry? = null;
    for (entry of all) {
        if (entry.errno == code_num) {
            found = entry;
        }
    }
    return found;
}

pub fn byCode(code_name: []const u8): ErrnoEntry? {
    let found: ErrnoEntry? = null;
    for (entry of all) {
        if (std.mem.eql(u8, entry.code, code_name)) {
            found = entry;
        }
    }
    return found;
}

pub fn byCodeIgnoreCase(code_name: []const u8): ErrnoEntry? {
    let found: ErrnoEntry? = null;
    for (entry of all) {
        if (eqIgnoreCase(entry.code, code_name)) {
            found = entry;
        }
    }
    return found;
}

pub fn description(code_num: i32): ([]const u8)? {
    if (entry := byErrno(code_num)) {
        return entry.description;
    }
    return null;
}

pub fn codeFromErrno(code_num: i32): ([]const u8)? {
    if (entry := byErrno(code_num)) {
        return entry.code;
    }
    return null;
}

pub fn errnoFromCode(code_name: []const u8): i32? {
    if (entry := byCode(code_name)) {
        return entry.errno;
    }
    return null;
}

pub fn lookup(query: []const u8): ErrnoEntry? {
    const parsed = std.fmt.parseInt(i32, query, 10) catch null;
    if (num := parsed) {
        return byErrno(num);
    }
    return byCodeIgnoreCase(query);
}

pub struct CustomError {
    pub err_type: []const u8,
    pub name: []const u8,
    pub message: []const u8,
    pub cause_message: ([]const u8)? = null,
    pub errno: i32? = null,
    pub code: ([]const u8)? = null,
    pub path: ([]const u8)? = null,
}

pub fn createError(err_type: []const u8, message: []const u8, cause_message: ([]const u8)?): CustomError {
    return CustomError {
        err_type: err_type,
        name: err_type,
        message: message,
        cause_message: cause_message,
    };
}

pub fn createFilesystemError(
    alloc: std.mem.Allocator,
    err_num: i32,
    code_name: ([]const u8)?,
    path: ([]const u8)?,
    fallback_msg: []const u8,
): !CustomError {
    const base_desc = description(err_num) ?? fallback_msg;
    let msg: []const u8 = base_desc;
    if (p := path) {
        msg = try std.fmt.allocPrint(alloc, "{s} [{s}]", .{ base_desc, p });
    } else {
        msg = try unsafe { alloc.dupe(u8, base_desc) };
    }
    const resolved_code = code_name ?? codeFromErrno(err_num);
    return CustomError {
        err_type: "FilesystemError",
        name: "FilesystemError",
        message: msg,
        cause_message: fallback_msg,
        errno: err_num,
        code: resolved_code,
        path: path,
    };
}
