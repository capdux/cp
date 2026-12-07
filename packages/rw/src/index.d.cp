// Type definitions for CP

import { exists, isDirectory } from "cap:fs";
export enum Encoding {
    Raw,
    Utf8,
    Ascii,
    Latin1
}

export class Decoder {
    buf: std.ArrayList(u8),
    encoding: Encoding,
    fn init(encoding: Encoding): Decoder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): void ! RwError;
    fn value(_: auto, alloc: std.mem.Allocator): []u8 ! RwError;
}

export fn encode(alloc: std.mem.Allocator, data: &[]u8, opts: WriteOptions): []u8 ! RwError;
export fn mapErrno(err_code: i32): RwError;
export fn openFlagsForWrite(flag: &[]u8): std.c.O;
export fn readFromFd(alloc: std.mem.Allocator, fd: i32, encoding: Encoding): []u8 ! RwError;
export fn writeToFd(fd: i32, data: &[]u8): void ! RwError;
export fn readFileSync(alloc: std.mem.Allocator, filename: &[]u8, opts: ReadOptions): []u8 ! RwError;
export fn writeFileSync(filename: &[]u8, data: &[]u8, opts: WriteOptions): void ! RwError;
export fn readFile(alloc: std.mem.Allocator, filename: &[]u8, opts: ReadOptions, cb: ReadCallback?);
export fn writeFile(filename: &[]u8, data: &[]u8, opts: WriteOptions, cb: WriteCallback?);
export fn resolveDashRead(path: &[]u8): &[]u8;
export fn resolveDashWrite(path: &[]u8): &[]u8;
export fn dashReadFileSync(alloc: std.mem.Allocator, path: &[]u8, opts: ReadOptions): []u8 ! RwError;
export fn dashWriteFileSync(path: &[]u8, data: &[]u8, opts: WriteOptions): void ! RwError;
export fn dashReadFile(alloc: std.mem.Allocator, path: &[]u8, opts: ReadOptions, cb: ReadCallback?);
export fn dashWriteFile(path: &[]u8, data: &[]u8, opts: WriteOptions, cb: WriteCallback?);
