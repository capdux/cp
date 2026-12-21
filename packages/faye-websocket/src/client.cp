import {
    Opcode, Mask, FrameHeader, FrameBuilder, ClosePayload, WebSocketHandshake,
} from "cap:ws";
import { WsEvent, EventTarget, EventHandlerFn } from "./event.cp";
import { CONNECTING, OPEN, CLOSING, CLOSED, WebSocketError, WebSocket, WebSocketOptions } from "./api.cp";
const std = @import("std");

pub const DEFAULT_HTTP_PORT: u16 = 80;
pub const DEFAULT_HTTPS_PORT: u16 = 443;

pub struct ParsedEndpoint {
    pub secure: bool,
    pub host: []const u8,
    pub port: u16,
    pub path: []const u8,
}

pub fn parseEndpoint(url: []const u8): !ParsedEndpoint {
    let secure = false;
    let rest: []const u8 = "";
    if (std.mem.startsWith(u8, url, "wss://")) {
        secure = true;
        rest = url[6..];
    } else if (std.mem.startsWith(u8, url, "ws://")) {
        rest = url[5..];
    } else {
        return WebSocketError.InvalidUrl;
    }
    const slash = std.mem.indexOfScalar(u8, rest, '/');
    const auth = if (slash != null) rest[0..slash.?] else rest;
    const path = if (slash != null) rest[slash.?..] else "/";
    if (auth.len == 0) return WebSocketError.InvalidUrl;
    const def_port: u16 = if (secure) DEFAULT_HTTPS_PORT else DEFAULT_HTTP_PORT;
    if (colon := std.mem.lastIndexOfScalar(u8, auth, ':')) {
        const port = std.fmt.parseInt(u16, auth[colon + 1 ..], 10) catch def_port;
        return ParsedEndpoint{ .secure = secure, .host = auth[0..colon], .port = port, .path = path };
    }
    return ParsedEndpoint{ .secure = secure, .host = auth, .port = def_port, .path = path };
}

pub struct ClientOptions {
    pub subprotocol: string? = null,
    pub mask_key: [4]u8 = [0x37, 0xfa, 0x21, 0x3d],
}

pub struct Client {
    allocator: std.mem.Allocator,
    pub ws: WebSocket,
    pub url: []u8,
    pub endpoint: ParsedEndpoint,
    pub readyState: u8 = CONNECTING,
    pub statusCode: u16 = 0,
    pub protocol: []const u8 = "",
    subprotocol: string? = null,
    mask_key: [4]u8,
    client_key: [24]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    handshake_done: bool = false,

    pub static fn init(allocator: std.mem.Allocator, url: []const u8, opts: ClientOptions): !Client {
        const dup = try unsafe { allocator.dupe(u8, url) };
        errdefer { unsafe { allocator.free(dup); } }
        const ep = try parseEndpoint(dup);
        let ws = WebSocket.init(allocator, WebSocketOptions{ .subprotocol = opts.subprotocol });
        ws.client_mask = opts.mask_key;
        return Client{
            .allocator = allocator, .ws = ws, .url = dup, .endpoint = ep,
            .subprotocol = opts.subprotocol, .mask_key = opts.mask_key,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.url); }
        _.ws.deinit();
    }

    pub fn addEventListener(*_, event_type: []const u8, handler: EventHandlerFn, ctx: *anyopaque?): !void {
        try _.ws.addEventListener(event_type, handler, ctx);
    }

    pub fn start(*_): !bool {
        const key = try WebSocketHandshake.generateClientKey(&_.client_key);
        let req_buf: [1024]u8 = undefined;
        const req = try WebSocketHandshake.buildClientUpgradeRequest(&req_buf, _.endpoint.host, _.endpoint.path, key, _.subprotocol);
        try _.ws.appendRawOutput(req);
        return true;
    }

    pub fn receiveBytes(*_, data: []const u8): !void {
        try _.ws.appendRawInput(data);
        if (!_.handshake_done) {
            const items = _.ws.inputItems();
            const end_idx = std.mem.indexOf(u8, items, "\r\n\r\n") ?? return;
            const resp = WebSocketHandshake.validateServerUpgradeResponse(items[0 .. end_idx + 4], &_.client_key) catch {
                return WebSocketError.InvalidHandshake;
            };
            _.statusCode = 101;
            _.protocol = resp.protocol;
            _.handshake_done = true;
            _.ws.consumeInput(end_idx + 4);
            _.ws.markHandshakeOpen(resp.protocol);
        }
        try _.ws.parseFrames();
        _.readyState = _.ws.readyState;
    }

    pub fn sendText(*_, message: []const u8): !bool { return try _.ws.sendText(message); }
    pub fn sendBinary(*_, payload: []const u8): !bool { return try _.ws.sendBinary(payload); }
    pub fn ping(*_, message: []const u8): !bool { return try _.ws.ping(message); }
    pub fn close(*_, code: u16, reason: []const u8): !void {
        try _.ws.close(code, reason);
        _.readyState = _.ws.readyState;
    }
    pub fn takeOutput(*_, alloc: std.mem.Allocator): ![]u8 { return try _.ws.takeOutput(alloc); }
}
