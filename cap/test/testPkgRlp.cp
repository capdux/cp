// Tests for rlp (crates.io/rlp@0.6.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DecoderError,
    EMPTY_LIST_RLP,
    NULL_RLP,
    PayloadInfo,
    Prototype,
    Rlp,
    RlpStream,
    decodeBool,
    decodeBytes,
    decodeListBytes,
    decodeListU64,
    decodeU64,
    encodeBool,
    encodeBytes,
    encodeListBytes,
    encodeListU64,
    encodeString,
    encodeU64,
    validateRlp,
} from "rlp";

test("rlp: Ethereum yellow paper vectors (strings, ints, empty, single byte)", () => {
    const alloc = std.testing.allocator;

    // "dog" -> [0x83, 'd', 'o', 'g']
    const dog = try encodeString(alloc, "dog");
    defer alloc.free(dog);
    expect(dog.len == 4 && dog[0] == 0x83 && dog[1] == 'd' && dog[2] == 'o' && dog[3] == 'g');
    expect(std.mem.eql(u8, try decodeBytes(dog), "dog"));

    // "" -> [0x80]
    const empty = try encodeBytes(alloc, "");
    defer alloc.free(empty);
    expect(empty.len == 1 && empty[0] == NULL_RLP[0]);
    expect((try decodeBytes(empty)).len == 0);

    // 0 -> [0x80], 15 -> [0x0f], 1024 -> [0x82, 0x04, 0x00]
    const z = try encodeU64(alloc, 0);
    defer alloc.free(z);
    expect(z.len == 1 && z[0] == 0x80);
    expect((try decodeU64(z)) == 0);

    const fifteen = try encodeU64(alloc, 15);
    defer alloc.free(fifteen);
    expect(fifteen.len == 1 && fifteen[0] == 0x0F);
    expect((try decodeU64(fifteen)) == 15);

    const k1024 = try encodeU64(alloc, 1024);
    defer alloc.free(k1024);
    expect(k1024.len == 3 && k1024[0] == 0x82 && k1024[1] == 0x04 && k1024[2] == 0x00);
    expect((try decodeU64(k1024)) == 1024);

    // bool
    const t = try encodeBool(alloc, true);
    defer alloc.free(t);
    expect(try decodeBool(t));
    const f = try encodeBool(alloc, false);
    defer alloc.free(f);
    expect(!(try decodeBool(f)));
});

test("rlp: lists, nested lists, unbounded lists, and long strings (>55 bytes)", () => {
    const alloc = std.testing.allocator;

    // ["cat", "dog"] -> [0xc8, 0x83, 'c', 'a', 't', 0x83, 'd', 'o', 'g']
    const animals: [2][]const u8 = [ "cat", "dog" ];
    const enc = try encodeListBytes(alloc, &animals);
    defer alloc.free(enc);
    expect(enc.len == 9 && enc[0] == 0xC8);
    try validateRlp(enc);

    let decoded = try decodeListBytes(alloc, enc);
    defer decoded.deinit(alloc);
    expect(decoded.items.len == 2);
    expect(std.mem.eql(u8, decoded.items[0], "cat"));
    expect(std.mem.eql(u8, decoded.items[1], "dog"));

    // Set-theoretic representation of 3: [ [], [[]], [ [], [[]] ] ] -> [0xc7, 0xc0, 0xc1, 0xc0, 0xc3, 0xc0, 0xc1, 0xc0]
    let s = try RlpStream.initList(alloc, 3);
    defer s.deinit();
    try s.beginList(0);
    try s.beginList(1);
    try s.beginList(0);
    try s.beginList(2);
    try s.beginList(0);
    try s.beginList(1);
    try s.beginList(0);
    expect(s.isFinished());
    const set3 = try s.out(alloc);
    defer alloc.free(set3);
    const expected_set3: [8]u8 = [ 0xC7, 0xC0, 0xC1, 0xC0, 0xC3, 0xC0, 0xC1, 0xC0 ];
    expect(std.mem.eql(u8, set3, &expected_set3));
    try validateRlp(set3);

    // Unbounded list + long string (56 bytes)
    const lorem = "Lorem ipsum dolor sit amet, consectetur adipisicing elit";
    expect(lorem.len == 56);
    let us = RlpStream.init(alloc);
    defer us.deinit();
    try us.beginUnboundedList();
    try us.appendString(lorem);
    try us.appendU64(0xDEADBEEF);
    try us.finalizeUnboundedList();
    const uout = try us.toOwnedSlice();
    defer alloc.free(uout);
    try validateRlp(uout);

    const view = Rlp.init(uout);
    expect(view.isList());
    expect((try view.itemCount()) == 2);
    expect(std.mem.eql(u8, try view.bytesAt(0), lorem));
    expect((try view.uintAt(u64, 1)) == 0xDEADBEEF);
});

test("rlp: canonicality rejection and Display formatting", () => {
    const alloc = std.testing.allocator;

    // Non-canonical single byte (0x81 0x05 should have been 0x05)
    const non_canon: [2]u8 = [ 0x81, 0x05 ];
    expect(std.meta.isError(decodeBytes(&non_canon)));

    // Trailing garbage
    const trailing: [5]u8 = [ 0x83, 'd', 'o', 'g', 0x00 ];
    expect(std.meta.isError(validateRlp(&trailing)));

    // Truncated payload
    const trunc: [3]u8 = [ 0x83, 'd', 'o' ];
    expect(std.meta.isError(decodeBytes(&trunc)));

    // Leading zero in long length prefix
    const zero_pref: [3]u8 = [ 0xB8, 0x00, 0x01 ];
    expect(std.meta.isError(PayloadInfo.from(&zero_pref)));

    // Display formatting
    const nums: [2]u64 = [ 1, 256 ];
    const num_enc = try encodeListU64(alloc, &nums);
    defer alloc.free(num_enc);
    const disp = try Rlp.init(num_enc).formatDisplay(alloc);
    defer alloc.free(disp);
    expect(std.mem.eql(u8, disp, "[\"0x01\", \"0x0100\"]"));
});
