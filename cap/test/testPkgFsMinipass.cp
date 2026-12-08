import {
    FsStreamError,
    ReadStreamOptions,
    ReadStream,
    ReadStreamSync,
    WriteStreamOptions,
    WriteStream,
    WriteStreamSync,
    toPathZ,
} from "../../packages/fs-minipass/src/index.cp";
const std = @import("std");

let g_open_count: u32 = 0;
let g_finish_count: u32 = 0;
let g_close_count: u32 = 0;
let g_end_count: u32 = 0;

fn onOpen(_: i32) {
    g_open_count += 1;
}
fn onFinish() {
    g_finish_count += 1;
}
fn onClose() {
    g_close_count += 1;
}
fn onEnd() {
    g_end_count += 1;
}

fn unlinkPath(path: []const u8) {
    let b: [4096]u8 = undefined;
    const pz = toPathZ(&b, path) catch return;
    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, pz, 0);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    const file_path = "/tmp/cp_test_fs_minipass.dat";
    unlinkPath(file_path);
    defer unlinkPath(file_path);

    // 1. WriteStream basic write + end + callbacks + write-after-end error
    {
        let ws = try WriteStream.init(alloc, file_path, WriteStreamOptions{
            .on_open = onOpen,
            .on_finish = onFinish,
            .on_close = onClose,
        });
        defer ws.deinit();

        try std.testing.expect(ws.writable);
        try std.testing.expect(!ws.readable);
        * = try ws.write("hello ");
        try ws.end("fs-minipass!");
        try std.testing.expect(ws.finished);
        try std.testing.expect(ws.closed);
        try std.testing.expectEqual(@as(usize, 18), ws.bytes_written);
        try std.testing.expectError(FsStreamError.WriteAfterEnd, ws.write("nope"));
    }
    try std.testing.expectEqual(@as(u32, 1), g_open_count);
    try std.testing.expectEqual(@as(u32, 1), g_finish_count);
    try std.testing.expectEqual(@as(u32, 1), g_close_count);

    // 2. ReadStream chunked read + ReadableOnly guard
    {
        let rs = try ReadStream.init(alloc, file_path, ReadStreamOptions{
            .read_size = 5,
            .on_end = onEnd,
        });
        defer rs.deinit();

        try std.testing.expect(rs.readable);
        try std.testing.expect(!rs.writable);
        try std.testing.expectError(FsStreamError.ReadableOnly, rs.write("x"));
        try std.testing.expectError(FsStreamError.ReadableOnly, rs.end());

        const c1 = try rs.read(alloc, 5);
        defer alloc.free(c1);
        try std.testing.expectEqualStrings("hello", c1);

        const rest = try rs.readAll(alloc);
        defer alloc.free(rest);
        try std.testing.expectEqualStrings(" fs-minipass!", rest);
        try std.testing.expect(rs.ended);
        try std.testing.expect(rs.closed);
    }
    try std.testing.expectEqual(@as(u32, 1), g_end_count);

    // 3. ReadStreamSync with bounded `size` option
    {
        let rss = try ReadStreamSync.init(alloc, file_path, ReadStreamOptions{
            .size = 11,
            .read_size = 4,
        });
        defer rss.deinit();
        const data = try rss.readAll(alloc);
        defer alloc.free(data);
        try std.testing.expectEqualStrings("hello fs-mi", data);
        try std.testing.expect(rss.isEnded());
        try std.testing.expect(rss.isClosed());
    }

    // 4. WriteStreamSync with `start` offset (defaults to r+ in-place overwrite)
    {
        let ws2 = try WriteStreamSync.init(alloc, file_path, WriteStreamOptions{
            .start = 6,
        });
        defer ws2.deinit();
        try ws2.end("CP-MINIPASS!");
    }
    {
        let rss2 = try ReadStreamSync.init(alloc, file_path, ReadStreamOptions{});
        defer rss2.deinit();
        const data2 = try rss2.readAll(alloc);
        defer alloc.free(data2);
        try std.testing.expectEqualStrings("hello CP-MINIPASS!", data2);
    }

    // 5. Opening non-existent file with ReadStream returns FileNotFound
    try std.testing.expectError(
        FsStreamError.FileNotFound,
        ReadStream.init(alloc, "/tmp/cp_test_fs_minipass_does_not_exist_12345.dat", ReadStreamOptions{}),
    );
}
