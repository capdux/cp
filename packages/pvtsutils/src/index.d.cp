// Type definitions for CP

import { bytesEq, readU16BE, readU16LE, writeU16BE, writeU16LE } from "cap:bin";
import { isHexDigit, isSpace, hexVal, hexCharLower, eqIgnoreCase } from "cap:ascii";
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";
export class BufferSource {
    data: &[]u8,
    byte_offset: usize,
    byte_length: usize,
    is_view: bool,
    fn fromBuffer(buf: &[]u8): BufferSource;
    fn fromView(buf: &[]u8, offset: usize, length: usize): BufferSource;
}

export class BufferSourceConverter {
    fn isArrayBuffer(src: BufferSource): bool;
    fn isArrayBufferView(src: BufferSource): bool;
    fn isBufferSource(src: BufferSource): bool;
    fn toUint8Array(src: BufferSource): &[]u8;
    fn toArrayBuffer(alloc: std.mem.Allocator, src: BufferSource): ![]u8;
    fn isEqual(a: BufferSource, b: BufferSource): bool;
    fn concat(alloc: std.mem.Allocator, buffers: &[]BufferSource): ![]u8;
}

export class Utf8Converter {
    fn fromString(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
    fn toString(alloc: std.mem.Allocator, buffer: &[]u8): ![]u8;
}

export class Utf16Converter {
    fn toString(alloc: std.mem.Allocator, buffer: &[]u8, little_endian: bool): ![]u8;
    fn fromString(alloc: std.mem.Allocator, text: &[]u8, little_endian: bool): ![]u8;
}

export class Convert {
    fn isHex(data: &[]u8): bool;
    fn isBase64(data: &[]u8): bool;
    fn isBase64Url(data: &[]u8): bool;
    fn formatString(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
    fn Base64Padding(alloc: std.mem.Allocator, base64: &[]u8): ![]u8;
    fn ToBase64(alloc: std.mem.Allocator, buffer: &[]u8): ![]u8;
    fn FromBase64(alloc: std.mem.Allocator, base64: &[]u8): ![]u8;
    fn ToBase64Url(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
    fn FromBase64Url(alloc: std.mem.Allocator, base64url: &[]u8): ![]u8;
    fn ToHex(alloc: std.mem.Allocator, buffer: &[]u8): ![]u8;
    fn FromHex(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;
    fn FromBinary(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
    fn ToBinary(alloc: std.mem.Allocator, buffer: &[]u8): ![]u8;
    fn FromUtf8String(alloc: std.mem.Allocator, text: &[]u8, encoding: &[]u8): ![]u8;
    fn ToUtf8String(alloc: std.mem.Allocator, buffer: &[]u8, encoding: &[]u8): ![]u8;
    fn ToUtf16String(alloc: std.mem.Allocator, buffer: &[]u8, little_endian: bool): ![]u8;
    fn FromUtf16String(alloc: std.mem.Allocator, text: &[]u8, little_endian: bool): ![]u8;
    fn ToString(alloc: std.mem.Allocator, buffer: &[]u8, enc: &[]u8): ![]u8;
    fn FromString(alloc: std.mem.Allocator, str: &[]u8, enc: &[]u8): ![]u8;
}

export class PropEntry {
    key: &[]u8,
    value: &[]u8,
}

export fn assign(alloc: std.mem.Allocator, target: &mut std.ArrayList(PropEntry), sources: &[]&[]PropEntry): !void;
export fn combine(alloc: std.mem.Allocator, buffers: &[]&[]u8): ![]u8;
export fn isEqual(bytes1: &[]u8, bytes2: &[]u8): bool;
