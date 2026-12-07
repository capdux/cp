// Type definitions for CP

import { resolvePosix, isAbsolutePosix } from "cap:path";
import { Hex, Base64 } from "cap:encoding";
export class CacheItem {
    mtime_ns: i128,
    content: []u8,
}

export fn getIo(): std.Io;
export fn resolvePath(path: &[]u8, buf: []u8): &[]u8;
export fn convert(alloc: std.mem.Allocator, content: &[]u8, encoding: (&[]u8)?): ![]u8;
export class ReadCache {
    entries: std.StringHashMapUnmanaged(CacheItem),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): ReadCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn invalidate(_: auto, resolved: &[]u8);
    fn read(_: auto, path: &[]u8, encoding: (&[]u8)?): ![]u8;
    fn sync(_: auto, path: &[]u8, encoding: (&[]u8)?): ![]u8;
    fn get(_: auto, path: &[]u8, encoding: (&[]u8)?): !([]u8)?;
}

