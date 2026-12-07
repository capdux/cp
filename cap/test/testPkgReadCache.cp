// Tests for read-cache (npm/read-cache@1.0.2)
const std = @import("std");
import { ReadCache, convert, resolvePath } from "read-cache";

fn writeTempFile(path: []const u8, data: []const u8): !void {
    const io = std.Io.Threaded.global_single_threaded.io();
    const f = try std.Io.Dir.createFile(.cwd(), io, path, .{ .truncate = true });
    defer f.close(io);
    try f.writeStreamingAll(io, data);
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    const io = std.Io.Threaded.global_single_threaded.io();
    const tmp_path = "/tmp/cp_test_read_cache_1113.txt";
    try writeTempFile(tmp_path, "hello cache");
    defer std.Io.Dir.deleteFile(.cwd(), io, tmp_path) catch {};

    let cache = ReadCache.init(alloc);
    defer cache.deinit();

    // 1. Before read, get() returns null
    try std.testing.expect((try cache.get(tmp_path, null)) == null);

    // 2. read() caches raw content and returns converted views
    const raw = try cache.read(tmp_path, "utf8");
    defer alloc.free(raw);
    try std.testing.expectEqualStrings("hello cache", raw);

    // 3. get() returns cached content in hex & base64
    const hex_val = (try cache.get(tmp_path, "hex")).?;
    defer alloc.free(hex_val);
    try std.testing.expectEqualStrings("68656c6c6f206361636865", hex_val);

    const b64_val = (try cache.get(tmp_path, "base64")).?;
    defer alloc.free(b64_val);
    try std.testing.expectEqualStrings("aGVsbG8gY2FjaGU=", b64_val);

    // 4. sync() hits cache when mtime is unchanged
    const again = try cache.sync(tmp_path, null);
    defer alloc.free(again);
    try std.testing.expectEqualStrings("hello cache", again);

    // 5. clear() empties cache
    cache.clear();
    try std.testing.expect((try cache.get(tmp_path, null)) == null);

    // 6. Missing file returns error and invalidates entry
    let got_err = false;
    * = cache.read("/tmp/cp_nonexistent_read_cache_file_xyz", null) catch { got_err = true; };
    try std.testing.expect(got_err);
}
