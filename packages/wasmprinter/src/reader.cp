// WebAssembly binary reader built on `cap:leb128` for Core Modules and Component Model binaries.

import { decodeU64, decodeI64 } from "cap:leb128";
import { bytesEq } from "cap:bin";

const std = @import("std");

pub const WASM_MAGIC_BYTES: [4]u8 = [0x00, 0x61, 0x73, 0x6d];
pub const CORE_MODULE_VERSION: u32 = 0x0000_0001;
pub const COMPONENT_VERSION_13: u32 = 0x0001_000d;

/// Kind of WebAssembly binary detected from the 8-byte header.
pub enum WasmBinaryKind {
    CoreModule,
    Component,
}

/// Parsed 8-byte WebAssembly header.
pub struct WasmHeader {
    pub kind: WasmBinaryKind,
    pub version: u16,
    pub layer: u16,
}

/// Raw section header `(id, payload_slice, payload_offset)`.
pub struct RawSection {
    pub id: u8,
    pub payload: []const u8,
    pub offset: usize,
}

/// Stateful WebAssembly binary cursor with LEB128 decoding via `cap:leb128`.
pub struct BinaryReader {
    pub data: []const u8,
    pub pos: usize,
    pub base_offset: usize,

    pub static fn init(data: []const u8): BinaryReader {
        return BinaryReader { data: data, pos: 0, base_offset: 0 };
    }

    pub static fn initWithOffset(data: []const u8, base_offset: usize): BinaryReader {
        return BinaryReader { data: data, pos: 0, base_offset: base_offset };
    }

    pub fn eof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    pub fn originalOffset(): usize {
        return _.base_offset + _.pos;
    }

    pub fn peekByte(): !u8 {
        if (_.pos >= _.data.len) return error.UnexpectedEof;
        return _.data[_.pos];
    }

    pub fn readByte(*_): !u8 {
        if (_.pos >= _.data.len) return error.UnexpectedEof;
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn readBytes(*_, n: usize): ![]const u8 {
        if (_.pos + n > _.data.len) return error.UnexpectedEof;
        const slice = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return slice;
    }

    pub fn skip(*_, n: usize): !void {
        if (_.pos + n > _.data.len) return error.UnexpectedEof;
        _.pos += n;
    }

    pub fn readU16Le(*_): !u16 {
        const b = try _.readBytes(2);
        return @as(u16, b[0]) | (@as(u16, b[1]) << 8);
    }

    pub fn readU32Le(*_): !u32 {
        const b = try _.readBytes(4);
        return @as(u32, b[0]) | (@as(u32, b[1]) << 8) | (@as(u32, b[2]) << 16) | (@as(u32, b[3]) << 24);
    }

    pub fn readU64Le(*_): !u64 {
        const b = try _.readBytes(8);
        return @as(u64, b[0]) |
            (@as(u64, b[1]) << 8) |
            (@as(u64, b[2]) << 16) |
            (@as(u64, b[3]) << 24) |
            (@as(u64, b[4]) << 32) |
            (@as(u64, b[5]) << 40) |
            (@as(u64, b[6]) << 48) |
            (@as(u64, b[7]) << 56);
    }

    pub fn readF32Bits(*_): !u32 {
        return try _.readU32Le();
    }

    pub fn readF64Bits(*_): !u64 {
        return try _.readU64Le();
    }

    pub fn readV128(*_): ![16]u8 {
        const b = try _.readBytes(16);
        let out: [16]u8 = undefined;
        std.mem.copyForwards(u8, out[0..], b);
        return out;
    }

    /// Read ULEB128 `u32` via `cap:leb128`.
    pub fn readVarU32(*_): !u32 {
        const r = decodeU64(_.data[_.pos..]) catch return error.InvalidLeb128;
        if (r.value > 0xffffffff) return error.Leb128Overflow;
        _.pos += r.bytes_read;
        return @truncate(r.value);
    }

    /// Read ULEB128 `u64` via `cap:leb128`.
    pub fn readVarU64(*_): !u64 {
        const r = decodeU64(_.data[_.pos..]) catch return error.InvalidLeb128;
        _.pos += r.bytes_read;
        return r.value;
    }

    /// Read SLEB128 `i32` via `cap:leb128`.
    pub fn readVarI32(*_): !i32 {
        const r = decodeI64(_.data[_.pos..]) catch return error.InvalidLeb128;
        if (r.value < -2147483648 or r.value > 2147483647) return error.Leb128Overflow;
        _.pos += r.bytes_read;
        return @intCast(r.value);
    }

    /// Read SLEB128 `i64` via `cap:leb128`.
    pub fn readVarI64(*_): !i64 {
        const r = decodeI64(_.data[_.pos..]) catch return error.InvalidLeb128;
        _.pos += r.bytes_read;
        return r.value;
    }

    /// Read SLEB128 `i33` (used for WebAssembly block type indices).
    pub fn readVarI33(*_): !i64 {
        const r = decodeI64(_.data[_.pos..]) catch return error.InvalidLeb128;
        _.pos += r.bytes_read;
        return r.value;
    }

    /// Read a length-prefixed UTF-8 string (`vec(byte)`).
    pub fn readString(*_): ![]const u8 {
        const n = try _.readVarU32();
        return try _.readBytes(@intCast(n));
    }

    /// Read and validate the 8-byte WebAssembly magic + version/layer header.
    pub fn readHeader(*_): !WasmHeader {
        const magic = try _.readBytes(4);
        if (!bytesEq(magic, WASM_MAGIC_BYTES[0..])) return error.InvalidWasmMagic;
        const ver = try _.readU16Le();
        const layer = try _.readU16Le();
        if (ver == 1 and layer == 0) {
            return WasmHeader { kind: WasmBinaryKind.CoreModule, version: ver, layer: layer };
        }
        if (layer == 1) {
            return WasmHeader { kind: WasmBinaryKind.Component, version: ver, layer: layer };
        }
        return error.UnsupportedWasmVersion;
    }

    /// Read the next top-level section `(id, size, payload)`.
    pub fn readSection(*_): !RawSection {
        const id = try _.readByte();
        const size: usize = @intCast(try _.readVarU32());
        const off = _.originalOffset();
        const payload = try _.readBytes(size);
        return RawSection { id: id, payload: payload, offset: off };
    }

    /// Create a sub-reader over the remaining bytes.
    pub fn subReader(slice: []const u8, offset: usize): BinaryReader {
        return BinaryReader.initWithOffset(slice, offset);
    }
}
