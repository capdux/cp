// Local hostname query via POSIX `gethostname`.
// Ported 1:1 from crates.io/dns-lookup@4.0.2 src/hostname.rs.

const std = @import("std");

/// Fetch the local hostname into a caller-provided stack buffer.
pub fn getHostnameBuf(buf: []u8): ![]const u8 {
    if (buf.len == 0) return error.BufferTooSmall;
    let i: usize = 0;
    while (i < buf.len) {
        buf[i] = 0;
        i += 1;
    }
    const rc = std.c.gethostname(buf.ptr, buf.len);
    if (rc != 0) return error.GetHostnameFailed;

    let len: usize = 0;
    while (len < buf.len && buf[len] != 0) {
        len += 1;
    }
    if (!std.unicode.utf8ValidateSlice(buf[0..len])) {
        return error.NonUtf8Hostname;
    }
    return buf[0..len];
}

/// Fetch the local hostname as a newly allocated UTF-8 byte slice.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn getHostname(alloc: std.mem.Allocator): ![]u8 {
    let raw: [256]u8 = undefined;
    const slice = try getHostnameBuf(raw[0..]);
    return unsafe { alloc.dupe(u8, slice) };
}
