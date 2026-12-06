// Tests for form-data-encoder (npm form-data-encoder@4.1.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    MAX_CHUNK_SIZE,
    FileLike,
    FormData,
    FormValue,
    EncoderOptions,
    FormDataEncoder,
    createBoundary,
    escapeName,
    normalizeValue,
    isFile,
    isFormData,
    freeChunks,
} from "../../packages/form-data-encoder/src/index.cp";

test("1. form-data-encoder — boundary generation, escapeName & normalizeValue", () => {
    const alloc = std.testing.allocator;

    const b1 = createBoundary(12345);
    expect(b1.len).toBe(16);

    const escaped = try escapeName(alloc, "my\"file\r\nname");
    defer alloc.free(escaped);
    expect(std.mem.eql(u8, escaped, "my%22file%0D%0Aname")).toBe(true);

    const norm = try normalizeValue(alloc, "line1\nline2\rline3\r\nline4");
    defer alloc.free(norm);
    expect(std.mem.eql(u8, norm, "line1\r\nline2\r\nline3\r\nline4")).toBe(true);

    expect(isFile(FormValue.fromText("abc"))).toBe(false);
    expect(isFile(FormValue.fromFile(FileLike { name: "a.txt" }))).toBe(true);
});

test("2. form-data-encoder — RFC 7578 encoding, Content-Length & case-insensitive headers", () => {
    const alloc = std.testing.allocator;

    let form = FormData.init();
    defer form.deinit(alloc);
    expect(isFormData(form)).toBe(true);

    try form.append(alloc, "greeting", "hello\nworld");
    try form.appendFile(alloc, "upload", FileLike {
        name: "note\"1.txt",
        content_type: "text/plain",
        data: "file-body",
    });

    let encoder = try FormDataEncoder.init(alloc, form, EncoderOptions {
        boundary: "test-boundary-123",
    });
    defer encoder.deinit(alloc);

    expect(std.mem.eql(u8, encoder.boundary, "test-boundary-123")).toBe(true);
    expect(std.mem.eql(u8, encoder.contentType, "multipart/form-data; boundary=test-boundary-123")).toBe(true);
    expect(encoder.headers.has("content-type")).toBe(true);
    expect(encoder.headers.has("CONTENT-LENGTH")).toBe(true);
    expect(encoder.headers.has("x-missing")).toBe(false);

    const encoded = try encoder.encodeAll(alloc);
    defer alloc.free(encoded);

    const expected =
        "--test-boundary-123\r\n" ++
        "Content-Disposition: form-data; name=\"greeting\"\r\n\r\n" ++
        "hello\r\nworld\r\n" ++
        "--test-boundary-123\r\n" ++
        "Content-Disposition: form-data; name=\"upload\"; filename=\"note%221.txt\"\r\n" ++
        "Content-Type: text/plain\r\n\r\n" ++
        "file-body\r\n" ++
        "--test-boundary-123--\r\n\r\n";

    expect(std.mem.eql(u8, encoded, expected)).toBe(true);
    const cl_parsed = try std.fmt.parseInt(usize, encoder.contentLength.?, 10);
    expect(cl_parsed).toBe(encoded.len);
});

test("3. form-data-encoder — enableAdditionalHeaders, unknown file size & chunking", () => {
    const alloc = std.testing.allocator;

    let form = FormData.init();
    defer form.deinit(alloc);
    try form.set(alloc, "k", "old");
    try form.set(alloc, "k", "new");
    try form.appendFile(alloc, "bin", FileLike {
        name: "data.bin",
        data: "12345",
    });

    let enc = try FormDataEncoder.init(alloc, form, EncoderOptions {
        boundary: "b99",
        enableAdditionalHeaders: true,
    });
    defer enc.deinit(alloc);

    const body = try enc.encodeAll(alloc);
    defer alloc.free(body);
    expect(std.mem.indexOf(u8, body, "Content-Length: 3\r\n\r\nnew") != null).toBe(true);
    expect(std.mem.indexOf(u8, body, "Content-Type: application/octet-stream\r\nContent-Length: 5\r\n\r\n12345") != null).toBe(true);

    const chunks = try enc.encode(alloc);
    defer freeChunks(alloc, chunks);
    expect(chunks.len > 0).toBe(true);
    expect(MAX_CHUNK_SIZE).toBe(65536);

    // Unknown file size omits Content-Length header
    let stream_form = FormData.init();
    defer stream_form.deinit(alloc);
    try stream_form.appendFile(alloc, "stream", FileLike {
        name: "live.bin",
        data: "",
        known_size: false,
    });

    let stream_enc = try FormDataEncoder.init(alloc, stream_form, EncoderOptions {
        boundary: "bs",
    });
    defer stream_enc.deinit(alloc);
    expect(stream_enc.contentLength == null).toBe(true);
    expect(stream_enc.headers.has("Content-Length")).toBe(false);
});
