// Source: npm/http-deceiver@1.2.7 (https://github.com/indutny/http-deceiver, MIT) | Upstream LOC: 250 -> CP LOC: 278 (111.2%)
const std = @import("std");
import { eqIgnoreCase, isAlnum } from "cap:ascii";

pub const ParserMode = enum {
    rusty,
    old,
    normal,
    modern,
};

pub const HTTP_METHODS: [33][]const u8 = [
    "DELETE", "GET", "HEAD", "POST", "PUT",
    "CONNECT", "OPTIONS", "TRACE",
    "COPY", "LOCK", "MKCOL", "MOVE", "PROPFIND", "PROPPATCH", "SEARCH", "UNLOCK",
    "BIND", "REBIND", "UNBIND", "ACL",
    "REPORT", "MKACTIVITY", "CHECKOUT", "MERGE",
    "M-SEARCH", "NOTIFY", "SUBSCRIBE", "UNSUBSCRIBE",
    "PATCH", "PURGE", "MKCALENDAR", "LINK", "UNLINK",
];

pub fn methodToCode(method: []const u8): u8? {
    for (i of 0..HTTP_METHODS.len) {
        if (std.mem.eql(u8, HTTP_METHODS[i], method)) return @intCast(i);
    }
    return null;
}

pub fn codeToMethod(code: u8): ([]const u8)? {
    if (code < HTTP_METHODS.len) return HTTP_METHODS[code];
    return null;
}

pub struct HeaderPair {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct DeceiverOptions {
    pub is_client: bool = false,
    pub mode: ParserMode = .modern,
    pub chunked: bool = false,
}

pub struct RequestInfo {
    pub method: []const u8 = "GET",
    pub path: []const u8 = "/",
    pub headers: []const HeaderPair = &.{},
}

pub struct ResponseInfo {
    pub status: u16 = 200,
    pub reason: []const u8 = "",
    pub path: []const u8 = "",
    pub headers: []const HeaderPair = &.{},
}

pub struct HeadersCompleteEvent {
    pub version_major: u8 = 1,
    pub version_minor: u8 = 1,
    pub method_code: u8? = null,
    pub method_name: []const u8 = "",
    pub url: []const u8 = "",
    pub status_code: u16 = 0,
    pub status_message: []const u8 = "",
    pub upgrade: bool = false,
    pub should_keep_alive: bool = true,
    pub header_count: usize = 0,
}

pub const HttpEventKind = enum {
    headers_complete,
    body,
    message_complete,
    empty_data,
};

pub struct HttpEvent {
    pub kind: HttpEventKind,
    pub headers_info: HeadersCompleteEvent = HeadersCompleteEvent {},
    pub body_offset: usize = 0,
    pub body_len: usize = 0,
}

fn isWordChar(c: u8): bool {
    return isAlnum(c) || c == '_';
}

pub fn containsUpgradeToken(val: []const u8): bool {
    const needle = "upgrade";
    if (val.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= val.len) : (i += 1) {
        if (eqIgnoreCase(val[i .. i + needle.len], needle)) {
            const left_ok = (i == 0) || !isWordChar(val[i - 1]);
            const right_ok = (i + needle.len == val.len) || !isWordChar(val[i + needle.len]);
            if (left_ok && right_ok) return true;
        }
    }
    return false;
}

pub fn isUpgradeRequest(method: []const u8, headers: []const HeaderPair): bool {
    if (std.mem.eql(u8, method, "CONNECT")) return true;
    for (h of headers) {
        if (eqIgnoreCase(h.name, "upgrade") && h.value.len > 0) return true;
        if (eqIgnoreCase(h.name, "connection") && containsUpgradeToken(h.value)) return true;
    }
    return false;
}

pub fn toHeaderList(allocator: std.mem.Allocator, headers: []const HeaderPair): ![]const []const u8 {
    let out = try unsafe { allocator.alloc([]const u8, headers.len * 2) };
    for (i of 0..headers.len) {
        out[i * 2] = headers[i].name;
        out[i * 2 + 1] = headers[i].value;
    }
    return out;
}

pub struct Deceiver {
    pub allocator: std.mem.Allocator,
    pub options: DeceiverOptions,
    pub is_client: bool,
    pub skipping_execute: bool = false,
    pub active: bool = false,
    events_list: std.ArrayListUnmanaged(HttpEvent) = .empty,
    body_buf: std.ArrayListUnmanaged(u8) = .empty,
    wire_buf: std.ArrayListUnmanaged(u8) = .empty,

    pub static fn create(allocator: std.mem.Allocator, options: DeceiverOptions): Deceiver {
        return Deceiver {
            allocator: allocator,
            options: options,
            is_client: options.is_client,
            skipping_execute: false,
            active: false,
            events_list: .empty,
            body_buf: .empty,
            wire_buf: .empty,
        };
    }

    pub fn emitRequest(*_, req: RequestInfo): !void {
        _.active = true;
        _.skipping_execute = true;
        const upg = isUpgradeRequest(req.method, req.headers);
        const mcode = methodToCode(req.method);
        try _.events_list.append(_.allocator, HttpEvent {
            kind: .headers_complete,
            headers_info: HeadersCompleteEvent {
                version_major: 1,
                version_minor: 1,
                method_code: mcode,
                method_name: req.method,
                url: req.path,
                status_code: 0,
                status_message: "",
                upgrade: upg,
                should_keep_alive: true,
                header_count: req.headers.len,
            },
        });
        try _.wire_buf.appendSlice(_.allocator, req.method);
        try _.wire_buf.append(_.allocator, ' ');
        try _.wire_buf.appendSlice(_.allocator, req.path);
        try _.wire_buf.appendSlice(_.allocator, " HTTP/1.1\r\n");
        for (h of req.headers) {
            try _.wire_buf.appendSlice(_.allocator, h.name);
            try _.wire_buf.appendSlice(_.allocator, ": ");
            try _.wire_buf.appendSlice(_.allocator, h.value);
            try _.wire_buf.appendSlice(_.allocator, "\r\n");
        }
        try _.wire_buf.appendSlice(_.allocator, "\r\n");
        try _.emitEmpty();
    }

    pub fn emitResponse(*_, res: ResponseInfo): !void {
        _.active = true;
        _.skipping_execute = true;
        const upg = isUpgradeRequest("", res.headers);
        try _.events_list.append(_.allocator, HttpEvent {
            kind: .headers_complete,
            headers_info: HeadersCompleteEvent {
                version_major: 1,
                version_minor: 1,
                method_code: null,
                method_name: "",
                url: res.path,
                status_code: res.status,
                status_message: res.reason,
                upgrade: upg,
                should_keep_alive: true,
                header_count: res.headers.len,
            },
        });
        let status_buf: [16]u8 = undefined;
        const status_str = try std.fmt.bufPrint(&status_buf, "{d}", .{res.status});
        try _.wire_buf.appendSlice(_.allocator, "HTTP/1.1 ");
        try _.wire_buf.appendSlice(_.allocator, status_str);
        try _.wire_buf.append(_.allocator, ' ');
        try _.wire_buf.appendSlice(_.allocator, res.reason);
        try _.wire_buf.appendSlice(_.allocator, "\r\n");
        for (h of res.headers) {
            try _.wire_buf.appendSlice(_.allocator, h.name);
            try _.wire_buf.appendSlice(_.allocator, ": ");
            try _.wire_buf.appendSlice(_.allocator, h.value);
            try _.wire_buf.appendSlice(_.allocator, "\r\n");
        }
        try _.wire_buf.appendSlice(_.allocator, "\r\n");
        try _.emitEmpty();
    }

    pub fn emitBody(*_, chunk: []const u8): !void {
        if (!_.active) return error.NoParserPresent;
        const offset = _.body_buf.items.len;
        try _.body_buf.appendSlice(_.allocator, chunk);
        try _.events_list.append(_.allocator, HttpEvent {
            kind: .body,
            body_offset: offset,
            body_len: chunk.len,
        });
        if (_.options.chunked) {
            if (chunk.len > 0) {
                let hex_buf: [32]u8 = undefined;
                const hex_str = try std.fmt.bufPrint(&hex_buf, "{x}\r\n", .{chunk.len});
                try _.wire_buf.appendSlice(_.allocator, hex_str);
                try _.wire_buf.appendSlice(_.allocator, chunk);
                try _.wire_buf.appendSlice(_.allocator, "\r\n");
            }
        } else {
            try _.wire_buf.appendSlice(_.allocator, chunk);
        }
    }

    pub fn emitEmpty(*_): !void {
        try _.events_list.append(_.allocator, HttpEvent { kind: .empty_data });
    }

    pub fn emitMessageComplete(*_): !void {
        if (!_.active) return error.NoParserPresent;
        if (_.options.chunked) {
            try _.wire_buf.appendSlice(_.allocator, "0\r\n\r\n");
        }
        try _.events_list.append(_.allocator, HttpEvent { kind: .message_complete });
        _.skipping_execute = false;
        _.active = false;
    }

    pub fn execute(*_, data: []const u8, start: usize, len: usize): !usize {
        const end = if (start + len <= data.len) start + len else data.len;
        const slice = if (start <= end) data[start..end] else "";
        try _.emitBody(slice);
        return slice.len;
    }

    pub fn finish(*_): !void {
        try _.emitMessageComplete();
    }

    pub fn wireBytes(): []const u8 { return _.wire_buf.items; }
    pub fn bodyBytes(): []const u8 { return _.body_buf.items; }
    pub fn events(): []const HttpEvent { return _.events_list.items; }

    pub fn reset(*_) {
        _.events_list.clearRetainingCapacity();
        _.body_buf.clearRetainingCapacity();
        _.wire_buf.clearRetainingCapacity();
        _.skipping_execute = false;
        _.active = false;
    }

    pub fn deinit(*_) {
        _.events_list.deinit(_.allocator);
        _.body_buf.deinit(_.allocator);
        _.wire_buf.deinit(_.allocator);
    }
}
