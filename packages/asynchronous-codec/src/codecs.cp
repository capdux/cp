// Built-in framing codecs: LinesCodec, BytesCodec, LengthCodec, JsonCodec, CborCodec.
const std = @import("std");
import { JSON } from "cap:json";
import { BytesMut, CodecError } from "./buffer.cp";

pub const U64_LENGTH: usize = @sizeOf(u64);

/// Codec that splits a byte stream into UTF-8 newline-terminated lines (`\n`).
pub struct LinesCodec {
    pub max_length: usize?,
    pub is_discarding: bool,

    pub static fn new(): LinesCodec {
        return LinesCodec {
            max_length: null,
            is_discarding: false,
        };
    }

    pub static fn newWithMaxLength(max_length: usize): LinesCodec {
        return LinesCodec {
            max_length: max_length,
            is_discarding: false,
        };
    }

    pub fn maxLength(): usize? {
        return _.max_length;
    }

    pub fn encode(*_, allocator: std.mem.Allocator, item: []const u8, dst: *BytesMut)! {
        if (limit := _.max_length) {
            if (item.len > limit) return error.MaxLengthExceeded;
        }
        try dst.reserve(allocator, item.len);
        try dst.extendFromSlice(allocator, item);
    }

    pub fn decode(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        const slice = src.readable();
        if (_.is_discarding) {
            if (nl := std.mem.indexOfScalar(u8, slice, '\n')) {
                src.advance(nl + 1);
                _.is_discarding = false;
            } else {
                src.clear();
                return null;
            }
        }

        const cur = src.readable();
        if (nl := std.mem.indexOfScalar(u8, cur, '\n')) {
            if (limit := _.max_length) {
                if (nl + 1 > limit) {
                    src.advance(nl + 1);
                    return error.MaxLengthExceeded;
                }
            }
            const frame = try src.splitTo(allocator, nl + 1);
            errdefer { unsafe { allocator.free(frame); } }
            if (!std.unicode.utf8ValidateSlice(frame)) {
                return error.InvalidUtf8;
            }
            return frame;
        }

        if (limit := _.max_length) {
            if (cur.len > limit) {
                src.clear();
                _.is_discarding = true;
                return error.MaxLengthExceeded;
            }
        }
        return null;
    }

    pub fn decodeEof(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        if (frame := try _.decode(allocator, src)) {
            return frame;
        }
        if (src.isEmpty()) return null;
        const remaining = try src.toOwnedSlice(allocator);
        errdefer { unsafe { allocator.free(remaining); } }
        if (!std.unicode.utf8ValidateSlice(remaining)) {
            return error.InvalidUtf8;
        }
        return remaining;
    }
}

/// Simple pass-through codec that yields all currently buffered bytes as a single frame.
pub struct BytesCodec {
    pub static fn new(): BytesCodec {
        return BytesCodec {};
    }

    pub fn encode(*_, allocator: std.mem.Allocator, item: []const u8, dst: *BytesMut)! {
        * = _;
        try dst.extendFromSlice(allocator, item);
    }

    pub fn decode(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        * = _;
        const n = src.len();
        if (n == 0) return null;
        return try src.splitTo(allocator, n);
    }

    pub fn decodeEof(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        return _.decode(allocator, src);
    }
}

/// Length-prefixed binary codec using an 8-byte big-endian `u64` length header.
pub struct LengthCodec {
    pub max_frame_len: usize?,

    pub static fn new(): LengthCodec {
        return LengthCodec { max_frame_len: null };
    }

    pub static fn withMaxFrameLen(max_frame_len: usize): LengthCodec {
        return LengthCodec { max_frame_len: max_frame_len };
    }

    pub fn encode(*_, allocator: std.mem.Allocator, item: []const u8, dst: *BytesMut)! {
        if (limit := _.max_frame_len) {
            if (item.len > limit) return error.MaxLengthExceeded;
        }
        try dst.reserve(allocator, U64_LENGTH + item.len);
        try dst.putU64Be(allocator, @as(u64, @intCast(item.len)));
        try dst.extendFromSlice(allocator, item);
    }

    pub fn decode(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        const slice = src.readable();
        if (slice.len < U64_LENGTH) return null;

        let len_bytes: [U64_LENGTH]u8 = undefined;
        @memcpy(&len_bytes, slice[0..U64_LENGTH]);
        const payload_len_u64 = std.mem.readInt(u64, &len_bytes, .big);
        const payload_len: usize = @intCast(payload_len_u64);

        if (limit := _.max_frame_len) {
            if (payload_len > limit) return error.MaxLengthExceeded;
        }

        if (slice.len - U64_LENGTH >= payload_len) {
            src.advance(U64_LENGTH);
            return try src.splitTo(allocator, payload_len);
        }
        return null;
    }

    pub fn decodeEof(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        if (frame := try _.decode(allocator, src)) {
            return frame;
        }
        if (!src.isEmpty()) return error.UnexpectedEof;
        return null;
    }
}

/// Self-delimiting JSON frame codec backed by `cap:json` RFC 8259 validation.
/// Encodes each JSON value followed by `\n`; decodes complete JSON values from a stream.
pub struct JsonCodec {
    pub max_frame_len: usize?,

    pub static fn new(): JsonCodec {
        return JsonCodec { max_frame_len: null };
    }

    pub static fn withMaxFrameLen(max_frame_len: usize): JsonCodec {
        return JsonCodec { max_frame_len: max_frame_len };
    }

    pub fn encode(*_, allocator: std.mem.Allocator, json_bytes: []const u8, dst: *BytesMut)! {
        if (limit := _.max_frame_len) {
            if (json_bytes.len > limit) return error.MaxLengthExceeded;
        }
        if (!JSON.validate(json_bytes)) return error.InvalidJson;
        try dst.reserve(allocator, json_bytes.len + 1);
        try dst.extendFromSlice(allocator, json_bytes);
        try dst.putU8(allocator, '\n');
    }

    pub fn decode(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        // Skip leading JSON whitespace
        let slice = src.readable();
        let ws: usize = 0;
        while (ws < slice.len and isJsonWhitespace(slice[ws])) {
            ws += 1;
        }
        if (ws > 0) {
            src.advance(ws);
            slice = src.readable();
        }
        if (slice.len == 0) return null;

        if (limit := _.max_frame_len) {
            if (slice.len > limit) {
                const scan_res = scanJsonFrameEnd(slice[0..limit]);
                if (scan_res == null) return error.MaxLengthExceeded;
            }
        }

        const end_opt = scanJsonFrameEnd(slice);
        const end_idx = end_opt orelse return null;
        const candidate = slice[0..end_idx];
        if (!JSON.validate(candidate)) return error.InvalidJson;
        return try src.splitTo(allocator, end_idx);
    }

    pub fn decodeEof(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        if (frame := try _.decode(allocator, src)) {
            return frame;
        }
        const trimmed = std.mem.trim(u8, src.readable(), " \t\r\n");
        if (trimmed.len == 0) {
            src.clear();
            return null;
        }
        if (!JSON.validate(trimmed)) return error.InvalidJson;
        const out = try unsafe { allocator.dupe(u8, trimmed) };
        src.clear();
        return out;
    }
}

fn isJsonWhitespace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\r' or b == '\n';
}

/// Scans a byte slice starting at a JSON value and returns the exclusive end index if complete.
fn scanJsonFrameEnd(src: []const u8): usize? {
    if (src.len == 0) return null;
    const first = src[0];
    if (first == '{' or first == '[') {
        let depth: usize = 0;
        let in_str = false;
        let escaped = false;
        for (i of 0..src.len) {
            const b = src[i];
            if (in_str) {
                if (escaped) {
                    escaped = false;
                } else if (b == '\\') {
                    escaped = true;
                } else if (b == '"') {
                    in_str = false;
                }
            } else {
                if (b == '"') {
                    in_str = true;
                } else if (b == '{' or b == '[') {
                    depth += 1;
                } else if (b == '}' or b == ']') {
                    if (depth == 0) return null;
                    depth -= 1;
                    if (depth == 0) return i + 1;
                }
            }
        }
        return null;
    }
    if (first == '"') {
        let escaped = false;
        let i: usize = 1;
        while (i < src.len) {
            const b = src[i];
            if (escaped) {
                escaped = false;
            } else if (b == '\\') {
                escaped = true;
            } else if (b == '"') {
                return i + 1;
            }
            i += 1;
        }
        return null;
    }
    // Primitive literal (number, true, false, null): delimited by whitespace or structural char.
    for (i of 0..src.len) {
        const b = src[i];
        if (isJsonWhitespace(b) or b == ',' or b == ']' or b == '}') {
            return i;
        }
    }
    return null;
}

/// Self-delimiting CBOR (RFC 8949) binary frame codec.
pub struct CborCodec {
    pub max_frame_len: usize?,

    pub static fn new(): CborCodec {
        return CborCodec { max_frame_len: null };
    }

    pub static fn withMaxFrameLen(max_frame_len: usize): CborCodec {
        return CborCodec { max_frame_len: max_frame_len };
    }

    pub fn encode(*_, allocator: std.mem.Allocator, cbor_item: []const u8, dst: *BytesMut)! {
        if (limit := _.max_frame_len) {
            if (cbor_item.len > limit) return error.MaxLengthExceeded;
        }
        const item_len = scanCborItemLen(cbor_item, 0) catch return error.InvalidCbor;
        if (item_len == null or item_len.? != cbor_item.len) return error.InvalidCbor;
        try dst.extendFromSlice(allocator, cbor_item);
    }

    pub fn decode(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        const slice = src.readable();
        if (slice.len == 0) return null;
        const end_opt = scanCborItemLen(slice, 0) catch return error.InvalidCbor;
        if (end_idx := end_opt) {
            if (limit := _.max_frame_len) {
                if (end_idx > limit) return error.MaxLengthExceeded;
            }
            return try src.splitTo(allocator, end_idx);
        }
        if (limit := _.max_frame_len) {
            if (slice.len > limit) return error.MaxLengthExceeded;
        }
        return null;
    }

    pub fn decodeEof(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        if (frame := try _.decode(allocator, src)) {
            return frame;
        }
        if (!src.isEmpty()) return error.UnexpectedEof;
        return null;
    }
}

fn readCborArg(data: []const u8, pos: usize, ai: u8): (struct { val: u64, next: usize }?)! {
    if (ai < 24) {
        return .{ .val = @as(u64, ai), .next = pos };
    }
    if (ai == 24) {
        if (pos + 1 > data.len) return null;
        return .{ .val = @as(u64, data[pos]), .next = pos + 1 };
    }
    if (ai == 25) {
        if (pos + 2 > data.len) return null;
        let b: [2]u8 = undefined;
        @memcpy(&b, data[pos..pos + 2]);
        return .{ .val = @as(u64, std.mem.readInt(u16, &b, .big)), .next = pos + 2 };
    }
    if (ai == 26) {
        if (pos + 4 > data.len) return null;
        let b: [4]u8 = undefined;
        @memcpy(&b, data[pos..pos + 4]);
        return .{ .val = @as(u64, std.mem.readInt(u32, &b, .big)), .next = pos + 4 };
    }
    if (ai == 27) {
        if (pos + 8 > data.len) return null;
        let b: [8]u8 = undefined;
        @memcpy(&b, data[pos..pos + 8]);
        return .{ .val = std.mem.readInt(u64, &b, .big), .next = pos + 8 };
    }
    return error.InvalidCbor;
}

/// Scans a single complete CBOR data item starting at `start`, returning its exclusive end offset or `null` if incomplete.
fn scanCborItemLen(data: []const u8, start: usize): (usize?)! {
    if (start >= data.len) return null;
    const head = data[start];
    const major = head >> 5;
    const ai = head & 0x1F;
    let pos = start + 1;

    // Indefinite-length items (ai == 31) for major types 2, 3, 4, 5
    if (ai == 31) {
        if (major == 2 or major == 3 or major == 4 or major == 5) {
            while (true) {
                if (pos >= data.len) return null;
                if (data[pos] == 0xFF) return pos + 1;
                const next_opt = try scanCborItemLen(data, pos);
                pos = next_opt orelse return null;
                if (major == 5) {
                    const val_opt = try scanCborItemLen(data, pos);
                    pos = val_opt orelse return null;
                }
            }
        }
        return error.InvalidCbor;
    }

    const arg_opt = try readCborArg(data, pos, ai);
    const arg = arg_opt orelse return null;
    pos = arg.next;

    if (major == 0 or major == 1 or major == 7) {
        return pos;
    }
    if (major == 2 or major == 3) {
        const byte_len: usize = @intCast(arg.val);
        if (pos + byte_len > data.len) return null;
        return pos + byte_len;
    }
    if (major == 4) {
        const count: usize = @intCast(arg.val);
        for (i of 0..count) {
            * = i;
            const next_opt = try scanCborItemLen(data, pos);
            pos = next_opt orelse return null;
        }
        return pos;
    }
    if (major == 5) {
        const pairs: usize = @intCast(arg.val);
        for (i of 0..pairs) {
            * = i;
            const k_opt = try scanCborItemLen(data, pos);
            pos = k_opt orelse return null;
            const v_opt = try scanCborItemLen(data, pos);
            pos = v_opt orelse return null;
        }
        return pos;
    }
    if (major == 6) {
        return try scanCborItemLen(data, pos);
    }
    return error.InvalidCbor;
}

/// Byte order for `LengthDelimitedCodec`.
pub enum Endianness {
    big,
    little,
}

/// Configurable length-delimited binary frame codec (1, 2, 4, or 8 byte header, big or little endian).
pub struct LengthDelimitedCodec {
    pub length_field_length: usize,
    pub length_field_offset: usize,
    pub length_adjustment: isize,
    pub num_skip: usize?,
    pub max_frame_length: usize,
    pub endianness: Endianness,

    pub static fn new(): LengthDelimitedCodec {
        return LengthDelimitedCodec {
            length_field_length: 4,
            length_field_offset: 0,
            length_adjustment: 0,
            num_skip: null,
            max_frame_length: 8 * 1024 * 1024,
            endianness: .big,
        };
    }

    pub fn withLengthFieldLength(len: usize): LengthDelimitedCodec {
        let out = _.*;
        out.length_field_length = len;
        return out;
    }

    pub fn withLittleEndian(): LengthDelimitedCodec {
        let out = _.*;
        out.endianness = .little;
        return out;
    }

    pub fn withMaxFrameLength(max_len: usize): LengthDelimitedCodec {
        let out = _.*;
        out.max_frame_length = max_len;
        return out;
    }

    pub fn headLen(): usize {
        return _.length_field_offset + _.length_field_length;
    }

    pub fn encode(*_, allocator: std.mem.Allocator, item: []const u8, dst: *BytesMut)! {
        if (item.len > _.max_frame_length) return error.MaxLengthExceeded;
        try dst.reserve(allocator, _.length_field_length + item.len);
        const len_u64: u64 = @intCast(item.len);
        if (_.length_field_length == 1) {
            if (len_u64 > 0xFF) return error.MaxLengthExceeded;
            try dst.putU8(allocator, @intCast(len_u64));
        } else if (_.length_field_length == 2) {
            if (len_u64 > 0xFFFF) return error.MaxLengthExceeded;
            let b: [2]u8 = undefined;
            if (_.endianness == .big) {
                std.mem.writeInt(u16, &b, @intCast(len_u64), .big);
            } else {
                std.mem.writeInt(u16, &b, @intCast(len_u64), .little);
            }
            try dst.extendFromSlice(allocator, &b);
        } else if (_.length_field_length == 4) {
            if (len_u64 > 0xFFFFFFFF) return error.MaxLengthExceeded;
            let b: [4]u8 = undefined;
            if (_.endianness == .big) {
                std.mem.writeInt(u32, &b, @intCast(len_u64), .big);
            } else {
                std.mem.writeInt(u32, &b, @intCast(len_u64), .little);
            }
            try dst.extendFromSlice(allocator, &b);
        } else if (_.length_field_length == 8) {
            let b: [8]u8 = undefined;
            if (_.endianness == .big) {
                std.mem.writeInt(u64, &b, len_u64, .big);
            } else {
                std.mem.writeInt(u64, &b, len_u64, .little);
            }
            try dst.extendFromSlice(allocator, &b);
        } else {
            return error.InvalidData;
        }
        try dst.extendFromSlice(allocator, item);
    }

    pub fn decode(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        const slice = src.readable();
        const hdr = _.headLen();
        if (slice.len < hdr) return null;

        const field = slice[_.length_field_offset..hdr];
        let raw_len: u64 = 0;
        if (_.length_field_length == 1) {
            raw_len = @as(u64, field[0]);
        } else if (_.length_field_length == 2) {
            let b: [2]u8 = undefined;
            @memcpy(&b, field);
            raw_len = if (_.endianness == .big)
                @as(u64, std.mem.readInt(u16, &b, .big))
            else
                @as(u64, std.mem.readInt(u16, &b, .little));
        } else if (_.length_field_length == 4) {
            let b: [4]u8 = undefined;
            @memcpy(&b, field);
            raw_len = if (_.endianness == .big)
                @as(u64, std.mem.readInt(u32, &b, .big))
            else
                @as(u64, std.mem.readInt(u32, &b, .little));
        } else if (_.length_field_length == 8) {
            let b: [8]u8 = undefined;
            @memcpy(&b, field);
            raw_len = if (_.endianness == .big)
                std.mem.readInt(u64, &b, .big)
            else
                std.mem.readInt(u64, &b, .little);
        } else {
            return error.InvalidData;
        }

        const adjusted_i64: i64 = @as(i64, @intCast(raw_len)) + @as(i64, @intCast(_.length_adjustment));
        if (adjusted_i64 < 0) return error.InvalidData;
        const payload_len: usize = @intCast(adjusted_i64);
        if (payload_len > _.max_frame_length) return error.MaxLengthExceeded;

        if (slice.len - hdr < payload_len) return null;

        const skip = _.num_skip orelse hdr;
        if (skip > hdr + payload_len) return error.InvalidData;
        src.advance(skip);
        return try src.splitTo(allocator, hdr + payload_len - skip);
    }

    pub fn decodeEof(*_, allocator: std.mem.Allocator, src: *BytesMut): (([]u8)?)! {
        if (frame := try _.decode(allocator, src)) {
            return frame;
        }
        if (!src.isEmpty()) return error.UnexpectedEof;
        return null;
    }
}
