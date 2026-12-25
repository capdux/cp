// Source: Absorbed from _ref/opencode/packages/server/src/handlers/{pty-socket,persistent-pty-handoff,rpc}.ts @ f31f18c8 | Synced: 2026-12-26
// CP-Adaptation: Reuses cap:crypto, cap:base64 & cap:col (OwnedBytes, ManagedVec, ManagedStringMap)
// Upstream-Candidate: yes -> @cap/opencode-pty-ws
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { HashAlg, StreamingHasher } from "cap:crypto";
import { Base64Variant, encodeToSlice } from "cap:base64";

// ============================================================================
// 1. PtyWsProtocol — RFC 6455 WebSocket Handshake & Frame Codec
// ============================================================================

pub const WS_MAGIC_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
pub const WS_ACCEPT_KEY_LEN: usize = 28;
pub const WS_DEFAULT_MAX_FRAME_BYTES: usize = 1024 * 1024; // 1 MiB
pub const WS_MAX_CONTROL_PAYLOAD: usize = 125;

pub const WS_CLOSE_NORMAL: u16 = 1000;
pub const WS_CLOSE_GOING_AWAY: u16 = 1001;
pub const WS_CLOSE_PROTOCOL_ERROR: u16 = 1002;
pub const WS_CLOSE_MESSAGE_TOO_BIG: u16 = 1009;
pub const WS_CLOSE_SERVICE_RESTART: u16 = 1012; // holdLocation shutdown code

pub err WsError {
    OutOfMemory,
    InvalidHandshakeKey,
    InvalidUpgradeRequest,
    IncompleteFrame,
    FrameTooLarge,
    ProtocolViolation,
    InvalidOpcode,
    ControlFrameFragmented,
    ControlFrameTooLarge,
    ReservedBitsNonZero,
    InvalidPayloadLength,
    InvalidClosePayload,
}

pub enum WsOpcode {
    Continuation,
    Text,
    Binary,
    Close,
    Ping,
    Pong,

    pub static fn fromU8(v: u8): WsOpcode? {
        return switch (v) {
            0x0 => WsOpcode.Continuation,
            0x1 => WsOpcode.Text,
            0x2 => WsOpcode.Binary,
            0x8 => WsOpcode.Close,
            0x9 => WsOpcode.Ping,
            0xA => WsOpcode.Pong,
            else => null,
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .Continuation => 0x0,
            .Text => 0x1,
            .Binary => 0x2,
            .Close => 0x8,
            .Ping => 0x9,
            .Pong => 0xA,
        };
    }

    pub fn isControl(): bool {
        return switch (_) {
            .Close, .Ping, .Pong => true,
            .Continuation, .Text, .Binary => false,
        };
    }
}

pub struct WsHandshakeRequest {
    pub sec_websocket_key: []const u8 = "",
    pub sec_websocket_version: []const u8 = "13",
    pub upgrade: []const u8 = "websocket",
    pub connection: []const u8 = "Upgrade",
    pub sec_websocket_protocol: []const u8 = "",
}

pub struct WsCloseInfo {
    pub code: u16 = WS_CLOSE_NORMAL,
    pub reason: []const u8 = "",
}

pub type WsMaskKey = [4]u8;

pub struct WsFrame {
    pub fin: bool = true,
    pub opcode: WsOpcode = WsOpcode.Binary,
    pub masked: bool = false,
    pub mask_key: [4]u8 = [0, 0, 0, 0],
    pub payload: OwnedBytes,
    pub bytes_consumed: usize = 0,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): WsFrame {
        return WsFrame {
            payload: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.payload.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn payloadSlice(): []const u8 {
        return _.payload.asSlice();
    }
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

fn asciiContainsTokenIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0 || haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (asciiEqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn writeBe16(out: *OwnedBytes, v: u16): WsError!void {
    out.appendByte(((v >> 8) & 0xFF) as u8) catch return WsError.OutOfMemory;
    out.appendByte((v & 0xFF) as u8) catch return WsError.OutOfMemory;
}

fn writeBe32(out: *OwnedBytes, v: u32): PtyMuxError!void {
    out.appendByte(((v >> 24) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte(((v >> 16) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte(((v >> 8) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte((v & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
}

fn writeBe64Ws(out: *OwnedBytes, v: u64): WsError!void {
    out.appendByte(((v >> 56) & 0xFF) as u8) catch return WsError.OutOfMemory;
    out.appendByte(((v >> 48) & 0xFF) as u8) catch return WsError.OutOfMemory;
    out.appendByte(((v >> 40) & 0xFF) as u8) catch return WsError.OutOfMemory;
    out.appendByte(((v >> 32) & 0xFF) as u8) catch return WsError.OutOfMemory;
    out.appendByte(((v >> 24) & 0xFF) as u8) catch return WsError.OutOfMemory;
    out.appendByte(((v >> 16) & 0xFF) as u8) catch return WsError.OutOfMemory;
    out.appendByte(((v >> 8) & 0xFF) as u8) catch return WsError.OutOfMemory;
    out.appendByte((v & 0xFF) as u8) catch return WsError.OutOfMemory;
}

fn writeBe64Mux(out: *OwnedBytes, v: u64): PtyMuxError!void {
    out.appendByte(((v >> 56) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte(((v >> 48) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte(((v >> 40) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte(((v >> 32) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte(((v >> 24) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte(((v >> 16) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte(((v >> 8) & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
    out.appendByte((v & 0xFF) as u8) catch return PtyMuxError.OutOfMemory;
}

fn readBe16(buf: []const u8): u16 {
    return ((buf[0] as u16) << 8) | (buf[1] as u16);
}

fn readBe32(buf: []const u8): u32 {
    return ((buf[0] as u32) << 24) |
        ((buf[1] as u32) << 16) |
        ((buf[2] as u32) << 8) |
        (buf[3] as u32);
}

fn readBe64(buf: []const u8): u64 {
    return ((buf[0] as u64) << 56) |
        ((buf[1] as u64) << 48) |
        ((buf[2] as u64) << 40) |
        ((buf[3] as u64) << 32) |
        ((buf[4] as u64) << 24) |
        ((buf[5] as u64) << 16) |
        ((buf[6] as u64) << 8) |
        (buf[7] as u64);
}

pub struct PtyWsProtocol {
    pub max_frame_bytes: usize = WS_DEFAULT_MAX_FRAME_BYTES,
    pub require_client_mask: bool = false,

    pub static fn init(max_frame_bytes: usize, require_client_mask: bool): PtyWsProtocol {
        return PtyWsProtocol {
            max_frame_bytes: max_frame_bytes,
            require_client_mask: require_client_mask,
        };
    }

    /// Derives the RFC 6455 §1.3 `Sec-WebSocket-Accept` header value:
    /// `Base64(SHA-1(Sec-WebSocket-Key || "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"))`.
    pub static fn deriveAcceptKey(sec_websocket_key: []const u8, out_buf: *[WS_ACCEPT_KEY_LEN]u8): WsError![]const u8 {
        if (sec_websocket_key.len == 0 || sec_websocket_key.len > 128) {
            return WsError.InvalidHandshakeKey;
        }
        let hasher = StreamingHasher.init(HashAlg.Sha1);
        hasher.update(sec_websocket_key);
        hasher.update(WS_MAGIC_GUID);
        let digest_buf: [20]u8 = [0; 20];
        const digest = hasher.final(digest_buf[0..]) catch return WsError.InvalidHandshakeKey;
        const encoded = encodeToSlice(out_buf[0..], digest, Base64Variant.Standard) catch return WsError.InvalidHandshakeKey;
        return encoded;
    }

    pub static fn deriveAcceptKeyOwned(alloc: std.mem.Allocator, sec_websocket_key: []const u8): WsError!OwnedBytes {
        let key_buf: [WS_ACCEPT_KEY_LEN]u8 = [0; WS_ACCEPT_KEY_LEN];
        const accept = PtyWsProtocol.deriveAcceptKey(sec_websocket_key, &key_buf)?;
        let out = OwnedBytes.init(alloc);
        out.appendSlice(accept) catch {
            out.deinit();
            return WsError.OutOfMemory;
        };
        return out;
    }

    /// Validates an HTTP/1.1 WebSocket upgrade request and builds the 101 Switching Protocols response.
    pub static fn buildHandshakeResponse(alloc: std.mem.Allocator, req: WsHandshakeRequest): WsError!OwnedBytes {
        if (!asciiEqlIgnoreCase(req.upgrade, "websocket")) {
            return WsError.InvalidUpgradeRequest;
        }
        if (!asciiContainsTokenIgnoreCase(req.connection, "upgrade")) {
            return WsError.InvalidUpgradeRequest;
        }
        if (!std.mem.eql(u8, req.sec_websocket_version, "13")) {
            return WsError.InvalidUpgradeRequest;
        }
        let key_buf: [WS_ACCEPT_KEY_LEN]u8 = [0; WS_ACCEPT_KEY_LEN];
        const accept = PtyWsProtocol.deriveAcceptKey(req.sec_websocket_key, &key_buf)?;

        let out = OwnedBytes.init(alloc);
        out.appendSlice(
            "HTTP/1.1 101 Switching Protocols\r\n" ++
                "Upgrade: websocket\r\n" ++
                "Connection: Upgrade\r\n" ++
                "Sec-WebSocket-Accept: ",
        ) catch {
            out.deinit();
            return WsError.OutOfMemory;
        };
        out.appendSlice(accept) catch {
            out.deinit();
            return WsError.OutOfMemory;
        };
        out.appendSlice("\r\n") catch {
            out.deinit();
            return WsError.OutOfMemory;
        };
        if (req.sec_websocket_protocol.len > 0) {
            out.appendSlice("Sec-WebSocket-Protocol: ") catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
            out.appendSlice(req.sec_websocket_protocol) catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
            out.appendSlice("\r\n") catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
        }
        out.appendSlice("\r\n") catch {
            out.deinit();
            return WsError.OutOfMemory;
        };
        return out;
    }

    /// Encodes a single RFC 6455 WebSocket frame (supports 7-bit, 16-bit, and 64-bit payload lengths & optional masking).
    pub fn encodeFrame(
        alloc: std.mem.Allocator,
        opcode: WsOpcode,
        payload: []const u8,
        fin: bool,
        mask_key: WsMaskKey?,
    ): WsError!OwnedBytes {
        if (payload.len > _.max_frame_bytes) {
            return WsError.FrameTooLarge;
        }
        if (opcode.isControl()) {
            if (!fin) return WsError.ControlFrameFragmented;
            if (payload.len > WS_MAX_CONTROL_PAYLOAD) return WsError.ControlFrameTooLarge;
        }

        let out = OwnedBytes.init(alloc);
        const b0: u8 = (if (fin) (0x80 as u8) else (0x00 as u8)) | opcode.toU8();
        out.appendByte(b0) catch {
            out.deinit();
            return WsError.OutOfMemory;
        };

        const mask_bit: u8 = if (mask_key != null) (0x80 as u8) else (0x00 as u8);
        if (payload.len <= 125) {
            out.appendByte(mask_bit | (payload.len as u8)) catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
        } else if (payload.len <= 65535) {
            out.appendByte(mask_bit | (126 as u8)) catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
            writeBe16(&out, payload.len as u16) catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
        } else {
            out.appendByte(mask_bit | (127 as u8)) catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
            writeBe64Ws(&out, payload.len as u64) catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
        }

        if (mk := mask_key) {
            out.appendSlice(mk[0..]) catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
            let i: usize = 0;
            while (i < payload.len) : (i += 1) {
                out.appendByte(payload[i] ^ mk[i & 3]) catch {
                    out.deinit();
                    return WsError.OutOfMemory;
                };
            }
        } else {
            out.appendSlice(payload) catch {
                out.deinit();
                return WsError.OutOfMemory;
            };
        }
        return out;
    }

    pub fn encodeTextFrame(alloc: std.mem.Allocator, text: []const u8, mask_key: WsMaskKey?): WsError!OwnedBytes {
        return _.encodeFrame(alloc, WsOpcode.Text, text, true, mask_key);
    }

    pub fn encodeBinaryFrame(alloc: std.mem.Allocator, data: []const u8, mask_key: WsMaskKey?): WsError!OwnedBytes {
        return _.encodeFrame(alloc, WsOpcode.Binary, data, true, mask_key);
    }

    pub fn encodePingFrame(alloc: std.mem.Allocator, payload: []const u8, mask_key: WsMaskKey?): WsError!OwnedBytes {
        return _.encodeFrame(alloc, WsOpcode.Ping, payload, true, mask_key);
    }

    pub fn encodePongFrame(alloc: std.mem.Allocator, payload: []const u8, mask_key: WsMaskKey?): WsError!OwnedBytes {
        return _.encodeFrame(alloc, WsOpcode.Pong, payload, true, mask_key);
    }

    pub fn encodeCloseFrame(
        alloc: std.mem.Allocator,
        code: u16,
        reason: []const u8,
        mask_key: WsMaskKey?,
    ): WsError!OwnedBytes {
        if (reason.len + 2 > WS_MAX_CONTROL_PAYLOAD) {
            return WsError.ControlFrameTooLarge;
        }
        let body = OwnedBytes.init(alloc);
        defer body.deinit();
        writeBe16(&body, code)?;
        body.appendSlice(reason) catch return WsError.OutOfMemory;
        return _.encodeFrame(alloc, WsOpcode.Close, body.asSlice(), true, mask_key);
    }

    /// Builds the 1012 "location shut down" close frame from `pty-socket.ts`'s `holdLocation`.
    pub fn encodeLocationShutdownCloseFrame(alloc: std.mem.Allocator): WsError!OwnedBytes {
        return _.encodeCloseFrame(alloc, WS_CLOSE_SERVICE_RESTART, "location shut down", null);
    }

    /// Decodes a single RFC 6455 WebSocket frame from `wire`, unmasking payload if masked.
    pub fn decodeFrame(alloc: std.mem.Allocator, wire: []const u8): WsError!WsFrame {
        if (wire.len < 2) return WsError.IncompleteFrame;

        const b0 = wire[0];
        const b1 = wire[1];
        const fin = (b0 & 0x80) != 0;
        const rsv = (b0 & 0x70);
        if (rsv != 0) return WsError.ReservedBitsNonZero;

        const opcode = WsOpcode.fromU8(b0 & 0x0F) orelse return WsError.InvalidOpcode;
        const masked = (b1 & 0x80) != 0;
        if (_.require_client_mask && !masked) {
            return WsError.ProtocolViolation;
        }

        const len7: u8 = b1 & 0x7F;
        let pos: usize = 2;
        let payload_len: u64 = 0;

        if (len7 <= 125) {
            payload_len = len7 as u64;
        } else if (len7 == 126) {
            if (wire.len < pos + 2) return WsError.IncompleteFrame;
            payload_len = readBe16(wire[pos .. pos + 2]) as u64;
            pos += 2;
        } else {
            if (wire.len < pos + 8) return WsError.IncompleteFrame;
            const raw64 = readBe64(wire[pos .. pos + 8]);
            // RFC 6455 §5.2: most significant bit MUST be 0.
            if ((raw64 & (1 << 63)) != 0) return WsError.InvalidPayloadLength;
            payload_len = raw64;
            pos += 8;
        }

        if (opcode.isControl()) {
            if (!fin) return WsError.ControlFrameFragmented;
            if (payload_len > WS_MAX_CONTROL_PAYLOAD) return WsError.ControlFrameTooLarge;
        }

        if (payload_len > (_.max_frame_bytes as u64)) {
            return WsError.FrameTooLarge;
        }

        let mask_key: [4]u8 = [0, 0, 0, 0];
        if (masked) {
            if (wire.len < pos + 4) return WsError.IncompleteFrame;
            mask_key[0] = wire[pos];
            mask_key[1] = wire[pos + 1];
            mask_key[2] = wire[pos + 2];
            mask_key[3] = wire[pos + 3];
            pos += 4;
        }

        const plen = payload_len as usize;
        if (wire.len < pos + plen) return WsError.IncompleteFrame;

        let frame = WsFrame.init(alloc);
        frame.fin = fin;
        frame.opcode = opcode;
        frame.masked = masked;
        frame.mask_key = mask_key;
        frame.bytes_consumed = pos + plen;

        if (plen > 0) {
            frame.payload.reserve(plen) catch {
                frame.deinit();
                return WsError.OutOfMemory;
            };
            const raw_payload = wire[pos .. pos + plen];
            if (masked) {
                let i: usize = 0;
                while (i < plen) : (i += 1) {
                    frame.payload.appendByte(raw_payload[i] ^ mask_key[i & 3]) catch {
                        frame.deinit();
                        return WsError.OutOfMemory;
                    };
                }
            } else {
                frame.payload.appendSlice(raw_payload) catch {
                    frame.deinit();
                    return WsError.OutOfMemory;
                };
            }
        }
        return frame;
    }

    pub static fn parseClosePayload(payload: []const u8): WsError!WsCloseInfo {
        if (payload.len == 0) {
            return WsCloseInfo { code: WS_CLOSE_NORMAL, reason: "" };
        }
        if (payload.len == 1) {
            return WsError.InvalidClosePayload;
        }
        const code = readBe16(payload[0..2]);
        return WsCloseInfo {
            code: code,
            reason: payload[2..],
        };
    }
}

// ============================================================================
// 2. PtyStreamMultiplexer & PersistentPtyHandoffCoordinator
// ============================================================================

pub const PTY_MUX_MAGIC: u8 = 0x4F; // 'O' (OpenCode PTY Mux)
pub const PTY_MUX_VERSION: u8 = 1;
pub const PTY_MUX_HEADER_LEN: usize = 24;
pub const PTY_MUX_DEFAULT_MAX_PAYLOAD: usize = 512 * 1024; // 512 KiB
pub const PTY_HANDOFF_DEFAULT_TTL_MS: i64 = 30_000;
pub const PTY_HANDOFF_SCRIPT_BUDGET_MS: i64 = 1_000; // 1s PTY_TIMEOUT from persistent-pty-handoff.ts

pub err PtyMuxError {
    OutOfMemory,
    InvalidHeader,
    UnsupportedVersion,
    InvalidMessageKind,
    TruncatedFrame,
    PayloadTooLarge,
    BackpressureDropped,
    HandoffTimedOut,
    HandoffUnavailable,
}

pub enum PtyMsgKind {
    Stdin,
    Stdout,
    Resize,
    Ping,
    Pong,
    Handoff,
    Exit,

    pub static fn fromU8(v: u8): PtyMsgKind? {
        return switch (v) {
            1 => PtyMsgKind.Stdin,
            2 => PtyMsgKind.Stdout,
            3 => PtyMsgKind.Resize,
            4 => PtyMsgKind.Ping,
            5 => PtyMsgKind.Pong,
            6 => PtyMsgKind.Handoff,
            7 => PtyMsgKind.Exit,
            else => null,
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .Stdin => 1,
            .Stdout => 2,
            .Resize => 3,
            .Ping => 4,
            .Pong => 5,
            .Handoff => 6,
            .Exit => 7,
        };
    }

    pub fn asName(): []const u8 {
        return switch (_) {
            .Stdin => "stdin",
            .Stdout => "stdout",
            .Resize => "resize",
            .Ping => "ping",
            .Pong => "pong",
            .Handoff => "handoff",
            .Exit => "exit",
        };
    }
}

pub struct PtyMuxMessage {
    pub kind: PtyMsgKind = PtyMsgKind.Stdout,
    pub seq: u64 = 0,
    pub flags: u8 = 0,
    pub cols: u32 = 0,
    pub rows: u32 = 0,
    pub exit_code: i32 = 0,
    pub timeout_ms: u32 = 0,
    pub prepared_scripts: bool = false,
    pub payload: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): PtyMuxMessage {
        return PtyMuxMessage {
            payload: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.payload.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn payloadSlice(): []const u8 {
        return _.payload.asSlice();
    }
}

pub struct PtyBackpressureStats {
    pub enqueued_frames: u64 = 0,
    pub dequeued_frames: u64 = 0,
    pub dropped_frames: u64 = 0,
    pub dropped_bytes: u64 = 0,
    pub queued_frames: usize = 0,
    pub queued_bytes: usize = 0,
    pub next_seq: u64 = 1,
}

/// Ordered PTY frame multiplexer with sequence numbering, backpressure drop accounting,
/// and reverse-proxy keepalive cadence (mirroring `runPtySocket` in `pty-socket.ts`).
pub struct PtyStreamMultiplexer {
    alloc: std.mem.Allocator,
    pub max_queue_frames: usize = 64,
    pub max_queue_bytes: usize = 256 * 1024,
    pub max_payload_bytes: usize = PTY_MUX_DEFAULT_MAX_PAYLOAD,
    pub keepalive_interval_ms: i64 = 30_000,
    pub last_activity_ms: i64 = 0,
    pub stats: PtyBackpressureStats = PtyBackpressureStats {},
    outbox: ManagedVec<OwnedBytes>,
    pub active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        max_queue_frames: usize,
        max_queue_bytes: usize,
        max_payload_bytes: usize,
        keepalive_interval_ms: i64,
        now_ms: i64,
    ): PtyStreamMultiplexer {
        return PtyStreamMultiplexer {
            alloc: alloc,
            max_queue_frames: max_queue_frames,
            max_queue_bytes: max_queue_bytes,
            max_payload_bytes: max_payload_bytes,
            keepalive_interval_ms: keepalive_interval_ms,
            last_activity_ms: now_ms,
            stats: PtyBackpressureStats {},
            outbox: ManagedVec<OwnedBytes>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            const slice = _.outbox.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                slice[i].deinit();
            }
            _.outbox.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Wire format (24-byte big-endian header + payload):
    /// `[0]=magic(0x4F) [1]=version(1) [2]=kind [3]=flags [4..12]=seq [12..16]=aux1 [16..20]=aux2 [20..24]=payload_len [24..]=payload`
    pub static fn encodeRaw(
        alloc: std.mem.Allocator,
        kind: PtyMsgKind,
        seq: u64,
        flags: u8,
        aux1: u32,
        aux2: u32,
        payload: []const u8,
        max_payload_bytes: usize,
    ): PtyMuxError!OwnedBytes {
        if (payload.len > max_payload_bytes) {
            return PtyMuxError.PayloadTooLarge;
        }
        let out = OwnedBytes.init(alloc);
        out.reserve(PTY_MUX_HEADER_LEN + payload.len) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        out.appendByte(PTY_MUX_MAGIC) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        out.appendByte(PTY_MUX_VERSION) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        out.appendByte(kind.toU8()) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        out.appendByte(flags) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        writeBe64Mux(&out, seq) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        writeBe32(&out, aux1) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        writeBe32(&out, aux2) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        writeBe32(&out, payload.len as u32) catch {
            out.deinit();
            return PtyMuxError.OutOfMemory;
        };
        if (payload.len > 0) {
            out.appendSlice(payload) catch {
                out.deinit();
                return PtyMuxError.OutOfMemory;
            };
        }
        return out;
    }

    pub static fn decodeRaw(
        alloc: std.mem.Allocator,
        raw: []const u8,
        max_payload_bytes: usize,
    ): PtyMuxError!PtyMuxMessage {
        if (raw.len < PTY_MUX_HEADER_LEN) return PtyMuxError.TruncatedFrame;
        if (raw[0] != PTY_MUX_MAGIC) return PtyMuxError.InvalidHeader;
        if (raw[1] != PTY_MUX_VERSION) return PtyMuxError.UnsupportedVersion;

        const kind = PtyMsgKind.fromU8(raw[2]) orelse return PtyMuxError.InvalidMessageKind;
        const flags = raw[3];
        const seq = readBe64(raw[4..12]);
        const aux1 = readBe32(raw[12..16]);
        const aux2 = readBe32(raw[16..20]);
        const plen = readBe32(raw[20..24]) as usize;

        if (plen > max_payload_bytes) return PtyMuxError.PayloadTooLarge;
        if (raw.len < PTY_MUX_HEADER_LEN + plen) return PtyMuxError.TruncatedFrame;

        let msg = PtyMuxMessage.init(alloc);
        msg.kind = kind;
        msg.seq = seq;
        msg.flags = flags;
        switch (kind) {
            .Resize => {
                msg.cols = aux1;
                msg.rows = aux2;
            },
            .Handoff => {
                msg.timeout_ms = aux1;
                msg.prepared_scripts = (aux2 & 1) != 0;
            },
            .Exit => {
                msg.exit_code = @bitCast(aux1);
            },
            else => {},
        }
        if (plen > 0) {
            msg.payload.appendSlice(raw[PTY_MUX_HEADER_LEN .. PTY_MUX_HEADER_LEN + plen]) catch {
                msg.deinit();
                return PtyMuxError.OutOfMemory;
            };
        }
        return msg;
    }

    pub fn enqueueFrame(
        *_,
        kind: PtyMsgKind,
        flags: u8,
        aux1: u32,
        aux2: u32,
        payload: []const u8,
        now_ms: i64,
    ): PtyMuxError!u64 {
        if (payload.len > _.max_payload_bytes) {
            _.stats.dropped_frames += 1;
            _.stats.dropped_bytes += (PTY_MUX_HEADER_LEN + payload.len) as u64;
            return PtyMuxError.PayloadTooLarge;
        }
        const frame_bytes = PTY_MUX_HEADER_LEN + payload.len;
        if (_.stats.queued_frames >= _.max_queue_frames || _.stats.queued_bytes + frame_bytes > _.max_queue_bytes) {
            _.stats.dropped_frames += 1;
            _.stats.dropped_bytes += frame_bytes as u64;
            return PtyMuxError.BackpressureDropped;
        }

        const seq = _.stats.next_seq;
        let encoded = PtyStreamMultiplexer.encodeRaw(
            _.alloc,
            kind,
            seq,
            flags,
            aux1,
            aux2,
            payload,
            _.max_payload_bytes,
        )?;
        _.outbox.push(encoded) catch {
            encoded.deinit();
            return PtyMuxError.OutOfMemory;
        };

        _.stats.next_seq += 1;
        _.stats.enqueued_frames += 1;
        _.stats.queued_frames += 1;
        _.stats.queued_bytes += frame_bytes;
        _.last_activity_ms = now_ms;
        return seq;
    }

    pub fn enqueueStdin(*_, data: []const u8, now_ms: i64): PtyMuxError!u64 {
        return _.enqueueFrame(PtyMsgKind.Stdin, 0, 0, 0, data, now_ms);
    }

    pub fn enqueueStdout(*_, data: []const u8, now_ms: i64): PtyMuxError!u64 {
        return _.enqueueFrame(PtyMsgKind.Stdout, 0, 0, 0, data, now_ms);
    }

    pub fn enqueueResize(*_, cols: u32, rows: u32, now_ms: i64): PtyMuxError!u64 {
        return _.enqueueFrame(PtyMsgKind.Resize, 0, cols, rows, "", now_ms);
    }

    pub fn enqueuePing(*_, nonce: []const u8, now_ms: i64): PtyMuxError!u64 {
        return _.enqueueFrame(PtyMsgKind.Ping, 0, 0, 0, nonce, now_ms);
    }

    pub fn enqueuePong(*_, nonce: []const u8, now_ms: i64): PtyMuxError!u64 {
        return _.enqueueFrame(PtyMsgKind.Pong, 0, 0, 0, nonce, now_ms);
    }

    pub fn enqueueHandoff(
        *_,
        ticket: []const u8,
        timeout_ms: u32,
        prepared_scripts: bool,
        now_ms: i64,
    ): PtyMuxError!u64 {
        const aux2: u32 = if (prepared_scripts) 1 else 0;
        return _.enqueueFrame(PtyMsgKind.Handoff, 0, timeout_ms, aux2, ticket, now_ms);
    }

    pub fn enqueueExit(*_, exit_code: i32, reason: []const u8, now_ms: i64): PtyMuxError!u64 {
        const raw_code: u32 = @bitCast(exit_code);
        return _.enqueueFrame(PtyMsgKind.Exit, 0, raw_code, 0, reason, now_ms);
    }

    pub fn dequeueFrame(*_): OwnedBytes? {
        if (_.outbox.isEmpty()) return null;
        const item = _.outbox.orderedRemove(0) orelse return null;
        const flen = item.length();
        _.stats.dequeued_frames += 1;
        if (_.stats.queued_frames > 0) _.stats.queued_frames -= 1;
        if (_.stats.queued_bytes >= flen) {
            _.stats.queued_bytes -= flen;
        } else {
            _.stats.queued_bytes = 0;
        }
        return item;
    }

    pub fn shouldEmitKeepalive(now_ms: i64): bool {
        if (_.keepalive_interval_ms <= 0) return false;
        return (now_ms - _.last_activity_ms) >= _.keepalive_interval_ms;
    }

    pub fn emitKeepaliveIfDue(*_, now_ms: i64): PtyMuxError!bool {
        if (!_.shouldEmitKeepalive(now_ms)) return false;
        * = _.enqueuePing("ka", now_ms)?;
        return true;
    }

    pub static fn wrapAsWsBinaryFrame(
        alloc: std.mem.Allocator,
        ws: *const PtyWsProtocol,
        mux_bytes: []const u8,
    ): WsError!OwnedBytes {
        return ws.encodeBinaryFrame(alloc, mux_bytes, null);
    }
}

pub enum HandoffState {
    Idle,
    InFlight,
    Completed,
    Failed,
}

/// Single-flight persistent PTY handoff coordinator (1:1 port of `persistent-pty-handoff.ts`).
/// Shares one cached handoff within TTL, enforces 1s daemon budget when Code Mode scripts were saved,
/// and clears signal + discards saved scripts on failure or shutdown.
pub struct PersistentPtyHandoffCoordinator {
    pub state: HandoffState = HandoffState.Idle,
    pub ttl_ms: i64 = PTY_HANDOFF_DEFAULT_TTL_MS,
    pub script_budget_timeout_ms: i64 = PTY_HANDOFF_SCRIPT_BUDGET_MS,
    pub started_at_ms: i64 = 0,
    pub completed_at_ms: i64 = 0,
    pub prepared_scripts: bool = false,
    pub signal_active: bool = false,
    pub cached_ticket: OwnedBytes,
    pub handoff_runs: u64 = 0,
    pub cache_hits: u64 = 0,
    pub discarded_runs: u64 = 0,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, ttl_ms: i64): PersistentPtyHandoffCoordinator {
        return PersistentPtyHandoffCoordinator {
            ttl_ms: ttl_ms,
            cached_ticket: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.cached_ticket.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn hasValidCache(now_ms: i64): bool {
        if (_.state != HandoffState.Completed) return false;
        if (_.cached_ticket.isEmpty()) return false;
        return (now_ms - _.completed_at_ms) < _.ttl_ms;
    }

    /// Returns `true` if a new handoff run started, or `false` if an existing in-TTL ticket was reused.
    pub fn beginHandoff(*_, now_ms: i64, has_prepared_scripts: bool): bool {
        if (_.hasValidCache(now_ms)) {
            _.cache_hits += 1;
            return false;
        }
        _.state = HandoffState.InFlight;
        _.signal_active = true;
        _.prepared_scripts = has_prepared_scripts;
        _.started_at_ms = now_ms;
        _.handoff_runs += 1;
        return true;
    }

    /// Mirrors `persistent-pty-handoff.ts`: 1s cap when `prepared_scripts` is true, uncapped (`null`) otherwise.
    pub fn effectiveTimeoutMs(): i64? {
        if (_.prepared_scripts) return _.script_budget_timeout_ms;
        return null;
    }

    pub fn completeHandoff(*_, ticket: []const u8, now_ms: i64): PtyMuxError!void {
        if (_.state != HandoffState.InFlight) {
            return PtyMuxError.HandoffUnavailable;
        }
        if (cap_ms := _.effectiveTimeoutMs()) {
            if ((now_ms - _.started_at_ms) > cap_ms) {
                _.resetOrShutdown();
                _.state = HandoffState.Failed;
                return PtyMuxError.HandoffTimedOut;
            }
        }
        _.cached_ticket.clearRetainingCapacity();
        _.cached_ticket.appendSlice(ticket) catch return PtyMuxError.OutOfMemory;
        _.completed_at_ms = now_ms;
        _.state = HandoffState.Completed;
    }

    /// Clears handoff signal, discards cached ticket, and marks a rollback/shutdown reset.
    pub fn resetOrShutdown(*_) {
        _.signal_active = false;
        _.prepared_scripts = false;
        _.cached_ticket.clearRetainingCapacity();
        _.state = HandoffState.Idle;
        _.discarded_runs += 1;
    }

    pub fn cachedTicketSlice(): []const u8 {
        return _.cached_ticket.asSlice();
    }
}

// ============================================================================
// 3. RpcMethodDispatcher — /api/rpc/:rpcID/:method Typed RPC Registry
// ============================================================================

pub err RpcDispatchError {
    OutOfMemory,
    InvalidRoutePath,
    MethodAlreadyRegistered,
}

pub enum RpcErrorCode {
    Ok,
    InvalidParams,
    MethodNotFound,
    Unauthorized,
    InternalError,

    pub fn jsonRpcCode(): i32 {
        return switch (_) {
            .Ok => 0,
            .InvalidParams => -32602,
            .MethodNotFound => -32601,
            .Unauthorized => -32001,
            .InternalError => -32603,
        };
    }

    pub fn httpStatus(): u16 {
        return switch (_) {
            .Ok => 200,
            .InvalidParams => 400,
            .MethodNotFound => 404,
            .Unauthorized => 401,
            .InternalError => 500,
        };
    }

    pub fn errorType(): []const u8 {
        return switch (_) {
            .Ok => "rpc.ok",
            .InvalidParams => "rpc.invalid_params",
            .MethodNotFound => "rpc.method_not_found",
            .Unauthorized => "rpc.unauthorized",
            .InternalError => "rpc.internal",
        };
    }

    pub fn defaultMessage(): []const u8 {
        return switch (_) {
            .Ok => "ok",
            .InvalidParams => "Invalid RPC parameters",
            .MethodNotFound => "RPC method not found",
            .Unauthorized => "Unauthorized RPC invocation",
            .InternalError => "RPC call failed",
        };
    }
}

pub struct ParsedRpcRoute {
    pub rpc_id: []const u8 = "",
    pub method: []const u8 = "",
}

/// Parses `/api/rpc/:rpcID/:method` (ignoring optional query string).
pub fn parseRpcPath(path: []const u8): RpcDispatchError!ParsedRpcRoute {
    const prefix = "/api/rpc/";
    if (!std.mem.startsWith(u8, path, prefix)) {
        return RpcDispatchError.InvalidRoutePath;
    }
    let rest = path[prefix.len..];
    if (qpos := std.mem.indexOfScalar(u8, rest, '?')) {
        rest = rest[0..qpos];
    }
    const slash = std.mem.indexOfScalar(u8, rest, '/') orelse return RpcDispatchError.InvalidRoutePath;
    const rpc_id = rest[0..slash];
    const method = rest[slash + 1 ..];
    if (rpc_id.len == 0 || method.len == 0) {
        return RpcDispatchError.InvalidRoutePath;
    }
    if (std.mem.indexOfScalar(u8, method, '/') != null) {
        return RpcDispatchError.InvalidRoutePath;
    }
    return ParsedRpcRoute {
        rpc_id: rpc_id,
        method: method,
    };
}

pub struct RpcCallContext {
    pub rpc_id: []const u8 = "",
    pub method: []const u8 = "",
    pub tenant_id: []const u8 = "default",
    pub authorized: bool = true,
    pub request_id: u64 = 0,
}

pub type RpcHandlerFn = *const fn (std.mem.Allocator, RpcCallContext, []const u8, *OwnedBytes) RpcErrorCode;

pub struct RpcMethodStats {
    pub invocations: u64 = 0,
    pub successes: u64 = 0,
    pub errors: u64 = 0,
    pub last_error: RpcErrorCode = RpcErrorCode.Ok,
}

pub struct RpcMethodEntry {
    pub handler: RpcHandlerFn,
    pub require_auth: bool = false,
    pub stats: RpcMethodStats = RpcMethodStats {},
}

pub struct RpcResponse {
    pub ok: bool = true,
    pub http_status: u16 = 200,
    pub error_code: RpcErrorCode = RpcErrorCode.Ok,
    pub json_rpc_code: i32 = 0,
    pub body: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): RpcResponse {
        return RpcResponse {
            body: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.body.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn bodySlice(): []const u8 {
        return _.body.asSlice();
    }
}

fn buildCompositeKey(alloc: std.mem.Allocator, rpc_id: []const u8, method: []const u8): RpcDispatchError!OwnedBytes {
    let key = OwnedBytes.init(alloc);
    key.appendSlice(rpc_id) catch {
        key.deinit();
        return RpcDispatchError.OutOfMemory;
    };
    key.appendByte('/') catch {
        key.deinit();
        return RpcDispatchError.OutOfMemory;
    };
    key.appendSlice(method) catch {
        key.deinit();
        return RpcDispatchError.OutOfMemory;
    };
    return key;
}

fn writeErrorEnvelope(out: *OwnedBytes, code: RpcErrorCode, req_id: u64): RpcDispatchError!void {
    out.appendFmt(
        "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"error\":{{\"code\":{d},\"type\":\"{s}\",\"message\":\"{s}\"}}}}",
        .{ req_id, code.jsonRpcCode(), code.errorType(), code.defaultMessage() },
    ) catch return RpcDispatchError.OutOfMemory;
}

fn writeSuccessEnvelope(out: *OwnedBytes, output_json: []const u8, req_id: u64): RpcDispatchError!void {
    if (output_json.len == 0) {
        out.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":{d},\"output\":{{}}}}", .{req_id}) catch {
            return RpcDispatchError.OutOfMemory;
        };
        return;
    }
    out.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":{d},\"output\":", .{req_id}) catch {
        return RpcDispatchError.OutOfMemory;
    };
    out.appendSlice(output_json) catch return RpcDispatchError.OutOfMemory;
    out.appendByte('}') catch return RpcDispatchError.OutOfMemory;
}

pub struct RpcMethodDispatcher {
    alloc: std.mem.Allocator,
    methods: ManagedStringMap<RpcMethodEntry>,
    pub total_calls: u64 = 0,
    pub total_successes: u64 = 0,
    pub total_errors: u64 = 0,
    pub unknown_method_calls: u64 = 0,
    pub unauthorized_calls: u64 = 0,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): RpcMethodDispatcher {
        return RpcMethodDispatcher {
            alloc: alloc,
            methods: ManagedStringMap<RpcMethodEntry>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.methods.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn registerMethod(
        *_,
        rpc_id: []const u8,
        method: []const u8,
        handler: RpcHandlerFn,
        require_auth: bool,
    ): RpcDispatchError!void {
        if (rpc_id.len == 0 || method.len == 0) {
            return RpcDispatchError.InvalidRoutePath;
        }
        let key = buildCompositeKey(_.alloc, rpc_id, method)?;
        defer key.deinit();
        if (_.methods.contains(key.asSlice())) {
            return RpcDispatchError.MethodAlreadyRegistered;
        }
        _.methods.put(key.asSlice(), RpcMethodEntry {
            handler: handler,
            require_auth: require_auth,
            stats: RpcMethodStats {},
        }) catch return RpcDispatchError.OutOfMemory;
    }

    pub fn unregisterMethod(*_, rpc_id: []const u8, method: []const u8): bool {
        let key = buildCompositeKey(_.alloc, rpc_id, method) catch return false;
        defer key.deinit();
        return _.methods.remove(key.asSlice());
    }

    pub fn methodCount(): usize {
        return _.methods.count();
    }

    pub fn getMethodStats(rpc_id: []const u8, method: []const u8): RpcMethodStats? {
        let key = buildCompositeKey(_.alloc, rpc_id, method) catch return null;
        defer key.deinit();
        if (entry := _.methods.get(key.asSlice())) {
            return entry.stats;
        }
        return null;
    }

    pub fn dispatch(*_, ctx: RpcCallContext, input_json: []const u8): RpcDispatchError!RpcResponse {
        _.total_calls += 1;
        let resp = RpcResponse.init(_.alloc);

        let key = buildCompositeKey(_.alloc, ctx.rpc_id, ctx.method) catch {
            resp.deinit();
            return RpcDispatchError.OutOfMemory;
        };
        defer key.deinit();

        const entry_ptr = _.methods.getPtr(key.asSlice());
        if (entry_ptr == null) {
            _.total_errors += 1;
            _.unknown_method_calls += 1;
            resp.ok = false;
            resp.error_code = RpcErrorCode.MethodNotFound;
            resp.http_status = RpcErrorCode.MethodNotFound.httpStatus();
            resp.json_rpc_code = RpcErrorCode.MethodNotFound.jsonRpcCode();
            writeErrorEnvelope(&resp.body, RpcErrorCode.MethodNotFound, ctx.request_id) catch {
                resp.deinit();
                return RpcDispatchError.OutOfMemory;
            };
            return resp;
        }

        const entry = entry_ptr.?;
        entry.stats.invocations += 1;

        if (entry.require_auth && !ctx.authorized) {
            entry.stats.errors += 1;
            entry.stats.last_error = RpcErrorCode.Unauthorized;
            _.total_errors += 1;
            _.unauthorized_calls += 1;
            resp.ok = false;
            resp.error_code = RpcErrorCode.Unauthorized;
            resp.http_status = RpcErrorCode.Unauthorized.httpStatus();
            resp.json_rpc_code = RpcErrorCode.Unauthorized.jsonRpcCode();
            writeErrorEnvelope(&resp.body, RpcErrorCode.Unauthorized, ctx.request_id) catch {
                resp.deinit();
                return RpcDispatchError.OutOfMemory;
            };
            return resp;
        }

        let out_payload = OwnedBytes.init(_.alloc);
        defer out_payload.deinit();

        const result_code = entry.handler(_.alloc, ctx, input_json, &out_payload);
        if (result_code != RpcErrorCode.Ok) {
            entry.stats.errors += 1;
            entry.stats.last_error = result_code;
            _.total_errors += 1;
            resp.ok = false;
            resp.error_code = result_code;
            resp.http_status = result_code.httpStatus();
            resp.json_rpc_code = result_code.jsonRpcCode();
            writeErrorEnvelope(&resp.body, result_code, ctx.request_id) catch {
                resp.deinit();
                return RpcDispatchError.OutOfMemory;
            };
            return resp;
        }

        entry.stats.successes += 1;
        entry.stats.last_error = RpcErrorCode.Ok;
        _.total_successes += 1;
        resp.ok = true;
        resp.error_code = RpcErrorCode.Ok;
        resp.http_status = 200;
        resp.json_rpc_code = 0;
        writeSuccessEnvelope(&resp.body, out_payload.asSlice(), ctx.request_id) catch {
            resp.deinit();
            return RpcDispatchError.OutOfMemory;
        };
        return resp;
    }

    pub fn dispatchPath(
        *_,
        path: []const u8,
        tenant_id: []const u8,
        authorized: bool,
        request_id: u64,
        input_json: []const u8,
    ): RpcDispatchError!RpcResponse {
        const parsed = parseRpcPath(path)?;
        return _.dispatch(RpcCallContext {
            rpc_id: parsed.rpc_id,
            method: parsed.method,
            tenant_id: tenant_id,
            authorized: authorized,
            request_id: request_id,
        }, input_json);
    }
}
