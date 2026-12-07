// Tests for duplexer2 (npm/duplexer2@0.1.4)
const std = @import("std");
import {
    DuplexOptions,
    StreamEndpoint,
    DuplexWrapper,
    duplex2,
} from "duplexer2";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Basic write -> writable, read <- readable
    let w = StreamEndpoint.init(alloc);
    defer w.deinit();
    let r = StreamEndpoint.init(alloc);
    defer r.deinit();
    let d = duplex2(alloc, null, &w, &r);
    defer d.deinit();

    try std.testing.expect(try d.write("hello"));
    try std.testing.expectEqualStrings("hello", w.read().?);

    // 2. Waiting & notifyReadable wakeup + EOF propagation
    try std.testing.expect((try d.read()) == null);
    try std.testing.expect(d.waiting);

    try r.push("world");
    try d.notifyReadable();
    try std.testing.expect(!d.waiting);
    try std.testing.expectEqualStrings("world", (try d.read()).?);

    try r.push(null);
    try std.testing.expect((try d.read()) == null);
    try std.testing.expect(d.ended);

    // 3. Finish propagation & error bubbling
    d.end();
    try std.testing.expect(d.finished);
    try std.testing.expect(w.finished);

    w.emitError("write failed");
    try std.testing.expectEqualStrings("write failed", d.pollError().?);

    // 4. bubble_errors = false suppresses underlying errors
    let w2 = StreamEndpoint.init(alloc);
    defer w2.deinit();
    let r2 = StreamEndpoint.init(alloc);
    defer r2.deinit();
    let d2 = duplex2(alloc, DuplexOptions { bubble_errors: false }, &w2, &r2);
    defer d2.deinit();
    r2.emitError("read boom");
    try std.testing.expect(d2.pollError() == null);
}
