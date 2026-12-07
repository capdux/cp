// cap/test/testPkgGixBitmap.cp — Tests for gix-bitmap package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    EwahVec,
    EwahError,
    DecodeResult,
    decode,
    rlwRunningLen,
    rlwRunningLenBits,
    rlwLiteralWords,
    rlwRunbitIsSet,
} from "gix-bitmap";

struct CollectBitsCtx {
    pub alloc: std.mem.Allocator,
    pub indices: std.ArrayList(usize),
    pub stop_after: usize,
}

fn collectBit(ctx: *CollectBitsCtx, idx: usize): bool {
    if (ctx.stop_after > 0 and ctx.indices.items.len >= ctx.stop_after) {
        return false;
    }
    ctx.indices.append(ctx.alloc, idx) catch return false;
    return true;
}

test("gix-bitmap: decode doc example and iterate set bits", () => {
    const alloc = std.testing.allocator;
    const encoded: [28]u8 = [
        0, 0, 0, 64,
        0, 0, 0, 2,
        0, 0, 0, 2, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 21,
        0, 0, 0, 0,
    ];

    let res = decode(alloc, &encoded);
    switch (res) {
        .ok => |*decoded| {
            defer decoded.bitmap.deinit(alloc);
            expect(decoded.rest.len).toBe(0);
            expect(decoded.bitmap.numBits()).toBe(64);

            let ctx = CollectBitsCtx {
                alloc: alloc,
                indices: .empty,
                stop_after: 0,
            };
            defer ctx.indices.deinit(alloc);

            const ok = decoded.bitmap.forEachSetBit(CollectBitsCtx, &ctx, collectBit);
            expect(ok).toBe(true);
            expect(ctx.indices.items.len).toBe(3);
            expect(ctx.indices.items[0]).toBe(0);
            expect(ctx.indices.items[1]).toBe(2);
            expect(ctx.indices.items[2]).toBe(4);
        },
        .err => |_| {
            expect(false).toBe(true);
        },
    }
});

test("gix-bitmap: fromBits and writeTo roundtrip", () => {
    const alloc = std.testing.allocator;
    const bits: [8]bool = [true, false, true, false, true, false, false, true];
    let maybe_vec = try EwahVec.fromBits(alloc, &bits);
    expect(maybe_vec != null).toBe(true);
    let vec = maybe_vec.?;
    defer vec.deinit(alloc);

    expect(vec.numBits()).toBe(8);

    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    const write_err = vec.writeTo(alloc, &out);
    expect(write_err == null).toBe(true);

    let decoded_res = decode(alloc, out.items);
    switch (decoded_res) {
        .ok => |*decoded| {
            defer decoded.bitmap.deinit(alloc);
            expect(decoded.rest.len).toBe(0);
            expect(decoded.bitmap.numBits()).toBe(8);

            let ctx = CollectBitsCtx {
                alloc: alloc,
                indices: .empty,
                stop_after: 0,
            };
            defer ctx.indices.deinit(alloc);

            expect(decoded.bitmap.forEachSetBit(CollectBitsCtx, &ctx, collectBit)).toBe(true);
            expect(ctx.indices.items.len).toBe(4);
            expect(ctx.indices.items[0]).toBe(0);
            expect(ctx.indices.items[1]).toBe(2);
            expect(ctx.indices.items[2]).toBe(4);
            expect(ctx.indices.items[3]).toBe(7);
        },
        .err => |_| {
            expect(false).toBe(true);
        },
    }
});

test("gix-bitmap: decode errors on truncated inputs and RLW helpers", () => {
    const alloc = std.testing.allocator;
    const empty: [0]u8 = [];
    const res_empty = decode(alloc, &empty);
    switch (res_empty) {
        .ok => |_| expect(false).toBe(true),
        .err => |e| expect(e == EwahError.EofReadingNumBits).toBe(true),
    }

    const rlw_word: u64 = (@as(u64, 3) << 33) | (@as(u64, 2) << 1) | 1;
    expect(rlwRunbitIsSet(rlw_word)).toBe(true);
    expect(rlwRunningLen(rlw_word)).toBe(2);
    expect(rlwRunningLenBits(rlw_word)).toBe(128);
    expect(rlwLiteralWords(rlw_word)).toBe(3);
});
