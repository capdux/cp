// Tests for sse-stream (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Error,
    EncodeError,
    BodyError,
    Sse,
    encodeSse,
    encodeComment,
    KeepAlive,
    PollFrame,
    SseBody,
    SseByteStream,
    SseStream,
} from "sse-stream";

test("sse-stream: decode BOM, comments, multiline data, metadata, CRLF", () => {
    const alloc = std.testing.allocator;
    const raw = "\xEF\xBB\xBF: initial comment\r\n" ++
        "event: update\r\n" ++
        "id: 42\r\n" ++
        "retry: 3000\r\n" ++
        "data: line1\r\n" ++
        "data: line2\r\n" ++
        "\r\n" ++
        "data: simple\n\n";

    let stream = try SseStream.fromBytes(alloc, raw);
    defer stream.deinit(alloc);

    const e1_opt = try stream.nextEvent(alloc);
    expect(e1_opt != null);
    let e1 = e1_opt.?;
    defer e1.deinit(alloc);
    expect(e1.isEvent());
    expect(!e1.isMessage());
    expect(std.mem.eql(u8, e1.event.?, "update"));
    expect(std.mem.eql(u8, e1.id.?, "42"));
    expect(e1.retry.? == 3000);
    expect(std.mem.eql(u8, e1.data.?, "line1\nline2"));

    const e2_opt = try stream.nextEvent(alloc);
    expect(e2_opt != null);
    let e2 = e2_opt.?;
    defer e2.deinit(alloc);
    expect(e2.isMessage());
    expect(e2.event == null);
    expect(e2.id == null);
    expect(e2.retry == null);
    expect(std.mem.eql(u8, e2.data.?, "simple"));

    const e3 = try stream.nextEvent(alloc);
    expect(e3 == null);
    expect(stream.isTerminated());
});

test("sse-stream: chunked split across data prefix, CRLF, and UTF-8", () => {
    const alloc = std.testing.allocator;
    let bs = SseByteStream.init();
    defer bs.deinit(alloc);

    try bs.pushChunk(alloc, "da");
    try bs.pushChunk(alloc, "ta:");
    try bs.pushChunk(alloc, " hello");
    try bs.pushChunk(alloc, "\r");
    try bs.pushChunk(alloc, "\n");
    try bs.pushChunk(alloc, "data: world\n\n");
    bs.finishInput();

    const ev_opt = try bs.nextEvent(alloc);
    expect(ev_opt != null);
    let ev = ev_opt.?;
    defer ev.deinit(alloc);
    expect(std.mem.eql(u8, ev.data.?, "hello\nworld"));
});

test("sse-stream: strict-fields and invalid UTF-8 errors terminate stream", () => {
    const alloc = std.testing.allocator;
    let strict = SseStream.initStrict();
    defer strict.deinit(alloc);
    try strict.pushChunk(alloc, "foo: bar\n\n");
    strict.finishInput();

    let got_unknown = false;
    * = strict.nextEvent(alloc) catch |e| {
        if (e == Error.UnknownField) got_unknown = true;
    };
    expect(got_unknown);
    expect(strict.isTerminated());

    let bad_utf8 = SseStream.init();
    defer bad_utf8.deinit(alloc);
    try bad_utf8.pushChunk(alloc, "data: \xFF\xFE\n\n");
    bad_utf8.finishInput();

    let got_utf8 = false;
    * = bad_utf8.nextEvent(alloc) catch |e| {
        if (e == Error.Utf8Parse) got_utf8 = true;
    };
    expect(got_utf8);
    expect(bad_utf8.isTerminated());
});

test("sse-stream: encode Sse, comment, and SseBody keep-alive", () => {
    const alloc = std.testing.allocator;
    let ev = Sse.default();
    defer ev.deinit(alloc);
    try ev.withEvent(alloc, "ping");
    try ev.withData(alloc, "a\r\nb\rc");
    try ev.withId(alloc, "id-1");
    ev.withRetry(500);

    const encoded = try ev.encode(alloc);
    defer alloc.free(encoded);
    expect(std.mem.eql(u8, encoded, "event: ping\ndata: a\ndata: b\ndata: c\nid: id-1\nretry: 500\n\n"));

    // Invalid event with newline
    let bad = Sse.default();
    defer bad.deinit(alloc);
    try bad.withEvent(alloc, "bad\nevent");
    let got_inv = false;
    * = encodeSse(alloc, &bad) catch |e| {
        if (e == EncodeError.InvalidEvent) got_inv = true;
    };
    expect(got_inv);

    // Comment encoding
    const cmt = try encodeComment(alloc, "hi\r\nthere");
    defer alloc.free(cmt);
    expect(std.mem.eql(u8, cmt, ": hi\n: there\n\n"));

    // SseBody with keep-alive
    let ka = KeepAlive.init();
    ka.withIntervalMs(1000);
    let body = SseBody.initWithKeepAlive(ka, 0);
    defer body.deinit(alloc);
    expect(body.hasKeepAlive());

    const p0 = try body.pollFrame(alloc, 500);
    expect(p0 == PollFrame.Pending);

    const p1 = try body.pollFrame(alloc, 1000);
    match (p1) {
        PollFrame.Data(bytes) => {
            defer alloc.free(bytes);
            expect(std.mem.eql(u8, bytes, ":\n\n"));
        },
        _ => expect(false),
    }

    let ev2 = Sse.default();
    try ev2.withData(alloc, "msg");
    try body.pushEvent(alloc, ev2);
    const p2 = try body.pollFrame(alloc, 1200);
    match (p2) {
        PollFrame.Data(bytes) => {
            defer alloc.free(bytes);
            expect(std.mem.eql(u8, bytes, "data: msg\n\n"));
        },
        _ => expect(false),
    }

    body.closeInput();
    const p3 = try body.pollFrame(alloc, 1300);
    expect(p3 == PollFrame.EndOfStream);
    expect(body.isEndStream());
});
