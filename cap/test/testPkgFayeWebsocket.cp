import {
    CONNECTING,
    OPEN,
    CLOSING,
    CLOSED,
    WsEvent,
    WebSocket,
    WebSocketOptions,
    WebSocketError,
    Client,
    ClientOptions,
    HeaderPair,
    EventSource,
    EventSourceOptions,
    SendOptions,
    isEventSource,
    isWebSocket,
    validateCloseCode,
} from "../../packages/faye-websocket/src/index.cp";
const std = @import("std");

struct TestCounters {
    opens: usize = 0,
    messages: usize = 0,
    closes: usize = 0,
    last_code: u16 = 0,
}

fn onEventCounter(ctx: *anyopaque?, ev: *const WsEvent) {
    const c_ptr: *TestCounters = unsafe { @ptrCast(@alignCast(ctx.?)) };
    if (std.mem.eql(u8, ev.event_type, "open")) {
        c_ptr.opens += 1;
    } else if (std.mem.eql(u8, ev.event_type, "message")) {
        c_ptr.messages += 1;
    } else if (std.mem.eql(u8, ev.event_type, "close")) {
        c_ptr.closes += 1;
        c_ptr.last_code = ev.code;
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Close code validation
    try validateCloseCode(1000);
    try validateCloseCode(3000);
    try validateCloseCode(4999);
    try std.testing.expectError(WebSocketError.InvalidCloseCode, validateCloseCode(1001));
    try std.testing.expectError(WebSocketError.InvalidCloseCode, validateCloseCode(2999));

    // 2. Full Client <-> Server WebSocket handshake, messaging, and close
    let client = try Client.init(alloc, "ws://example.com:8080/chat", ClientOptions{});
    defer client.deinit();
    let server = WebSocket.init(alloc, WebSocketOptions{});
    defer server.deinit();

    let client_counts = TestCounters{};
    let server_counts = TestCounters{};
    try client.addEventListener("open", &onEventCounter, &client_counts);
    try client.addEventListener("message", &onEventCounter, &client_counts);
    try client.addEventListener("close", &onEventCounter, &client_counts);
    try server.addEventListener("open", &onEventCounter, &server_counts);
    try server.addEventListener("message", &onEventCounter, &server_counts);
    try server.addEventListener("close", &onEventCounter, &server_counts);

    try std.testing.expectEqual(CONNECTING, client.readyState);
    * = try client.start();
    const req_bytes = try client.takeOutput(alloc);
    defer alloc.free(req_bytes);
    try std.testing.expect(isWebSocket(req_bytes));

    try server.receiveBytes(req_bytes);
    try std.testing.expectEqual(OPEN, server.readyState);
    try std.testing.expectEqual(@as(usize, 1), server_counts.opens);

    const res_bytes = try server.takeOutput(alloc);
    defer alloc.free(res_bytes);
    try client.receiveBytes(res_bytes);
    try std.testing.expectEqual(OPEN, client.readyState);
    try std.testing.expectEqual(@as(u16, 101), client.statusCode);
    try std.testing.expectEqual(@as(usize, 1), client_counts.opens);

    // Client sends text frame -> Server receives it
    try std.testing.expect(try client.sendText("hello faye"));
    const c2s = try client.takeOutput(alloc);
    defer alloc.free(c2s);
    try server.receiveBytes(c2s);
    try std.testing.expectEqual(@as(usize, 1), server_counts.messages);

    // Server replies -> Client receives it
    try std.testing.expect(try server.sendText("world faye"));
    const s2c = try server.takeOutput(alloc);
    defer alloc.free(s2c);
    try client.receiveBytes(s2c);
    try std.testing.expectEqual(@as(usize, 1), client_counts.messages);

    // Close handshake
    try client.close(1000, "bye");
    try std.testing.expectEqual(CLOSING, client.readyState);
    const close_frame = try client.takeOutput(alloc);
    defer alloc.free(close_frame);
    try server.receiveBytes(close_frame);
    try std.testing.expectEqual(CLOSED, server.readyState);
    try std.testing.expectEqual(@as(u16, 1000), server_counts.last_code);

    // 3. EventSource detection, handshake, multiline SSE framing, ping, and close
    const hdrs: [3]HeaderPair = [
        HeaderPair{ .name = "Host", .value = "stream.example.com" },
        HeaderPair{ .name = "Accept", .value = "text/html, text/event-stream" },
        HeaderPair{ .name = "Last-Event-ID", .value = "42" },
    ];
    try std.testing.expect(isEventSource("GET", &hdrs));
    try std.testing.expect(!isEventSource("POST", &hdrs));

    let es = try EventSource.init(alloc, "/events", &hdrs, &.{}, EventSourceOptions{ .retry = 3 });
    defer es.deinit();
    try std.testing.expectEqualStrings("http://stream.example.com/events", es.url);
    try std.testing.expectEqualStrings("42", es.lastEventId);

    const hs = try es.takeOutput(alloc);
    defer alloc.free(hs);
    try std.testing.expect(std.mem.indexOf(u8, hs, "Content-Type: text/event-stream") != null);
    try std.testing.expect(std.mem.indexOf(u8, hs, "retry: 3000\r\n\r\n") != null);

    es.open();
    try std.testing.expectEqual(OPEN, es.readyState);
    try std.testing.expect(try es.sendMessage("line1\nline2", SendOptions{ .event = "update", .id = "43" }));
    try std.testing.expect(try es.ping());
    const sse_out = try es.takeOutput(alloc);
    defer alloc.free(sse_out);
    try std.testing.expect(std.mem.indexOf(u8, sse_out, "event: update\r\nid: 43\r\ndata: line1\ndata: line2\r\n\r\n") != null);
    try std.testing.expect(std.mem.indexOf(u8, sse_out, ":\r\n\r\n") != null);

    try std.testing.expect(es.close());
    try std.testing.expectEqual(CLOSED, es.readyState);
    try std.testing.expect(!(try es.sendMessage("after close", SendOptions{})));
}
