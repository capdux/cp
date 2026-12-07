// cap/test/testPkgEventsourceStream.cp — Tests for eventsource-stream package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Event,
    EventStream,
    EventStreamError,
    Utf8ByteStream,
    parseEventLine,
} from "eventsource-stream";

test("eventsource-stream: basic SSE fields, comments, retry, and sticky id", () => {
    const alloc = std.heap.page_allocator;
    const raw = ": keepalive comment\n" ++
        "event: update\n" ++
        "id: 42\n" ++
        "retry: 1500\n" ++
        "data: hello\n" ++
        "data: world\n\n" ++
        "data: second\n\n";

    const events = try EventStream.collectAll(alloc, raw);
    defer {
        for (i of 0..events.len) {
            events[i].deinit(alloc);
        }
        alloc.free(events);
    }

    expect(events.len).toBe(2);
    expect(std.mem.eql(u8, events[0].event, "update")).toBe(true);
    expect(std.mem.eql(u8, events[0].data, "hello\nworld")).toBe(true);
    expect(std.mem.eql(u8, events[0].id, "42")).toBe(true);
    expect(events[0].retry_ms.?).toBe(1500);

    // Second event inherits sticky id "42", defaults event type to "message", retry_ms = null
    expect(std.mem.eql(u8, events[1].event, "message")).toBe(true);
    expect(std.mem.eql(u8, events[1].data, "second")).toBe(true);
    expect(std.mem.eql(u8, events[1].id, "42")).toBe(true);
    expect(events[1].retry_ms == null).toBe(true);
});

test("eventsource-stream: chunked UTF-8, BOM stripping, CRLF/CR line endings", () => {
    const alloc = std.heap.page_allocator;
    let stream = EventStream.init();
    defer stream.deinit(alloc);

    // Feed BOM + "data: 你好\r\n\r\n" split right in the middle of UTF-8 '你' (E4 BD A0)
    const c1: [11]u8 = [0xEF, 0xBB, 0xBF, 'd', 'a', 't', 'a', ':', ' ', 0xE4, 0xBD];
    const c2: [8]u8 = [0xA0, 0xE5, 0xA5, 0xBD, '\r', '\n', '\r', '\n'];

    try stream.pushChunk(alloc, &c1);
    expect((try stream.nextEvent(alloc)) == null).toBe(true);

    try stream.pushChunk(alloc, &c2);
    let ev = (try stream.nextEvent(alloc)).?;
    defer ev.deinit(alloc);
    expect(std.mem.eql(u8, ev.event, "message")).toBe(true);
    expect(std.mem.eql(u8, ev.data, "你好")).toBe(true);

    try stream.finish(alloc);
    expect(stream.isTerminated()).toBe(true);
    expect((try stream.nextEvent(alloc)) == null).toBe(true);
});

test("eventsource-stream: invalid retry, NUL in id, and invalid UTF-8 error", () => {
    const alloc = std.heap.page_allocator;
    const raw = "id: good\nid: bad\x00id\nretry: abc\ndata: payload\n\n";
    const events = try EventStream.collectAll(alloc, raw);
    defer {
        for (i of 0..events.len) {
            events[i].deinit(alloc);
        }
        alloc.free(events);
    }
    expect(events.len).toBe(1);
    expect(std.mem.eql(u8, events[0].id, "good")).toBe(true);
    expect(events[0].retry_ms == null).toBe(true);
    expect(std.mem.eql(u8, events[0].data, "payload")).toBe(true);

    // Invalid UTF-8 triggers InvalidUtf8
    let ustream = Utf8ByteStream.init();
    defer ustream.deinit(alloc);
    const bad_bytes: [2]u8 = [0xFF, 0xFE];
    let got_err = false;
    * = ustream.push(alloc, &bad_bytes) catch {
        got_err = true;
    };
    expect(got_err).toBe(true);
});
