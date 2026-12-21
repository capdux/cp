// Source: npm/uint8array-extras@1.6.0 (https://github.com/sindresorhus/uint8array-extras, MIT) | Upstream LOC: 332 -> CP LOC: 287 (86.4%)

const std = @import("std");

pub enum Uint8ArrayError {
    OutOfMemory,
    InvalidType,
    InvalidHexLength,
    InvalidHexCharacter,
    InvalidBase64Length,
    InvalidBase64Character,
    BufferTooSmall,
}

pub struct Base64Options {
    pub urlSafe: bool = false,
}

pub enum ByteSourceKind {
    Uint8Array,
    ArrayBuffer,
    Other,
}

pub struct ByteSource {
    pub kind: ByteSourceKind,
    pub bytes: []const u8,
}

pub fn isUint8Array(value: ByteSource) -> bool {
    return value.kind == ByteSourceKind.Uint8Array;
}

pub fn isArrayBuffer(value: ByteSource) -> bool {
    return value.kind == ByteSourceKind.ArrayBuffer;
}

pub fn isUint8ArrayOrArrayBuffer(value: ByteSource) -> bool {
    return isUint8Array(value) || isArrayBuffer(value);
}

pub fn assertUint8Array(value: ByteSource) -> !void {
    if (!isUint8Array(value)) return error.InvalidType;
}

pub fn assertUint8ArrayOrArrayBuffer(value: ByteSource) -> !void {
    if (!isUint8ArrayOrArrayBuffer(value)) return error.InvalidType;
}

pub fn toUint8Array(value: ByteSource) -> ![]const u8 {
    if (isUint8ArrayOrArrayBuffer(value)) return value.bytes;
    return error.InvalidType;
}

pub fn concatUint8Arrays(allocator: std.mem.Allocator, arrays: []const []const u8, totalLength: usize?) -> ![]u8 {
    if (arrays.len == 0) return unsafe { allocator.alloc(u8, 0) }?;

    let targetLen: usize = 0;
    if (explicitLen := totalLength) {
        targetLen = explicitLen;
    } else {
        for (chunk of arrays) targetLen += chunk.len;
    }

    let out = unsafe { allocator.alloc(u8, targetLen) }?;
    @memset(out, 0);

    let offset: usize = 0;
    for (chunk of arrays) {
        if (offset >= out.len) break;
        const copyLen = @min(chunk.len, out.len - offset);
        @memcpy(out[offset .. offset + copyLen], chunk[0..copyLen]);
        offset += copyLen;
    }
    return out;
}

pub fn areUint8ArraysEqual(a: []const u8, b: []const u8) -> bool {
    return std.mem.eql(u8, a, b);
}

pub fn compareUint8Arrays(a: []const u8, b: []const u8) -> i8 {
    const ord = std.mem.order(u8, a, b);
    if (ord == .lt) return -1;
    if (ord == .gt) return 1;
    return 0;
}

pub fn uint8ArrayToString(allocator: std.mem.Allocator, array: []const u8) -> ![]u8 {
    return unsafe { allocator.dupe(u8, array) };
}

pub fn stringToUint8Array(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    return unsafe { allocator.dupe(u8, str) };
}

const BASE64_STD_ALPHA: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const BASE64_URL_ALPHA: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

fn buildBase64DecLut() -> [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [255; 256];
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        lut[BASE64_STD_ALPHA[i] as usize] = i as u8;
    }
    lut['-' as usize] = 62;
    lut['_' as usize] = 63;
    return lut;
}

const BASE64_DEC_LUT: [256]u8 = buildBase64DecLut();

pub fn uint8ArrayToBase64(allocator: std.mem.Allocator, array: []const u8, options: Base64Options) -> ![]u8 {
    if (array.len == 0) return unsafe { allocator.alloc(u8, 0) }?;

    const alpha = if (options.urlSafe) BASE64_URL_ALPHA else BASE64_STD_ALPHA;
    const rem = array.len % 3;
    let outLen = (array.len / 3) * 4;
    if (rem > 0) {
        outLen += if (options.urlSafe) rem + 1 else 4;
    }

    let out = unsafe { allocator.alloc(u8, outLen) }?;
    let i: usize = 0;
    let w: usize = 0;
    while (i + 3 <= array.len) {
        const triple = ((array[i] as u32) << 16) | ((array[i + 1] as u32) << 8) | (array[i + 2] as u32);
        out[w] = alpha[((triple >> 18) & 0x3F) as usize];
        out[w + 1] = alpha[((triple >> 12) & 0x3F) as usize];
        out[w + 2] = alpha[((triple >> 6) & 0x3F) as usize];
        out[w + 3] = alpha[(triple & 0x3F) as usize];
        i += 3;
        w += 4;
    }

    if (rem == 1) {
        const b0 = array[i] as u32;
        out[w] = alpha[((b0 >> 2) & 0x3F) as usize];
        out[w + 1] = alpha[((b0 & 0x03) << 4) as usize];
        if (!options.urlSafe) {
            out[w + 2] = '=';
            out[w + 3] = '=';
        }
    } else if (rem == 2) {
        const b0 = array[i] as u32;
        const b1 = array[i + 1] as u32;
        out[w] = alpha[((b0 >> 2) & 0x3F) as usize];
        out[w + 1] = alpha[(((b0 & 0x03) << 4) | ((b1 >> 4) & 0x0F)) as usize];
        out[w + 2] = alpha[((b1 & 0x0F) << 2) as usize];
        if (!options.urlSafe) out[w + 3] = '=';
    }
    return out;
}

pub fn base64ToUint8Array(allocator: std.mem.Allocator, base64String: []const u8) -> ![]u8 {
    let effectiveLen = base64String.len;
    while (effectiveLen > 0 && base64String[effectiveLen - 1] == '=') {
        effectiveLen -= 1;
    }
    if (effectiveLen == 0) return unsafe { allocator.alloc(u8, 0) }?;

    const rem = effectiveLen % 4;
    if (rem == 1) return error.InvalidBase64Length;

    let outLen = (effectiveLen / 4) * 3;
    if (rem == 2) outLen += 1 else if (rem == 3) outLen += 2;

    let out = unsafe { allocator.alloc(u8, outLen) }?;
    errdefer { unsafe { allocator.free(out); } }
    let i: usize = 0;
    let w: usize = 0;

    while (i + 4 <= effectiveLen) {
        const v0 = BASE64_DEC_LUT[base64String[i] as usize];
        const v1 = BASE64_DEC_LUT[base64String[i + 1] as usize];
        const v2 = BASE64_DEC_LUT[base64String[i + 2] as usize];
        const v3 = BASE64_DEC_LUT[base64String[i + 3] as usize];
        if (v0 == 255 || v1 == 255 || v2 == 255 || v3 == 255) return error.InvalidBase64Character;
        const triple: u32 = ((v0 as u32) << 18) | ((v1 as u32) << 12) | ((v2 as u32) << 6) | (v3 as u32);
        out[w] = ((triple >> 16) & 0xFF) as u8;
        out[w + 1] = ((triple >> 8) & 0xFF) as u8;
        out[w + 2] = (triple & 0xFF) as u8;
        i += 4;
        w += 3;
    }

    if (rem == 2) {
        const v0 = BASE64_DEC_LUT[base64String[i] as usize];
        const v1 = BASE64_DEC_LUT[base64String[i + 1] as usize];
        if (v0 == 255 || v1 == 255) return error.InvalidBase64Character;
        out[w] = (((v0 as u32) << 2) | ((v1 as u32) >> 4)) as u8;
    } else if (rem == 3) {
        const v0 = BASE64_DEC_LUT[base64String[i] as usize];
        const v1 = BASE64_DEC_LUT[base64String[i + 1] as usize];
        const v2 = BASE64_DEC_LUT[base64String[i + 2] as usize];
        if (v0 == 255 || v1 == 255 || v2 == 255) return error.InvalidBase64Character;
        out[w] = (((v0 as u32) << 2) | ((v1 as u32) >> 4)) as u8;
        out[w + 1] = ((((v1 as u32) & 0x0F) << 4) | ((v2 as u32) >> 2)) as u8;
    }
    return out;
}

pub fn stringToBase64(allocator: std.mem.Allocator, str: []const u8, options: Base64Options) -> ![]u8 {
    return uint8ArrayToBase64(allocator, str, options);
}

pub fn base64ToString(allocator: std.mem.Allocator, base64String: []const u8) -> ![]u8 {
    return base64ToUint8Array(allocator, base64String);
}

const HEX_DIGITS: string = "0123456789abcdef";

fn buildByteToHexLut() -> [256][2]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256][2]u8 = [[0, 0]; 256];
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        lut[i][0] = HEX_DIGITS[i >> 4];
        lut[i][1] = HEX_DIGITS[i & 0x0F];
    }
    return lut;
}

fn buildHexToDecLut() -> [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [255; 256];
    let d: usize = 0;
    while (d < 10) : (d += 1) {
        lut[('0' as usize) + d] = d as u8;
    }
    let a: usize = 0;
    while (a < 6) : (a += 1) {
        lut[('a' as usize) + a] = (10 + a) as u8;
        lut[('A' as usize) + a] = (10 + a) as u8;
    }
    return lut;
}

pub const byteToHexLookupTable: [256][2]u8 = buildByteToHexLut();
pub const hexToDecimalLookupTable: [256]u8 = buildHexToDecLut();

pub fn uint8ArrayToHex(allocator: std.mem.Allocator, array: []const u8) -> ![]u8 {
    let out = unsafe { allocator.alloc(u8, array.len * 2) }?;
    let i: usize = 0;
    while (i < array.len) : (i += 1) {
        const pair = byteToHexLookupTable[array[i] as usize];
        out[i * 2] = pair[0];
        out[i * 2 + 1] = pair[1];
    }
    return out;
}

pub fn hexToUint8Array(allocator: std.mem.Allocator, hexString: []const u8) -> ![]u8 {
    if (hexString.len % 2 != 0) return error.InvalidHexLength;
    const resultLength = hexString.len / 2;
    let bytes = unsafe { allocator.alloc(u8, resultLength) }?;
    errdefer { unsafe { allocator.free(bytes); } }

    let i: usize = 0;
    while (i < resultLength) : (i += 1) {
        const hi = hexToDecimalLookupTable[hexString[i * 2] as usize];
        const lo = hexToDecimalLookupTable[hexString[i * 2 + 1] as usize];
        if (hi == 255 || lo == 255) return error.InvalidHexCharacter;
        bytes[i] = (hi << 4) | lo;
    }
    return bytes;
}

pub fn getUintBE(view: []const u8) -> u64? {
    if (view.len == 0 || view.len > 6) return null;
    let v: u64 = 0;
    for (b of view) {
        v = (v << 8) | (b as u64);
    }
    return v;
}

pub fn indexOf(array: []const u8, value: []const u8) -> isize {
    if (value.len == 0) return -1;
    if (pos := std.mem.indexOf(u8, array, value)) return pos as isize;
    return -1;
}

pub fn includes(array: []const u8, value: []const u8) -> bool {
    return indexOf(array, value) != -1;
}
