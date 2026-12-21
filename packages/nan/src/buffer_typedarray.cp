// nan::buffer_typedarray — Nan::NewBuffer, Nan::CopyBuffer, Nan::TypedArrayContents & Nan::Encode/Decode
const std = @import("std");

/// String/buffer encoding enum matching `Nan::Encoding`.
pub enum NanEncoding {
    ascii,
    utf8,
    base64,
    ucs2,
    binary,
    hex,
    buffer,
}

/// TypedArray element kind matching `v8::TypedArray` subclasses.
pub enum NanTypedArrayKind {
    int8_array,
    uint8_array,
    uint8_clamped_array,
    int16_array,
    uint16_array,
    int32_array,
    uint32_array,
    float32_array,
    float64_array,
    bigint64_array,
    biguint64_array,
    data_view,
}

/// Return byte width per element for a `NanTypedArrayKind`.
pub fn typedArrayElementSize(kind: NanTypedArrayKind): usize {
    return switch (kind) {
        .int8_array, .uint8_array, .uint8_clamped_array, .data_view => 1,
        .int16_array, .uint16_array => 2,
        .int32_array, .uint32_array, .float32_array => 4,
        .float64_array, .bigint64_array, .biguint64_array => 8,
    };
}

/// Owned Node.js `Buffer` backing store (`Nan::NewBuffer` / `Nan::CopyBuffer`).
pub struct NanBuffer {
    pub data: []u8,
    pub owned: bool,

    pub static fn alloc(allocator: std.mem.Allocator, size: usize): !NanBuffer {
        let mem = try unsafe { allocator.alloc(u8, size) };
        @memset(mem, 0);
        return NanBuffer{ data: mem, owned: true };
    }

    /// `Nan::CopyBuffer(const char* data, uint32_t size)`
    pub static fn copyFrom(allocator: std.mem.Allocator, src: []const u8): !NanBuffer {
        let mem = try unsafe { allocator.dupe(u8, src) };
        return NanBuffer{ data: mem, owned: true };
    }

    /// `Nan::NewBuffer(char* data, uint32_t size)` taking ownership of slice.
    pub static fn takeOwned(buf: []u8): NanBuffer {
        return NanBuffer{ data: buf, owned: true };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned and _.data.len > 0) {
            unsafe { allocator.free(_.data); }
            _.data = "";
            _.owned = false;
        }
    }

    pub fn length(): usize {
        return _.data.len;
    }

    pub fn asSlice(): []const u8 {
        return _.data;
    }

    pub fn slice(start: usize, end: usize): []const u8 {
        let s = if (start > _.data.len) _.data.len else start;
        let e = if (end > _.data.len) _.data.len else end;
        if (e < s) return "";
        return _.data[s..e];
    }

    pub fn writeByte(*_, idx: usize, val: u8): bool {
        if (idx >= _.data.len) return false;
        _.data[idx] = val;
        return true;
    }

    pub fn readU32LE(offset: usize): u32? {
        if (offset + 4 > _.data.len) return null;
        return std.mem.readInt(u32, _.data[offset .. offset + 4][0..4], .little);
    }

    pub fn writeU32LE(*_, offset: usize, val: u32): bool {
        if (offset + 4 > _.data.len) return false;
        std.mem.writeInt(u32, _.data[offset .. offset + 4][0..4], val, .little);
        return true;
    }
}

/// View over a `TypedArray` slice (`Nan::TypedArrayContents<T>`).
pub struct NanTypedArrayView {
    pub kind: NanTypedArrayKind,
    pub bytes: []const u8,
    pub byte_offset: usize,
    pub byte_length: usize,

    pub static fn init(kind: NanTypedArrayKind, backing: []const u8, byte_offset: usize, byte_length: usize): NanTypedArrayView {
        let off = if (byte_offset > backing.len) backing.len else byte_offset;
        let avail = backing.len - off;
        let len = if (byte_length > avail) avail else byte_length;
        return NanTypedArrayView{
            kind: kind,
            bytes: backing[off .. off + len],
            byte_offset: off,
            byte_length: len,
        };
    }

    pub fn length(): usize {
        let elem_sz = typedArrayElementSize(_.kind);
        return _.byte_length / elem_sz;
    }

    pub fn byteLength(): usize {
        return _.byte_length;
    }

    pub fn readF64(index: usize): f64? {
        let off = index * 8;
        if (off + 8 > _.bytes.len) return null;
        let bits = std.mem.readInt(u64, _.bytes[off .. off + 8][0..8], .little);
        return @bitCast(bits);
    }

    pub fn readI32(index: usize): i32? {
        let off = index * 4;
        if (off + 4 > _.bytes.len) return null;
        return std.mem.readInt(i32, _.bytes[off .. off + 4][0..4], .little);
    }
}

/// Compute encoded byte length for `Nan::Encode` / `Nan::DecodeBytes`.
pub fn nanDecodeBytesLength(input: []const u8, enc: NanEncoding): usize {
    return switch (enc) {
        .hex => input.len / 2,
        .base64 => blk: {
            let trimmed = input.len;
            while (trimmed > 0 and input[trimmed - 1] == '=') : (trimmed -= 1) {}
            break :blk (trimmed * 3) / 4;
        },
        .ucs2 => input.len * 2,
        else => input.len,
    };
}

/// `Nan::Encode(const void* buf, size_t len, Nan::Encoding)` into an allocated string.
pub fn nanEncode(allocator: std.mem.Allocator, bytes: []const u8, enc: NanEncoding): ![]u8 {
    return switch (enc) {
        .hex => encodeHexLower(allocator, bytes),
        .base64 => encodeBase64Std(allocator, bytes),
        .ascii => blk: {
            let out = try unsafe { allocator.alloc(u8, bytes.len) };
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                out[i] = bytes[i] & 0x7F;
            }
            break :blk out;
        },
        else => try unsafe { allocator.dupe(u8, bytes) },
    };
}

/// `Nan::DecodeWrite(char* buf, size_t len, v8::Local<v8::Value>, Nan::Encoding)`.
pub fn nanDecode(allocator: std.mem.Allocator, text: []const u8, enc: NanEncoding): ![]u8 {
    return switch (enc) {
        .hex => decodeHex(allocator, text),
        .base64 => decodeBase64Std(allocator, text),
        else => try unsafe { allocator.dupe(u8, text) },
    };
}

fn encodeHexLower(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let digits = "0123456789abcdef";
    let out = try unsafe { allocator.alloc(u8, bytes.len * 2) };
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        out[i * 2] = digits[(bytes[i] >> 4) & 0xF];
        out[i * 2 + 1] = digits[bytes[i] & 0xF];
    }
    return out;
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

fn decodeHex(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let pairs = text.len / 2;
    let out = try unsafe { allocator.alloc(u8, pairs) };
    errdefer { unsafe { allocator.free(out); } }
    let i: usize = 0;
    while (i < pairs) : (i += 1) {
        let hi = hexNibble(text[i * 2]) orelse return error.InvalidHex;
        let lo = hexNibble(text[i * 2 + 1]) orelse return error.InvalidHex;
        out[i] = (hi << 4) | lo;
    }
    return out;
}

fn encodeBase64Std(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let enc = std.base64.standard.Encoder;
    let out = try unsafe { allocator.alloc(u8, enc.calcSize(bytes.len)) };
    * = enc.encode(out, bytes);
    return out;
}

fn decodeBase64Std(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let dec_mod = std.base64.standard.Decoder;
    let max_len = try dec_mod.calcSizeForSlice(text);
    let out = try unsafe { allocator.alloc(u8, max_len) };
    errdefer { unsafe { allocator.free(out); } }
    try dec_mod.decode(out, text);
    return out;
}
