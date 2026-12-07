// Tests for sparse-bitfield (npm/sparse-bitfield@3.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import { Bitfield, Options } from "sparse-bitfield";

test("sparse-bitfield: get/set bits across sparse pages", () => {
    const alloc = std.testing.allocator;
    let bf = try Bitfield.init(alloc, Options {});
    defer bf.deinit();

    expect(bf.get(0)).toBe(false);
    expect(bf.get(100000)).toBe(false);

    expect(try bf.set(0, true)).toBe(true);
    expect(try bf.set(0, true)).toBe(false);
    expect(bf.get(0)).toBe(true);
    expect(bf.getByte(0) == 128).toBe(true);

    expect(try bf.set(100000, true)).toBe(true);
    expect(bf.get(100000)).toBe(true);
    expect(bf.byte_length == 12501).toBe(true);
    expect(bf.length == 12501 * 8).toBe(true);

    expect(try bf.set(100000, false)).toBe(true);
    expect(bf.get(100000)).toBe(false);
});

test("sparse-bitfield: init from buffer, toBuffer, trackUpdates, invalid page size", () => {
    const alloc = std.testing.allocator;
    const init_buf: [2]u8 = [ 0x80, 0x01 ];
    let bf = try Bitfield.init(alloc, Options {
        page_size: 4,
        track_updates: true,
        buffer: &init_buf,
    });
    defer bf.deinit();

    expect(bf.get(0)).toBe(true);
    expect(bf.get(15)).toBe(true);
    expect(bf.get(1)).toBe(false);

    * = try bf.setByte(5, 0xff);
    const flat = try bf.toBuffer(alloc);
    defer alloc.free(flat);
    expect(flat.len == 8).toBe(true);
    expect(flat[0] == 0x80).toBe(true);
    expect(flat[1] == 0x01).toBe(true);
    expect(flat[5] == 0xff).toBe(true);

    const bad = Bitfield.init(alloc, Options { page_size: 3 });
    expect(bad == error.InvalidPageSize).toBe(true);
});
