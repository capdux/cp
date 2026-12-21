// async-tungstenite/src/protocol.cp
// Core WebSocket protocol types: Role, Mode, CloseFrame, Message, Frame, WebSocketConfig,
// HTTP Request/Response headers, and RFC 6455 URI parsing (domain/port/uriMode).

const std = @import("std");
import { Utf8 } from "cap:string";
import { WsError, UrlError, ProtocolError } from "./error.cp";

pub const WS_MAGIC_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

pub enum Opcode: u4 {
    Continue = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,

    fn isControl(): bool { return (@intFromEnum(_) & 0x8) != 0; }
    fn isData(): bool { return _ == .Text || _ == .Binary || _ == .Continue; }

    static fn fromU4(raw: u4): Opcode? {
        return switch (raw) {
            0x0 => Opcode.Continue,
            0x1 => Opcode.Text,
            0x2 => Opcode.Binary,
            0x8 => Opcode.Close,
            0x9 => Opcode.Ping,
            0xA => Opcode.Pong,
            else => null,
        };
    }
}

pub enum CloseCode: u16 {
    NormalClosure = 1000,
    GoingAway = 1001,
    ProtocolError = 1002,
    UnsupportedData = 1003,
    NoStatusReceived = 1005,
    AbnormalClosure = 1006,
    InvalidFramePayload = 1007,
    PolicyViolation = 1008,
    MessageTooBig = 1009,
    MissingExtension = 1010,
    InternalError = 1011,

    static fn isValidWireCode(code: u16): bool {
        if (code >= 1000 && code <= 1003) return true;
        if (code >= 1007 && code <= 1011) return true;
        if (code >= 3000 && code <= 4999) return true;
        return false;
    }

    static fn fromU16(code: u16): CloseCode? {
        return switch (code) {
            1000 => CloseCode.NormalClosure,
            1001 => CloseCode.GoingAway,
            1002 => CloseCode.ProtocolError,
            1003 => CloseCode.UnsupportedData,
            1005 => CloseCode.NoStatusReceived,
            1006 => CloseCode.AbnormalClosure,
            1007 => CloseCode.InvalidFramePayload,
            1008 => CloseCode.PolicyViolation,
            1009 => CloseCode.MessageTooBig,
            1010 => CloseCode.MissingExtension,
            1011 => CloseCode.InternalError,
            else => null,
        };
    }
}

pub struct Mask {
    static fn apply(buf: []u8, key: [4]u8) {
        let i: usize = 0;
        while (i < buf.len) : (i += 1) {
            buf[i] ^= key[i & 3];
        }
    }
}

let g_prng_seed: u64 = 0x9E3779B97F4A7C15;

pub fn fillRandomBytes(dst: []u8) {
    g_prng_seed +%= 0x517CC1B727220A95;
    let prng = std.Random.DefaultPrng.init(g_prng_seed);
    prng.random().bytes(dst);
}

pub struct ClosePayload {
    code: u16 = 1000,
    reason: []const u8 = "",

    static fn parse(payload: []const u8): ClosePayload! {
        if (payload.len > 125) return err.ControlFrameTooLarge;
        if (payload.len == 0) return ClosePayload{ code: 1005, reason: "" };
        if (payload.len == 1) return err.InvalidClosePayload;
        const code = std.mem.readInt(u16, payload[0..2], .big);
        if (!CloseCode.isValidWireCode(code)) return err.InvalidClosePayload;
        const reason = payload[2..];
        if (reason.len > 0 && !Utf8.isValid(reason)) return err.InvalidUtf8;
        return ClosePayload{ code: code, reason: reason };
    }

    static fn encode(dst: []u8, code: u16, reason: []const u8): usize! {
        if (!CloseCode.isValidWireCode(code)) return err.InvalidClosePayload;
        if (reason.len > 123) return err.ControlFrameTooLarge;
        if (reason.len > 0 && !Utf8.isValid(reason)) return err.InvalidUtf8;
        const total = 2 + reason.len;
        if (dst.len < total) return err.BufferTooSmall;
        std.mem.writeInt(u16, dst[0..2], code, .big);
        if (reason.len > 0) @memcpy(dst[2..total], reason);
        return total;
    }
}

pub struct FrameHeader {
    fin: bool = true,
    rsv1: bool = false,
    rsv2: bool = false,
    rsv3: bool = false,
    opcode: Opcode = .Text,
    masked: bool = false,
    payload_len: usize = 0,
    mask_key: [4]u8 = [0, 0, 0, 0],
    header_len: usize = 2,

    fn encodedSize(): usize {
        let needed: usize = 2;
        if (_.payload_len >= 126 && _.payload_len <= 0xFFFF) needed += 2
        else if (_.payload_len > 0xFFFF) needed += 8;
        if (_.masked) needed += 4;
        return needed;
    }

    fn encode(dst: []u8): usize! {
        if (_.opcode.isControl() && (!_.fin || _.payload_len > 125)) return err.InvalidControlFrame;
        const needed = _.encodedSize();
        if (dst.len < needed) return err.BufferTooSmall;
        let b0: u8 = @intFromEnum(_.opcode);
        if (_.fin) b0 |= 0x80;
        if (_.rsv1) b0 |= 0x40;
        if (_.rsv2) b0 |= 0x20;
        if (_.rsv3) b0 |= 0x10;
        dst[0] = b0;
        let b1: u8 = if (_.masked) 0x80 else 0;
        let offset: usize = 2;
        if (_.payload_len <= 125) {
            dst[1] = b1 | @as(u8, @truncate(_.payload_len));
        } else if (_.payload_len <= 0xFFFF) {
            dst[1] = b1 | 126;
            std.mem.writeInt(u16, dst[offset .. offset + 2][0..2], @as(u16, @truncate(_.payload_len)), .big);
            offset += 2;
        } else {
            dst[1] = b1 | 127;
            std.mem.writeInt(u64, dst[offset .. offset + 8][0..8], @as(u64, _.payload_len), .big);
            offset += 8;
        }
        if (_.masked) {
            @memcpy(dst[offset .. offset + 4], &_.mask_key);
            offset += 4;
        }
        return offset;
    }
}

pub enum Role: u8 {
    Server = 0,
    Client = 1,
    fn isClient(): bool { return _ == .Client; }
    fn isServer(): bool { return _ == .Server; }
}

pub enum Mode: u8 {
    Plain = 0,
    Tls = 1,
    fn isTls(): bool { return _ == .Tls; }
}

pub struct CloseFrame {
    code: u16 = 1000,
    reason: []const u8 = "",
    owned_reason: ([]u8)? = null,

    static fn new(code: u16, reason: []const u8): CloseFrame { return CloseFrame{ code: code, reason: reason, owned_reason: null }; }
    static fn normal(reason: []const u8): CloseFrame { return CloseFrame{ code: @intFromEnum(CloseCode.NormalClosure), reason: reason, owned_reason: null }; }
    static fn fromCode(code: CloseCode, reason: []const u8): CloseFrame { return CloseFrame{ code: @intFromEnum(code), reason: reason, owned_reason: null }; }

    static fn cloneAlloc(alloc: std.mem.Allocator, code: u16, reason: []const u8): CloseFrame! {
        if (reason.len == 0) return CloseFrame{ code: code, reason: "", owned_reason: null };
        const dup = unsafe { alloc.dupe(u8, reason) }?;
        return CloseFrame{ code: code, reason: dup, owned_reason: dup };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (buf := _.owned_reason) {
            unsafe { alloc.free(buf); }
            _.owned_reason = null;
            _.reason = "";
        }
    }

    fn closeCode(): CloseCode? { return CloseCode.fromU16(_.code); }
    fn isValidWire(): bool { return CloseCode.isValidWireCode(_.code); }
    fn encodePayload(dst: []u8): usize! { return ClosePayload.encode(dst, _.code, _.reason); }

    static fn parsePayload(payload: []const u8): CloseFrame! {
        const parsed = ClosePayload.parse(payload)?;
        return CloseFrame{ code: parsed.code, reason: parsed.reason, owned_reason: null };
    }
}

pub struct Frame {
    header: FrameHeader = FrameHeader{},
    payload: std.ArrayList(u8) = .empty,

    static fn init(opcode: Opcode, fin: bool): Frame {
        return Frame{ header: FrameHeader{ fin: fin, opcode: opcode, masked: false, payload_len: 0 }, payload: .empty };
    }

    static fn fromPayload(alloc: std.mem.Allocator, opcode: Opcode, bytes: []const u8, fin: bool): Frame! {
        let f = Frame.init(opcode, fin);
        if (bytes.len > 0) {
            f.payload.appendSlice(alloc, bytes)?;
            f.header.payload_len = bytes.len;
        }
        return f;
    }

    static fn message(alloc: std.mem.Allocator, bytes: []const u8, opcode: Opcode, is_final: bool): Frame! {
        return Frame.fromPayload(alloc, opcode, bytes, is_final);
    }
    static fn ping(alloc: std.mem.Allocator, bytes: []const u8): Frame! { return Frame.fromPayload(alloc, .Ping, bytes, true); }
    static fn pong(alloc: std.mem.Allocator, bytes: []const u8): Frame! { return Frame.fromPayload(alloc, .Pong, bytes, true); }

    static fn close(alloc: std.mem.Allocator, frame: CloseFrame?): Frame! {
        if (cf := frame) {
            let tmp: [125]u8 = undefined;
            const n = cf.encodePayload(tmp[0..])?;
            return Frame.fromPayload(alloc, .Close, tmp[0..n], true);
        }
        return Frame.fromPayload(alloc, .Close, "", true);
    }

    fn deinit(*_, alloc: std.mem.Allocator) { _.payload.deinit(alloc); }
    fn len(): usize { return _.payload.items.len; }
    fn isEmpty(): bool { return _.payload.items.len == 0; }
    fn data(): []const u8 { return _.payload.items; }
    fn setMask(*_, mask_key: [4]u8) { _.header.masked = true; _.header.mask_key = mask_key; }
    fn clearMask(*_) { _.header.masked = false; _.header.mask_key = [0, 0, 0, 0]; }

    fn encodeTo(out: *std.ArrayList(u8), alloc: std.mem.Allocator): usize! {
        let hdr = _.header;
        hdr.payload_len = _.payload.items.len;
        const hdr_size = hdr.encodedSize();
        const total = hdr_size + hdr.payload_len;
        const start = out.items.len;
        out.resize(alloc, start + total)?;
        const written_hdr = hdr.encode(out.items[start .. start + hdr_size])?;
        if (hdr.payload_len > 0) {
            @memcpy(out.items[start + written_hdr .. start + total], _.payload.items);
            if (hdr.masked) Mask.apply(out.items[start + written_hdr .. start + total], hdr.mask_key);
        }
        return total;
    }
}

pub enum MessageKind: u8 { Text = 0, Binary = 1, Ping = 2, Pong = 3, Close = 4, Frame = 5 }

pub struct WsMessage {
    kind: MessageKind = .Text,
    data: std.ArrayList(u8) = .empty,
    close_frame: CloseFrame? = null,
    raw_opcode: Opcode = .Text,
    fin: bool = true,

    static fn makePayload(alloc: std.mem.Allocator, kind: MessageKind, op: Opcode, bytes: []const u8): WsMessage! {
        let m = WsMessage{ kind: kind, raw_opcode: op, fin: true };
        if (bytes.len > 0) m.data.appendSlice(alloc, bytes)?;
        return m;
    }

    static fn text(alloc: std.mem.Allocator, s: []const u8): WsMessage! { return WsMessage.makePayload(alloc, .Text, .Text, s); }
    static fn binary(alloc: std.mem.Allocator, bytes: []const u8): WsMessage! { return WsMessage.makePayload(alloc, .Binary, .Binary, bytes); }
    static fn ping(alloc: std.mem.Allocator, bytes: []const u8): WsMessage! { return WsMessage.makePayload(alloc, .Ping, .Ping, bytes); }
    static fn pong(alloc: std.mem.Allocator, bytes: []const u8): WsMessage! { return WsMessage.makePayload(alloc, .Pong, .Pong, bytes); }

    static fn close(alloc: std.mem.Allocator, cf: CloseFrame?): WsMessage! {
        let m = WsMessage{ kind: .Close, raw_opcode: .Close, fin: true };
        if (c := cf) m.close_frame = CloseFrame.cloneAlloc(alloc, c.code, c.reason)?;
        return m;
    }

    static fn fromFrame(alloc: std.mem.Allocator, f: Frame): WsMessage! {
        let m = WsMessage{ kind: .Frame, raw_opcode: f.header.opcode, fin: f.header.fin };
        if (f.payload.items.len > 0) m.data.appendSlice(alloc, f.payload.items)?;
        return m;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
        if (*cf := _.close_frame) cf.deinit(alloc);
        _.close_frame = null;
    }

    fn clone(alloc: std.mem.Allocator): WsMessage! {
        let m = WsMessage{ kind: _.kind, raw_opcode: _.raw_opcode, fin: _.fin };
        if (_.data.items.len > 0) m.data.appendSlice(alloc, _.data.items)?;
        if (cf := _.close_frame) m.close_frame = CloseFrame.cloneAlloc(alloc, cf.code, cf.reason)?;
        return m;
    }

    fn isText(): bool { return _.kind == .Text; }
    fn isBinary(): bool { return _.kind == .Binary; }
    fn isPing(): bool { return _.kind == .Ping; }
    fn isPong(): bool { return _.kind == .Pong; }
    fn isClose(): bool { return _.kind == .Close; }
    fn isFrame(): bool { return _.kind == .Frame; }
    fn isEmpty(): bool { return _.len() == 0; }
    fn asBytes(): []const u8 { return _.data.items; }

    fn len(): usize {
        if (_.kind == .Close) {
            if (cf := _.close_frame) return 2 + cf.reason.len;
            return 0;
        }
        return _.data.items.len;
    }

    fn asText(): ([]const u8)? {
        if (_.kind == .Text || Utf8.isValid(_.data.items)) return _.data.items;
        return null;
    }

    fn intoData(alloc: std.mem.Allocator): ([]u8)! {
        if (_.kind == .Close) {
            if (cf := _.close_frame) {
                let tmp: [125]u8 = undefined;
                const n = cf.encodePayload(tmp[0..])?;
                return unsafe { alloc.dupe(u8, tmp[0..n]) };
            }
            return unsafe { alloc.dupe(u8, "") };
        }
        return unsafe { alloc.dupe(u8, _.data.items) };
    }

    fn opcode(): Opcode {
        return switch (_.kind) {
            .Text => .Text,
            .Binary => .Binary,
            .Ping => .Ping,
            .Pong => .Pong,
            .Close => .Close,
            .Frame => _.raw_opcode,
        };
    }
}

pub struct WebSocketConfig {
    read_buffer_size: usize = 128 * 1024,
    write_buffer_size: usize = 128 * 1024,
    max_write_buffer_size: usize = 1024 * 1024 * 16,
    max_message_size: usize? = 64 * 1024 * 1024,
    max_frame_size: usize? = 16 * 1024 * 1024,
    accept_unmasked_frames: bool = false,

    static fn defaultConfig(): WebSocketConfig { return WebSocketConfig{}; }
    fn readBufferSize(size: usize): WebSocketConfig {
        return WebSocketConfig{
            read_buffer_size: size, write_buffer_size: _.write_buffer_size, max_write_buffer_size: _.max_write_buffer_size,
            max_message_size: _.max_message_size, max_frame_size: _.max_frame_size, accept_unmasked_frames: _.accept_unmasked_frames,
        };
    }
    fn writeBufferSize(size: usize): WebSocketConfig {
        return WebSocketConfig{
            read_buffer_size: _.read_buffer_size, write_buffer_size: size, max_write_buffer_size: _.max_write_buffer_size,
            max_message_size: _.max_message_size, max_frame_size: _.max_frame_size, accept_unmasked_frames: _.accept_unmasked_frames,
        };
    }
    fn maxWriteBufferSize(size: usize): WebSocketConfig {
        return WebSocketConfig{
            read_buffer_size: _.read_buffer_size, write_buffer_size: _.write_buffer_size, max_write_buffer_size: size,
            max_message_size: _.max_message_size, max_frame_size: _.max_frame_size, accept_unmasked_frames: _.accept_unmasked_frames,
        };
    }
    fn maxMessageSize(size: usize?): WebSocketConfig {
        return WebSocketConfig{
            read_buffer_size: _.read_buffer_size, write_buffer_size: _.write_buffer_size, max_write_buffer_size: _.max_write_buffer_size,
            max_message_size: size, max_frame_size: _.max_frame_size, accept_unmasked_frames: _.accept_unmasked_frames,
        };
    }
    fn maxFrameSize(size: usize?): WebSocketConfig {
        return WebSocketConfig{
            read_buffer_size: _.read_buffer_size, write_buffer_size: _.write_buffer_size, max_write_buffer_size: _.max_write_buffer_size,
            max_message_size: _.max_message_size, max_frame_size: size, accept_unmasked_frames: _.accept_unmasked_frames,
        };
    }
    fn acceptUnmaskedFrames(accept: bool): WebSocketConfig {
        return WebSocketConfig{
            read_buffer_size: _.read_buffer_size, write_buffer_size: _.write_buffer_size, max_write_buffer_size: _.max_write_buffer_size,
            max_message_size: _.max_message_size, max_frame_size: _.max_frame_size, accept_unmasked_frames: accept,
        };
    }
}

pub struct HeaderEntry {
    name: []const u8 = "",
    value: []const u8 = "",
    owned_name: ([]u8)? = null,
    owned_value: ([]u8)? = null,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (n := _.owned_name) unsafe { alloc.free(n); }
        if (v := _.owned_value) unsafe { alloc.free(v); }
        _.owned_name = null;
        _.owned_value = null;
    }
}

pub struct HttpHeaders {
    entries: std.ArrayList(HeaderEntry) = .empty,

    static fn init(): HttpHeaders { return HttpHeaders{ entries: .empty }; }
    fn deinit(*_, alloc: std.mem.Allocator) {
        for (*entry of _.entries.items) entry.deinit(alloc);
        _.entries.deinit(alloc);
    }
    fn append(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): ! {
        const dn = unsafe { alloc.dupe(u8, name) }?;
        const dv = unsafe { alloc.dupe(u8, value) }?;
        _.entries.append(alloc, HeaderEntry{ name: dn, value: dv, owned_name: dn, owned_value: dv })?;
    }
    fn insert(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): ! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.ascii.eqlIgnoreCase(_.entries.items[i].name, name)) {
                if (old_v := _.entries.items[i].owned_value) unsafe { alloc.free(old_v); }
                const dv = unsafe { alloc.dupe(u8, value) }?;
                _.entries.items[i].value = dv;
                _.entries.items[i].owned_value = dv;
                return;
            }
        }
        _.append(alloc, name, value)?;
    }
    fn get(name: []const u8): ([]const u8)? {
        for (entry of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(entry.name, name)) return entry.value;
        }
        return null;
    }
    fn contains(name: []const u8): bool { return _.get(name) != null; }
    fn len(): usize { return _.entries.items.len; }
}

pub struct UriParts {
    scheme: []const u8 = "",
    host: []const u8 = "",
    raw_host: []const u8 = "",
    port: u16? = null,
    path_and_query: []const u8 = "/",
    is_ipv6: bool = false,
}

/// Parses a `ws://` or `wss://` URI, validating IPv6 brackets, host, port, and path.
pub fn parseWsUri(raw: []const u8): UriParts! {
    const sep = std.mem.indexOf(u8, raw, "://") ?? return error.InvalidUri;
    const scheme = raw[0..sep];
    if (!std.mem.eql(u8, scheme, "ws") && !std.mem.eql(u8, scheme, "wss")) return error.UnsupportedUrlScheme;
    const rest = raw[sep + 3 ..];
    if (rest.len == 0) return error.NoHostName;

    let path_start: usize = rest.len;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        if (rest[i] == '/' || rest[i] == '?') { path_start = i; break; }
    }
    const authority = rest[0..path_start];
    const path_and_query = if (path_start < rest.len) rest[path_start..] else "/";
    if (authority.len == 0) return error.EmptyHostName;

    if (authority[0] == '[') {
        const close_idx = std.mem.indexOfScalar(u8, authority, ']') ?? return error.InvalidUri;
        if (close_idx <= 1) return error.InvalidUri;
        const inner_host = authority[1..close_idx];
        for (ch of inner_host) {
            const ok = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F') || ch == ':' || ch == '.';
            if (!ok) return error.InvalidUri;
        }
        let parsed_port: u16? = null;
        if (close_idx + 1 < authority.len) {
            if (authority[close_idx + 1] != ':') return error.InvalidUri;
            const port_str = authority[close_idx + 2 ..];
            if (port_str.len == 0) return error.InvalidPort;
            parsed_port = std.fmt.parseInt(u16, port_str, 10) catch return error.InvalidPort;
        }
        return UriParts{
            scheme: scheme, host: inner_host, raw_host: authority[0 .. close_idx + 1],
            port: parsed_port, path_and_query: path_and_query, is_ipv6: true,
        };
    }

    if (std.mem.indexOfScalar(u8, authority, '[') != null || std.mem.indexOfScalar(u8, authority, ']') != null) return error.InvalidUri;

    let host_part = authority;
    let parsed_port: u16? = null;
    if (colon := std.mem.lastIndexOfScalar(u8, authority, ':')) {
        host_part = authority[0..colon];
        const port_str = authority[colon + 1 ..];
        if (port_str.len == 0) return error.InvalidPort;
        parsed_port = std.fmt.parseInt(u16, port_str, 10) catch return error.InvalidPort;
    }
    if (host_part.len == 0) return error.EmptyHostName;
    for (ch of host_part) {
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') return error.InvalidUri;
    }

    return UriParts{
        scheme: scheme, host: host_part, raw_host: host_part,
        port: parsed_port, path_and_query: path_and_query, is_ipv6: false,
    };
}

pub struct ClientRequest {
    uri: []const u8 = "",
    parts: UriParts = UriParts{},
    headers: HttpHeaders = HttpHeaders{},

    static fn fromUri(uri: []const u8): ClientRequest! {
        return ClientRequest{ uri: uri, parts: parseWsUri(uri)?, headers: HttpHeaders.init() };
    }
    fn deinit(*_, alloc: std.mem.Allocator) { _.headers.deinit(alloc); }
    fn hostHeader(buf: []u8): ([]const u8)! {
        if (p := _.parts.port) return std.fmt.bufPrint(buf, "{s}:{d}", .{ _.parts.raw_host, p });
        return _.parts.raw_host;
    }
}

pub struct ServerResponse {
    status: u16 = 101,
    reason: []const u8 = "Switching Protocols",
    headers: HttpHeaders = HttpHeaders{},

    static fn switchingProtocols(): ServerResponse { return ServerResponse{ status: 101, reason: "Switching Protocols", headers: HttpHeaders.init() }; }
    static fn errorResponse(status: u16, reason: []const u8): ServerResponse { return ServerResponse{ status: status, reason: reason, headers: HttpHeaders.init() }; }
    fn deinit(*_, alloc: std.mem.Allocator) { _.headers.deinit(alloc); }
}

/// Extracts the domain/host from a `ClientRequest`, stripping IPv6 brackets (`[::1]` -> `::1`).
pub fn domain(request: ClientRequest): ([]const u8)! {
    if (request.parts.host.len == 0) return error.NoHostName;
    const h = request.parts.host;
    if (h.len >= 2 && h[0] == '[' && h[h.len - 1] == ']') return h[1 .. h.len - 1];
    return h;
}

/// Extracts the target port from a `ClientRequest`, defaulting to 80 for `ws` and 443 for `wss`.
pub fn port(request: ClientRequest): u16! {
    if (p := request.parts.port) return p;
    if (std.mem.eql(u8, request.parts.scheme, "wss")) return 443;
    if (std.mem.eql(u8, request.parts.scheme, "ws")) return 80;
    return error.UnsupportedUrlScheme;
}

/// Determines whether a URI uses plain TCP (`ws`) or TLS (`wss`).
pub fn uriMode(uri: []const u8): Mode! {
    if (std.mem.startsWith(u8, uri, "wss://")) return .Tls;
    if (std.mem.startsWith(u8, uri, "ws://")) return .Plain;
    return error.UnsupportedUrlScheme;
}
