const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isValidUtf8 } from "cap:utf8";
import { trim, eqIgnoreCase } from "cap:ascii";
import { Headers, StreamReader } from "./headers.cp";
import {
    OPCODE_CONTINUATION,
    OPCODE_TEXT,
    OPCODE_BINARY,
    OPCODE_CLOSE,
    OPCODE_PING,
    OPCODE_PONG,
    CLOSE_NORMAL,
    CLOSE_PROTOCOL_ERROR,
    CLOSE_INVALID_ENCODING,
    CLOSE_TOO_LARGE,
    FIN_BIT,
    RSV1_BIT,
    RSV2_BIT,
    RSV3_BIT,
    OPCODE_MASK,
    MASK_BIT,
    LENGTH_MASK,
    isValidOpcode,
    isControlOpcode,
    isValidCloseCode,
    WsFrame,
    WsMessage,
    applyMask,
    generateAccept,
    readBigEndianUInt,
    writeBigEndianU16,
    writeBigEndianU64,
} from "./frame.cp";

pub enum DriverState {
    connecting,
    open,
    closing,
    closed,
}

pub enum DriverEventKind {
    open,
    message,
    ping,
    pong,
    close,
    protocol_err,
}

pub struct DriverEvent {
    pub kind: DriverEventKind,
    pub data: []u8 = "",
    pub code: u16 = 0,
    pub reason: []u8 = "",
    pub is_binary: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        if (_.reason.len > 0) unsafe { alloc.free(_.reason); }
    }
}

pub struct DriverOptions {
    pub max_length: usize = 0x3FFFFFF,
    pub masking: bool = false,
    pub require_masking: bool = true,
    pub protocols: []const []const u8 = &.{},
}

struct QueuedFrame {
    opcode: u8,
    data: []u8,
    code: u16 = 0,
}

pub struct HybiDriver {
    pub allocator: std.mem.Allocator,
    pub state: DriverState = DriverState.connecting,
    pub version: []const u8 = "hybi-13",
    pub protocol: ([]u8)? = null,
    pub max_length: usize = 0x3FFFFFF,
    pub masking: bool = false,
    pub require_masking: bool = true,
    pub headers: Headers = .{},
    pub reader: StreamReader = .{},
    pub out_buf: std.ArrayListUnmanaged(u8) = .empty,
    pub events: std.ArrayListUnmanaged(DriverEvent) = .empty,
    pub queue: std.ArrayListUnmanaged(QueuedFrame) = .empty,
    pub stage: u8 = 0,
    pub cur_frame: WsFrame = .{},
    pub cur_message: WsMessage? = null,
    pub sec_ws_key: ([]u8)? = null,
    pub mask_seed: u64 = 0x123456789ABCDEF0,

    pub static fn init(allocator: std.mem.Allocator, opts: DriverOptions): HybiDriver {
        return HybiDriver {
            allocator: allocator,
            max_length: opts.max_length,
            masking: opts.masking,
            require_masking: opts.require_masking,
        };
    }

    pub fn deinit(*_) {
        if (_.protocol != null) unsafe { _.allocator.free(_.protocol.?); }
        if (_.sec_ws_key != null) unsafe { _.allocator.free(_.sec_ws_key.?); }
        _.headers.deinit(_.allocator);
        _.reader.deinit(_.allocator);
        _.out_buf.deinit(_.allocator);
        for (i of 0.._.events.items.len) {
            _.events.items[i].deinit(_.allocator);
        }
        _.events.deinit(_.allocator);
        for (i of 0.._.queue.items.len) {
            if (_.queue.items[i].data.len > 0) unsafe { _.allocator.free(_.queue.items[i].data); }
        }
        _.queue.deinit(_.allocator);
        if (_.cur_message != null) {
            _.cur_message.?.deinit(_.allocator);
        }
    }

    pub fn getState(): DriverState {
        return _.state;
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !bool {
        if (_.state != DriverState.connecting) return false;
        try _.headers.set(_.allocator, name, value);
        return true;
    }

    pub fn setRequestKey(*_, key: []const u8): !void {
        if (_.sec_ws_key != null) unsafe { _.allocator.free(_.sec_ws_key.?); }
        _.sec_ws_key = try unsafe { _.allocator.dupe(u8, key) };
    }

    pub fn selectProtocol(*_, client_protos: ([]const u8)?, supported: []const []const u8): !void {
        if (client_protos == null || supported.len == 0) return;
        let it = std.mem.splitScalar(u8, client_protos.?, ',');
        while (part := it.next()) {
            const p = trim(part);
            if (p.len == 0) continue;
            for (i of 0..supported.len) {
                if (std.mem.eql(u8, p, supported[i])) {
                    if (_.protocol != null) unsafe { _.allocator.free(_.protocol.?); }
                    _.protocol = try unsafe { _.allocator.dupe(u8, p) };
                    return;
                }
            }
        }
    }

    pub fn start(*_): !bool {
        if (_.state != DriverState.connecting) return false;
        const resp = try _.buildHandshakeResponse();
        defer { unsafe { _.allocator.free(resp); } }
        if (resp.len > 0) {
            try _.out_buf.appendSlice(_.allocator, resp);
        }
        try _.openConnection();
        return true;
    }

    pub fn openConnection(*_): !void {
        _.state = DriverState.open;
        try _.events.append(_.allocator, DriverEvent { kind: DriverEventKind.open });
        for (i of 0.._.queue.items.len) {
            const q = _.queue.items[i];
            try _.sendWireFrame(q.data, q.opcode, q.code);
            if (q.data.len > 0) unsafe { _.allocator.free(q.data); }
        }
        _.queue.clearRetainingCapacity();
    }

    pub fn buildHandshakeResponse(*_): ![]u8 {
        if (_.sec_ws_key == null) return try unsafe { _.allocator.alloc(u8, 0) };
        const accept = try generateAccept(_.allocator, _.sec_ws_key.?);
        defer { unsafe { _.allocator.free(accept); } }

        let out = OwnedBytes.init(_.allocator);
        try out.appendSlice("HTTP/1.1 101 Switching Protocols\r\n");
        try out.appendSlice("Upgrade: websocket\r\n");
        try out.appendSlice("Connection: Upgrade\r\n");
        try out.appendSlice("Sec-WebSocket-Accept: ");
        try out.appendSlice(accept);
        try out.appendSlice("\r\n");
        if (_.protocol != null) {
            try out.appendSlice("Sec-WebSocket-Protocol: ");
            try out.appendSlice(_.protocol.?);
            try out.appendSlice("\r\n");
        }
        const custom = try _.headers.toWireString(_.allocator);
        defer { unsafe { _.allocator.free(custom); } }
        if (custom.len > 0) try out.appendSlice(custom);
        try out.appendSlice("\r\n");
        return try out.toOwnedSlice();
    }

    pub fn text(*_, msg: []const u8): !bool {
        return try _.frame(msg, OPCODE_TEXT, 0);
    }

    pub fn binary(*_, msg: []const u8): !bool {
        return try _.frame(msg, OPCODE_BINARY, 0);
    }

    pub fn ping(*_, msg: []const u8): !bool {
        return try _.frame(msg, OPCODE_PING, 0);
    }

    pub fn pong(*_, msg: []const u8): !bool {
        return try _.frame(msg, OPCODE_PONG, 0);
    }

    pub fn close(*_, reason: []const u8, code_in: u16): !bool {
        const code = if (code_in == 0) CLOSE_NORMAL else code_in;
        if (_.state == DriverState.closed) return false;
        if (_.state == DriverState.open) {
            _.state = DriverState.closing;
            try _.sendWireFrame(reason, OPCODE_CLOSE, code);
        } else if (_.state == DriverState.connecting) {
            _.state = DriverState.closed;
            const rdup = try unsafe { _.allocator.dupe(u8, reason) };
            try _.events.append(_.allocator, DriverEvent {
                kind: DriverEventKind.close,
                code: code,
                reason: rdup,
            });
        }
        return true;
    }

    pub fn frame(*_, payload: []const u8, opcode: u8, code: u16): !bool {
        if (_.state == DriverState.connecting) {
            const ddup = if (payload.len > 0) try unsafe { _.allocator.dupe(u8, payload) } else try unsafe { _.allocator.alloc(u8, 0) };
            try _.queue.append(_.allocator, QueuedFrame { opcode: opcode, data: ddup, code: code });
            return true;
        }
        if (_.state != DriverState.open) return false;
        try _.sendWireFrame(payload, opcode, code);
        return true;
    }

    fn nextMaskKey(*_): [4]u8 {
        _.mask_seed = _.mask_seed *% 6364136223846793005 +% 1442695040888963407;
        return [
            @truncate(_.mask_seed >> 24),
            @truncate(_.mask_seed >> 32),
            @truncate(_.mask_seed >> 40),
            @truncate(_.mask_seed >> 48),
        ];
    }

    fn sendWireFrame(*_, payload: []const u8, opcode: u8, code: u16): !void {
        const is_close = opcode == OPCODE_CLOSE;
        const extra: usize = if (is_close && code != 0) 2 else 0;
        const total_len = payload.len + extra;
        const mask_flag: u8 = if (_.masking) MASK_BIT else 0;

        let hdr_len: usize = 2;
        if (total_len > 65535) {
            hdr_len += 8;
        } else if (total_len > 125) {
            hdr_len += 2;
        }
        if (_.masking) hdr_len += 4;

        let wire = try unsafe { _.allocator.alloc(u8, hdr_len + total_len) };
        defer { unsafe { _.allocator.free(wire); } }

        wire[0] = FIN_BIT | (opcode & OPCODE_MASK);
        let pos: usize = 2;
        if (total_len <= 125) {
            wire[1] = mask_flag | @as(u8, @intCast(total_len));
        } else if (total_len <= 65535) {
            wire[1] = mask_flag | 126;
            writeBigEndianU16(wire, 2, @as(u16, @intCast(total_len)));
            pos = 4;
        } else {
            wire[1] = mask_flag | 127;
            writeBigEndianU64(wire, 2, @as(u64, @intCast(total_len)));
            pos = 10;
        }

        let mask_key: [4]u8 = [0, 0, 0, 0];
        if (_.masking) {
            mask_key = _.nextMaskKey();
            @memcpy(wire[pos..pos + 4], &mask_key);
            pos += 4;
        }

        const payload_start = pos;
        if (is_close && code != 0) {
            writeBigEndianU16(wire, pos, code);
            pos += 2;
        }
        if (payload.len > 0) {
            @memcpy(wire[pos..pos + payload.len], payload);
        }
        if (_.masking && total_len > 0) {
            let body_slice = wire[payload_start..payload_start + total_len];
            applyMask(body_slice, mask_key);
        }
        try _.out_buf.appendSlice(_.allocator, wire);
    }

    pub fn parse(*_, chunk: []const u8): !void {
        try _.reader.put(_.allocator, chunk);
        while (_.state != DriverState.closed) {
            if (_.stage == 0) {
                const b = _.reader.readByte() orelse break;
                if (!try _.parseOpcode(b)) break;
            } else if (_.stage == 1) {
                const b = _.reader.readByte() orelse break;
                if (!try _.parseLength(b)) break;
            } else if (_.stage == 2) {
                const len_bytes = _.cur_frame.length_bytes as usize;
                const raw = (try _.reader.read(_.allocator, len_bytes)) orelse break;
                defer { unsafe { _.allocator.free(raw); } }
                if (!try _.parseExtendedLength(raw)) break;
            } else if (_.stage == 3) {
                const raw = (try _.reader.read(_.allocator, 4)) orelse break;
                defer { unsafe { _.allocator.free(raw); } }
                @memcpy(&_.cur_frame.masking_key, raw[0..4]);
                _.stage = 4;
            } else if (_.stage == 4) {
                const raw = (try _.reader.read(_.allocator, _.cur_frame.length)) orelse break;
                defer { unsafe { _.allocator.free(raw); } }
                _.stage = 0;
                try _.emitFrame(raw);
            } else {
                break;
            }
        }
    }

    fn parseOpcode(*_, octet: u8): !bool {
        const rsvs = (octet & (RSV1_BIT | RSV2_BIT | RSV3_BIT)) != 0;
        if (rsvs) {
            try _.failProtocol(CLOSE_PROTOCOL_ERROR, "One or more reserved bits are on");
            return false;
        }
        const op = octet & OPCODE_MASK;
        if (!isValidOpcode(op)) {
            try _.failProtocol(CLOSE_PROTOCOL_ERROR, "Unrecognized frame opcode");
            return false;
        }
        const final = (octet & FIN_BIT) != 0;
        if (isControlOpcode(op) && !final) {
            try _.failProtocol(CLOSE_PROTOCOL_ERROR, "Received fragmented control frame");
            return false;
        }
        _.cur_frame = WsFrame {
            final: final,
            rsv1: (octet & RSV1_BIT) != 0,
            rsv2: (octet & RSV2_BIT) != 0,
            rsv3: (octet & RSV3_BIT) != 0,
            opcode: op,
        };
        _.stage = 1;
        return true;
    }

    fn parseLength(*_, octet: u8): !bool {
        _.cur_frame.masked = (octet & MASK_BIT) != 0;
        if (_.require_masking && !_.cur_frame.masked) {
            try _.failProtocol(CLOSE_PROTOCOL_ERROR, "Received unmasked frame but masking is required");
            return false;
        }
        const len_code = octet & LENGTH_MASK;
        if (len_code <= 125) {
            _.cur_frame.length_bytes = 1;
            _.cur_frame.length = len_code as usize;
            return try _.checkFrameLength();
        } else if (len_code == 126) {
            _.cur_frame.length_bytes = 2;
            _.stage = 2;
            return true;
        } else {
            _.cur_frame.length_bytes = 8;
            _.stage = 2;
            return true;
        }
    }

    fn parseExtendedLength(*_, raw: []const u8): !bool {
        if (raw.len == 8 && (raw[0] & 0x80) != 0) {
            try _.failProtocol(CLOSE_PROTOCOL_ERROR, "64-bit frame length has MSB set");
            return false;
        }
        const v = readBigEndianUInt(raw);
        if (v > @as(u64, @intCast(_.max_length))) {
            try _.failProtocol(CLOSE_TOO_LARGE, "WebSocket frame length too large");
            return false;
        }
        _.cur_frame.length = @as(usize, @intCast(v));
        return try _.checkFrameLength();
    }

    fn checkFrameLength(*_): !bool {
        if (isControlOpcode(_.cur_frame.opcode) && _.cur_frame.length > 125) {
            try _.failProtocol(CLOSE_PROTOCOL_ERROR, "Control frame payload exceeds 125 bytes");
            return false;
        }
        const cur_msg_len: usize = if (_.cur_message != null) _.cur_message.?.data.items.len else 0;
        if (cur_msg_len + _.cur_frame.length > _.max_length) {
            try _.failProtocol(CLOSE_TOO_LARGE, "WebSocket message length too large");
            return false;
        }
        _.stage = if (_.cur_frame.masked) 3 else 4;
        return true;
    }

    fn emitFrame(*_, raw_in: []u8): !void {
        let payload = try unsafe { _.allocator.dupe(u8, raw_in) };
        let consumed = false;
        defer { if (!consumed) unsafe { _.allocator.free(payload); } }
        if (_.cur_frame.masked && payload.len > 0) {
            applyMask(payload, _.cur_frame.masking_key);
        }
        const op = _.cur_frame.opcode;

        if (op == OPCODE_CONTINUATION) {
            if (_.cur_message == null) {
                try _.failProtocol(CLOSE_PROTOCOL_ERROR, "Received unexpected continuation frame");
                return;
            }
            try _.cur_message.?.data.appendSlice(_.allocator, payload);
            if (_.cur_frame.final) {
                try _.flushMessage();
            }
            return;
        }

        if (op == OPCODE_TEXT || op == OPCODE_BINARY) {
            if (_.cur_message != null) {
                try _.failProtocol(CLOSE_PROTOCOL_ERROR, "Received new data frame while fragmented message in progress");
                return;
            }
            let msg = WsMessage {
                rsv1: _.cur_frame.rsv1,
                rsv2: _.cur_frame.rsv2,
                rsv3: _.cur_frame.rsv3,
                opcode: op,
            };
            try msg.data.appendSlice(_.allocator, payload);
            _.cur_message = msg;
            if (_.cur_frame.final) {
                try _.flushMessage();
            }
            return;
        }

        if (op == OPCODE_CLOSE) {
            let code: u16 = CLOSE_NORMAL;
            let reason: []u8 = "";
            if (payload.len == 1) {
                try _.failProtocol(CLOSE_PROTOCOL_ERROR, "Close frame payload cannot be 1 byte");
                return;
            }
            if (payload.len >= 2) {
                code = (@as(u16, payload[0]) << 8) | @as(u16, payload[1]);
                if (!isValidCloseCode(code)) {
                    try _.failProtocol(CLOSE_PROTOCOL_ERROR, "Invalid close status code");
                    return;
                }
                if (payload.len > 2) {
                    const r_slice = payload[2..payload.len];
                    if (!isValidUtf8(r_slice)) {
                        try _.failProtocol(CLOSE_INVALID_ENCODING, "Invalid UTF-8 in close reason");
                        return;
                    }
                    reason = try unsafe { _.allocator.dupe(u8, r_slice) };
                }
            }
            if (_.state == DriverState.open) {
                try _.sendWireFrame(reason, OPCODE_CLOSE, code);
            }
            _.state = DriverState.closed;
            try _.events.append(_.allocator, DriverEvent {
                kind: DriverEventKind.close,
                code: code,
                reason: reason,
            });
            return;
        }

        if (op == OPCODE_PING) {
            if (_.state == DriverState.open) {
                try _.sendWireFrame(payload, OPCODE_PONG, 0);
            }
            consumed = true;
            try _.events.append(_.allocator, DriverEvent {
                kind: DriverEventKind.ping,
                data: payload,
            });
            return;
        }

        if (op == OPCODE_PONG) {
            consumed = true;
            try _.events.append(_.allocator, DriverEvent {
                kind: DriverEventKind.pong,
                data: payload,
            });
        }
    }

    fn flushMessage(*_): !void {
        if (_.cur_message == null) return;
        let msg = _.cur_message.?;
        _.cur_message = null;
        defer msg.deinit(_.allocator);

        if (msg.opcode == OPCODE_TEXT && !isValidUtf8(msg.data.items)) {
            try _.failProtocol(CLOSE_INVALID_ENCODING, "Invalid UTF-8 in text message");
            return;
        }
        const data_dup = try unsafe { _.allocator.dupe(u8, msg.data.items) };
        try _.events.append(_.allocator, DriverEvent {
            kind: DriverEventKind.message,
            data: data_dup,
            is_binary: msg.opcode == OPCODE_BINARY,
        });
    }

    fn failProtocol(*_, code: u16, reason: []const u8): !void {
        if (_.state == DriverState.open) {
            try _.sendWireFrame(reason, OPCODE_CLOSE, code);
        }
        _.state = DriverState.closed;
        const err_dup = try unsafe { _.allocator.dupe(u8, reason) };
        try _.events.append(_.allocator, DriverEvent {
            kind: DriverEventKind.protocol_err,
            code: code,
            reason: err_dup,
        });
        const r_dup = try unsafe { _.allocator.dupe(u8, reason) };
        try _.events.append(_.allocator, DriverEvent {
            kind: DriverEventKind.close,
            code: code,
            reason: r_dup,
        });
    }

    pub fn takeOutput(*_, alloc: std.mem.Allocator): ![]u8 {
        const out = try unsafe { alloc.dupe(u8, _.out_buf.items) };
        _.out_buf.clearRetainingCapacity();
        return out;
    }

    pub fn eventCount(): usize {
        return _.events.items.len;
    }
}
