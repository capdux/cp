// packages/google-gax/src/grpc_framing.cp
// gRPC HTTP/2 Length-Prefixed Message framing, gRPC-Web trailer framing (0x80),
// grpc-timeout header encoder/decoder, and grpc-status/grpc-message trailer parser.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { readU32BE, writeU32BE } from "cap:bin";
import { trim, eqIgnoreCase } from "cap:ascii";
import { Status, parseStatus } from "./status.cp";
import { percentEncode, percentDecode, KeyValueParam } from "./routing_header.cp";

pub const GRPC_FRAME_HEADER_LEN: usize = 5;
pub const GRPC_FLAG_UNCOMPRESSED: u8 = 0x00;
pub const GRPC_FLAG_COMPRESSED: u8 = 0x01;
pub const GRPC_WEB_FLAG_TRAILER: u8 = 0x80;

/// Single decoded gRPC length-prefixed frame (`[flags:u8][len:u32be][payload]`).
pub struct GrpcFrame {
    pub flags: u8 = 0;
    pub compressed: bool = false;
    pub isTrailer: bool = false;
    pub payload: []const u8 = "";
    pub bytesConsumed: usize = 0;
}

/// Encode a single gRPC data frame (5-byte prefix + payload).
pub fn encodeGrpcFrame(alloc: std.mem.Allocator, payload: []const u8, compressed: bool): []u8! {
    let out = try unsafe { alloc.alloc(u8, GRPC_FRAME_HEADER_LEN + payload.len) };
    out[0] = if (compressed) GRPC_FLAG_COMPRESSED else GRPC_FLAG_UNCOMPRESSED;
    writeU32BE(out, 1, u32(payload.len));
    if (payload.len > 0) @memcpy(out[5..], payload);
    return out;
}

/// Encode a gRPC-Web trailer frame (`0x80` flag + CRLF-separated `key: value\r\n` lines).
pub fn encodeGrpcWebTrailerFrame(alloc: std.mem.Allocator, trailers: []const KeyValueParam): []u8! {
    let body = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < trailers.len) {
        try body.appendSlice(trailers[i].key);
        try body.appendSlice(": ");
        try body.appendSlice(trailers[i].value);
        try body.appendSlice("\r\n");
        i += 1;
    }
    let out = try unsafe { alloc.alloc(u8, GRPC_FRAME_HEADER_LEN + body.length()) };
    out[0] = GRPC_WEB_FLAG_TRAILER;
    writeU32BE(out, 1, u32(body.length()));
    if (body.length() > 0) @memcpy(out[5..], body.asSlice());
    return out;
}

/// Read one complete gRPC or gRPC-Web frame from `data` (`null` if incomplete).
pub fn readGrpcFrame(data: []const u8): GrpcFrame? {
    if (data.len < GRPC_FRAME_HEADER_LEN) return null;
    const flags = data[0];
    const msgLen = usize(readU32BE(data, 1) ?? 0);
    if (data.len < GRPC_FRAME_HEADER_LEN + msgLen) return null;
    return GrpcFrame{
        flags: flags,
        compressed: (flags & GRPC_FLAG_COMPRESSED) != 0,
        isTrailer: (flags & GRPC_WEB_FLAG_TRAILER) != 0,
        payload: data[GRPC_FRAME_HEADER_LEN .. GRPC_FRAME_HEADER_LEN + msgLen],
        bytesConsumed: GRPC_FRAME_HEADER_LEN + msgLen,
    };
}

/// Incremental streaming gRPC frame accumulator for chunked HTTP/2 / gRPC-Web responses.
pub struct GrpcFrameStreamDecoder {
    pub buffer: OwnedBytes? = null;
    pub framesDecoded: u64;
    pub maxMessageLength: usize;

    pub static fn init(maxMessageLength: usize): GrpcFrameStreamDecoder {
        return GrpcFrameStreamDecoder{
            buffer: null,
            framesDecoded: 0,
            maxMessageLength: if (maxMessageLength > 0) maxMessageLength else 64 * 1024 * 1024,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.buffer != null) {
            const b = &_.buffer.?;
            b.deinit();
            _.buffer = null;
        }
    }

    pub fn pushBytes(*_, alloc: std.mem.Allocator, chunk: []const u8): void! {
        if (_.buffer == null) {
            _.buffer = OwnedBytes.init(alloc);
        }
        const b = &_.buffer.?;
        try b.appendSlice(chunk);
    }

    /// Pop the next complete frame payload (caller owns returned slice), or `null` if incomplete.
    pub fn popFrame(*_, alloc: std.mem.Allocator): ([]u8)?! {
        if (_.buffer == null) return null;
        const b = &_.buffer.?;
        const slice = b.asMutSlice();
        if (slice.len < GRPC_FRAME_HEADER_LEN) return null;
        const msgLen = usize(readU32BE(slice, 1) ?? 0);
        if (msgLen > _.maxMessageLength) return error.MessageTooLarge;
        const total = GRPC_FRAME_HEADER_LEN + msgLen;
        if (slice.len < total) return null;

        const copy = try unsafe { alloc.dupe(u8, slice[GRPC_FRAME_HEADER_LEN..total]) };
        const rem = slice.len - total;
        if (rem > 0) {
            std.mem.copyForwards(u8, slice[0..rem], slice[total..]);
        }
        b.truncate(rem);
        _.framesDecoded += 1;
        return copy;
    }

    pub fn bufferedBytes(): usize {
        if (_.buffer != null) return _.buffer.?.length();
        return 0;
    }
}

/// Decoded gRPC trailing headers (`grpc-status`, `grpc-message`, `grpc-status-details-bin`).
pub struct GrpcTrailers {
    pub status: Status = Status.OK;
    pub message: []u8 = "";
    pub statusDetailsBin: string = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) unsafe { alloc.free(_.message); }
    }
}

/// Parse CRLF-delimited gRPC-Web trailer block into `GrpcTrailers`.
pub fn parseGrpcWebTrailers(alloc: std.mem.Allocator, payload: []const u8): GrpcTrailers! {
    let out = GrpcTrailers{};
    errdefer out.deinit(alloc);

    let lines = std.mem.splitScalar(u8, payload, '\n');
    while (raw := lines.next()) {
        const line = trim(raw);
        if (line.len == 0) continue;
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        const key = trim(line[0..colon]);
        const val = trim(line[colon + 1 ..]);
        if (eqIgnoreCase(key, "grpc-status")) {
            out.status = parseStatus(val);
        } else if (eqIgnoreCase(key, "grpc-message")) {
            if (out.message.len > 0) unsafe { alloc.free(out.message); }
            out.message = try percentDecode(alloc, val);
        } else if (eqIgnoreCase(key, "grpc-status-details-bin")) {
            out.statusDetailsBin = val;
        }
    }
    return out;
}

/// Format a millisecond timeout into canonical gRPC `grpc-timeout` header value (`<N>m` / `<N>S` / `<N>M` / `<N>H`).
pub fn formatGrpcTimeout(alloc: std.mem.Allocator, timeoutMs: u64): []u8! {
    if (timeoutMs == 0) return unsafe { alloc.dupe(u8, "1m") };
    if (timeoutMs < 100000) {
        return std.fmt.allocPrint(alloc, "{d}m", .{ timeoutMs });
    }
    const secs = timeoutMs / 1000;
    if (secs < 100000) {
        return std.fmt.allocPrint(alloc, "{d}S", .{ secs });
    }
    const mins = secs / 60;
    return std.fmt.allocPrint(alloc, "{d}M", .{ mins });
}

/// Parse a gRPC `grpc-timeout` header value (`H`/`M`/`S`/`m`/`u`/`n`) into milliseconds.
pub fn parseGrpcTimeoutMs(raw: string): u64? {
    const s = trim(raw);
    if (s.len < 2) return null;
    const unit = s[s.len - 1];
    const num = std.fmt.parseInt(u64, s[0 .. s.len - 1], 10) catch return null;
    return switch (unit) {
        'H' => num * 3600000,
        'M' => num * 60000,
        'S' => num * 1000,
        'm' => num,
        'u' => num / 1000,
        'n' => num / 1000000,
        else => null,
    };
}

/// Percent-encode a gRPC `grpc-message` trailer value per gRPC HTTP/2 spec.
pub fn encodeGrpcMessage(alloc: std.mem.Allocator, msg: string): []u8! {
    return percentEncode(alloc, msg);
}
