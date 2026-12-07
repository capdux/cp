// Tests for libflate-lz77 (crates.io/libflate_lz77@2.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MAX_LENGTH,
    MAX_DISTANCE,
    MAX_WINDOW_SIZE,
    Code,
    PointerCode,
    CompressionLevel,
    CodeVecSink,
    NoCompressionLz77Encoder,
    DefaultLz77Encoder,
    DefaultLz77EncoderBuilder,
    Lz77Decoder,
    Lz77Error,
} from "libflate-lz77";

test("libflate-lz77: DefaultLz77Encoder + Lz77Decoder roundtrip", () => {
    const alloc = std.testing.allocator;
    let sink = CodeVecSink.init(alloc);
    defer sink.deinit();

    let encoder = DefaultLz77Encoder.new(alloc);
    defer encoder.deinit();
    expect(encoder.windowSize() == MAX_WINDOW_SIZE).toBe(true);
    expect(encoder.compressionLevel() == CompressionLevel.Balance).toBe(true);

    const input = "hello world! hello world! hello world! abcdefghij abcdefghij";
    try encoder.encode(input, &sink);
    try encoder.flush(&sink);
    expect(sink.slice().len > 0).toBe(true);
    expect(sink.slice().len < input.len).toBe(true);

    let decoder = Lz77Decoder.new(alloc);
    defer decoder.deinit();
    for (code of sink.slice()) {
        try decoder.decode(code);
    }
    expect(std.mem.eql(u8, decoder.buffer(), input)).toBe(true);

    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    const n = try decoder.readToEnd(alloc, &out);
    expect(n == input.len).toBe(true);
    expect(std.mem.eql(u8, out.items, input)).toBe(true);
    expect(decoder.buffer().len == 0).toBe(true);
});

test("libflate-lz77: NoCompressionLz77Encoder and Builder", () => {
    const alloc = std.testing.allocator;
    let sink = CodeVecSink.init(alloc);
    defer sink.deinit();

    let no_comp = NoCompressionLz77Encoder.new();
    expect(no_comp.compressionLevel() == CompressionLevel.None).toBe(true);
    expect(no_comp.windowSize() == MAX_WINDOW_SIZE).toBe(true);
    try no_comp.encode("abc", &sink);
    try no_comp.flush(&sink);
    expect(sink.slice().len == 3).toBe(true);
    expect(sink.slice()[0].eql(Code { .Literal = 'a' })).toBe(true);

    let custom = DefaultLz77EncoderBuilder.new()
        .windowSize(1024)
        .maxLength(64)
        .build(alloc);
    defer custom.deinit();
    expect(custom.windowSize() == 1024).toBe(true);
    expect(custom.maxLength() == 64).toBe(true);
    expect(MAX_LENGTH == 258 and MAX_DISTANCE == 32768).toBe(true);
});

test("libflate-lz77: invalid backward distance returns error", () => {
    const alloc = std.testing.allocator;
    let decoder = Lz77Decoder.new(alloc);
    defer decoder.deinit();
    try decoder.decode(Code { .Literal = 'x' });
    let got_invalid = false;
    decoder.decode(Code {
        .Pointer = PointerCode { length: 3, backward_distance: 5 },
    }) catch |e| {
        if (e == Lz77Error.InvalidDistance) {
            got_invalid = true;
        }
    };
    expect(got_invalid).toBe(true);
});
