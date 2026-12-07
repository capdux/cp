// RFC 8089 `file:` URI <-> POSIX / Windows filesystem path bidirectional converter.
const std = @import("std");
import { isUnreserved, HEX_UPPER, percentDecode } from "./utility.cp";
import { URI } from "./uri.cp";

pub error FileUriError {
    NotFileScheme,
    UnsupportedRemoteHost,
    RelativePathNotAllowed,
    InvalidWindowsDrive,
    InvalidPercentEncoding,
    OutOfMemory,
}

fn isAlpha(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

/// Returns true if `path` starts with a Windows drive prefix like `C:\` or `C:/`.
pub fn isWindowsDrivePath(path: []const u8): bool {
    return path.len >= 3 && isAlpha(path[0]) && path[1] == ':' && (path[2] == '\\' || path[2] == '/');
}

/// Converts a POSIX absolute path (e.g. `/usr/local/my file.txt`) to an RFC 8089 `file://` URI.
pub fn posixPathToFileUri(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    if (path.len == 0 || path[0] != '/') return FileUriError.RelativePathNotAllowed;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "file://");
    for (i of 0..path.len) {
        const b = path[i];
        if (b == '/' || isUnreserved(b) || b == ':' || b == '@') {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, HEX_UPPER[@as(usize, b >> 4)]);
            try out.append(alloc, HEX_UPPER[@as(usize, b & 0x0F)]);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Converts a Windows absolute path (`C:\Users\Alice\doc.txt` or `\\server\share\file`) to an RFC 8089 `file:` URI.
pub fn windowsPathToFileUri(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (path.len >= 2 && path[0] == '\\' && path[1] == '\\') {
        // UNC path: \\host\share\rest -> file://host/share/rest
        try out.appendSlice(alloc, "file://");
        for (i of 2..path.len) {
            const b = if (path[i] == '\\') '/' else path[i];
            if (b == '/' || isUnreserved(b)) {
                try out.append(alloc, b);
            } else {
                try out.append(alloc, '%');
                try out.append(alloc, HEX_UPPER[@as(usize, b >> 4)]);
                try out.append(alloc, HEX_UPPER[@as(usize, b & 0x0F)]);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    if (!isWindowsDrivePath(path)) return FileUriError.InvalidWindowsDrive;
    try out.appendSlice(alloc, "file:///");
    try out.append(alloc, std.ascii.toUpper(path[0]));
    try out.append(alloc, ':');
    for (i of 2..path.len) {
        const b = if (path[i] == '\\') '/' else path[i];
        if (b == '/' || isUnreserved(b)) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, HEX_UPPER[@as(usize, b >> 4)]);
            try out.append(alloc, HEX_UPPER[@as(usize, b & 0x0F)]);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Converts an RFC 8089 `file:` URI string into a decoded POSIX filesystem path.
/// Rejects non-local hosts (anything other than empty host or `localhost`).
pub fn fileUriToPosixPath(alloc: std.mem.Allocator, uri_str: []const u8): ![]u8 {
    let u = try URI.parse(alloc, uri_str);
    defer u.deinit();
    if (!u.scheme().eqlStr("file")) return FileUriError.NotFileScheme;

    if (auth := u.authority()) {
        const host_str = try auth.host.toString(alloc);
        defer alloc.free(host_str);
        if (host_str.len > 0 && !std.ascii.eqlIgnoreCase(host_str, "localhost")) {
            return FileUriError.UnsupportedRemoteHost;
        }
    }

    const raw_path = try u.path().toString(alloc);
    defer alloc.free(raw_path);
    return percentDecode(alloc, raw_path) catch return FileUriError.InvalidPercentEncoding;
}

/// Converts an RFC 8089 `file:` URI string into a Windows path (supporting `/C:/...` and UNC `file://host/share`).
pub fn fileUriToWindowsPath(alloc: std.mem.Allocator, uri_str: []const u8): ![]u8 {
    let u = try URI.parse(alloc, uri_str);
    defer u.deinit();
    if (!u.scheme().eqlStr("file")) return FileUriError.NotFileScheme;

    const raw_path = try u.path().toString(alloc);
    defer alloc.free(raw_path);
    const decoded = percentDecode(alloc, raw_path) catch return FileUriError.InvalidPercentEncoding;
    defer alloc.free(decoded);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (auth := u.authority()) {
        const host_str = try auth.host.toString(alloc);
        defer alloc.free(host_str);
        if (host_str.len > 0 && !std.ascii.eqlIgnoreCase(host_str, "localhost")) {
            try out.appendSlice(alloc, "\\\\");
            try out.appendSlice(alloc, host_str);
            for (i of 0..decoded.len) {
                try out.append(alloc, if (decoded[i] == '/') '\\' else decoded[i]);
            }
            return try out.toOwnedSlice(alloc);
        }
    }

    // Strip leading `/` before Windows drive letter (`/C:/foo` -> `C:\foo`)
    let slice = decoded;
    if (slice.len >= 3 && slice[0] == '/' && isAlpha(slice[1]) && (slice[2] == ':' || slice[2] == '|')) {
        try out.append(alloc, std.ascii.toUpper(slice[1]));
        try out.append(alloc, ':');
        slice = slice[3..];
    }
    for (i of 0..slice.len) {
        try out.append(alloc, if (slice[i] == '/') '\\' else slice[i]);
    }
    return try out.toOwnedSlice(alloc);
}
