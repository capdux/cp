// Tests for birpc (npm/birpc@4.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Birpc,
    BirpcOptions,
    BirpcGroup,
    BirpcError,
    RpcRequest,
    RpcResponse,
    serializeRequest,
    serializeResponse,
    deserializeFrame,
    nanoid,
} from "birpc";

struct PipeBox {
    peer: (*Birpc)? = null,
    last_payload: []u8 = "",
    allocator: std.mem.Allocator,
}

fn pipePost(payload: []const u8, ctx: (*anyopaque)?): void! {
    let box: *PipeBox = unsafe { @ptrCast(@alignCast(ctx.?)) };
    if (box.last_payload.len > 0) box.allocator.free(box.last_payload);
    box.last_payload = try box.allocator.dupe(u8, payload);
    if (target := box.peer) {
        try target.onMessage(payload);
    }
}

fn echoHandler(allocator: std.mem.Allocator, args: []const u8, ctx: (*anyopaque)?): ([]u8)! {
    * = ctx;
    return try std.fmt.allocPrint(allocator, "echo:{s}", .{args});
}

fn failHandler(allocator: std.mem.Allocator, args: []const u8, ctx: (*anyopaque)?): ([]u8)! {
    * = allocator;
    * = args;
    * = ctx;
    return error.Boom;
}

test("birpc: nanoid and request/response framing", () => {
    const alloc = std.testing.allocator;
    let seed: u64 = 42;
    const id1 = try nanoid(alloc, 21, &seed);
    defer alloc.free(id1);
    const id2 = try nanoid(alloc, 21, &seed);
    defer alloc.free(id2);
    expect(id1.len).toBe(21);
    expect(!std.mem.eql(u8, id1, id2)).toBe(true);

    const wire = try serializeRequest(alloc, RpcRequest{ method: "ping", args: "123", id: id1, optional: true });
    defer alloc.free(wire);
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const frame = try deserializeFrame(arena.allocator(), wire);
    expect(std.mem.eql(u8, frame.Request.method, "ping")).toBe(true);
    expect(frame.Request.optional).toBe(true);
});

test("birpc: bidirectional call, resolve, reject, optional, event, close", () => {
    const alloc = std.testing.allocator;
    let box_a = PipeBox{ allocator: alloc };
    let box_b = PipeBox{ allocator: alloc };
    defer {
        if (box_a.last_payload.len > 0) alloc.free(box_a.last_payload);
        if (box_b.last_payload.len > 0) alloc.free(box_b.last_payload);
    }

    let client_a = Birpc.init(alloc, BirpcOptions{ post: pipePost, post_ctx: &box_a, seed: 101 });
    defer client_a.deinit();
    let client_b = Birpc.init(alloc, BirpcOptions{ post: pipePost, post_ctx: &box_b, seed: 202 });
    defer client_b.deinit();

    box_a.peer = &client_b;
    box_b.peer = &client_a;

    try client_b.register("echo", echoHandler, null);
    try client_b.register("fail", failHandler, null);

    // 1. Successful RPC call + response resolution
    const id1 = try client_a.call("echo", "hello");
    const c1 = client_a.getCall(id1).?;
    expect(c1.settled).toBe(true);
    expect(c1.resolved).toBe(true);
    expect(std.mem.eql(u8, c1.result.?, "echo:hello")).toBe(true);

    // 2. Handler error -> rejected response
    const id2 = try client_a.call("fail", "");
    const c2 = client_a.getCall(id2).?;
    expect(c2.settled).toBe(true);
    expect(c2.resolved).toBe(false);
    expect(std.mem.eql(u8, c2.err_msg.?, "Boom")).toBe(true);

    // 3. Missing function -> error response vs optional call -> empty resolve
    const id3 = try client_a.call("missing", "");
    expect(client_a.getCall(id3).?.resolved).toBe(false);
    const id4 = try client_a.callOptional("missing", "");
    expect(client_a.getCall(id4).?.resolved).toBe(true);

    // 4. Broadcast event via BirpcGroup
    let group = BirpcGroup.init(alloc);
    defer group.deinit();
    try group.addClient(&client_a);
    try group.broadcastEvent("echo", "notify");

    // 5. Close rejects future calls
    * = try client_a.close("shutdown");
    expect(client_a.closed).toBe(true);
});
