// packages/compiler-builtins/src/mem_ops.cp — Compiler memory intrinsics (memcpy, memmove, memset, memcmp, bcmp, strlen)

const std = @import("std");

pub const COMPILER_BUILTINS_VERSION: []const u8 = "0.1.160";

pub fn cbMemcpy(dst: []u8, src: []const u8, n: usize): usize {
    let count = if (n < dst.len) n else dst.len;
    let c = if (count < src.len) count else src.len;
    let i: usize = 0;
    while (i < c) {
        dst[i] = src[i];
        i += 1;
    }
    return c;
}

pub fn cbMemmove(buf: []u8, dst_off: usize, src_off: usize, n: usize): usize {
    if (dst_off >= buf.len || src_off >= buf.len || n == 0) { return 0; }
    let max_d = buf.len - dst_off;
    let max_s = buf.len - src_off;
    let c0 = if (n < max_d) n else max_d;
    let c = if (c0 < max_s) c0 else max_s;
    if (dst_off < src_off) {
        let i: usize = 0;
        while (i < c) {
            buf[dst_off + i] = buf[src_off + i];
            i += 1;
        }
    } else if (dst_off > src_off) {
        let i: usize = c;
        while (i > 0) {
            i -= 1;
            buf[dst_off + i] = buf[src_off + i];
        }
    }
    return c;
}

pub fn cbMemset(dst: []u8, val: u8, n: usize): usize {
    let c = if (n < dst.len) n else dst.len;
    let i: usize = 0;
    while (i < c) {
        dst[i] = val;
        i += 1;
    }
    return c;
}

pub fn cbMemcmp(s1: []const u8, s2: []const u8, n: usize): i32 {
    let c0 = if (n < s1.len) n else s1.len;
    let c = if (c0 < s2.len) c0 else s2.len;
    let i: usize = 0;
    while (i < c) {
        if (s1[i] != s2[i]) {
            return @as(i32, s1[i]) - @as(i32, s2[i]);
        }
        i += 1;
    }
    return 0;
}

pub fn cbBcmp(s1: []const u8, s2: []const u8, n: usize): i32 {
    return if (cbMemcmp(s1, s2, n) == 0) 0 else 1;
}

pub fn cbStrlen(buf: []const u8): usize {
    let i: usize = 0;
    while (i < buf.len && buf[i] != 0) {
        i += 1;
    }
    return i;
}

pub fn cbMemchr(haystack: []const u8, needle: u8): (usize)? {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) { return i; }
        i += 1;
    }
    return null;
}

pub fn cbMemrchr(haystack: []const u8, needle: u8): (usize)? {
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) { return i; }
    }
    return null;
}

pub fn cbZeroSlice(dst: []u8) {
    * = cbMemset(dst, 0, dst.len);
}
