const std = @import("std");
import { test, expect } from "cap:test";
import { ExtendedQueryBuilder, BindParam, ParamFormat } from "cap:pg";

test("cap:pg ExtendedQueryBuilder.writeBind encodes non-null and NULL params", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let b = ExtendedQueryBuilder.init(alloc);
    const fmts: [0]ParamFormat = [];
    const params: [2]BindParam = [
        BindParam{ value: "hello" },
        BindParam{ value: null },
    ];
    b.writeBind("", "s1", fmts[0..], params[0..], fmts[0..]) catch unreachable;

    const wire = b.bytes();
    expect(wire.len > 10).toBe(true);
    // Tag 'B' (0x42)
    expect(wire[0]).toBe('B');
    // Total length field = wire.len - 1
    const msg_len: u32 = (@as(u32, wire[1]) << 24)
        | (@as(u32, wire[2]) << 16)
        | (@as(u32, wire[3]) << 8)
        | @as(u32, wire[4]);
    expect(@as(usize, msg_len)).toBe(wire.len - 1);
    // Last 4 bytes should be -1 (0xFF, 0xFF, 0xFF, 0xFF) followed by 2-byte result_formats count (0x00, 0x00)
    const n = wire.len;
    expect(wire[n - 6]).toBe(0xFF);
    expect(wire[n - 5]).toBe(0xFF);
    expect(wire[n - 4]).toBe(0xFF);
    expect(wire[n - 3]).toBe(0xFF);
    expect(wire[n - 2]).toBe(0x00);
    expect(wire[n - 1]).toBe(0x00);
});
