// packages/soup3/src/http2_frames.cp — RFC 9113 HTTP/2 Binary Framing, Settings, Flow Control & HPACK Static Table

const std = @import("std");
import { SoupErr } from "./enums_flags.cp";

pub const HTTP2_CLIENT_PREFACE: []const u8 = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
pub const HTTP2_FRAME_HEADER_SIZE: usize = 9;
pub const HTTP2_DEFAULT_WINDOW_SIZE: i32 = 65535;
pub const HTTP2_DEFAULT_MAX_FRAME_SIZE: u32 = 16384;

pub enum Http2FrameType: u8 {
    Data = 0x0,
    Headers = 0x1,
    Priority = 0x2,
    RstStream = 0x3,
    Settings = 0x4,
    PushPromise = 0x5,
    Ping = 0x6,
    GoAway = 0x7,
    WindowUpdate = 0x8,
    Continuation = 0x9,
}

pub fn http2FrameTypeFromU8(v: u8): (Http2FrameType)? {
    switch (v) {
        0x0 => return Http2FrameType.Data,
        0x1 => return Http2FrameType.Headers,
        0x2 => return Http2FrameType.Priority,
        0x3 => return Http2FrameType.RstStream,
        0x4 => return Http2FrameType.Settings,
        0x5 => return Http2FrameType.PushPromise,
        0x6 => return Http2FrameType.Ping,
        0x7 => return Http2FrameType.GoAway,
        0x8 => return Http2FrameType.WindowUpdate,
        0x9 => return Http2FrameType.Continuation,
        else => return null,
    }
}

pub enum Http2ErrorCode: u32 {
    NoError = 0x0,
    ProtocolError = 0x1,
    InternalError = 0x2,
    FlowControlError = 0x3,
    SettingsTimeout = 0x4,
    StreamClosed = 0x5,
    FrameSizeError = 0x6,
    RefusedStream = 0x7,
    Cancel = 0x8,
    CompressionError = 0x9,
    ConnectError = 0xA,
    EnhanceYourCalm = 0xB,
    InadequateSecurity = 0xC,
    Http11Required = 0xD,
}

pub const H2_FLAG_ACK: u8 = 0x01;
pub const H2_FLAG_END_STREAM: u8 = 0x01;
pub const H2_FLAG_END_HEADERS: u8 = 0x04;
pub const H2_FLAG_PADDED: u8 = 0x08;
pub const H2_FLAG_PRIORITY: u8 = 0x20;

pub struct Http2FrameHeader {
    pub length: u32;
    pub frame_type: Http2FrameType;
    pub flags: u8;
    pub stream_id: u32;

    pub static fn init(length: u32, frame_type: Http2FrameType, flags: u8, stream_id: u32): Http2FrameHeader {
        return Http2FrameHeader {
            length: length & 0x00FFFFFF,
            frame_type: frame_type,
            flags: flags,
            stream_id: stream_id & 0x7FFFFFFF,
        };
    }

    pub fn encode(out: []u8): !void {
        if (out.len < 9) { return SoupErr.CapacityExceeded; }
        out[0] = @intCast((_.length >> 16) & 0xFF);
        out[1] = @intCast((_.length >> 8) & 0xFF);
        out[2] = @intCast(_.length & 0xFF);
        out[3] = @intFromEnum(_.frame_type);
        out[4] = _.flags;
        std.mem.writeInt(u32, out[5..9], _.stream_id & 0x7FFFFFFF, .big);
    }

    pub static fn decode(raw: []const u8): !Http2FrameHeader {
        if (raw.len < 9) { return SoupErr.InvalidHeader; }
        const len_val: u32 = (@as(u32, raw[0]) << 16) | (@as(u32, raw[1]) << 8) | @as(u32, raw[2]);
        const ft = http2FrameTypeFromU8(raw[3]) orelse return SoupErr.InvalidHeader;
        const fl = raw[4];
        const sid = std.mem.readInt(u32, raw[5..9], .big) & 0x7FFFFFFF;
        return Http2FrameHeader { length: len_val, frame_type: ft, flags: fl, stream_id: sid };
    }

    pub fn isEndStream(): bool { return (_.flags & H2_FLAG_END_STREAM) != 0; }
    pub fn isEndHeaders(): bool { return (_.flags & H2_FLAG_END_HEADERS) != 0; }
    pub fn isAck(): bool { return (_.flags & H2_FLAG_ACK) != 0; }
}

pub struct Http2Settings {
    pub header_table_size: u32;
    pub enable_push: bool;
    pub max_concurrent_streams: u32;
    pub initial_window_size: u32;
    pub max_frame_size: u32;
    pub max_header_list_size: u32;

    pub static fn defaultSettings(): Http2Settings {
        return Http2Settings {
            header_table_size: 4096,
            enable_push: true,
            max_concurrent_streams: 100,
            initial_window_size: 65535,
            max_frame_size: 16384,
            max_header_list_size: 65536,
        };
    }

    pub fn applyParam(*_, id: u16, val: u32): !void {
        switch (id) {
            0x1 => _.header_table_size = val,
            0x2 => {
                if (val > 1) { return SoupErr.InvalidHeader; }
                _.enable_push = val == 1;
            },
            0x3 => _.max_concurrent_streams = val,
            0x4 => {
                if (val > 0x7FFFFFFF) { return SoupErr.InvalidHeader; }
                _.initial_window_size = val;
            },
            0x5 => {
                if (val < 16384 || val > 16777215) { return SoupErr.InvalidHeader; }
                _.max_frame_size = val;
            },
            0x6 => _.max_header_list_size = val,
            else => {},
        }
    }

    pub fn encodePayload(out: []u8): !usize {
        if (out.len < 36) { return SoupErr.CapacityExceeded; }
        std.mem.writeInt(u16, out[0..2], 0x1, .big);
        std.mem.writeInt(u32, out[2..6], _.header_table_size, .big);
        std.mem.writeInt(u16, out[6..8], 0x2, .big);
        std.mem.writeInt(u32, out[8..12], if (_.enable_push) @as(u32, 1) else @as(u32, 0), .big);
        std.mem.writeInt(u16, out[12..14], 0x3, .big);
        std.mem.writeInt(u32, out[14..18], _.max_concurrent_streams, .big);
        std.mem.writeInt(u16, out[18..20], 0x4, .big);
        std.mem.writeInt(u32, out[20..24], _.initial_window_size, .big);
        std.mem.writeInt(u16, out[24..26], 0x5, .big);
        std.mem.writeInt(u32, out[26..30], _.max_frame_size, .big);
        std.mem.writeInt(u16, out[30..32], 0x6, .big);
        std.mem.writeInt(u32, out[32..36], _.max_header_list_size, .big);
        return 36;
    }

    pub fn decodePayload(*_, payload: []const u8): !void {
        if ((payload.len % 6) != 0) { return SoupErr.InvalidHeader; }
        let pos: usize = 0;
        while (pos + 6 <= payload.len) {
            const id = std.mem.readInt(u16, payload[pos..][0..2], .big);
            const val = std.mem.readInt(u32, payload[(pos + 2)..][0..4], .big);
            try _.applyParam(id, val);
            pos = pos + 6;
        }
    }
}

pub enum Http2StreamState: u8 {
    Idle = 0,
    Open = 1,
    HalfClosedLocal = 2,
    HalfClosedRemote = 3,
    Closed = 4,
}

pub struct Http2FlowControl {
    pub send_window: i32;
    pub recv_window: i32;

    pub static fn init(initial_window: i32): Http2FlowControl {
        return Http2FlowControl { send_window: initial_window, recv_window: initial_window };
    }

    pub fn consumeSend(*_, bytes: i32): bool {
        if (bytes > _.send_window) { return false; }
        _.send_window = _.send_window - bytes;
        return true;
    }

    pub fn replenishSend(*_, increment: i32): !void {
        if (increment <= 0) { return SoupErr.InvalidHeader; }
        const next: i64 = @as(i64, _.send_window) + @as(i64, increment);
        if (next > 0x7FFFFFFF) { return SoupErr.PayloadTooLarge; }
        _.send_window = @intCast(next);
    }

    pub fn consumeRecv(*_, bytes: i32): bool {
        if (bytes > _.recv_window) { return false; }
        _.recv_window = _.recv_window - bytes;
        return true;
    }
}

// RFC 7541 HPACK Static Table (all 61 standard entries)
pub struct HpackEntry {
    pub name: []const u8;
    pub value: []const u8;
}

pub fn hpackStaticLookup(index: u8): (HpackEntry)? {
    switch (index) {
        1 => return HpackEntry { name: ":authority", value: "" },
        2 => return HpackEntry { name: ":method", value: "GET" },
        3 => return HpackEntry { name: ":method", value: "POST" },
        4 => return HpackEntry { name: ":path", value: "/" },
        5 => return HpackEntry { name: ":path", value: "/index.html" },
        6 => return HpackEntry { name: ":scheme", value: "http" },
        7 => return HpackEntry { name: ":scheme", value: "https" },
        8 => return HpackEntry { name: ":status", value: "200" },
        9 => return HpackEntry { name: ":status", value: "204" },
        10 => return HpackEntry { name: ":status", value: "206" },
        11 => return HpackEntry { name: ":status", value: "304" },
        12 => return HpackEntry { name: ":status", value: "400" },
        13 => return HpackEntry { name: ":status", value: "404" },
        14 => return HpackEntry { name: ":status", value: "500" },
        15 => return HpackEntry { name: "accept-charset", value: "" },
        16 => return HpackEntry { name: "accept-encoding", value: "gzip, deflate" },
        17 => return HpackEntry { name: "accept-language", value: "" },
        18 => return HpackEntry { name: "accept-ranges", value: "" },
        19 => return HpackEntry { name: "accept", value: "" },
        20 => return HpackEntry { name: "access-control-allow-origin", value: "" },
        21 => return HpackEntry { name: "age", value: "" },
        22 => return HpackEntry { name: "allow", value: "" },
        23 => return HpackEntry { name: "authorization", value: "" },
        24 => return HpackEntry { name: "cache-control", value: "" },
        25 => return HpackEntry { name: "content-disposition", value: "" },
        26 => return HpackEntry { name: "content-encoding", value: "" },
        27 => return HpackEntry { name: "content-language", value: "" },
        28 => return HpackEntry { name: "content-length", value: "" },
        29 => return HpackEntry { name: "content-location", value: "" },
        30 => return HpackEntry { name: "content-range", value: "" },
        31 => return HpackEntry { name: "content-type", value: "" },
        32 => return HpackEntry { name: "cookie", value: "" },
        33 => return HpackEntry { name: "date", value: "" },
        34 => return HpackEntry { name: "etag", value: "" },
        35 => return HpackEntry { name: "expect", value: "" },
        36 => return HpackEntry { name: "expires", value: "" },
        37 => return HpackEntry { name: "from", value: "" },
        38 => return HpackEntry { name: "host", value: "" },
        39 => return HpackEntry { name: "if-match", value: "" },
        40 => return HpackEntry { name: "if-modified-since", value: "" },
        41 => return HpackEntry { name: "if-none-match", value: "" },
        42 => return HpackEntry { name: "if-range", value: "" },
        43 => return HpackEntry { name: "if-unmodified-since", value: "" },
        44 => return HpackEntry { name: "last-modified", value: "" },
        45 => return HpackEntry { name: "link", value: "" },
        46 => return HpackEntry { name: "location", value: "" },
        47 => return HpackEntry { name: "max-forwards", value: "" },
        48 => return HpackEntry { name: "proxy-authenticate", value: "" },
        49 => return HpackEntry { name: "proxy-authorization", value: "" },
        50 => return HpackEntry { name: "range", value: "" },
        51 => return HpackEntry { name: "referer", value: "" },
        52 => return HpackEntry { name: "refresh", value: "" },
        53 => return HpackEntry { name: "retry-after", value: "" },
        54 => return HpackEntry { name: "server", value: "" },
        55 => return HpackEntry { name: "set-cookie", value: "" },
        56 => return HpackEntry { name: "strict-transport-security", value: "" },
        57 => return HpackEntry { name: "transfer-encoding", value: "" },
        58 => return HpackEntry { name: "user-agent", value: "" },
        59 => return HpackEntry { name: "vary", value: "" },
        60 => return HpackEntry { name: "via", value: "" },
        61 => return HpackEntry { name: "www-authenticate", value: "" },
        else => return null,
    }
}

pub fn hpackEncodeInt(val_in: u64, prefix_bits: u4, first_byte_mask: u8, out: []u8): !usize {
    if (out.len == 0 || prefix_bits == 0 || prefix_bits > 8) { return SoupErr.CapacityExceeded; }
    const max_prefix: u64 = (@as(u64, 1) << @as(u6, @intCast(prefix_bits))) - 1;
    if (val_in < max_prefix) {
        out[0] = first_byte_mask | @as(u8, @intCast(val_in));
        return 1;
    }
    out[0] = first_byte_mask | @as(u8, @intCast(max_prefix));
    let rem = val_in - max_prefix;
    let w: usize = 1;
    while (rem >= 128) {
        if (w >= out.len) { return SoupErr.CapacityExceeded; }
        out[w] = @as(u8, @intCast((rem & 0x7F) | 0x80));
        rem = rem >> 7;
        w = w + 1;
    }
    if (w >= out.len) { return SoupErr.CapacityExceeded; }
    out[w] = @as(u8, @intCast(rem));
    return w + 1;
}

pub struct HpackIntDecoded {
    pub value: u64;
    pub bytes_read: usize;
}

pub fn hpackDecodeInt(data: []const u8, prefix_bits: u4): !HpackIntDecoded {
    if (data.len == 0 || prefix_bits == 0 || prefix_bits > 8) { return SoupErr.InvalidHeader; }
    const max_prefix: u64 = (@as(u64, 1) << @as(u6, @intCast(prefix_bits))) - 1;
    let val: u64 = @as(u64, data[0]) & max_prefix;
    if (val < max_prefix) {
        return HpackIntDecoded { value: val, bytes_read: 1 };
    }
    let m: u6 = 0;
    let i: usize = 1;
    while (i < data.len) {
        const b = data[i];
        val = val + (@as(u64, b & 0x7F) << m);
        i = i + 1;
        if ((b & 0x80) == 0) {
            return HpackIntDecoded { value: val, bytes_read: i };
        }
        if (m >= 56) { return SoupErr.InvalidHeader; }
        m = m + 7;
    }
    return SoupErr.InvalidHeader;
}
