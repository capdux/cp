// packages/engine.io/src/transports.cp
// Server-side Engine.IO transports: Polling, JSONP, WebSocket, WebTransport,
// and uWebSockets (uWS) Polling & WebSocket transports.

import {
    Packet,
    PacketType,
    encodePacket,
    encodePayload,
    decodePayload,
    freePackets,
} from "engine.io-parser";
import {
    encodePacketV3,
    encodePayloadV3,
    decodePayloadV3,
    decodePayloadAsBinaryV3,
} from "./parser_v3.cp";
import { ServerRequest, ServerResponse } from "./contrib.cp";
import { ServerTransport, ServerTransportKind } from "./transport.cp";

const std = @import("std");

pub struct ServerPolling {
    base: ServerTransport,
    has_poll_req: bool = false,
    has_data_req: bool = false,
    should_close: bool = false,
    is_jsonp: bool = false,
    jsonp_head: ([]u8)? = null,
    is_uws: bool = false,

    pub static fn init(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerPolling {
        return .{
            base: ServerTransport.init(alloc, .polling, protocol, max_http_buf),
            has_poll_req: false,
            has_data_req: false,
            should_close: false,
            is_jsonp: false,
            jsonp_head: null,
            is_uws: false,
        };
    }

    pub static fn initJsonp(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize, j_index: []const u8): !ServerPolling {
        let p = ServerPolling.init(alloc, protocol, max_http_buf);
        p.base.kind = .jsonp;
        p.is_jsonp = true;
        // Validate numeric j index to prevent XSS injection
        for (c of j_index) {
            if (c < '0' or c > '9') return error.InvalidJsonpIndex;
        }
        let head: std.ArrayList(u8) = .empty;
        errdefer head.deinit(alloc);
        try head.appendSlice(alloc, "___eio[");
        try head.appendSlice(alloc, j_index);
        try head.appendSlice(alloc, "](\"");
        p.jsonp_head = try head.toOwnedSlice(alloc);
        return p;
    }

    pub static fn initUws(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerPolling {
        let p = ServerPolling.init(alloc, protocol, max_http_buf);
        p.base.kind = .uws_polling;
        p.is_uws = true;
        return p;
    }

    pub fn deinit(*_) {
        if (h := _.jsonp_head) _.base.alloc.free(h);
        _.base.deinit();
    }

    pub fn onRequest(*_, req: *ServerRequest, res: *ServerResponse): !void {
        if (std.mem.eql(u8, req.method, "GET")) {
            try _.onPollRequest(req, res);
        } else if (std.mem.eql(u8, req.method, "POST")) {
            try _.onDataRequest(req, res);
        } else {
            res.writeHead(500);
            try res.end("");
        }
    }

    pub fn onPollRequest(*_, req: *ServerRequest, res: *ServerResponse): !void {
        * = req;
        if (_.has_poll_req) {
            try _.base.onError("overlap from client", "polling GET overlap");
            res.writeHead(500);
            try res.end("");
            return;
        }
        _.has_poll_req = true;
        _.base.writable = true;
        try _.base.emitEvent(.drain, .noop, "", "");
        if (_.base.writable and _.should_close) {
            const noop_pkt: [1]Packet = [.{ packetType: .noop, data: .none, owned: false }];
            try _.writePackets(noop_pkt[0..], res);
        }
    }

    pub fn onDataRequest(*_, req: *ServerRequest, res: *ServerResponse): !void {
        if (_.has_data_req) {
            try _.base.onError("data request overlap from client", "polling POST overlap");
            res.writeHead(500);
            try res.end("");
            return;
        }
        _.has_data_req = true;
        defer _.has_data_req = false;

        if (req.body.len > _.base.maxHttpBufferSize) {
            res.writeHead(413);
            try res.end("Payload Too Large");
            try _.base.onError("payload too large", "maxHttpBufferSize exceeded");
            return;
        }

        const ct = req.getHeader("content-type") orelse "";
        const is_binary = std.mem.eql(u8, ct, "application/octet-stream");
        try _.onDataPayload(req.body, is_binary);

        try res.setHeader("Content-Type", "text/html");
        try res.setHeader("Content-Length", "2");
        res.writeHead(200);
        try res.end("ok");
    }

    pub fn onDataPayload(*_, payload: []const u8, is_binary: bool): !void {
        if (_.base.protocol == 3) {
            const packets = if (is_binary)
                try decodePayloadAsBinaryV3(_.base.alloc, payload)
            else
                try decodePayloadV3(_.base.alloc, payload);
            defer freePackets(_.base.alloc, packets);
            for (pkt of packets) {
                if (pkt.packetType == .close) {
                    try _.base.onClose();
                    return;
                }
                try _.base.onPacket(pkt);
            }
        } else {
            const packets = try decodePayload(_.base.alloc, payload, .nodebuffer);
            defer freePackets(_.base.alloc, packets);
            for (pkt of packets) {
                if (pkt.packetType == .close) {
                    try _.base.onClose();
                    return;
                }
                try _.base.onPacket(pkt);
            }
        }
    }

    pub fn writePackets(*_, packets: []const Packet, res: *ServerResponse): !void {
        _.base.writable = false;
        let wire: []u8 = undefined;
        let is_binary = false;

        if (_.base.protocol == 3) {
            let enc = try encodePayloadV3(_.base.alloc, packets, _.base.supportsBinary);
            switch (enc) {
                .text => |t| {
                    wire = t;
                    is_binary = false;
                },
                .binary => |b| {
                    wire = b;
                    is_binary = true;
                },
            }
        } else {
            wire = try encodePayload(_.base.alloc, packets);
            is_binary = false;
        }
        defer _.base.alloc.free(wire);

        if (_.is_jsonp) {
            const wrapped = try _.wrapJsonp(wire);
            defer _.base.alloc.free(wrapped);
            try res.setHeader("Content-Type", "text/javascript; charset=UTF-8");
            try res.setHeader("X-XSS-Protection", "0");
            res.writeHead(200);
            try res.end(wrapped);
            try _.base.sent_frames.append(_.base.alloc, try _.base.alloc.dupe(u8, wrapped));
        } else {
            const ct = if (is_binary) "application/octet-stream" else "text/plain; charset=UTF-8";
            try res.setHeader("Content-Type", ct);
            res.writeHead(200);
            try res.end(wire);
            try _.base.sent_frames.append(_.base.alloc, try _.base.alloc.dupe(u8, wire));
        }

        _.has_poll_req = false;
        if (_.should_close) {
            _.should_close = false;
            try _.base.onClose();
        }
    }

    pub fn wrapJsonp(raw: []const u8): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.base.alloc);
        if (h := _.jsonp_head) {
            try out.appendSlice(_.base.alloc, h);
        } else {
            try out.appendSlice(_.base.alloc, "___eio[0](\"");
        }
        for (c of raw) {
            if (c == '\\') {
                try out.appendSlice(_.base.alloc, "\\\\");
            } else if (c == '"') {
                try out.appendSlice(_.base.alloc, "\\\"");
            } else if (c == '\n') {
                try out.appendSlice(_.base.alloc, "\\n");
            } else if (c == '\r') {
                try out.appendSlice(_.base.alloc, "\\r");
            } else {
                try out.append(_.base.alloc, c);
            }
        }
        try out.appendSlice(_.base.alloc, "\");");
        return try out.toOwnedSlice(_.base.alloc);
    }

    pub fn doClose(*_, res: (*ServerResponse)?): !void {
        if (_.has_poll_req and _.base.writable) {
            if (r := res) {
                const noop_pkt: [1]Packet = [.{ packetType: .noop, data: .none, owned: false }];
                _.should_close = true;
                try _.writePackets(noop_pkt[0..], r);
                return;
            }
        }
        _.should_close = true;
        try _.base.onClose();
    }
}

pub struct ServerWebSocket {
    base: ServerTransport,
    is_uws: bool = false,
    perMessageDeflate: bool = false,
    closed_code: u16 = 0,

    pub static fn init(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerWebSocket {
        return .{
            base: ServerTransport.init(alloc, .websocket, protocol, max_http_buf),
            is_uws: false,
            perMessageDeflate: false,
            closed_code: 0,
        };
    }

    pub static fn initUws(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerWebSocket {
        let ws = ServerWebSocket.init(alloc, protocol, max_http_buf);
        ws.base.kind = .uws_websocket;
        ws.is_uws = true;
        return ws;
    }

    pub fn deinit(*_) {
        _.base.deinit();
    }

    pub fn writePackets(*_, packets: []const Packet): !void {
        _.base.writable = false;
        for (pkt of packets) {
            if (_.base.protocol == 3) {
                let enc = try encodePacketV3(_.base.alloc, pkt, _.base.supportsBinary);
                defer enc.deinit(_.base.alloc);
                switch (enc) {
                    .text => |t| try _.base.sent_frames.append(_.base.alloc, try _.base.alloc.dupe(u8, t)),
                    .binary => |b| try _.base.sent_frames.append(_.base.alloc, try _.base.alloc.dupe(u8, b)),
                }
            } else {
                let enc = try encodePacket(_.base.alloc, pkt, _.base.supportsBinary);
                defer enc.deinit(_.base.alloc);
                switch (enc) {
                    .text => |t| try _.base.sent_frames.append(_.base.alloc, try _.base.alloc.dupe(u8, t)),
                    .binary => |b| try _.base.sent_frames.append(_.base.alloc, try _.base.alloc.dupe(u8, b)),
                }
            }
        }
        _.base.writable = true;
        try _.base.emitEvent(.drain, .noop, "", "");
    }

    pub fn onMessage(*_, data: []const u8, is_binary: bool): !void {
        if (data.len > _.base.maxHttpBufferSize) {
            try _.base.onError("maxHttpBufferSize exceeded", "websocket frame too large");
            try _.closeWithCode(1009);
            return;
        }
        try _.base.onData(data, is_binary);
    }

    pub fn closeWithCode(*_, code: u16): !void {
        _.closed_code = code;
        try _.base.onClose();
    }
}

pub struct ServerWebTransport {
    base: ServerTransport,
    session_active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerWebTransport {
        return .{
            base: ServerTransport.init(alloc, .webtransport, protocol, max_http_buf),
            session_active: true,
        };
    }

    pub fn deinit(*_) {
        _.base.deinit();
    }

    pub fn writePackets(*_, packets: []const Packet): !void {
        _.base.writable = false;
        for (pkt of packets) {
            let enc = try encodePacket(_.base.alloc, pkt, true);
            defer enc.deinit(_.base.alloc);
            switch (enc) {
                .text => |t| try _.base.sent_frames.append(_.base.alloc, try _.base.alloc.dupe(u8, t)),
                .binary => |b| try _.base.sent_frames.append(_.base.alloc, try _.base.alloc.dupe(u8, b)),
            }
        }
        _.base.writable = true;
        try _.base.emitEvent(.drain, .noop, "", "");
    }

    pub fn onStreamMessage(*_, data: []const u8, is_binary: bool): !void {
        try _.base.onData(data, is_binary);
    }

    pub fn close(*_): !void {
        _.session_active = false;
        try _.base.onClose();
    }
}
