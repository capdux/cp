import {
    Handle,
    HandleOptions,
    UV_EOF,
    UV_ECONNRESET,
    HANDLE_MODE,
} from "../../packages/handle-thing/src/index.cp";
const std = @import("std");

let g_last_nread: i32 = 0;
let g_read_events: usize = 0;

fn onRead(nread: i32, _: []const u8) {
    g_last_nread = nread;
    g_read_events += 1;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try std.testing.expectEqualStrings("modern", HANDLE_MODE);

    // Deferred stream attachment
    let h = Handle.create(false, HandleOptions{ get_peer_name: "127.0.0.1:443" });
    defer h.deinit(alloc);
    h.onread = onRead;

    try std.testing.expectEqual(@as(i32, 0), h.readStart());
    try std.testing.expect(!h.flowing);
    try h.setStream();
    try std.testing.expect(h.flowing);
    try std.testing.expectError(error.StreamAlreadySet, h.setStream());

    // Data + EOF delivery
    h.pushData("hello");
    try std.testing.expectEqual(@as(i32, 5), g_last_nread);
    try std.testing.expectEqual(@as(usize, 5), h.bytes_read);
    h.pushEof();
    try std.testing.expectEqual(UV_EOF, g_last_nread);

    // Writes + shutdown
    * = try h.writeUtf8String(alloc, "world");
    try std.testing.expectEqual(@as(usize, 5), h.bytes_written);
    try std.testing.expectEqualStrings("world", h.write_buffer.items);
    * = try h.shutdown(alloc);
    try std.testing.expect(h.shutdown_requested);
    try std.testing.expectEqualStrings("127.0.0.1:443", h.getPeerName());

    // Close emits ECONNRESET while reading
    h.close();
    try std.testing.expect(h.closed);
    try std.testing.expectEqual(UV_ECONNRESET, g_last_nread);
    try std.testing.expect(!h.reading);
}
