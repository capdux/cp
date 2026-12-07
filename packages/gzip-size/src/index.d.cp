// Type definitions for CP

import { readFileSync } from "cap:fs";
import { gzipSync, ZlibOptions, ZlibLevel, ZlibError } from "cap:zlib";
export class GzipSizeOptions {
    level: u8,
}

export fn toZlibOptions(options: GzipSizeOptions?): ZlibOptions;
export fn gzipSize(alloc: std.mem.Allocator, input: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;
export fn gzipSizeSync(alloc: std.mem.Allocator, input: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;
export fn gzipSizeFromFileSync(alloc: std.mem.Allocator, path: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;
export fn gzipSizeFromFile(alloc: std.mem.Allocator, path: &[]u8, options: GzipSizeOptions?): usize ! ZlibError;
export class GzipSizeStream {
    alloc: std.mem.Allocator,
    options: GzipSizeOptions?,
    buf: std.ArrayList(u8),
    gzip_size: usize,
    fn init(alloc: std.mem.Allocator, options: GzipSizeOptions?): GzipSizeStream;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): void ! AnyErr;
    fn finish(_: auto): usize ! ZlibError;
}

