import {
    Opcode, Mask, FrameHeader, FrameBuilder, ClosePayload, WebSocketHandshake,
} from "cap:ws";
import { WsEvent, EventTarget, EventHandlerFn } from "./event.cp";
const std = @import("std");

pub const CONNECTING: u8 = 0;
pub const OPEN: u8 = 1;
pub const CLOSING: u8 = 2;
pub const CLOSED: u8 = 3;
pub const CLOSE_TIMEOUT: u64 = 30000;

pub error WebSocketError {
    InvalidCloseCode,
    InvalidUrl,
    InvalidHandshake,
    OutOfMemory,
}

pub struct WebSocketOptions {
    pub max_length: usize = 0x3ffffff,
    pub subprotocol: string? = null,
    pub ping_interval_s: u32 = 0,
}

pub fn validateCloseCode(code: u16): !void {
    if (code != 1000 and (code < 3000 or code > 4999)) {
        return WebSocketError.InvalidCloseCode;
    }
}

pub fn isWebSocket(raw_http: []const u8): bool {
    * = WebSocketHandshake.validateClientUpgradeRequest(raw_http) catch return false;
    return true;
}

pub struct WebSocket {
    allocator: std.mem.Allocator,
    pub target: EventTarget,
    pub readyState: u8 = CONNECTING,
    pub readable: bool = true,
    pub writable: bool = true,
    pub paused: bool = false,
    pub bufferedAmount: usize = 0,
    pub protocol: []const u8 = "",
    pub url: []const u8 = "",
    pub version: []const u8 = "hybi-13",
    pub ping_interval_s: u32 = 0,
    pub ping_id: u64 = 0,
    pub client_mask: ([4]u8)? = null,
    subprotocol: string? = null,
    handshake_done: bool = false,
    close_code: u16 = 1006,
    close_reason: []const u8 = "",
    in_buf: std.ArrayListUnmanaged(u8),
    out_buf: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator, opts: WebSocketOptions): WebSocket {
        return WebSocket{
            .allocator = allocator,
            .target = EventTarget.init(allocator),
            .ping_interval_s = opts.ping_interval_s,
            .subprotocol = opts.subprotocol,
            .in_buf = .empty,
            .out_buf = .empty,
        };
    }

    pub fn deinit(*_) {
        _.in_buf.deinit(_.allocator);
        _.out_buf.deinit(_.allocator);
        _.target.deinit();
    }

    pub fn addEventListener(*_, event_type: []const u8, handler: EventHandlerFn, ctx: *anyopaque?): !void {
        try _.target.addEventListener(event_type, handler, ctx);
    }

    pub fn removeEventListener(*_, event_type: []const u8, handler: EventHandlerFn) {
        _.target.removeEventListener(event_type, handler);
    }

    pub fn receiveBytes(*_, data: []const u8): !void {
        try _.in_buf.appendSlice(_.allocator, data);
        if (!_.handshake_done) {
            const end_idx = std.mem.indexOf(u8, _.in_buf.items, "\r\n\r\n") ?? return;
            const req = WebSocketHandshake.validateClientUpgradeRequest(_.in_buf.items[0 .. end_idx + 4]) catch {
                _.emitError("Invalid WebSocket upgrade request");
                return WebSocketError.InvalidHandshake;
            };
            let resp_buf: [512]u8 = undefined;
            const resp = try WebSocketHandshake.buildServerUpgradeResponse(&resp_buf, req.key, _.subprotocol);
            try _.out_buf.appendSlice(_.allocator, resp);
            _.handshake_done = true;
            if (proto := _.subprotocol) _.protocol = proto;
            const consumed = end_idx + 4;
            const rem = _.in_buf.items.len - consumed;
            if (rem > 0) std.mem.copyForwards(u8, _.in_buf.items[0..rem], _.in_buf.items[consumed..]);
            _.in_buf.items.len = rem;
            _.handleOpen();
        }
        try _.parseFrames();
    }

    pub fn appendRawOutput(*_, bytes: []const u8): !void { try _.out_buf.appendSlice(_.allocator, bytes); }
    pub fn appendRawInput(*_, bytes: []const u8): !void { try _.in_buf.appendSlice(_.allocator, bytes); }
    pub fn inputItems(): []const u8 { return _.in_buf.items; }
    pub fn consumeInput(*_, n: usize) {
        const rem = _.in_buf.items.len - n;
        if (rem > 0) std.mem.copyForwards(u8, _.in_buf.items[0..rem], _.in_buf.items[n..]);
        _.in_buf.items.len = rem;
    }
    pub fn markHandshakeOpen(*_, proto: []const u8) {
        _.handshake_done = true;
        _.protocol = proto;
        _.handleOpen();
    }

    pub fn parseFrames(*_): !void {
        while (_.in_buf.items.len >= 2) {
            const hdr = FrameHeader.decode(_.in_buf.items) catch return;
            const total = hdr.header_len + @as(usize, @intCast(hdr.payload_len));
            if (_.in_buf.items.len < total) return;
            const payload_raw = try unsafe { _.allocator.dupe(u8, _.in_buf.items[hdr.header_len..total]) };
            defer { unsafe { _.allocator.free(payload_raw); } }
            if (hdr.masked) Mask.apply(payload_raw, hdr.mask_key);
            const rem = _.in_buf.items.len - total;
            if (rem > 0) std.mem.copyForwards(u8, _.in_buf.items[0..rem], _.in_buf.items[total..]);
            _.in_buf.items.len = rem;

            if (hdr.opcode == Opcode.Text) {
                _.handleMessage(payload_raw, false);
            } else if (hdr.opcode == Opcode.Binary) {
                _.handleMessage(payload_raw, true);
            } else if (hdr.opcode == Opcode.Ping) {
                try _.appendFrame(Opcode.Pong, payload_raw, null);
            } else if (hdr.opcode == Opcode.Close) {
                let code: u16 = 1000;
                let reason: []const u8 = "";
                if (payload_raw.len >= 2) {
                    const cp = ClosePayload.parse(payload_raw) catch ClosePayload{ .code = 1000, .reason = "" };
                    code = cp.code;
                    reason = cp.reason;
                }
                _.beginClose(reason, code);
            }
        }
    }

    fn appendFrame(*_, op: Opcode, payload: []const u8, mask_key: ([4]u8)?): !void {
        const cap_needed = payload.len + 16;
        const tmp = try unsafe { _.allocator.alloc(u8, cap_needed) };
        defer { unsafe { _.allocator.free(tmp); } }
        const n = try FrameBuilder.build(tmp, op, payload, mask_key);
        try _.out_buf.appendSlice(_.allocator, tmp[0..n]);
    }

    pub fn sendText(*_, message: []const u8): !bool {
        if (_.readyState > OPEN) return false;
        try _.appendFrame(Opcode.Text, message, _.client_mask);
        return true;
    }

    pub fn sendBinary(*_, payload: []const u8): !bool {
        if (_.readyState > OPEN) return false;
        try _.appendFrame(Opcode.Binary, payload, _.client_mask);
        return true;
    }

    pub fn write(*_, data: []const u8): !bool { return try _.sendText(data); }
    pub fn end(*_, data: string?): !void { if (msg := data) * = try _.sendText(msg); try _.close(1000, ""); }
    pub fn ping(*_, message: []const u8): !bool {
        if (_.readyState > OPEN) return false;
        _.ping_id += 1;
        try _.appendFrame(Opcode.Ping, message, _.client_mask);
        return true;
    }
    pub fn pause(*_) { _.paused = true; }
    pub fn resumeStream(*_) { _.paused = false; }

    pub fn close(*_, code: u16, reason: []const u8): !void {
        try validateCloseCode(code);
        if (_.readyState != CLOSED) _.readyState = CLOSING;
        _.close_code = code;
        _.close_reason = reason;
        let tmp: [256]u8 = undefined;
        const n = try FrameBuilder.buildCloseCode(&tmp, code, reason, _.client_mask);
        try _.out_buf.appendSlice(_.allocator, tmp[0..n]);
    }

    pub fn takeOutput(*_, alloc: std.mem.Allocator): ![]u8 {
        const out = try unsafe { alloc.dupe(u8, _.out_buf.items) };
        _.out_buf.clearRetainingCapacity();
        return out;
    }

    fn handleOpen(*_) {
        if (_.readyState != CONNECTING) return;
        _.readyState = OPEN;
        let ev = WsEvent.init("open");
        _.target.dispatchEvent(&ev);
    }

    fn handleMessage(*_, data: []const u8, is_binary: bool) {
        if (_.readyState > OPEN) return;
        let ev = WsEvent.init("message");
        ev.data = data;
        ev.is_binary = is_binary;
        _.target.dispatchEvent(&ev);
    }

    fn emitError(*_, message: []const u8) {
        if (_.readyState >= CLOSING) return;
        let ev = WsEvent.init("error");
        ev.message = message;
        _.target.dispatchEvent(&ev);
    }

    pub fn beginClose(*_, reason: []const u8, code: u16) {
        if (_.readyState == CLOSED) return;
        _.readyState = CLOSING;
        _.close_code = code;
        _.close_reason = reason;
        _.finalizeClose();
    }

    pub fn finalizeClose(*_) {
        if (_.readyState == CLOSED) return;
        _.readyState = CLOSED;
        _.readable = false;
        _.writable = false;
        let ev = WsEvent.init("close");
        ev.code = _.close_code;
        ev.reason = _.close_reason;
        _.target.dispatchEvent(&ev);
    }
}
