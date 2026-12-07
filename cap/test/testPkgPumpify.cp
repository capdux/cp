import { Pumpify, PumpifyOptions, StageFn } from "../../packages/pumpify/src/index.cp";
const std = @import("std");

fn toUpperStage(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = try alloc.alloc(u8, input.len);
    for (i of 0..input.len) {
        const c = input[i];
        out[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
    }
    return out;
}

fn bangStage(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = try alloc.alloc(u8, input.len + 1);
    for (i of 0..input.len) out[i] = input[i];
    out[input.len] = '!';
    return out;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let p = Pumpify.init(PumpifyOptions{});
    defer p.deinit(alloc);

    try p.addStage(alloc, toUpperStage);
    try p.addStage(alloc, bangStage);
    try p.write(alloc, "hello");
    p.end();
    try std.testing.expect(p.ended);
    try std.testing.expect(p.options.auto_destroy);

    const out = p.read().?;
    defer alloc.free(out);
    try std.testing.expectEqualStrings("HELLO!", out);
    try std.testing.expect(p.read() == null);

    let obj_p = Pumpify.obj();
    defer obj_p.deinit(alloc);
    try std.testing.expect(obj_p.options.object_mode);
    obj_p.destroy();
    try std.testing.expectError(error.StreamDestroyed, obj_p.write(alloc, "x"));
}
