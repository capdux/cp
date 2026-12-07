// Little-endian integer encoding and variable-width uint packing (mirroring fst/src/bytes.rs).
const std = @import("std");

/// Read a little-endian u32 from the first 4 bytes of `slice`.
pub fn readU32Le(slice: []const u8): u32 {
    std.debug.assert(slice.len >= 4);
    return std.mem.readInt(u32, slice[0..4], .little);
}

/// Read a little-endian u64 from the first 8 bytes of `slice`.
pub fn readU64Le(slice: []const u8): u64 {
    std.debug.assert(slice.len >= 8);
    return std.mem.readInt(u64, slice[0..8], .little);
}

/// Write a little-endian u32 into the first 4 bytes of `slice`.
pub fn writeU32Le(n: u32, slice: []u8) {
    std.debug.assert(slice.len >= 4);
    std.mem.writeInt(u32, slice[0..4], n, .little);
}

/// Write a little-endian u64 into the first 8 bytes of `slice`.
pub fn writeU64Le(n: u64, slice: []u8) {
    std.debug.assert(slice.len >= 8);
    std.mem.writeInt(u64, slice[0..8], n, .little);
}

/// Append a little-endian u32 to `out`.
pub fn appendU32Le(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, n: u32): !void {
    let buf: [4]u8 = undefined;
    writeU32Le(n, &buf);
    try out.appendSlice(alloc, &buf);
}

/// Append a little-endian u64 to `out`.
pub fn appendU64Le(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, n: u64): !void {
    let buf: [8]u8 = undefined;
    writeU64Le(n, &buf);
    try out.appendSlice(alloc, &buf);
}

/// Returns the minimum number of bytes (1..8) needed to represent `n` in little-endian.
pub fn packSize(n: u64): u8 {
    if (n < (@as(u64, 1) << 8)) return 1;
    if (n < (@as(u64, 1) << 16)) return 2;
    if (n < (@as(u64, 1) << 24)) return 3;
    if (n < (@as(u64, 1) << 32)) return 4;
    if (n < (@as(u64, 1) << 40)) return 5;
    if (n < (@as(u64, 1) << 48)) return 6;
    if (n < (@as(u64, 1) << 56)) return 7;
    return 8;
}

/// Packs `n` using the minimum number of little-endian bytes into `out` and returns the byte count.
pub fn packUint(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, n: u64): !u8 {
    const nbytes = packSize(n);
    try packUintIn(out, alloc, n, nbytes);
    return nbytes;
}

/// Packs `n` in exactly `nbytes` (1..8) little-endian bytes into `out`.
pub fn packUintIn(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, n: u64, nbytes: u8): !void {
    std.debug.assert(nbytes >= 1 && nbytes <= 8);
    let buf: [8]u8 = undefined;
    writeU64Le(n, &buf);
    try out.appendSlice(alloc, buf[0..@as(usize, nbytes)]);
}

/// Unpacks an `nbytes`-wide (0..8) little-endian unsigned integer from `slice`.
pub fn unpackUint(slice: []const u8, nbytes: u8): u64 {
    if (nbytes == 0) return 0;
    std.debug.assert(nbytes <= 8 && slice.len >= @as(usize, nbytes));
    let n: u64 = 0;
    let i: usize = @as(usize, nbytes);
    while (i > 0) {
        i -= 1;
        n = (n << 8) | @as(u64, slice[i]);
    }
    return n;
}

/// Packs a delta address `node_addr - trans_addr` into `out` using the minimal byte count.
pub fn packDelta(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, node_addr: usize, trans_addr: usize): !u8 {
    const delta: u64 = if (trans_addr == 0) 0 else @intCast(node_addr - trans_addr);
    return packUint(out, alloc, delta);
}

/// Packs a delta address `node_addr - trans_addr` in exactly `nbytes` bytes into `out`.
pub fn packDeltaIn(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, node_addr: usize, trans_addr: usize, nbytes: u8): !void {
    const delta: u64 = if (trans_addr == 0) 0 else @intCast(node_addr - trans_addr);
    try packUintIn(out, alloc, delta, nbytes);
}

/// Returns the number of bytes required to pack the delta between `node_addr` and `trans_addr`.
pub fn packDeltaSize(node_addr: usize, trans_addr: usize): u8 {
    const delta: u64 = if (trans_addr == 0) 0 else @intCast(node_addr - trans_addr);
    return packSize(delta);
}

/// Unpacks a delta-encoded transition address relative to `node_addr`.
pub fn unpackDelta(slice: []const u8, trans_bytes: u8, node_addr: usize): usize {
    const delta = unpackUint(slice, trans_bytes);
    if (delta == 0) return 0;
    return node_addr - @as(usize, @intCast(delta));
}

/// Compares two byte slices lexicographically.
pub fn cmpBytes(a: []const u8, b: []const u8): std.math.Order {
    return std.mem.order(u8, a, b);
}

/// Returns the length of the longest common prefix of `a` and `b`.
pub fn commonPrefixLen(a: []const u8, b: []const u8): usize {
    const limit = @min(a.len, b.len);
    let i: usize = 0;
    while (i < limit && a[i] == b[i]) {
        i += 1;
    }
    return i;
}
