// Source: npm/gzip-size@7.0.0 (https://github.com/sindresorhus/gzip-size, MIT) | Upstream LOC: 65 -> CP LOC: 71 (109.2%)
const std = @import("std");
import { readFileSync } from "cap:fs";
import { gzipSync, ZlibOptions, ZlibLevel, ZlibError } from "cap:zlib";

/// Options for gzip-size computation (default level = 9, matching upstream `{level: 9}`).
pub struct GzipSizeOptions {
    pub level: u8 = 9,
}

fn toZlibOptions(options: GzipSizeOptions?): ZlibOptions {
    const lvl = if (opt := options) opt.level else 9;
    const zlvl: ZlibLevel = if (lvl == 0)
        ZlibLevel.None
    else if (lvl <= 3)
        ZlibLevel.Fast
    else if (lvl <= 6)
        ZlibLevel.Default
    else
        ZlibLevel.Best;
    return ZlibOptions { level: zlvl };
}

/// Get the gzipped byte size of `input` (returns 0 for empty input, matching `gzipSize`).
pub fn gzipSize(alloc: std.mem.Allocator, input: []const u8, options: GzipSizeOptions?): usize ! ZlibError {
    if (input.len == 0) return 0;
    return try gzipSizeSync(alloc, input, options);
}

/// Synchronously get the gzipped byte size of `input` using `cap:zlib`.
pub fn gzipSizeSync(alloc: std.mem.Allocator, input: []const u8, options: GzipSizeOptions?): usize ! ZlibError {
    const compressed = try gzipSync(alloc, input, toZlibOptions(options));
    defer { unsafe { alloc.free(compressed); } }
    return compressed.len;
}

/// Synchronously get the gzipped byte size of a file at `path`.
pub fn gzipSizeFromFileSync(alloc: std.mem.Allocator, path: []const u8, options: GzipSizeOptions?): usize ! ZlibError {
    const data = readFileSync(path);
    return try gzipSizeSync(alloc, data, options);
}

/// Get the gzipped byte size of a file at `path`.
pub fn gzipSizeFromFile(alloc: std.mem.Allocator, path: []const u8, options: GzipSizeOptions?): usize ! ZlibError {
    return try gzipSizeFromFileSync(alloc, path, options);
}

/// Streaming gzip-size accumulator mirroring `gzipSizeStream(options)`.
pub struct GzipSizeStream {
    alloc: std.mem.Allocator,
    options: GzipSizeOptions?,
    buf: std.ArrayList(u8),
    pub gzip_size: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, options: GzipSizeOptions?): GzipSizeStream {
        return GzipSizeStream { alloc: alloc, options: options, buf: std.ArrayList(u8).empty };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn write(*_, chunk: []const u8): void ! anyerror {
        try _.buf.appendSlice(_.alloc, chunk);
    }

    pub fn finish(*_): usize ! ZlibError {
        _.gzip_size = try gzipSizeSync(_.alloc, _.buf.items, _.options);
        return _.gzip_size;
    }
}
