// standback::pattern::memchr — Fast byte scanning primitives (src/pattern/memchr.rs)
const std = @import("std");

/// Find the first occurrence of `needle` in `haystack` (`standback::pattern::memchr`).
pub fn memchr(needle: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == needle) return i;
    }
    return null;
}

/// Find the last occurrence of `needle` in `haystack` (`standback::pattern::memrchr`).
pub fn memrchr(needle: u8, haystack: []const u8): usize? {
    let i = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) return i;
    }
    return null;
}

/// Find the first occurrence of either `n1` or `n2` in `haystack`.
pub fn memchr2(n1: u8, n2: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        const b = haystack[i];
        if (b == n1 or b == n2) return i;
    }
    return null;
}

/// Find the last occurrence of either `n1` or `n2` in `haystack`.
pub fn memrchr2(n1: u8, n2: u8, haystack: []const u8): usize? {
    let i = haystack.len;
    while (i > 0) {
        i -= 1;
        const b = haystack[i];
        if (b == n1 or b == n2) return i;
    }
    return null;
}

/// Find the first occurrence of `n1`, `n2`, or `n3` in `haystack`.
pub fn memchr3(n1: u8, n2: u8, n3: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        const b = haystack[i];
        if (b == n1 or b == n2 or b == n3) return i;
    }
    return null;
}

/// Find the last occurrence of `n1`, `n2`, or `n3` in `haystack`.
pub fn memrchr3(n1: u8, n2: u8, n3: u8, haystack: []const u8): usize? {
    let i = haystack.len;
    while (i > 0) {
        i -= 1;
        const b = haystack[i];
        if (b == n1 or b == n2 or b == n3) return i;
    }
    return null;
}

/// Count occurrences of `needle` in `haystack`.
pub fn countByte(needle: u8, haystack: []const u8): usize {
    let count: usize = 0;
    for (b of haystack) {
        if (b == needle) count += 1;
    }
    return count;
}

/// Find the first index in `haystack` whose byte is NOT equal to `byte`.
pub fn findFirstNotByte(byte: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] != byte) return i;
    }
    return null;
}

/// Find the last index in `haystack` whose byte is NOT equal to `byte`.
pub fn findLastNotByte(byte: u8, haystack: []const u8): usize? {
    let i = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] != byte) return i;
    }
    return null;
}

/// Check if all bytes in `haystack` equal `byte`.
pub fn allBytesEqual(byte: u8, haystack: []const u8): bool {
    for (b of haystack) {
        if (b != byte) return false;
    }
    return true;
}

/// Collect all byte offsets where `needle` occurs in `haystack`.
pub fn findAllByteOffsets(allocator: std.mem.Allocator, needle: u8, haystack: []const u8): ![]usize {
    let out: std.ArrayList(usize) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == needle) try out.append(allocator, i);
    }
    return try out.toOwnedSlice(allocator);
}
