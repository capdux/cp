// Tests for hpack.js (npm/hpack.js@2.1.6 — RFC 7541 HTTP/2 HPACK)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    HpackError,
    STATIC_TABLE_LEN,
    lookupStatic,
    reverseLookupStatic,
    encodeHuffman,
    decodeHuffman,
    Table,
    TableOptions,
    Encoder,
    Decoder,
    HeaderInput,
    Compressor,
    CompressorOptions,
    Decompressor,
    DecompressorOptions,
} from "hpack.js";

test("hpack.js: RFC 7541 C.1 integer encoding and decoding", () => {
    const alloc = std.testing.allocator;

    // C.1.1: 10 using a 5-bit prefix => 0x0a
    let enc1 = Encoder.init(alloc);
    defer enc1.deinit();
    try enc1.skipBits(3);
    try enc1.encodeInt(10);
    const bytes1 = try enc1.render();
    defer alloc.free(bytes1);
    expect(bytes1.len).toBe(1);
    expect(bytes1[0]).toBe(0x0a);

    // C.1.2: 1337 using a 5-bit prefix => 0x1f 0x9a 0x0a
    let enc2 = Encoder.init(alloc);
    defer enc2.deinit();
    try enc2.skipBits(3);
    try enc2.encodeInt(1337);
    const bytes2 = try enc2.render();
    defer alloc.free(bytes2);
    expect(bytes2.len).toBe(3);
    expect(bytes2[0]).toBe(0x1f);
    expect(bytes2[1]).toBe(0x9a);
    expect(bytes2[2]).toBe(0x0a);

    let decoder = Decoder.init(alloc);
    defer decoder.deinit();
    try decoder.push(bytes2);
    try decoder.skipBits(3);
    const val = try decoder.decodeInt();
    expect(val).toBe(1337);
});

test("hpack.js: RFC 7541 Huffman encode/decode exact wire match", () => {
    const alloc = std.testing.allocator;

    // RFC 7541 C.4.1: "www.example.com" Huffman-encoded => f1 e3 c2 e5 f2 3a 6b a0 ab 90 f4 ff
    const encoded = try encodeHuffman(alloc, "www.example.com");
    defer alloc.free(encoded);
    const expected: [12]u8 = [0xf1, 0xe3, 0xc2, 0xe5, 0xf2, 0x3a, 0x6b, 0xa0, 0xab, 0x90, 0xf4, 0xff];
    expect(std.mem.eql(u8, encoded, expected[0..])).toBe(true);

    const decoded = try decodeHuffman(alloc, encoded);
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, "www.example.com")).toBe(true);
});

test("hpack.js: static table lookup and reverseLookup", () => {
    expect(STATIC_TABLE_LEN).toBe(61);
    const e2 = lookupStatic(2).?;
    expect(std.mem.eql(u8, e2.name, ":method")).toBe(true);
    expect(std.mem.eql(u8, e2.value, "GET")).toBe(true);
    expect(lookupStatic(0) == null).toBe(true);
    expect(lookupStatic(62) == null).toBe(true);

    expect(reverseLookupStatic(":method", "GET")).toBe(2);
    expect(reverseLookupStatic(":status", "200")).toBe(8);
    expect(reverseLookupStatic(":path", "/custom")).toBe(-4);
    expect(reverseLookupStatic("x-unknown", "val")).toBe(0);
});

test("hpack.js: dynamic table FIFO eviction and size update", () => {
    const alloc = std.testing.allocator;
    let tbl = Table.init(alloc, TableOptions{ max_size: 128 });
    defer tbl.deinit();

    // Each entry: name(4) + val(4) + 32 = 40 bytes
    try tbl.add("key1", "val1", 4, 4);
    try tbl.add("key2", "val2", 4, 4);
    try tbl.add("key3", "val3", 4, 4);
    expect(tbl.size).toBe(120);
    expect(tbl.dynamic.items.len).toBe(3);

    // Adding 4th (40 bytes -> 160 > 128) evicts key1
    try tbl.add("key4", "val4", 4, 4);
    expect(tbl.size).toBe(120);
    expect(tbl.dynamic.items.len).toBe(3);
    const newest = try tbl.lookup(62);
    expect(std.mem.eql(u8, newest.name, "key4")).toBe(true);

    // Shrinking table evicts older entries
    try tbl.updateSize(40);
    expect(tbl.dynamic.items.len).toBe(1);
    expect(tbl.size).toBe(40);
});

test("hpack.js: Compressor -> Decompressor round-trip with dynamic table, neverIndex, and reset", () => {
    const alloc = std.testing.allocator;
    let comp = Compressor.init(alloc, CompressorOptions{ table: TableOptions{ max_size: 4096 } });
    defer comp.deinit();
    let decomp = Decompressor.init(alloc, DecompressorOptions{ table: TableOptions{ max_size: 4096 } });
    defer decomp.deinit();

    // First request
    const req1: [5]HeaderInput = [
        HeaderInput{ name: ":method", value: "GET" },
        HeaderInput{ name: ":scheme", value: "https" },
        HeaderInput{ name: ":path", value: "/api/v1/items" },
        HeaderInput{ name: ":authority", value: "www.example.com" },
        HeaderInput{ name: "authorization", value: "Bearer secret-token", never_index: true },
    ];
    try comp.write(req1[0..]);
    const wire1 = try comp.read();
    defer alloc.free(wire1);

    try decomp.write(wire1);
    try decomp.execute();
    const out1 = decomp.readAll();
    expect(out1.len).toBe(5);
    expect(std.mem.eql(u8, out1[0].name, ":method")).toBe(true);
    expect(std.mem.eql(u8, out1[0].value, "GET")).toBe(true);
    expect(std.mem.eql(u8, out1[2].value, "/api/v1/items")).toBe(true);
    expect(std.mem.eql(u8, out1[3].value, "www.example.com")).toBe(true);
    expect(std.mem.eql(u8, out1[4].name, "authorization")).toBe(true);
    expect(std.mem.eql(u8, out1[4].value, "Bearer secret-token")).toBe(true);
    expect(out1[4].never_index).toBe(true);
    decomp.clearHeaders();

    // Second request reuses dynamic table entries (much smaller wire size)
    const req2: [4]HeaderInput = [
        HeaderInput{ name: ":method", value: "GET" },
        HeaderInput{ name: ":scheme", value: "https" },
        HeaderInput{ name: ":path", value: "/api/v1/items" },
        HeaderInput{ name: ":authority", value: "www.example.com" },
    ];
    try comp.write(req2[0..]);
    const wire2 = try comp.read();
    defer alloc.free(wire2);
    expect(wire2.len).toBe(4); // All 4 headers are 1-byte indexed!

    try decomp.write(wire2);
    try decomp.execute();
    const out2 = decomp.readAll();
    expect(out2.len).toBe(4);
    expect(std.mem.eql(u8, out2[2].value, "/api/v1/items")).toBe(true);
    expect(std.mem.eql(u8, out2[3].value, "www.example.com")).toBe(true);
    decomp.clearHeaders();

    // Reset clears both compressor and decompressor dynamic tables
    try comp.reset();
    const reset_wire = try comp.read();
    defer alloc.free(reset_wire);
    try decomp.write(reset_wire);
    try decomp.execute();
    expect(comp.table.dynamic.items.len).toBe(0);
    expect(decomp.table.dynamic.items.len).toBe(0);
});

test("hpack.js: RFC 7541 C.4.1 exact wire block decode", () => {
    const alloc = std.testing.allocator;
    let decomp = Decompressor.init(alloc, DecompressorOptions{ table: TableOptions{ max_size: 4096 } });
    defer decomp.deinit();

    // RFC 7541 Appendix C.4.1 First Request (Huffman-encoded)
    const c41: [17]u8 = [
        0x82, 0x86, 0x84, 0x41, 0x8c,
        0xf1, 0xe3, 0xc2, 0xe5, 0xf2, 0x3a, 0x6b, 0xa0, 0xab, 0x90, 0xf4, 0xff,
    ];
    try decomp.write(c41[0..]);
    try decomp.execute();
    const headers = decomp.readAll();
    expect(headers.len).toBe(4);
    expect(std.mem.eql(u8, headers[0].name, ":method")).toBe(true);
    expect(std.mem.eql(u8, headers[0].value, "GET")).toBe(true);
    expect(std.mem.eql(u8, headers[1].name, ":scheme")).toBe(true);
    expect(std.mem.eql(u8, headers[1].value, "http")).toBe(true);
    expect(std.mem.eql(u8, headers[2].name, ":path")).toBe(true);
    expect(std.mem.eql(u8, headers[2].value, "/")).toBe(true);
    expect(std.mem.eql(u8, headers[3].name, ":authority")).toBe(true);
    expect(std.mem.eql(u8, headers[3].value, "www.example.com")).toBe(true);
});
