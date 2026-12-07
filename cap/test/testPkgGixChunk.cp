// cap/test/testPkgGixChunk.cp — Tests for gix-chunk package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Id,
    SENTINEL,
    idEquals,
    ENTRY_SIZE,
    EMPTY_SIZE,
    sizeForEntries,
    ChunkError,
    Index,
    ChunkWriter,
    UsizeRange,
} from "gix-chunk";

fn rangeLen(r: UsizeRange): usize {
    return r.len();
}

test("gix-chunk: plan, write, decode, and lookup chunks", () => {
    const alloc = std.testing.allocator;
    const oidf: [4]u8 = ['O', 'I', 'D', 'F'];
    const data_id: [4]u8 = ['D', 'A', 'T', 'A'];

    let idx = Index.forWriting();
    try idx.planChunk(alloc, oidf, 4);
    try idx.planChunk(alloc, data_id, 3);
    expect(idx.numChunks()).toBe(2);
    expect(idx.plannedStorageSize()).toBe(7);
    expect(sizeForEntries(2)).toBe(36);
    expect(ENTRY_SIZE).toBe(12);
    expect(EMPTY_SIZE).toBe(12);

    let out_buf: std.ArrayList(u8) = .empty;
    let writer = try idx.intoWrite(alloc, out_buf, 0);

    while (true) {
        const next_opt = writer.nextChunk();
        if (next_opt == null) {
            break;
        }
        const kind = next_opt.?;
        if (idEquals(kind, oidf)) {
            try writer.writeAll(alloc, "abcd");
        } else if (idEquals(kind, data_id)) {
            try writer.writeAll(alloc, "xyz");
        } else {
            expect(false).toBe(true);
        }
    }

    let raw = writer.intoInner(alloc);
    defer raw.deinit(alloc);

    let decoded_res = Index.fromBytes(alloc, raw.items, 0, 2);
    switch (decoded_res) {
        .ok => |*decoded| {
            defer decoded.deinit(alloc);
            expect(decoded.numChunks()).toBe(2);
            expect(decoded.highestOffset()).toBe(@as(u64, @intCast(raw.items.len)));

            const d1 = decoded.dataById(raw.items, oidf);
            switch (d1) {
                .ok => |slice| expect(std.mem.eql(u8, slice, "abcd")).toBe(true),
                .err => |_| expect(false).toBe(true),
            }

            const d2 = decoded.dataById(raw.items, data_id);
            switch (d2) {
                .ok => |slice| expect(std.mem.eql(u8, slice, "xyz")).toBe(true),
                .err => |_| expect(false).toBe(true),
            }

            const vlen = decoded.validatedUsizeOffsetById(usize, oidf, rangeLen);
            expect(vlen != null).toBe(true);
            expect(vlen.?).toBe(4);
        },
        .err => |_| expect(false).toBe(true),
    }
});

test("gix-chunk: error handling for empty or truncated indices", () => {
    const alloc = std.testing.allocator;
    const empty: [0]u8 = [];
    const res_empty = Index.fromBytes(alloc, &empty, 0, 0);
    switch (res_empty) {
        .ok => |_| expect(false).toBe(true),
        .err => |e| expect(e == ChunkError.EmptyIndex).toBe(true),
    }

    const res_trunc = Index.fromBytes(alloc, &empty, 0, 1);
    switch (res_trunc) {
        .ok => |_| expect(false).toBe(true),
        .err => |e| expect(e == ChunkError.TruncatedToc).toBe(true),
    }

    expect(idEquals(SENTINEL, [0, 0, 0, 0])).toBe(true);
});
