import { eqIgnoreCase, trim } from "cap:ascii";
import { H3Event, setResponseHeader, appendResponseHeader } from "./event.cp";
import { EventStream, EventStreamMessage } from "./response.cp";
import { CookiePair, parseCookieHeader, freeCookiePairs } from "./cookie.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub struct EventStreamSubscriber {
    pub id: []u8 = "",
    pub topic: []u8 = "",
    pub stream: EventStream = EventStream.init(),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        if (_.topic.len > 0) unsafe { allocator.free(_.topic); }
        _.stream.deinit(allocator);
    }
}

/// Multi-subscriber Server-Sent Events (SSE) broadcast hub.
pub struct EventStreamHub {
    pub subscribers: ManagedVec<EventStreamSubscriber>? = null,

    pub static fn init(): EventStreamHub {
        return EventStreamHub{ subscribers: null };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.subscribers != null) {
            const subs = &_.subscribers.?;
            for (i of 0..subs.items.len) {
                subs.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            subs.deinit();
            _.subscribers = null;
        }
    }

    pub fn subscribe(*_, allocator: std.mem.Allocator, id: []const u8, topic: []const u8): !usize {
        if (_.subscribers == null) _.subscribers = ManagedVec<EventStreamSubscriber>.init(allocator);
        const subs = &_.subscribers.?;
        const idx = subs.items.len;
        try subs.push(EventStreamSubscriber{
            id: try unsafe { allocator.dupe(u8, id) },
            topic: try unsafe { allocator.dupe(u8, topic) },
            stream: EventStream.init(),
        });
        return idx;
    }

    pub fn unsubscribe(*_, allocator: std.mem.Allocator, id: []const u8): bool {
        if (_.subscribers != null) {
            const subs = &_.subscribers.?;
            for (i of 0..subs.items.len) {
                const idx = @as(usize, @intCast(i));
                if (std.mem.eql(u8, subs.items[idx].id, id)) {
                    subs.items[idx].deinit(allocator);
                    * = subs.orderedRemove(idx);
                    return true;
                }
            }
        }
        return false;
    }

    pub fn broadcast(*_, allocator: std.mem.Allocator, topic: []const u8, msg: EventStreamMessage): !usize {
        let delivered: usize = 0;
        if (_.subscribers != null) {
            const subs = &_.subscribers.?;
            for (i of 0..subs.items.len) {
                const idx = @as(usize, @intCast(i));
                if (topic.len == 0 || std.mem.eql(u8, subs.items[idx].topic, topic)) {
                    try subs.items[idx].stream.push(allocator, msg);
                    delivered += 1;
                }
            }
        }
        return delivered;
    }

    pub fn subscriberCount(topic: []const u8): usize {
        if (_.subscribers == null) return 0;
        const subs = &_.subscribers.?;
        if (topic.len == 0) return subs.items.len;
        let count: usize = 0;
        for (sub of subs.items) {
            if (std.mem.eql(u8, sub.topic, topic)) count += 1;
        }
        return count;
    }
}

/// Format an RFC 6266 `Content-Disposition` header (`attachment` or `inline`).
pub fn formatContentDisposition(
    allocator: std.mem.Allocator,
    disposition: []const u8,
    filename: ([]const u8)?,
): ![]u8 {
    const disp = if (disposition.len > 0) disposition else "attachment";
    const fname = filename orelse return try unsafe { allocator.dupe(u8, disp) };
    let escaped = OwnedBytes.init(allocator);
    for (c of fname) {
        if (c == '"' || c == '\\') try escaped.appendByte('\\');
        if (c >= 0x20 && c <= 0x7E) try escaped.appendByte(c);
    }
    return try std.fmt.allocPrint(allocator, "{s}; filename=\"{s}\"", .{ disp, escaped.items });
}

/// Format an RFC 8288 `Link` header entry (`<url>; rel="..."; as="..."`).
pub fn formatLinkHeader(
    allocator: std.mem.Allocator,
    url: []const u8,
    rel: []const u8,
    as_type: ([]const u8)?,
): ![]u8 {
    if (a := as_type) {
        if (a.len > 0) {
            return try std.fmt.allocPrint(allocator, "<{s}>; rel=\"{s}\"; as=\"{s}\"", .{ url, rel, a });
        }
    }
    return try std.fmt.allocPrint(allocator, "<{s}>; rel=\"{s}\"", .{ url, rel });
}

/// Set a `Content-Disposition: attachment; filename="..."` response header on an H3Event.
pub fn setAttachmentHeader(event: *H3Event, allocator: std.mem.Allocator, filename: []const u8): !void {
    const hdr = try formatContentDisposition(allocator, "attachment", filename);
    defer { unsafe { allocator.free(hdr); } }
    try setResponseHeader(event, allocator, "content-disposition", hdr);
}

/// Append a `Link` header entry on an H3Event (useful for Early Hints / pagination).
pub fn appendLinkHeader(event: *H3Event, allocator: std.mem.Allocator, url: []const u8, rel: []const u8, as_type: ([]const u8)?): !void {
    const hdr = try formatLinkHeader(allocator, url, rel, as_type);
    defer { unsafe { allocator.free(hdr); } }
    try appendResponseHeader(event, allocator, "link", hdr);
}

/// Simple in-memory cookie jar that captures `Set-Cookie` headers from `H3Event` responses
/// and formats a `Cookie` header for subsequent requests.
pub struct CookieJar {
    pub cookies: ManagedVec<CookiePair>? = null,

    pub static fn init(): CookieJar {
        return CookieJar{ cookies: null };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.cookies != null) {
            const cookies = &_.cookies.?;
            for (c of cookies.items) {
                unsafe { allocator.free(c.name); }
                unsafe { allocator.free(c.value); }
            }
            cookies.deinit();
            _.cookies = null;
        }
    }

    pub fn set(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        if (_.cookies == null) _.cookies = ManagedVec<CookiePair>.init(allocator);
        const cookies = &_.cookies.?;
        for (i of 0..cookies.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, cookies.items[idx].name, name)) {
                unsafe { allocator.free(cookies.items[idx].value); }
                cookies.items[idx].value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
        }
        const k = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(k); } }
        const v = try unsafe { allocator.dupe(u8, value) };
        try cookies.push(CookiePair{ name: k, value: v });
    }

    pub fn get(name: []const u8): ([]const u8)? {
        if (_.cookies != null) {
            const cookies = &_.cookies.?;
            for (c of cookies.items) {
                if (std.mem.eql(u8, c.name, name)) return c.value;
            }
        }
        return null;
    }

    pub fn captureFromEvent(*_, allocator: std.mem.Allocator, event: *const H3Event): !void {
        for (entry of event.res.headers.entries.items) {
            if (!eqIgnoreCase(entry.name, "set-cookie")) continue;
            const first_seg = if (semi := std.mem.indexOfScalar(u8, entry.value, ';')) entry.value[0..semi] else entry.value;
            const pairs = try parseCookieHeader(allocator, first_seg);
            defer freeCookiePairs(allocator, pairs);
            for (p of pairs) {
                try _.set(allocator, p.name, p.value);
            }
        }
    }

    pub fn formatCookieHeader(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        if (_.cookies != null) {
            const cookies = &_.cookies.?;
            for (i of 0..cookies.items.len) {
                const idx = @as(usize, @intCast(i));
                if (idx > 0) try out.appendSlice("; ");
                try out.appendSlice(cookies.items[idx].name);
                try out.appendByte('=');
                try out.appendSlice(cookies.items[idx].value);
            }
        }
        return try out.toOwnedSlice();
    }
}
