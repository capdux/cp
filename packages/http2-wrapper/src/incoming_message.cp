const std = @import("std");
import { HeaderMap, ProxySocketHandle } from "./utils.cp";

pub fn defaultStatusMessage(code: u16): []const u8 {
    return switch (code) {
        100 => "Continue",
        101 => "Switching Protocols",
        200 => "OK",
        201 => "Created",
        202 => "Accepted",
        204 => "No Content",
        206 => "Partial Content",
        301 => "Moved Permanently",
        302 => "Found",
        304 => "Not Modified",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        407 => "Proxy Authentication Required",
        408 => "Request Timeout",
        409 => "Conflict",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        else => "",
    };
}

pub struct IncomingMessage {
    pub status_code: u16 = 200,
    pub status_message: []const u8 = "OK",
    pub http_version: []const u8 = "2.0",
    pub http_version_major: u8 = 2,
    pub http_version_minor: u8 = 0,
    pub complete: bool = false,
    pub aborted: bool = false,
    pub destroyed: bool = false,
    pub dumped: bool = false,
    pub high_water_mark: usize = 16384,
    pub timeout_ms: u64 = 0,
    pub headers: HeaderMap = HeaderMap{},
    pub trailers: HeaderMap = HeaderMap{},
    pub raw_headers: std.ArrayList([]const u8) = .empty,
    pub raw_trailers: std.ArrayList([]const u8) = .empty,
    pub body: std.ArrayList(u8) = .empty,
    pub read_offset: usize = 0,
    pub socket: ProxySocketHandle = ProxySocketHandle{},

    pub static fn init(socket: ProxySocketHandle, high_water_mark: usize): IncomingMessage {
        return IncomingMessage{
            socket: socket,
            high_water_mark: if (high_water_mark == 0) 16384 else high_water_mark,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.headers.deinit(allocator);
        _.trailers.deinit(allocator);
        for (s of _.raw_headers.items) unsafe { allocator.free(s); }
        _.raw_headers.deinit(allocator);
        for (s of _.raw_trailers.items) unsafe { allocator.free(s); }
        _.raw_trailers.deinit(allocator);
        _.body.deinit(allocator);
    }

    pub fn setStatus(*_, code: u16) {
        _.status_code = code;
        _.status_message = defaultStatusMessage(code);
    }

    pub fn addHeader(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        try _.raw_headers.append(allocator, try unsafe { allocator.dupe(u8, name) });
        try _.raw_headers.append(allocator, try unsafe { allocator.dupe(u8, value) });
        if (std.mem.eql(u8, name, ":status")) {
            const parsed = std.fmt.parseInt(u16, value, 10) catch 200;
            _.setStatus(parsed);
            return;
        }
        try _.headers.setRaw(allocator, name, value);
    }

    pub fn addTrailer(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        try _.raw_trailers.append(allocator, try unsafe { allocator.dupe(u8, name) });
        try _.raw_trailers.append(allocator, try unsafe { allocator.dupe(u8, value) });
        try _.trailers.setRaw(allocator, name, value);
    }

    pub fn pushBody(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (_.destroyed || _.dumped) return;
        try _.body.appendSlice(allocator, chunk);
    }

    pub fn finish(*_) {
        _.complete = true;
    }

    pub fn read(*_, max_len: usize): []const u8 {
        if (_.read_offset >= _.body.items.len) return "";
        const avail = _.body.items.len - _.read_offset;
        const n = if (max_len == 0) avail else @min(avail, max_len);
        const slice = _.body.items[_.read_offset .. _.read_offset + n];
        _.read_offset += n;
        return slice;
    }

    pub fn readAll(): []const u8 {
        return _.body.items;
    }

    pub fn setTimeout(*_, ms: u64) {
        _.timeout_ms = ms;
        _.socket.timeout_ms = ms;
    }

    pub fn dump(*_) {
        _.dumped = true;
        _.read_offset = _.body.items.len;
    }

    pub fn destroy(*_) {
        if (!_.complete) _.aborted = true;
        _.destroyed = true;
        _.socket.destroyed = true;
    }
}
