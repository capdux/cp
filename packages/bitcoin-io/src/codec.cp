// packages/bitcoin-io/src/codec.cp
// Streaming encoder/decoder drivers and Bitcoin CompactSize / LE binary I/O helpers

import { IoError } from "./error.cp";
import { Reader, BufReader, Writer } from "./io.cp";
import { readU16LE, readU32LE, readU64LE, writeU16LE, writeU32LE, writeU64LE } from "cap:bin";

/// Streaming encoder vtable (mirrors bitcoin_io::drain_to_writer / encode_to_writer).
pub struct EncoderVTable {
    currentChunkFn: *const fn (*const anyopaque): []const u8,
    advanceFn: *const fn (*anyopaque): bool,
}

pub struct Encoder {
    ptr: *anyopaque,
    vtable: *const EncoderVTable,

    fn currentChunk(): []const u8 {
        return _.vtable.currentChunkFn(_.ptr);
    }

    fn advance(*_): bool {
        return _.vtable.advanceFn(_.ptr);
    }
}

/// Drains all chunks from an Encoder into a Writer (mirrors `drain_to_writer`).
pub fn drainToWriter(enc: *Encoder, dst: *Writer): void ! IoError {
    while (true) {
        const chunk = enc.currentChunk();
        if (chunk.len > 0) {
            try dst.writeAll(chunk);
        }
        if (!enc.advance()) break;
    }
}

/// Streaming decoder vtable (mirrors `decode_from_read` / `decode_from_read_unbuffered`).
pub struct DecoderVTable {
    pushBytesFn: *const fn (*anyopaque, *[]const u8): bool ! IoError,
}

pub struct Decoder {
    ptr: *anyopaque,
    vtable: *const DecoderVTable,

    fn pushBytes(*_, slice: *[]const u8): bool ! IoError {
        return _.vtable.pushBytesFn(_.ptr, slice);
    }
}

/// Drives a streaming Decoder from a BufReader until it signals completion or EOF.
pub fn decodeFromBufRead(dec_inst: *Decoder, reader: *BufReader): void ! IoError {
    while (true) {
        const avail = try reader.fillBuf();
        let slice: []const u8 = avail;
        const need_more = try dec_inst.pushBytes(&slice);
        const consumed = avail.len - slice.len;
        reader.consume(consumed);
        if (!need_more) return;
        if (avail.len == 0) return error.UnexpectedEof;
    }
}

/// Drives a streaming Decoder from an unbuffered Reader using a 4 KiB stack buffer.
pub fn decodeFromReadUnbuffered(dec_inst: *Decoder, reader: *Reader): void ! IoError {
    let buf: [4096]u8 = undefined;
    while (true) {
        const n = reader.read(&buf) catch |e| {
            if (e == error.Interrupted) continue;
            return e;
        };
        let slice: []const u8 = buf[0..n];
        const need_more = try dec_inst.pushBytes(&slice);
        if (!need_more) return;
        if (n == 0) return error.UnexpectedEof;
    }
}

/// Reads a single byte from a Reader.
pub fn readU8(r: *Reader): u8 ! IoError {
    let b: [1]u8 = undefined;
    try r.readExact(&b);
    return b[0];
}

/// Reads a little-endian u16 from a Reader.
pub fn readLeU16(r: *Reader): u16 ! IoError {
    let b: [2]u8 = undefined;
    try r.readExact(&b);
    return readU16LE(&b, 0) orelse return error.UnexpectedEof;
}

/// Reads a little-endian u32 from a Reader.
pub fn readLeU32(r: *Reader): u32 ! IoError {
    let b: [4]u8 = undefined;
    try r.readExact(&b);
    return readU32LE(&b, 0) orelse return error.UnexpectedEof;
}

/// Reads a little-endian u64 from a Reader.
pub fn readLeU64(r: *Reader): u64 ! IoError {
    let b: [8]u8 = undefined;
    try r.readExact(&b);
    return readU64LE(&b, 0) orelse return error.UnexpectedEof;
}

/// Writes a single byte to a Writer.
pub fn writeU8(w: *Writer, v: u8): void ! IoError {
    let b: [1]u8 = [v];
    try w.writeAll(&b);
}

/// Writes a little-endian u16 to a Writer.
pub fn writeLeU16(w: *Writer, v: u16): void ! IoError {
    let b: [2]u8 = undefined;
    * = writeU16LE(&b, 0, v);
    try w.writeAll(&b);
}

/// Writes a little-endian u32 to a Writer.
pub fn writeLeU32(w: *Writer, v: u32): void ! IoError {
    let b: [4]u8 = undefined;
    * = writeU32LE(&b, 0, v);
    try w.writeAll(&b);
}

/// Writes a little-endian u64 to a Writer.
pub fn writeLeU64(w: *Writer, v: u64): void ! IoError {
    let b: [8]u8 = undefined;
    * = writeU64LE(&b, 0, v);
    try w.writeAll(&b);
}

/// Reads a canonical Bitcoin CompactSize variable-length integer.
pub fn readCompactSize(r: *Reader): u64 ! IoError {
    const tag = try readU8(r);
    if (tag < 0xFD) return @as(u64, tag);
    if (tag == 0xFD) {
        const v = try readLeU16(r);
        if (v < 0xFD) return error.InvalidData;
        return @as(u64, v);
    }
    if (tag == 0xFE) {
        const v = try readLeU32(r);
        if (v <= 0xFFFF) return error.InvalidData;
        return @as(u64, v);
    }
    const v = try readLeU64(r);
    if (v <= 0xFFFF_FFFF) return error.InvalidData;
    return v;
}

/// Writes a canonical Bitcoin CompactSize variable-length integer.
pub fn writeCompactSize(w: *Writer, v: u64): void ! IoError {
    if (v < 0xFD) {
        try writeU8(w, @intCast(v));
    } else if (v <= 0xFFFF) {
        try writeU8(w, 0xFD);
        try writeLeU16(w, @intCast(v));
    } else if (v <= 0xFFFF_FFFF) {
        try writeU8(w, 0xFE);
        try writeLeU32(w, @intCast(v));
    } else {
        try writeU8(w, 0xFF);
        try writeLeU64(w, v);
    }
}
