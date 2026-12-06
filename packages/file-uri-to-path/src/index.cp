// Source: npm/file-uri-to-path@2.0.0 (https://github.com/TooTallNate/file-uri-to-path, MIT) | Upstream LOC: 51 -> CP LOC: 167 (327.5%)

const std = @import("std");

/// Error set returned by `fileUriToPath` and `fileUriToPathWithSep`.
pub const FileUriError = error{
    /// Input is not a valid `file://` URI (equivalent to JS `TypeError('must pass in a file:// URI to convert to a file path')`).
    InvalidFileUri,
    /// Input contains a malformed percent-encoding sequence (equivalent to JS `URIError`).
    MalformedUri,
    /// Memory allocation failed.
    OutOfMemory,
};

/// Returns the numeric value of an ASCII hex digit, or `null` if invalid.
fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

/// Returns `true` if `b` is a URI reserved character that `decodeURI` preserves in percent-encoded form.
fn isUriReserved(b: u8): bool {
    return b == ';' || b == ',' || b == '/' || b == '?' || b == ':' ||
        b == '@' || b == '&' || b == '=' || b == '+' || b == '$' || b == '#';
}

/// Pure-CP equivalent of JavaScript's `decodeURI()`.
/// Decodes `%XX` sequences while preserving reserved URI characters (`; , / ? : @ & = + $ #`).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn decodeUri(allocator: std.mem.Allocator, input: []const u8): FileUriError![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%') {
            if (i + 2 >= input.len) {
                return FileUriError.MalformedUri;
            }
            const hi = hexVal(input[i + 1]) ?? return FileUriError.MalformedUri;
            const lo = hexVal(input[i + 2]) ?? return FileUriError.MalformedUri;
            const decoded: u8 = (hi << 4) | lo;
            if (isUriReserved(decoded)) {
                try out.appendSlice(allocator, input[i .. i + 3]);
            } else {
                try out.append(allocator, decoded);
            }
            i += 3;
        } else {
            try out.append(allocator, input[i]);
            i += 1;
        }
    }

    return out.toOwnedSlice(allocator);
}

/// Finds the last index of `needle` on the first line (before any `\n` or `\r`),
/// matching JS greedy `/^(.+)<needle>/` behavior when `idx > 0`.
fn findLastOnFirstLine(s: []const u8, needle: u8): usize? {
    let found: usize? = null;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\n' || s[i] == '\r') break;
        if (s[i] == needle && i > 0) {
            found = i;
        }
        i += 1;
    }
    return found;
}

/// Returns `true` if `s` matches `/^.+:/` (has a `:` after at least one non-newline char on the first line).
fn hasWindowsDriveColon(s: []const u8): bool {
    return findLastOnFirstLine(s, ':') != null;
}

/// File URI to Path function with an explicit platform path separator (`'/'` for POSIX, `'\\'` for Windows).
///
/// Mirrors `file-uri-to-path@2.0.0` 1:1, including:
/// - Scheme validation (`file://`)
/// - `decodeURI` percent-decoding
/// - RFC 8089 Section 2 `localhost` / UNC host handling
/// - RFC 8089 Section 3.2 Windows drive letter `|` -> `:` normalization
/// - Separator inversion on Windows and leading separator insertion on POSIX
///
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn fileUriToPathWithSep(allocator: std.mem.Allocator, uri: []const u8, sep: u8): FileUriError![]u8 {
    if (uri.len <= 7 || !std.mem.eql(u8, uri[0..7], "file://")) {
        return FileUriError.InvalidFileUri;
    }

    const rest = try decodeUri(allocator, uri[7..]);
    defer allocator.free(rest);

    const first_slash = std.mem.indexOfScalar(u8, rest, '/');
    let host: []const u8 = "";
    let raw_path: []const u8 = rest;
    if (idx := first_slash) {
        host = rest[0..idx];
        raw_path = rest[idx + 1 ..];
    }

    // 2. Scheme Definition
    // As a special case, <host> can be the string "localhost" or the empty
    // string; this is interpreted as "the machine from which the URL is
    // being interpreted".
    if (std.mem.eql(u8, host, "localhost")) {
        host = "";
    }

    // 3.2 Drives, drive letters, mount points, file system root
    // Drive letters are mapped into the top of a file URI in various ways,
    // depending on the implementation; some applications substitute
    // vertical bar ("|") for the colon after the drive letter, yielding
    // "file:///c|/tmp/test.txt". In some cases, the colon is left
    // unchanged, as in "file:///c:/tmp/test.txt". In other cases, the
    // colon is simply omitted, as in "file:///c/tmp/test.txt".
    let path_buf = try allocator.alloc(u8, raw_path.len);
    defer allocator.free(path_buf);
    @memcpy(path_buf, raw_path);

    if (bar_idx := findLastOnFirstLine(path_buf, '|')) {
        path_buf[bar_idx] = ':';
    }

    // For Windows, we need to invert the path separators from what a URI uses.
    if (sep == '\\') {
        let j: usize = 0;
        while (j < path_buf.len) {
            if (path_buf[j] == '/') {
                path_buf[j] = '\\';
            }
            j += 1;
        }
    }

    const is_win_drive = hasWindowsDriveColon(path_buf);

    let result: std.ArrayList(u8) = .empty;
    errdefer result.deinit(allocator);

    if (host.len > 0) {
        try result.append(allocator, sep);
        try result.append(allocator, sep);
        try result.appendSlice(allocator, host);
    }

    if (!is_win_drive) {
        // Unix path...
        try result.append(allocator, sep);
    }
    try result.appendSlice(allocator, path_buf);

    return result.toOwnedSlice(allocator);
}

/// File URI to Path function.
///
/// Converts a `file://` URI into a filesystem path using the current platform's
/// native path separator (`std.fs.path.sep`).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn fileUriToPath(allocator: std.mem.Allocator, uri: []const u8): FileUriError![]u8 {
    return fileUriToPathWithSep(allocator, uri, std.fs.path.sep);
}
