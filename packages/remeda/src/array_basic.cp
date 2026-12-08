import { RemedaRng } from "./math.cp";
const std = @import("std");

pub fn first(comptime T: type, data: []const T): T? {
    if (data.len == 0) return null;
    return data[0];
}

pub fn last(comptime T: type, data: []const T): T? {
    if (data.len == 0) return null;
    return data[data.len - 1];
}

pub fn only(comptime T: type, data: []const T): T? {
    if (data.len != 1) return null;
    return data[0];
}

pub fn length(comptime T: type, data: []const T): usize {
    return data.len;
}

pub fn hasAtLeast(comptime T: type, data: []const T, minimum: usize): bool {
    return data.len >= minimum;
}

pub fn take(alloc: std.mem.Allocator, comptime T: type, data: []const T, n: usize): ![]T {
    const count = if (n < data.len) n else data.len;
    return alloc.dupe(T, data[0..count]);
}

pub fn takeLast(alloc: std.mem.Allocator, comptime T: type, data: []const T, n: usize): ![]T {
    const count = if (n < data.len) n else data.len;
    return alloc.dupe(T, data[data.len - count ..]);
}

pub fn takeWhile(alloc: std.mem.Allocator, comptime T: type, data: []const T, pred: fn (T) bool): ![]T {
    let i: usize = 0;
    while (i < data.len && pred(data[i])) : (i += 1) {}
    return alloc.dupe(T, data[0..i]);
}

pub fn takeLastWhile(alloc: std.mem.Allocator, comptime T: type, data: []const T, pred: fn (T) bool): ![]T {
    let i: usize = data.len;
    while (i > 0 && pred(data[i - 1])) : (i -= 1) {}
    return alloc.dupe(T, data[i..]);
}

pub fn drop(alloc: std.mem.Allocator, comptime T: type, data: []const T, n: usize): ![]T {
    if (n >= data.len) return &.{};
    return alloc.dupe(T, data[n..]);
}

pub fn dropLast(alloc: std.mem.Allocator, comptime T: type, data: []const T, n: usize): ![]T {
    if (n >= data.len) return &.{};
    return alloc.dupe(T, data[0 .. data.len - n]);
}

pub fn dropWhile(alloc: std.mem.Allocator, comptime T: type, data: []const T, pred: fn (T) bool): ![]T {
    let i: usize = 0;
    while (i < data.len && pred(data[i])) : (i += 1) {}
    return alloc.dupe(T, data[i..]);
}

pub fn dropLastWhile(alloc: std.mem.Allocator, comptime T: type, data: []const T, pred: fn (T) bool): ![]T {
    let i: usize = data.len;
    while (i > 0 && pred(data[i - 1])) : (i -= 1) {}
    return alloc.dupe(T, data[0..i]);
}

pub fn chunk(alloc: std.mem.Allocator, comptime T: type, data: []const T, size: usize): ![][]const T {
    if (size == 0 || data.len == 0) return &.{};
    let out: std.ArrayList([]const T) = .empty;
    let i: usize = 0;
    while (i < data.len) : (i += size) {
        const end = if (i + size < data.len) i + size else data.len;
        try out.append(alloc, data[i..end]);
    }
    return out.toOwnedSlice(alloc);
}

pub fn concat(alloc: std.mem.Allocator, comptime T: type, a: []const T, b: []const T): ![]T {
    let out = try alloc.alloc(T, a.len + b.len);
    @memcpy(out[0..a.len], a);
    @memcpy(out[a.len..], b);
    return out;
}

pub fn reverse(alloc: std.mem.Allocator, comptime T: type, data: []const T): ![]T {
    let out = try alloc.alloc(T, data.len);
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        out[i] = data[data.len - 1 - i];
    }
    return out;
}

pub fn splice(alloc: std.mem.Allocator, comptime T: type, data: []const T, start_idx: usize, delete_count: usize, replacement: []const T): ![]T {
    const st = if (start_idx < data.len) start_idx else data.len;
    const rem = data.len - st;
    const del = if (delete_count < rem) delete_count else rem;
    const tail_start = st + del;
    const total = st + replacement.len + (data.len - tail_start);
    let out = try alloc.alloc(T, total);
    @memcpy(out[0..st], data[0..st]);
    @memcpy(out[st .. st + replacement.len], replacement);
    @memcpy(out[st + replacement.len ..], data[tail_start..]);
    return out;
}

pub struct SplitResult<T> {
    left: []T,
    right: []T,
}

pub fn splitAt(alloc: std.mem.Allocator, comptime T: type, data: []const T, index: isize): !SplitResult<T> {
    const slen: isize = @intCast(data.len);
    let idx = if (index < 0) slen + index else index;
    if (idx < 0) idx = 0;
    if (idx > slen) idx = slen;
    const u: usize = @intCast(idx);
    return SplitResult<T>{
        left: try alloc.dupe(T, data[0..u]),
        right: try alloc.dupe(T, data[u..]),
    };
}

pub fn splitWhen(alloc: std.mem.Allocator, comptime T: type, data: []const T, pred: fn (T) bool): !SplitResult<T> {
    let i: usize = 0;
    while (i < data.len && !pred(data[i])) : (i += 1) {}
    return SplitResult<T>{
        left: try alloc.dupe(T, data[0..i]),
        right: try alloc.dupe(T, data[i..]),
    };
}

pub fn swapIndices(alloc: std.mem.Allocator, comptime T: type, data: []const T, i_raw: isize, j_raw: isize): ![]T {
    let out = try alloc.dupe(T, data);
    if (out.len == 0) return out;
    const slen: isize = @intCast(out.len);
    const i_pos = if (i_raw < 0) slen + i_raw else i_raw;
    const j_pos = if (j_raw < 0) slen + j_raw else j_raw;
    if (i_pos >= 0 && i_pos < slen && j_pos >= 0 && j_pos < slen) {
        const ui: usize = @intCast(i_pos);
        const uj: usize = @intCast(j_pos);
        const tmp = out[ui];
        out[ui] = out[uj];
        out[uj] = tmp;
    }
    return out;
}

pub fn times(alloc: std.mem.Allocator, comptime T: type, count: usize, f: fn (usize) T): ![]T {
    let out = try alloc.alloc(T, count);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        out[i] = f(i);
    }
    return out;
}

pub struct Pair<A, B> {
    first: A,
    second: B,
}

pub fn zip(alloc: std.mem.Allocator, comptime A: type, comptime B: type, a: []const A, b: []const B): ![]Pair<A, B> {
    const n = if (a.len < b.len) a.len else b.len;
    let out: std.ArrayList(Pair<A, B>) = .empty;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        try out.append(alloc, Pair<A, B>{ first: a[i], second: b[i] });
    }
    return out.toOwnedSlice(alloc);
}

pub fn zipWith(alloc: std.mem.Allocator, comptime A: type, comptime B: type, comptime R: type, a: []const A, b: []const B, f: fn (A, B) R): ![]R {
    const n = if (a.len < b.len) a.len else b.len;
    let out = try alloc.alloc(R, n);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = f(a[i], b[i]);
    }
    return out;
}

pub fn flat(alloc: std.mem.Allocator, comptime T: type, nested: []const []const T): ![]T {
    let total: usize = 0;
    for (sub of nested) {
        total += sub.len;
    }
    let out = try alloc.alloc(T, total);
    let pos: usize = 0;
    for (sub of nested) {
        @memcpy(out[pos .. pos + sub.len], sub);
        pos += sub.len;
    }
    return out;
}

pub fn flatMap(alloc: std.mem.Allocator, comptime T: type, comptime R: type, data: []const T, f: fn (std.mem.Allocator, T) ![]R): ![]R {
    let out: std.ArrayList(R) = .empty;
    for (item of data) {
        const mapped = try f(alloc, item);
        defer alloc.free(mapped);
        try out.appendSlice(alloc, mapped);
    }
    return out.toOwnedSlice(alloc);
}

pub fn shuffle(alloc: std.mem.Allocator, comptime T: type, rng: *RemedaRng, data: []const T): ![]T {
    let out = try alloc.dupe(T, data);
    if (out.len <= 1) return out;
    let i: usize = out.len - 1;
    while (i > 0) : (i -= 1) {
        const j: usize = @intCast(rng.nextU64() % (i + 1));
        const tmp = out[i];
        out[i] = out[j];
        out[j] = tmp;
    }
    return out;
}

pub fn sample(alloc: std.mem.Allocator, comptime T: type, rng: *RemedaRng, data: []const T, count: usize): ![]T {
    if (count == 0 || data.len == 0) return &.{};
    const shuf = try shuffle(alloc, T, rng, data);
    defer alloc.free(shuf);
    const n = if (count < shuf.len) count else shuf.len;
    return alloc.dupe(T, shuf[0..n]);
}
