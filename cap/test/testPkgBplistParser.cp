// Tests for bplist-parser (npm bplist-parser@0.7.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    EPOCH,
    UID,
    ParserConfig,
    PlistValue,
    parseTrailer,
    parseBuffer,
    parseBufferWithConfig,
    parseBufferList,
    readUInt,
    readInteger,
    swapBytes,
    utf16BeToUtf8,
} from "../../packages/bplist-parser/src/index.cp";

/// Helper to append a 32-byte bplist00 trailer to an ArrayList(u8).
fn appendTrailer(
    out: *std.ArrayList(u8),
    allocator: std.mem.Allocator,
    offset_size: u8,
    object_ref_size: u8,
    num_objects: u64,
    top_object: u64,
    offset_table_offset: u64,
) -> !void {
    let trailer: [32]u8 = [0; 32];
    trailer[6] = offset_size;
    trailer[7] = object_ref_size;
    std.mem.writeInt(u64, trailer[8..16], num_objects, std.builtin.Endian.big);
    std.mem.writeInt(u64, trailer[16..24], top_object, std.builtin.Endian.big);
    std.mem.writeInt(u64, trailer[24..32], offset_table_offset, std.builtin.Endian.big);
    try out.appendSlice(allocator, &trailer);
}

test("1. bplist-parser — big-endian helpers, swapBytes, utf16BeToUtf8, and trailer validation", () => {
    const allocator = std.testing.allocator;

    const u_bytes: [4]u8 = [0x00, 0x01, 0x02, 0x03];
    expect(readUInt(&u_bytes) == 0x00010203).toBe(true);

    // 8-byte negative signed integer (-1)
    const neg_one: [8]u8 = [0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF];
    expect(readInteger(&neg_one) == -1).toBe(true);

    let sw: [4]u8 = [0x00, 0x41, 0x00, 0x42];
    swapBytes(&sw);
    expect(sw[0] == 0x41 && sw[1] == 0x00 && sw[2] == 0x42 && sw[3] == 0x00).toBe(true);

    // UTF-16BE: "Hi" + 🦄 (0xD83E 0xDD84)
    const utf16_bytes: [8]u8 = [0x00, 0x48, 0x00, 0x69, 0xD8, 0x3E, 0xDD, 0x84];
    const utf8 = try utf16BeToUtf8(allocator, &utf16_bytes);
    defer allocator.free(utf8);
    expect(std.mem.eql(u8, utf8, "Hi\xF0\x9F\xA6\x84")).toBe(true);

    // Invalid header & truncated buffer errors
    const bad_hdr = parseTrailer("notplist00000000000000000000000000000000", ParserConfig.init());
    expect(bad_hdr == error.InvalidHeader).toBe(true);

    const too_short = parseTrailer("bplist00short", ParserConfig.init());
    expect(too_short == error.MissingTrailer).toBe(true);
});

test("2. bplist-parser — decode dict with null, bool, int, real, date, data, ascii, utf16, uid, array", () => {
    const allocator = std.testing.allocator;
    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(allocator);

    try buf.appendSlice(allocator, "bplist00");

    // Build 13 objects:
    // #0: Dict with 6 entries:
    //     keys: #1("flag"), #2("num"), #3("pi"), #4("when"), #5("raw"), #6("arr")
    //     vals: #7(true),   #8(-42),   #9(3.5f), #10(Date +10s), #11(Data [0xDE,0xAD]), #12(Array [#13(null), #14(UID 7), #15(UTF16 "OK")])
    // Let's keep offsets in a fixed array of 16 objects.
    let offsets: [16]u8 = [0; 16];

    // #0: Dict (0xD6) + 6 key refs (1..6) + 6 val refs (7..12)
    offsets[0] = @intCast(buf.items.len);
    const _b_1: [13]u8 = [ 0xD6, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 ];
    try buf.appendSlice(allocator, &_b_1);

    // #1..#6: ASCII keys
    offsets[1] = @intCast(buf.items.len);
    const _b_2: [5]u8 = [ 0x54, 'f', 'l', 'a', 'g' ];
    try buf.appendSlice(allocator, &_b_2);
    offsets[2] = @intCast(buf.items.len);
    const _b_3: [4]u8 = [ 0x53, 'n', 'u', 'm' ];
    try buf.appendSlice(allocator, &_b_3);
    offsets[3] = @intCast(buf.items.len);
    const _b_4: [3]u8 = [ 0x52, 'p', 'i' ];
    try buf.appendSlice(allocator, &_b_4);
    offsets[4] = @intCast(buf.items.len);
    const _b_5: [5]u8 = [ 0x54, 'w', 'h', 'e', 'n' ];
    try buf.appendSlice(allocator, &_b_5);
    offsets[5] = @intCast(buf.items.len);
    const _b_6: [4]u8 = [ 0x53, 'r', 'a', 'w' ];
    try buf.appendSlice(allocator, &_b_6);
    offsets[6] = @intCast(buf.items.len);
    const _b_7: [4]u8 = [ 0x53, 'a', 'r', 'r' ];
    try buf.appendSlice(allocator, &_b_7);

    // #7: Bool true (0x09)
    offsets[7] = @intCast(buf.items.len);
    try buf.append(allocator, 0x09);

    // #8: 8-byte signed Int -42 (0x13 + 8 bytes BE)
    offsets[8] = @intCast(buf.items.len);
    try buf.append(allocator, 0x13);
    let i64_bytes: [8]u8 = [0; 8];
    std.mem.writeInt(i64, &i64_bytes, -42, std.builtin.Endian.big);
    try buf.appendSlice(allocator, &i64_bytes);

    // #9: 4-byte float32 3.5 (0x22 + 4 bytes BE)
    offsets[9] = @intCast(buf.items.len);
    try buf.append(allocator, 0x22);
    const f32_bits: u32 = @bitCast(@as(f32, 3.5));
    let f32_bytes: [4]u8 = [0; 4];
    std.mem.writeInt(u32, &f32_bytes, f32_bits, std.builtin.Endian.big);
    try buf.appendSlice(allocator, &f32_bytes);

    // #10: Date +10.0s after Apple epoch (0x33 + 8 bytes f64 BE)
    offsets[10] = @intCast(buf.items.len);
    try buf.append(allocator, 0x33);
    const d_bits: u64 = @bitCast(@as(f64, 10.0));
    let d_bytes: [8]u8 = [0; 8];
    std.mem.writeInt(u64, &d_bytes, d_bits, std.builtin.Endian.big);
    try buf.appendSlice(allocator, &d_bytes);

    // #11: Data [0xDE, 0xAD] (0x42, 0xDE, 0xAD)
    offsets[11] = @intCast(buf.items.len);
    const _b_8: [3]u8 = [ 0x42, 0xDE, 0xAD ];
    try buf.appendSlice(allocator, &_b_8);

    // #12: Array of 3 refs: #13, #14, #15 (0xA3, 13, 14, 15)
    offsets[12] = @intCast(buf.items.len);
    const _b_9: [4]u8 = [ 0xA3, 13, 14, 15 ];
    try buf.appendSlice(allocator, &_b_9);

    // #13: Null (0x00)
    offsets[13] = @intCast(buf.items.len);
    try buf.append(allocator, 0x00);

    // #14: UID 7 (0x80, 0x07)
    offsets[14] = @intCast(buf.items.len);
    const _b_10: [2]u8 = [ 0x80, 0x07 ];
    try buf.appendSlice(allocator, &_b_10);

    // #15: UTF-16BE string "OK" (0x62, 0x00, 'O', 0x00, 'K')
    offsets[15] = @intCast(buf.items.len);
    const _b_11: [5]u8 = [ 0x62, 0x00, 'O', 0x00, 'K' ];
    try buf.appendSlice(allocator, &_b_11);

    const offset_table_offset: u64 = @intCast(buf.items.len);
    try buf.appendSlice(allocator, &offsets);
    try appendTrailer(&buf, allocator, 1, 1, 16, 0, offset_table_offset);

    let root = try parseBuffer(allocator, buf.items);
    defer root.deinit(allocator);

    const v_flag = root.dictGet("flag");
    expect(v_flag != null).toBe(true);
    expect(v_flag.?.Bool == true).toBe(true);

    const v_num = root.dictGet("num");
    expect(v_num != null).toBe(true);
    expect(v_num.?.Int == -42).toBe(true);

    const v_pi = root.dictGet("pi");
    expect(v_pi != null).toBe(true);
    expect(v_pi.?.Real == 3.5).toBe(true);

    const v_when = root.dictGet("when");
    expect(v_when != null).toBe(true);
    expect(v_when.?.Date == @as(f64, @floatFromInt(EPOCH)) + 10000.0).toBe(true);

    const v_raw = root.dictGet("raw");
    expect(v_raw != null).toBe(true);
    expect(v_raw.?.Data.len == 2 && v_raw.?.Data[0] == 0xDE && v_raw.?.Data[1] == 0xAD).toBe(true);

    const v_arr = root.dictGet("arr");
    expect(v_arr != null).toBe(true);
    const items = v_arr.?.Array;
    expect(items.len == 3).toBe(true);
    expect(std.meta.activeTag(items[0]) == .Null).toBe(true);
    expect(items[1].Uid.id == 7).toBe(true);
    expect(std.mem.eql(u8, items[2].String, "OK")).toBe(true);

    // parseBufferList wraps root in a 1-element slice
    const list = try parseBufferList(allocator, buf.items);
    defer {
        let idx: usize = 0;
        while (idx < list.len) {
            list[idx].deinit(allocator);
            idx += 1;
        }
        allocator.free(list);
    }
    expect(list.len == 1).toBe(true);
});

test("3. bplist-parser — extended length strings, circular reference & limit guards", () => {
    const allocator = std.testing.allocator;

    // Extended-length ASCII string (16 chars: marker 0x5F, int marker 0x10, len 0x10, 16 'a' bytes)
    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(allocator);
    try buf.appendSlice(allocator, "bplist00");
    const obj0_off: u8 = @intCast(buf.items.len);
    const _b_12: [3]u8 = [ 0x5F, 0x10, 16 ];
    try buf.appendSlice(allocator, &_b_12);
    try buf.appendSlice(allocator, "aaaaaaaaaaaaaaaa");
    const ot_off: u64 = @intCast(buf.items.len);
    try buf.append(allocator, obj0_off);
    try appendTrailer(&buf, allocator, 1, 1, 1, 0, ot_off);

    let s_val = try parseBuffer(allocator, buf.items);
    defer s_val.deinit(allocator);
    expect(std.mem.eql(u8, s_val.String, "aaaaaaaaaaaaaaaa")).toBe(true);

    // maxObjectSize guard
    let small_cfg = ParserConfig.init();
    small_cfg.max_object_size = 8;
    const too_big = parseBufferWithConfig(allocator, buf.items, small_cfg);
    expect(too_big == error.MaxObjectSizeExceeded).toBe(true);

    // Circular reference: Array #0 referencing itself (#0)
    let cyc = std.ArrayList(u8).empty;
    defer cyc.deinit(allocator);
    try cyc.appendSlice(allocator, "bplist00");
    const c_off: u8 = @intCast(cyc.items.len);
    const _b_13: [2]u8 = [ 0xA1, 0x00 ];
    try cyc.appendSlice(allocator, &_b_13);
    const c_ot: u64 = @intCast(cyc.items.len);
    try cyc.append(allocator, c_off);
    try appendTrailer(&cyc, allocator, 1, 1, 1, 0, c_ot);

    const cyc_res = parseBuffer(allocator, cyc.items);
    expect(cyc_res == error.CircularReference).toBe(true);
});
