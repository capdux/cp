import { duplex, DuplexEventKind } from "../../packages/duplexer/src/index.cp";
import { StreamEndpoint } from "../../packages/duplexer2/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let writer = StreamEndpoint.init(alloc);
    defer writer.deinit();
    let reader = StreamEndpoint.init(alloc);
    defer reader.deinit();

    let d = duplex(alloc, &writer, &reader);
    defer d.deinit();

    try std.testing.expect(d.writable);
    try std.testing.expect(d.readable);
    try std.testing.expect(try d.write("hello"));
    try std.testing.expectEqualStrings("hello", writer.read().?);

    try reader.push("chunk1");
    try reader.push("chunk2");
    reader.end();
    try d.pause();
    try std.testing.expectEqual(0 as usize, try d.pump());
    try d.unpause();
    try std.testing.expectEqual(2 as usize, try d.pump());
    try std.testing.expect(d.ended);
    try std.testing.expectEqual(0 as usize, try d.pump());

    writer.emitError("boom");
    try std.testing.expectEqualStrings("boom", (try d.pollError()).?);
    try d.emitDrain();
    try d.emitClose();
    try std.testing.expect(d.closed);
    try std.testing.expect(d.events.items.len >= 7);
    try std.testing.expect(d.events.items[0].kind == DuplexEventKind.paused);

    d.end();
    try std.testing.expect(!d.writable);
    try std.testing.expectError(error.StreamEnded, d.write("after-end"));
    d.destroy();
    try std.testing.expect(d.destroyed);
}
