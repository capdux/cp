// Tests for for-in (npm/for-in@1.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonParser, JsonValue } from "cap:json";
import { forIn } from "for-in";

struct CollectState {
    sum: f64 = 0,
    stop_at: []const u8 = "",
    seen: usize = 0,
}

fn collectCb(val: JsonValue, key: []const u8, obj: JsonValue, raw_ctx: (*anyopaque)?): bool {
    * = obj;
    let ctx: *CollectState = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    ctx.seen += 1;
    if (n := val.asNumber()) {
        ctx.sum += n;
    }
    if (ctx.stop_at.len > 0 && std.mem.eql(u8, key, ctx.stop_at)) {
        return false;
    }
    return true;
}

test("for-in: iterates object entries and supports early stop", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let parser = JsonParser.init(alloc, "{\"a\":10,\"b\":20,\"c\":30}");
    const obj = try parser.parseValue();

    let full = CollectState {};
    const visited_all = forIn(obj, collectCb, &full);
    expect(visited_all).toBe(3);
    expect(full.seen).toBe(3);
    expect(full.sum).toBe(60.0);

    let early = CollectState { stop_at: "b" };
    const visited_early = forIn(obj, collectCb, &early);
    expect(visited_early).toBe(2);
    expect(early.seen).toBe(2);
    expect(early.sum).toBe(30.0);

    const non_obj = JsonValue { tag: .Number, num_val: 5.0 };
    expect(forIn(non_obj, collectCb, &full)).toBe(0);
});
