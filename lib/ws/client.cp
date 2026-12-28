// lib/ws/client.cp
// 100% Pure Safe CP Strict-RAII RFC 6455 TCP + TLS (`ws://` and `wss://`) WebSocket Client.
// Reuses `lib/ws/{opcode,mask,frame,handshake,clientUp}` and `lib/ws/_wsNet`.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { fillRandom } from "cap:crypto";
import { Utf8 } from "cap:string";
import { Opcode, CloseCode } from "./opcode";
import { Mask } from "./mask";
import { FrameHeader, FrameBuilder, ClosePayload } from "./frame";
import { WebSocketHandshake } from "./handshake";
import { WsClientUrl } from "./clientUp";
import {
    WsNetError,
    TlsClientConn,
    tcpConnect,
    tcpWriteAll,
    tcpRead,
    tcpClose,
} from "./_wsNet";

const MAX_HANDSHAKE_RESPONSE_BYTES: usize = 65536;

pub err WsClientError {
    InvalidUrl,
    DnsFailed,
    ConnectFailed,
    TlsLibraryNotFound,
    TlsInitFailed,
    TlsHandshakeFailed,
    UpgradeFailed,
    InvalidAcceptKey,
    ProtocolError,
    MessageTooLarge,
    Closed,
    IoError,
    Timeout,
    OutOfMemory,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum WsRecvKind: u8 {
    Text = 0,
    Binary = 1,
    Close = 2,
    Pong = 3,
}

/// Received RFC 6455 WebSocket message with deterministic `~init()` RAII payload ownership.
pub struct WsRecvMessage {
    kind: WsRecvKind = .Text,
    payload: OwnedBytes,
    close_code: u16 = 0,

    pub fn asSlice(): []const u8 {
        return _.payload.asSlice();
    }

    pub fn deinit(*_) {
        _.payload.deinit();
    }

    ~init() {
        _.payload.~init();
    }
}

/// Configuration options for `WsClient.connect`.
pub struct WsClientOptions {
    origin: []const u8 = "",
    user_agent: []const u8 = "CapSurf/0.1",
    protocols: []const u8 = "",
    cookie: []const u8 = "",
    extra_headers: []const u8 = "",
    ca_file: []const u8 = "",
    ca_pem: []const u8 = "",
    insecure: bool = false,
    verify_hostname: bool = true,
    connect_timeout_ms: u32 = 10_000,
    read_timeout_ms: u32 = 10_000,
    max_message_bytes: usize = 16 * 1024 * 1024,
}

fn mapNetError(e: WsNetError): WsClientError {
    return switch (e) {
        WsNetError.InvalidHost => WsClientError.InvalidUrl,
        WsNetError.DnsFailed => WsClientError.DnsFailed,
        WsNetError.ConnectFailed => WsClientError.ConnectFailed,
        WsNetError.TlsLibraryNotFound => WsClientError.TlsLibraryNotFound,
        WsNetError.TlsInitFailed => WsClientError.TlsInitFailed,
        WsNetError.TlsHandshakeFailed => WsClientError.TlsHandshakeFailed,
        WsNetError.Timeout => WsClientError.Timeout,
        WsNetError.IoError => WsClientError.IoError,
    };
}

fn trimOwsAscii(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r");
}

fn containsAsciiIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
    }
    return false;
}

fn findResponseHeader(header_block: []const u8, target_name: []const u8): ([]const u8)? {
    let lines = std.mem.splitSequence(u8, header_block, "\r\n");
    * = lines.next(); // skip status line
    while (line := lines.next()) {
        if (line.len == 0) break;
        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
            const name = trimOwsAscii(line[0..colon]);
            if (std.ascii.eqlIgnoreCase(name, target_name)) {
                return trimOwsAscii(line[colon + 1 ..]);
            }
        }
    }
    return null;
}

fn isOfferedProtocol(offered_csv: []const u8, selected: []const u8): bool {
    if (offered_csv.len == 0 || selected.len == 0) return false;
    let parts = std.mem.splitScalar(u8, offered_csv, ',');
    while (part := parts.next()) {
        const trimmed = trimOwsAscii(part);
        if (trimmed.len > 0 && std.mem.eql(u8, trimmed, selected)) {
            return true;
        }
    }
    return false;
}

fn appendReqSlice(out: *OwnedBytes, data: []const u8): void!WsClientError {
    out.appendSlice(data) catch return WsClientError.OutOfMemory;
}

/// Real RFC 6455 TCP + TLS (`ws://` and `wss://`) WebSocket client with deterministic `~init()` RAII cleanup.
pub struct WsClient {
    alloc: std.mem.Allocator,
    fd: i32 = -1,
    is_tls: bool = false,
    tls: TlsClientConn = TlsClientConn{},
    closed: bool = false,
    close_sent: bool = false,
    max_message_bytes: usize = 16 * 1024 * 1024,
    rx_buf: OwnedBytes,
    rx_pos: usize = 0,
    selected_protocol: OwnedBytes,

    /// Connects to a `ws://` or `wss://` endpoint, performs optional TLS 1.2/1.3 handshake
    /// and completes the RFC 6455 HTTP/1.1 Upgrade handshake while preserving pipelined bytes.
    pub static fn connect(
        alloc: std.mem.Allocator,
        url: []const u8,
        opts: WsClientOptions,
    ): WsClient!WsClientError {
        const parsed = WsClientUrl.parse(url) catch return WsClientError.InvalidUrl;

        const fd = tcpConnect(
            parsed.host,
            parsed.port,
            opts.connect_timeout_ms,
            opts.read_timeout_ms,
        ) catch e => {
            return mapNetError(e);
        };

        let client = WsClient{
            alloc: alloc,
            fd: fd,
            is_tls: parsed.isTls(),
            tls: TlsClientConn{},
            closed: false,
            close_sent: false,
            max_message_bytes: opts.max_message_bytes,
            rx_buf: OwnedBytes.init(alloc),
            rx_pos: 0,
            selected_protocol: OwnedBytes.init(alloc),
        };

        if (client.is_tls) {
            client.tls = TlsClientConn.handshake(
                client.fd,
                parsed.host,
                opts.ca_file,
                opts.ca_pem,
                opts.insecure,
                opts.verify_hostname,
            ) catch e => {
                client.releaseTransport();
                return mapNetError(e);
            };
        }

        let key_buf: [32]u8 = undefined;
        const client_key = WebSocketHandshake.generateClientKey(&key_buf) catch {
            client.releaseTransport();
            return WsClientError.UpgradeFailed;
        };

        let expected_accept_buf: [32]u8 = undefined;
        const expected_accept = WebSocketHandshake.computeAcceptKey(client_key, &expected_accept_buf) catch {
            client.releaseTransport();
            return WsClientError.InvalidAcceptKey;
        };

        let host_hdr_buf: [600]u8 = undefined;
        const host_hdr_len = parsed.formatHostHeader(&host_hdr_buf) catch {
            client.releaseTransport();
            return WsClientError.InvalidUrl;
        };
        const host_hdr = host_hdr_buf[0..host_hdr_len];

        let req_buf = OwnedBytes.init(alloc);
        appendReqSlice(&req_buf, "GET ")?;
        if (parsed.resource_path.len == 0) {
            appendReqSlice(&req_buf, "/")?;
        } else {
            if (parsed.resource_path[0] == '?') {
                appendReqSlice(&req_buf, "/")?;
            }
            appendReqSlice(&req_buf, parsed.resource_path)?;
        }
        appendReqSlice(&req_buf, " HTTP/1.1\r\nHost: ")?;
        appendReqSlice(&req_buf, host_hdr)?;
        appendReqSlice(&req_buf, "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: ")?;
        appendReqSlice(&req_buf, client_key)?;
        appendReqSlice(&req_buf, "\r\nSec-WebSocket-Version: 13\r\n")?;

        if (opts.origin.len > 0) {
            appendReqSlice(&req_buf, "Origin: ")?;
            appendReqSlice(&req_buf, opts.origin)?;
            appendReqSlice(&req_buf, "\r\n")?;
        }
        if (opts.user_agent.len > 0) {
            appendReqSlice(&req_buf, "User-Agent: ")?;
            appendReqSlice(&req_buf, opts.user_agent)?;
            appendReqSlice(&req_buf, "\r\n")?;
        }
        if (opts.protocols.len > 0) {
            appendReqSlice(&req_buf, "Sec-WebSocket-Protocol: ")?;
            appendReqSlice(&req_buf, opts.protocols)?;
            appendReqSlice(&req_buf, "\r\n")?;
        }
        if (opts.cookie.len > 0) {
            appendReqSlice(&req_buf, "Cookie: ")?;
            appendReqSlice(&req_buf, opts.cookie)?;
            appendReqSlice(&req_buf, "\r\n")?;
        }
        if (opts.extra_headers.len > 0) {
            appendReqSlice(&req_buf, opts.extra_headers)?;
            if (opts.extra_headers.len < 2 ||
                opts.extra_headers[opts.extra_headers.len - 2] != '\r' ||
                opts.extra_headers[opts.extra_headers.len - 1] != '\n')
            {
                appendReqSlice(&req_buf, "\r\n")?;
            }
        }
        appendReqSlice(&req_buf, "\r\n")?;

        client.writeTransport(req_buf.asSlice()) catch e => {
            client.releaseTransport();
            return e;
        };

        // Read HTTP/1.1 101 Switching Protocols response, keeping any pipelined WS bytes after \r\n\r\n
        let hdr_end_opt: usize? = null;
        while (hdr_end_opt == null) {
            if (client.rx_buf.len >= MAX_HANDSHAKE_RESPONSE_BYTES) {
                client.releaseTransport();
                return WsClientError.UpgradeFailed;
            }
            const got = client.readMoreRx() catch e => {
                client.releaseTransport();
                return e;
            };
            if (got == 0) {
                client.releaseTransport();
                return WsClientError.UpgradeFailed;
            }
            hdr_end_opt = std.mem.indexOf(u8, client.rx_buf.asSlice(), "\r\n\r\n");
        }

        const hdr_end = hdr_end_opt.?;
        const header_block = client.rx_buf.asSlice()[0..hdr_end];

        const first_crlf_opt = std.mem.indexOf(u8, header_block, "\r\n");
        if (first_crlf_opt == null) {
            client.releaseTransport();
            return WsClientError.UpgradeFailed;
        }
        const first_crlf = first_crlf_opt.?;
        const status_line = header_block[0..first_crlf];
        if (!std.mem.startsWith(u8, status_line, "HTTP/1.1 101")) {
            client.releaseTransport();
            return WsClientError.UpgradeFailed;
        }

        const upg_opt = findResponseHeader(header_block, "Upgrade");
        if (upg_opt == null || !std.ascii.eqlIgnoreCase(upg_opt.?, "websocket")) {
            client.releaseTransport();
            return WsClientError.UpgradeFailed;
        }

        const conn_opt = findResponseHeader(header_block, "Connection");
        if (conn_opt == null || !containsAsciiIgnoreCase(conn_opt.?, "upgrade")) {
            client.releaseTransport();
            return WsClientError.UpgradeFailed;
        }

        const actual_accept_opt = findResponseHeader(header_block, "Sec-WebSocket-Accept");
        if (actual_accept_opt == null || !std.mem.eql(u8, actual_accept_opt.?, expected_accept)) {
            client.releaseTransport();
            return WsClientError.InvalidAcceptKey;
        }

        if (sel_proto := findResponseHeader(header_block, "Sec-WebSocket-Protocol")) {
            if (sel_proto.len > 0) {
                if (!isOfferedProtocol(opts.protocols, sel_proto)) {
                    client.releaseTransport();
                    return WsClientError.UpgradeFailed;
                }
                client.selected_protocol.appendSlice(sel_proto) catch {
                    client.releaseTransport();
                    return WsClientError.OutOfMemory;
                };
            }
        }

        // Preserve any pipelined WebSocket frame bytes received after \r\n\r\n
        client.rx_pos = hdr_end + 4;
        client.compactRx();
        return client;
    }

    fn writeTransport(*_, data: []const u8): void!WsClientError {
        if (data.len == 0) return;
        if (_.fd < 0) return WsClientError.Closed;
        if (_.is_tls) {
            _.tls.writeAll(data) catch e => {
                return mapNetError(e);
            };
        } else {
            tcpWriteAll(_.fd, data) catch e => {
                return mapNetError(e);
            };
        }
    }

    fn readTransport(*_, buf: []u8): usize!WsClientError {
        if (_.fd < 0) return WsClientError.Closed;
        if (_.is_tls) {
            const n = _.tls.read(buf) catch e => {
                return mapNetError(e);
            };
            return n;
        }
        const n = tcpRead(_.fd, buf) catch e => {
            return mapNetError(e);
        };
        return n;
    }

    fn readMoreRx(*_): usize!WsClientError {
        let tmp: [4096]u8 = undefined;
        const n = _.readTransport(&tmp)?;
        if (n > 0) {
            _.rx_buf.appendSlice(tmp[0..n]) catch return WsClientError.OutOfMemory;
        }
        return n;
    }

    fn rxAvailable(): usize {
        if (_.rx_pos >= _.rx_buf.len) return 0;
        return _.rx_buf.len - _.rx_pos;
    }

    fn compactRx(*_) {
        if (_.rx_pos == 0) return;
        if (_.rx_pos >= _.rx_buf.len) {
            _.rx_buf.clearRetainingCapacity();
            _.rx_pos = 0;
            return;
        }
        const rem = _.rx_buf.len - _.rx_pos;
        let mut_s = _.rx_buf.asMutSlice();
        let i: usize = 0;
        while (i < rem) : (i += 1) {
            mut_s[i] = mut_s[_.rx_pos + i];
        }
        _.rx_buf.truncate(rem);
        _.rx_pos = 0;
    }

    fn ensureRxBytes(*_, needed: usize): void!WsClientError {
        while (_.rxAvailable() < needed) {
            const n = _.readMoreRx()?;
            if (n == 0) {
                _.closed = true;
                return WsClientError.Closed;
            }
        }
    }

    fn sendMaskedFrame(*_, opcode: Opcode, payload: []const u8): void!WsClientError {
        if (_.closed || _.fd < 0) return WsClientError.Closed;
        if (opcode.isControl() && payload.len > 125) return WsClientError.ProtocolError;

        let mask_key: [4]u8 = undefined;
        fillRandom(&mask_key);

        const hdr = FrameHeader{
            .fin = true,
            .opcode = opcode,
            .masked = true,
            .payload_len = payload.len,
            .mask_key = mask_key,
        };
        const total_len = hdr.encodedSize() + payload.len;

        if (total_len <= 4096) {
            let stack_frame: [4096]u8 = undefined;
            const written = FrameBuilder.build(&stack_frame, opcode, payload, mask_key) catch {
                return WsClientError.ProtocolError;
            };
            _.writeTransport(stack_frame[0..written])?;
            return;
        }

        let heap_frame = OwnedBytes.init(_.alloc);
        heap_frame.reserve(total_len) catch return WsClientError.OutOfMemory;

        let hdr_buf: [14]u8 = undefined;
        const hdr_len = hdr.encode(&hdr_buf) catch return WsClientError.ProtocolError;
        heap_frame.appendSlice(hdr_buf[0..hdr_len]) catch return WsClientError.OutOfMemory;
        if (payload.len > 0) {
            heap_frame.appendSlice(payload) catch return WsClientError.OutOfMemory;
            const mut_slice = heap_frame.asMutSlice();
            Mask.apply(mut_slice[hdr_len .. hdr_len + payload.len], mask_key);
        }
        _.writeTransport(heap_frame.asSlice())?;
    }

    /// Sends a masked RFC 6455 UTF-8 text frame.
    pub fn sendText(*_, text: []const u8): void!WsClientError {
        _.sendMaskedFrame(.Text, text)?;
    }

    /// Sends a masked RFC 6455 binary frame.
    pub fn sendBinary(*_, data: []const u8): void!WsClientError {
        _.sendMaskedFrame(.Binary, data)?;
    }

    /// Sends a masked RFC 6455 Ping control frame (payload <= 125 bytes).
    pub fn sendPing(*_, data: []const u8): void!WsClientError {
        _.sendMaskedFrame(.Ping, data)?;
    }

    /// Sends a masked RFC 6455 Pong control frame (payload <= 125 bytes).
    pub fn sendPong(*_, data: []const u8): void!WsClientError {
        _.sendMaskedFrame(.Pong, data)?;
    }

    /// Receives the next complete WebSocket message (reassembling fragmented frames,
    /// auto-replying Pong to incoming Ping, and echoing Close on incoming Close).
    pub fn recv(*_): WsRecvMessage!WsClientError {
        if (_.closed || _.fd < 0) return WsClientError.Closed;

        let in_fragment = false;
        let out_kind = WsRecvKind.Text;
        let out_close_code: u16 = 0;
        let msg_buf = OwnedBytes.init(_.alloc);

        while (true) {
            // Read and decode RFC 6455 frame header (handles 7-bit, 16-bit, and 64-bit lengths)
            _.ensureRxBytes(2)?;
            let hdr_ready = false;
            let hdr = FrameHeader{};
            while (!hdr_ready) {
                const avail = _.rx_buf.asSlice()[_.rx_pos..];
                const decoded = FrameHeader.decode(avail) catch e => {
                    if (e == error.IncompleteHeader) {
                        const n = _.readMoreRx()?;
                        if (n == 0) {
                            _.closed = true;
                            return WsClientError.Closed;
                        }
                        continue;
                    }
                    return WsClientError.ProtocolError;
                };
                hdr = decoded;
                hdr_ready = true;
            }

            if (hdr.rsv1 || hdr.rsv2 || hdr.rsv3) {
                return WsClientError.ProtocolError;
            }
            if (hdr.masked) {
                // RFC 6455 Section 5.1: server-to-client frames MUST NOT be masked
                return WsClientError.ProtocolError;
            }
            if (hdr.payload_len > _.max_message_bytes) {
                return WsClientError.MessageTooLarge;
            }

            // Consume frame header bytes
            _.rx_pos += hdr.header_len;

            // Read exact payload bytes (may arrive across multiple TCP/TLS reads)
            if (hdr.opcode.isControl()) {
                _.ensureRxBytes(hdr.payload_len)?;
                let ctrl_payload: [125]u8 = [0; 125];
                if (hdr.payload_len > 0) {
                    const src = _.rx_buf.asSlice()[_.rx_pos .. _.rx_pos + hdr.payload_len];
                    @memcpy(ctrl_payload[0..hdr.payload_len], src);
                }
                _.rx_pos += hdr.payload_len;
                if (_.rx_pos >= 4096 || _.rx_pos >= _.rx_buf.len) {
                    _.compactRx();
                }

                const ctrl_slice = ctrl_payload[0..hdr.payload_len];

                if (hdr.opcode == .Ping) {
                    // RFC 6455 Section 5.5.3: auto-reply with masked Pong echoing payload
                    _.sendPong(ctrl_slice) catch {};
                    continue;
                }

                if (hdr.opcode == .Pong) {
                    if (in_fragment) {
                        continue;
                    }
                    msg_buf.clearRetainingCapacity();
                    if (ctrl_slice.len > 0) {
                        msg_buf.appendSlice(ctrl_slice) catch return WsClientError.OutOfMemory;
                    }
                    out_kind = .Pong;
                    out_close_code = 0;
                    break;
                }

                // Opcode.Close
                const parsed_close = ClosePayload.parse(ctrl_slice) catch {
                    _.closed = true;
                    return WsClientError.ProtocolError;
                };
                if (!_.close_sent) {
                    const echo_code: u16 = if (CloseCode.isValidWireCode(parsed_close.code)) parsed_close.code else 1000;
                    let close_frame: [160]u8 = undefined;
                    let mask_key: [4]u8 = undefined;
                    fillRandom(&mask_key);
                    const n_opt = FrameBuilder.buildCloseCode(&close_frame, echo_code, "", mask_key) catch 0;
                    if (n_opt > 0) {
                        _.writeTransport(close_frame[0..n_opt]) catch {};
                    }
                    _.close_sent = true;
                }
                _.closed = true;

                msg_buf.clearRetainingCapacity();
                if (parsed_close.reason.len > 0) {
                    msg_buf.appendSlice(parsed_close.reason) catch return WsClientError.OutOfMemory;
                }
                out_kind = .Close;
                out_close_code = parsed_close.code;
                break;
            }

            // Data frames: Text / Binary / Continue
            if (hdr.opcode == .Continue) {
                if (!in_fragment) return WsClientError.ProtocolError;
                const next_total = std.math.add(usize, msg_buf.len, hdr.payload_len) catch {
                    return WsClientError.MessageTooLarge;
                };
                if (next_total > _.max_message_bytes) return WsClientError.MessageTooLarge;
                _.readExactInto(&msg_buf, hdr.payload_len)?;
                if (!hdr.fin) continue;
                in_fragment = false;
                if (out_kind == .Text && !Utf8.isValid(msg_buf.asSlice())) {
                    return WsClientError.ProtocolError;
                }
                break;
            }

            if (in_fragment) return WsClientError.ProtocolError;

            out_kind = if (hdr.opcode == .Text) .Text else .Binary;
            msg_buf.clearRetainingCapacity();
            _.readExactInto(&msg_buf, hdr.payload_len)?;
            if (hdr.fin) {
                if (out_kind == .Text && !Utf8.isValid(msg_buf.asSlice())) {
                    return WsClientError.ProtocolError;
                }
                break;
            }

            // First fragment of a multi-frame message
            in_fragment = true;
        }

        return WsRecvMessage{
            kind: out_kind,
            payload: move msg_buf,
            close_code: out_close_code,
        };
    }

    fn readExactInto(*_, out: *OwnedBytes, count: usize): void!WsClientError {
        if (count == 0) return;
        out.reserve(count) catch return WsClientError.OutOfMemory;

        let remaining = count;
        const buffered = _.rxAvailable();
        if (buffered > 0) {
            const take = if (buffered < remaining) buffered else remaining;
            out.appendSlice(_.rx_buf.asSlice()[_.rx_pos .. _.rx_pos + take]) catch {
                return WsClientError.OutOfMemory;
            };
            _.rx_pos += take;
            remaining -= take;
            if (_.rx_pos >= 4096 || _.rx_pos >= _.rx_buf.len) {
                _.compactRx();
            }
        }

        let tmp: [4096]u8 = undefined;
        while (remaining > 0) {
            const want = if (remaining < tmp.len) remaining else tmp.len;
            const n = _.readTransport(tmp[0..want])?;
            if (n == 0) {
                _.closed = true;
                return WsClientError.Closed;
            }
            out.appendSlice(tmp[0..n]) catch return WsClientError.OutOfMemory;
            remaining -= n;
        }
    }

    /// Sends a masked RFC 6455 Close frame (if not already closed) and shuts down TLS + TCP transport.
    pub fn close(*_, code: u16, reason: []const u8) {
        if (!_.closed && !_.close_sent && _.fd >= 0) {
            const wire_code: u16 = if (CloseCode.isValidWireCode(code)) code else 1000;
            const safe_reason = if (reason.len <= 123) reason else reason[0..123];
            let frame_buf: [160]u8 = undefined;
            let mask_key: [4]u8 = undefined;
            fillRandom(&mask_key);
            const written = FrameBuilder.buildCloseCode(&frame_buf, wire_code, safe_reason, mask_key) catch 0;
            if (written > 0) {
                _.writeTransport(frame_buf[0..written]) catch {};
            }
            _.close_sent = true;
        }
        _.releaseTransport();
        _.closed = true;
    }

    fn releaseTransport(*_) {
        if (_.is_tls) {
            _.tls.close();
        }
        if (_.fd >= 0) {
            tcpClose(_.fd);
            _.fd = -1;
        }
    }

    pub fn isClosed(): bool {
        return _.closed || _.fd < 0;
    }

    pub fn selectedProtocol(): []const u8 {
        return _.selected_protocol.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.releaseTransport();
        _.closed = true;
        _.rx_buf.~init();
        _.selected_protocol.~init();
    }
}
