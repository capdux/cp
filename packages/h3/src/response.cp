import { eqIgnoreCase } from "cap:ascii";
import { ServerResponse, statusTextFor } from "../../srvx/src/index.cp";
import { H3Event, setResponseStatus, setResponseHeader, defaultContentType } from "./event.cp";
import { H3Error, sanitizeStatusCode } from "./error.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct EventStreamMessage {
    pub id: []const u8 = "",
    pub event_name: []const u8 = "",
    pub data: []const u8 = "",
    pub retry: u64? = null,
}

pub struct EventStream {
    pub buffer: OwnedBytes? = null,
    pub closed: bool = false,

    pub static fn init(): EventStream {
        return EventStream{
            buffer: null,
            closed: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        if (_.buffer != null) {
            const buf = &_.buffer.?;
            buf.deinit();
            _.buffer = null;
        }
    }

    pub fn push(*_, allocator: std.mem.Allocator, msg: EventStreamMessage): !void {
        if (_.closed) return;
        if (_.buffer == null) _.buffer = OwnedBytes.init(allocator);
        const buf = &_.buffer.?;
        if (msg.id.len > 0) {
            try buf.appendSlice("id: ");
            try buf.appendSlice(msg.id);
            try buf.appendByte('\n');
        }
        if (msg.event_name.len > 0) {
            try buf.appendSlice("event: ");
            try buf.appendSlice(msg.event_name);
            try buf.appendByte('\n');
        }
        if (r := msg.retry) {
            try buf.appendFmt("retry: {d}\n", .{r});
        }
        let it = std.mem.splitScalar(u8, msg.data, '\n');
        while (line := it.next()) {
            try buf.appendSlice("data: ");
            try buf.appendSlice(line);
            try buf.appendByte('\n');
        }
        try buf.appendByte('\n');
    }

    pub fn pushText(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        try _.push(allocator, EventStreamMessage{ data: data });
    }

    pub fn pushComment(*_, allocator: std.mem.Allocator, comment: []const u8): !void {
        if (_.closed) return;
        if (_.buffer == null) _.buffer = OwnedBytes.init(allocator);
        const buf = &_.buffer.?;
        try buf.appendSlice(": ");
        try buf.appendSlice(comment);
        try buf.appendSlice("\n\n");
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn flushToEvent(*_, event: *H3Event, allocator: std.mem.Allocator): !void {
        try event.res.headers.set(allocator, "content-type", "text/event-stream; charset=utf-8");
        try event.res.headers.set(allocator, "cache-control", "no-cache");
        try event.res.headers.set(allocator, "connection", "keep-alive");
        if (_.buffer != null) {
            const buf = &_.buffer.?;
            try event.setBody(allocator, buf.items);
        } else {
            try event.setBody(allocator, "");
        }
    }
}

pub fn createEventStream(event: *H3Event, allocator: std.mem.Allocator): !EventStream {
    try event.res.headers.set(allocator, "content-type", "text/event-stream; charset=utf-8");
    try event.res.headers.set(allocator, "cache-control", "no-cache");
    return EventStream.init();
}

pub fn sendNoContent(event: *H3Event, allocator: std.mem.Allocator, code: u16): !void {
    const status = if (code == 0) @as(u16, 204) else sanitizeStatusCode(code, 204);
    try setResponseStatus(event, allocator, status, null);
    try event.setBody(allocator, "");
}

pub fn sendRedirect(event: *H3Event, allocator: std.mem.Allocator, location: []const u8, code: u16): !void {
    const status = if (code == 0) @as(u16, 302) else sanitizeStatusCode(code, 302);
    try setResponseStatus(event, allocator, status, null);
    try setResponseHeader(event, allocator, "location", location);
    try setResponseHeader(event, allocator, "content-type", "text/html; charset=utf-8");
    const html = try std.fmt.allocPrint(allocator, "<!DOCTYPE html><html><head><meta http-equiv=\"refresh\" content=\"0; url={s}\"></head></html>", .{location});
    defer { unsafe { allocator.free(html); } }
    try event.setBody(allocator, html);
}

pub fn sendHtml(event: *H3Event, allocator: std.mem.Allocator, html: []const u8, status: u16): !void {
    if (status > 0) try setResponseStatus(event, allocator, status, null);
    try setResponseHeader(event, allocator, "content-type", "text/html; charset=utf-8");
    try event.setBody(allocator, html);
}

pub fn sendJson(event: *H3Event, allocator: std.mem.Allocator, json_body: []const u8, status: u16): !void {
    if (status > 0) try setResponseStatus(event, allocator, status, null);
    try setResponseHeader(event, allocator, "content-type", "application/json; charset=utf-8");
    try event.setBody(allocator, json_body);
}

pub fn sendText(event: *H3Event, allocator: std.mem.Allocator, text_body: []const u8, status: u16): !void {
    if (status > 0) try setResponseStatus(event, allocator, status, null);
    try defaultContentType(event, allocator, "text/plain; charset=utf-8");
    try event.setBody(allocator, text_body);
}

pub fn sendError(event: *H3Event, allocator: std.mem.Allocator, err_val: *const H3Error): !void {
    try setResponseStatus(event, allocator, err_val.status, err_val.status_text);
    try setResponseHeader(event, allocator, "content-type", "application/json; charset=utf-8");
    const json = try err_val.toJson(allocator);
    defer { unsafe { allocator.free(json); } }
    try event.setBody(allocator, json);
}

pub fn sendWebResponse(event: *H3Event, allocator: std.mem.Allocator, resp: *const ServerResponse): !void {
    try setResponseStatus(event, allocator, resp.status, if (resp.status_text.len > 0) resp.status_text else null);
    for (p of resp.headers.entries.items) {
        try event.res.headers.set(allocator, p.name, p.value);
    }
    try event.setBody(allocator, resp.body);
}

pub fn sendIterable(event: *H3Event, allocator: std.mem.Allocator, chunks: []const []const u8): !void {
    let out = OwnedBytes.init(allocator);
    for (ch of chunks) {
        try out.appendSlice(ch);
    }
    try event.setBody(allocator, out.items);
}

pub fn mimeTypeForExt(ext: []const u8): []const u8 {
    if (eqIgnoreCase(ext, ".html") || eqIgnoreCase(ext, ".htm")) return "text/html; charset=utf-8";
    if (eqIgnoreCase(ext, ".css")) return "text/css; charset=utf-8";
    if (eqIgnoreCase(ext, ".js") || eqIgnoreCase(ext, ".mjs")) return "application/javascript; charset=utf-8";
    if (eqIgnoreCase(ext, ".json")) return "application/json; charset=utf-8";
    if (eqIgnoreCase(ext, ".txt")) return "text/plain; charset=utf-8";
    if (eqIgnoreCase(ext, ".xml")) return "application/xml; charset=utf-8";
    if (eqIgnoreCase(ext, ".svg")) return "image/svg+xml";
    if (eqIgnoreCase(ext, ".png")) return "image/png";
    if (eqIgnoreCase(ext, ".jpg") || eqIgnoreCase(ext, ".jpeg")) return "image/jpeg";
    if (eqIgnoreCase(ext, ".gif")) return "image/gif";
    if (eqIgnoreCase(ext, ".webp")) return "image/webp";
    if (eqIgnoreCase(ext, ".ico")) return "image/x-icon";
    if (eqIgnoreCase(ext, ".wasm")) return "application/wasm";
    if (eqIgnoreCase(ext, ".pdf")) return "application/pdf";
    if (eqIgnoreCase(ext, ".woff2")) return "font/woff2";
    if (eqIgnoreCase(ext, ".woff")) return "font/woff";
    return "application/octet-stream";
}

pub struct StaticAssetMeta {
    pub content_type: []const u8 = "application/octet-stream",
    pub etag: []const u8 = "",
    pub mtime: i64 = 0,
    pub size: usize = 0,
    pub content: []const u8 = "",
}

pub fn serveStaticAsset(event: *H3Event, allocator: std.mem.Allocator, asset: StaticAssetMeta): !bool {
    if (!eqIgnoreCase(event.req.method, "GET") && !eqIgnoreCase(event.req.method, "HEAD")) {
        return false;
    }
    if (asset.etag.len > 0) {
        try setResponseHeader(event, allocator, "etag", asset.etag);
        if (inm := event.req.headers.get("if-none-match")) {
            if (std.mem.eql(u8, inm, asset.etag)) {
                try sendNoContent(event, allocator, 304);
                return true;
            }
        }
    }
    try setResponseHeader(event, allocator, "content-type", asset.content_type);
    const cl = try std.fmt.allocPrint(allocator, "{d}", .{asset.content.len});
    defer { unsafe { allocator.free(cl); } }
    try setResponseHeader(event, allocator, "content-length", cl);
    if (eqIgnoreCase(event.req.method, "HEAD")) {
        try event.setBody(allocator, "");
    } else {
        try event.setBody(allocator, asset.content);
    }
    return true;
}
