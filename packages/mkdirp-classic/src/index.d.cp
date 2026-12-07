// Type definitions for CP

import { PosixPath, isAbsolutePosix, resolvePosix } from "cap:path";
import { isDirectory } from "cap:fs";
export fn mapErrno(err_code: i32): MkdirpError;
export fn resolvePath(alloc: std.mem.Allocator, p: &[]u8): []u8 ! MkdirpError;
export fn syncInternal(alloc: std.mem.Allocator, p: &[]u8, mode: u32, made_in: MadePath): MadePath ! MkdirpError;
export fn sync(alloc: std.mem.Allocator, p: &[]u8, opts: Options): MadePath ! MkdirpError;
export fn mkdirP(alloc: std.mem.Allocator, p: &[]u8, opts: Options, cb: Callback?);
export fn mkdirp(alloc: std.mem.Allocator, p: &[]u8, opts: Options, cb: Callback?);
