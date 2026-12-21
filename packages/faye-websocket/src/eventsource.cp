import { eqIgnoreCase, trim } from "cap:ascii";
import { WsEvent, EventTarget, EventHandlerFn } from "./event.cp";
import { CONNECTING, OPEN, CLOSED } from "./api.cp";
const std = @import("std");

pub const DEFAULT_PING: u32 = 10;
pub const DEFAULT_RETRY: u32 = 5;

pub struct HeaderPair {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct EventSourceOptions {
    pub ping: u32 = DEFAULT_PING,
    pub retry: u32 = DEFAULT_RETRY,
}

pub struct SendOptions {
    pub event: string? = null,
    pub id: string? = null,
}

pub fn findHeader(headers: []const HeaderPair, name: []const u8): string? {
    for (h in headers) {
        if (eqIgnoreCase(h.name, name)) return h.value;
    }
    return null;
}

pub fn isEventSource(method: []const u8, headers: []const HeaderPair): bool {
    if (!eqIgnoreCase(method, "GET")) return false;
    const accept = findHeader(headers, "accept") ?? return false;
    let it = std.mem.splitScalar(u8, accept, ',');
    while (part := it.next()) {
        if (eqIgnoreCase(trim(part), "text/event-stream")) return true;
    }
    return false;
}

pub struct EventSource {
    allocator: std.mem.Allocator,
    pub target: EventTarget,
    pub url: []u8,
    pub lastEventId: []u8,
    pub readyState: u8 = CONNECTING,
    pub writable: bool = true,
    pub ping_interval_s: u32,
    pub retry_s: u32,
    out_buf: std.ArrayListUnmanaged(u8),

    pub static fn init(
        allocator: std.mem.Allocator,
        request_url: []const u8,
        req_headers: []const HeaderPair,
        extra_headers: []const HeaderPair,
        opts: EventSourceOptions,
    ): !EventSource {
        const proto = findHeader(req_headers, "x-forwarded-proto") ?? "http";
        const scheme = if (eqIgnoreCase(trim(proto), "https")) "https:" else "http:";
        const host = findHeader(req_headers, "host") ?? "localhost";
        const full_url = try std.fmt.allocPrint(allocator, "{s}//{s}{s}", .{ scheme, host, request_url });
        errdefer { unsafe { allocator.free(full_url); } }
        const last_id = try unsafe { allocator.dupe(u8, findHeader(req_headers, "last-event-id") ?? "") };
        errdefer { unsafe { allocator.free(last_id); } }

        let es = EventSource{
            .allocator = allocator, .target = EventTarget.init(allocator),
            .url = full_url, .lastEventId = last_id,
            .ping_interval_s = opts.ping, .retry_s = opts.retry, .out_buf = .empty,
        };
        try es.out_buf.appendSlice(allocator, "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache, no-store\r\nConnection: close\r\n");
        for (h in extra_headers) {
            try es.out_buf.appendSlice(allocator, h.name);
            try es.out_buf.appendSlice(allocator, ": ");
            try es.out_buf.appendSlice(allocator, h.value);
            try es.out_buf.appendSlice(allocator, "\r\n");
        }
        const tail = try std.fmt.allocPrint(allocator, "\r\nretry: {d}\r\n\r\n", .{@as(u64, es.retry_s) * 1000});
        defer { unsafe { allocator.free(tail); } }
        try es.out_buf.appendSlice(allocator, tail);
        return es;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.url); }
        unsafe { _.allocator.free(_.lastEventId); }
        _.out_buf.deinit(_.allocator);
        _.target.deinit();
    }

    pub fn addEventListener(*_, event_type: []const u8, handler: EventHandlerFn, ctx: *anyopaque?): !void {
        try _.target.addEventListener(event_type, handler, ctx);
    }

    pub fn open(*_) {
        if (_.readyState != CONNECTING) return;
        _.readyState = OPEN;
        let ev = WsEvent.init("open");
        ev.initEvent("open", false, false);
        _.target.dispatchEvent(&ev);
    }

    pub fn sendMessage(*_, message: []const u8, opts: SendOptions): !bool {
        if (_.readyState > OPEN or !_.writable) return false;
        if (ev_name := opts.event) {
            try _.out_buf.appendSlice(_.allocator, "event: ");
            try _.out_buf.appendSlice(_.allocator, ev_name);
            try _.out_buf.appendSlice(_.allocator, "\r\n");
        }
        if (ev_id := opts.id) {
            try _.out_buf.appendSlice(_.allocator, "id: ");
            try _.out_buf.appendSlice(_.allocator, ev_id);
            try _.out_buf.appendSlice(_.allocator, "\r\n");
        }
        try _.out_buf.appendSlice(_.allocator, "data: ");
        let i: usize = 0;
        while (i < message.len) {
            const c = message[i];
            if (c == '\r') {
                if (i + 1 < message.len and message[i + 1] == '\n') {
                    try _.out_buf.appendSlice(_.allocator, "\r\ndata: ");
                    i += 2;
                    continue;
                }
                try _.out_buf.appendSlice(_.allocator, "\rdata: ");
                i += 1;
                continue;
            }
            if (c == '\n') {
                try _.out_buf.appendSlice(_.allocator, "\ndata: ");
                i += 1;
                continue;
            }
            try _.out_buf.append(_.allocator, c);
            i += 1;
        }
        try _.out_buf.appendSlice(_.allocator, "\r\n\r\n");
        return true;
    }

    pub fn write(*_, message: []const u8): !bool { return try _.sendMessage(message, SendOptions{}); }

    pub fn end(*_, message: string?): !void {
        if (msg := message) * = try _.write(msg);
        * = _.close();
    }

    pub fn ping(*_): !bool {
        if (!_.writable) return false;
        try _.out_buf.appendSlice(_.allocator, ":\r\n\r\n");
        return true;
    }

    pub fn close(*_): bool {
        if (_.readyState > OPEN) return false;
        _.readyState = CLOSED;
        _.writable = false;
        let ev = WsEvent.init("close");
        ev.initEvent("close", false, false);
        _.target.dispatchEvent(&ev);
        return true;
    }

    pub fn takeOutput(*_, alloc: std.mem.Allocator): ![]u8 {
        const out = try unsafe { alloc.dupe(u8, _.out_buf.items) };
        _.out_buf.clearRetainingCapacity();
        return out;
    }
}
