// Tests for hash-base (npm/hash-base@3.1.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    HashBase,
    Encoding,
    HashBaseError,
    toBuffer,
    encodeDigest,
} from "hash-base";

struct DummyHashState {
    blocks_processed: usize = 0,
    checksum: u32 = 0,
}

fn dummyUpdate(ctx_ptr: *anyopaque, block: []const u8) {
    let st: *DummyHashState = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    st.blocks_processed += 1;
    let i: usize = 0;
    while (i < block.len) {
        st.checksum +%= @as(u32, @intCast(block[i]));
        i += 1;
    }
}

fn dummyDigest(
    ctx_ptr: *anyopaque,
    alloc: std.mem.Allocator,
    block: []const u8,
    block_offset: usize,
    length: [4]u32,
): HashBaseError![]u8 {
    let st: *DummyHashState = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    let i: usize = 0;
    while (i < block_offset) {
        st.checksum +%= @as(u32, @intCast(block[i]));
        i += 1;
    }
    let out = alloc.alloc(u8, 4) catch return HashBaseError.OutOfMemory;
    const total = st.checksum +% length[0];
    out[0] = @as(u8, @intCast((total >> 24) & 0xff));
    out[1] = @as(u8, @intCast((total >> 16) & 0xff));
    out[2] = @as(u8, @intCast((total >> 8) & 0xff));
    out[3] = @as(u8, @intCast(total & 0xff));
    return out;
}

test("hash-base: toBuffer and encodeDigest hex/base64/utf8", () => {
    const alloc = std.testing.allocator;

    const hex_buf = try toBuffer(alloc, "68656c6c6f", Encoding.Hex);
    defer alloc.free(hex_buf);
    expect(std.mem.eql(u8, hex_buf, "hello")).toBe(true);

    const b64_buf = try toBuffer(alloc, "aGVsbG8=", Encoding.Base64);
    defer alloc.free(b64_buf);
    expect(std.mem.eql(u8, b64_buf, "hello")).toBe(true);

    const hex_out = try encodeDigest(alloc, "hi", Encoding.Hex);
    defer alloc.free(hex_out);
    expect(std.mem.eql(u8, hex_out, "6869")).toBe(true);

    const b64_out = try encodeDigest(alloc, "hello", Encoding.Base64);
    defer alloc.free(b64_out);
    expect(std.mem.eql(u8, b64_out, "aGVsbG8=")).toBe(true);
});

test("hash-base: block buffering, bit length, digest, and finalized guard", () => {
    const alloc = std.testing.allocator;
    let state = DummyHashState {};
    const ctx: *anyopaque = unsafe { @ptrCast(&state) };
    let hb = try HashBase.initWithHooks(alloc, 4, ctx, &dummyUpdate, &dummyDigest);
    defer hb.deinit();

    try hb.update("ab");
    expect(hb._block_offset == 2).toBe(true);
    expect(state.blocks_processed == 0).toBe(true);
    expect(hb.totalBitLength() == 16).toBe(true);

    try hb.update("cdefg");
    expect(state.blocks_processed == 1).toBe(true);
    expect(hb._block_offset == 3).toBe(true);
    expect(hb.totalBitLength() == 56).toBe(true);

    const dig_hex = try hb.digest(Encoding.Hex);
    defer alloc.free(dig_hex);
    expect(dig_hex.len == 8).toBe(true);
    expect(hb._finalized).toBe(true);
    expect(hb._block_offset == 0).toBe(true);
    expect(hb.totalBitLength() == 0).toBe(true);

    // Second update/digest after finalization must fail with DigestAlreadyCalled
    let got_err = false;
    hb.update("x") catch |e| {
        if (e == HashBaseError.DigestAlreadyCalled) {
            got_err = true;
        }
    };
    expect(got_err).toBe(true);
});
