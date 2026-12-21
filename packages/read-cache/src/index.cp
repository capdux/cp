// Source: npm/read-cache@1.0.2 (https://github.com/TrySound/read-cache, MIT) | Upstream LOC: 99 -> CP LOC: 100 (101.0%)
const std = @import("std");
import { resolvePosix, isAbsolutePosix } from "cap:path";
import { Hex, Base64 } from "cap:encoding";

pub const ReadCacheError = error { FileNotFound, StatFailed, ReadFailed, OutOfMemory };
pub struct CacheItem { mtime_ns: i128, content: []u8 }

fn getIo(): std.Io { return std.Io.Threaded.global_single_threaded.io(); }

pub fn resolvePath(path: []const u8, buf: []u8): []const u8 {
    if (isAbsolutePosix(path)) {
        const parts: [1][]const u8 = [path];
        return resolvePosix(&parts, buf);
    }
    let cwd_buf: [std.fs.max_path_bytes]u8 = undefined;
    const cwd_len = std.Io.Dir.realPath(.cwd(), getIo(), &cwd_buf) catch 0;
    const cwd = if (cwd_len > 0) cwd_buf[0..cwd_len] else "/";
    const parts: [2][]const u8 = [cwd, path];
    return resolvePosix(&parts, buf);
}

pub fn convert(alloc: std.mem.Allocator, content: []const u8, encoding: ([]const u8)?): ![]u8 {
    if (enc := encoding) {
        if (std.ascii.eqlIgnoreCase(enc, "hex")) return Hex.encodeAlloc(alloc, content) catch return ReadCacheError.OutOfMemory;
        if (std.ascii.eqlIgnoreCase(enc, "base64")) return Base64.encodeAlloc(alloc, content) catch return ReadCacheError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, content) } catch return ReadCacheError.OutOfMemory;
}

pub struct ReadCache {
    entries: std.StringHashMapUnmanaged(CacheItem),
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): ReadCache {
        return ReadCache { entries: .{}, alloc: alloc };
    }
    pub fn deinit(*_) {
        _.clear();
        _.entries.deinit(_.alloc);
    }
    pub fn clear(*_) {
        let it = _.entries.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            unsafe { _.alloc.free(entry.value_ptr.*.content); }
        }
        _.entries.clearRetainingCapacity();
    }
    fn invalidate(*_, resolved: []const u8) {
        if (kv := _.entries.fetchRemove(resolved)) {
            unsafe { _.alloc.free(kv.key); }
            unsafe { _.alloc.free(kv.value.content); }
        }
    }
    pub fn read(*_, path: []const u8, encoding: ([]const u8)?): ![]u8 {
        let path_buf: [std.fs.max_path_bytes]u8 = undefined;
        const resolved = resolvePath(path, &path_buf);
        const io = getIo();
        const stats = std.Io.Dir.statFile(.cwd(), io, resolved, .{}) catch {
            _.invalidate(resolved);
            return ReadCacheError.StatFailed;
        };
        const mtime_ns: i128 = stats.mtime.nanoseconds;
        if (item := _.entries.get(resolved)) {
            if (item.mtime_ns == mtime_ns) return convert(_.alloc, item.content, encoding);
        }
        const data = std.Io.Dir.readFileAlloc(.cwd(), io, resolved, _.alloc, @enumFromInt(64 * 1024 * 1024)) catch {
            _.invalidate(resolved);
            return ReadCacheError.ReadFailed;
        };
        if (old := _.entries.getPtr(resolved)) {
            unsafe { _.alloc.free(old.*.content); }
            old.*.mtime_ns = mtime_ns;
            old.*.content = data;
        } else {
            const owned_key = unsafe { _.alloc.dupe(u8, resolved) } catch {
                unsafe { _.alloc.free(data); }
                return ReadCacheError.OutOfMemory;
            };
            _.entries.put(_.alloc, owned_key, CacheItem { mtime_ns: mtime_ns, content: data }) catch {
                unsafe { _.alloc.free(owned_key); }
                unsafe { _.alloc.free(data); }
                return ReadCacheError.OutOfMemory;
            };
        }
        return convert(_.alloc, data, encoding);
    }
    pub fn sync(*_, path: []const u8, encoding: ([]const u8)?): ![]u8 {
        return _.read(path, encoding);
    }
    pub fn get(*_, path: []const u8, encoding: ([]const u8)?): !(([]u8)?) {
        let path_buf: [std.fs.max_path_bytes]u8 = undefined;
        const resolved = resolvePath(path, &path_buf);
        if (item := _.entries.get(resolved)) {
            return try convert(_.alloc, item.content, encoding);
        }
        return null;
    }
}
