// Source: npm/uint8array-extras@1.6.0 (https://github.com/sindresorhus/uint8array-extras, MIT) | Upstream LOC: 332 -> CP LOC: 482 (145.2%)

const std = @import("std");

/// Error set returned by fallible `uint8array-extras` operations.
pub enum Uint8ArrayError {
    OutOfMemory,
    InvalidType,
    InvalidHexLength,
    InvalidHexCharacter,
    InvalidBase64Length,
    InvalidBase64Character,
    BufferTooSmall,
}

/// Options for Base64 encoding (`uint8ArrayToBase64`, `stringToBase64`).
pub struct Base64Options {
    /// If `true`, outputs URL-safe Base64 (`-` and `_` instead of `+` and `/`, without `=` padding).
    pub urlSafe: bool = false,
}

/// Tagged byte source mirroring JS `Uint8Array | ArrayBuffer` inputs.
pub enum ByteSourceKind {
    Uint8Array,
    ArrayBuffer,
    Other,
}

pub struct ByteSource {
    pub kind: ByteSourceKind,
    pub bytes: []const u8,
}

/// Returns `true` if `value` is a `Uint8Array` source.
pub fn isUint8Array(value: ByteSource) -> bool {
    return value.kind == ByteSourceKind.Uint8Array;
}

/// Returns `true` if `value` is an `ArrayBuffer` source.
pub fn isArrayBuffer(value: ByteSource) -> bool {
    return value.kind == ByteSourceKind.ArrayBuffer;
}

/// Returns `true` if `value` is a `Uint8Array` or `ArrayBuffer` source.
pub fn isUint8ArrayOrArrayBuffer(value: ByteSource) -> bool {
    return isUint8Array(value) || isArrayBuffer(value);
}

/// Asserts that `value` is a `Uint8Array`, returning `InvalidType` otherwise.
pub fn assertUint8Array(value: ByteSource) -> !void {
    if (!isUint8Array(value)) {
        return error.InvalidType;
    }
}

/// Asserts that `value` is a `Uint8Array` or `ArrayBuffer`, returning `InvalidType` otherwise.
pub fn assertUint8ArrayOrArrayBuffer(value: ByteSource) -> !void {
    if (!isUint8ArrayOrArrayBuffer(value)) {
        return error.InvalidType;
    }
}

/// Converts a `Uint8Array` or `ArrayBuffer` `ByteSource` to a byte slice.
/// Returns `error.InvalidType` for unsupported sources.
pub fn toUint8Array(value: ByteSource) -> ![]const u8 {
    if (isUint8ArrayOrArrayBuffer(value)) {
        return value.bytes;
    }
    return error.InvalidType;
}

/// Concatenates multiple byte slices into a newly allocated `[]u8`.
///
/// If `totalLength` is provided, allocates exactly `totalLength` bytes (zero-filled beyond copied bytes
/// or truncated if `totalLength` is smaller than the sum of input lengths).
/// If `totalLength` is `null`, sums the byte lengths of all input slices.
pub fn concatUint8Arrays(allocator: std.mem.Allocator, arrays: []const []const u8, totalLength: usize?) -> ![]u8 {
    if (arrays.len == 0) {
        return allocator.alloc(u8, 0)?;
    }

    let targetLen: usize = 0;
    if (explicitLen := totalLength) {
        targetLen = explicitLen;
    } else {
        let i: usize = 0;
        while (i < arrays.len) {
            targetLen += arrays[i].len;
            i += 1;
        }
    }

    let out = allocator.alloc(u8, targetLen)?;
    let z: usize = 0;
    while (z < out.len) {
        out[z] = 0;
        z += 1;
    }

    let offset: usize = 0;
    let i: usize = 0;
    while (i < arrays.len && offset < out.len) {
        const chunk = arrays[i];
        let copyLen = chunk.len;
        if (offset + copyLen > out.len) {
            copyLen = out.len - offset;
        }
        let j: usize = 0;
        while (j < copyLen) {
            out[offset + j] = chunk[j];
            j += 1;
        }
        offset += copyLen;
        i += 1;
    }

    return out;
}

/// Checks if two byte slices have identical lengths and identical bytes.
pub fn areUint8ArraysEqual(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Compares two byte slices lexicographically and returns `-1`, `0`, or `1`.
///
/// If all compared elements are equal, the shorter slice sorts first.
pub fn compareUint8Arrays(a: []const u8, b: []const u8) -> i8 {
    const minLen = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < minLen) {
        if (a[i] < b[i]) {
            return -1;
        }
        if (a[i] > b[i]) {
            return 1;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}

/// Decodes a UTF-8 byte slice into a newly allocated string slice.
pub fn uint8ArrayToString(allocator: std.mem.Allocator, array: []const u8) -> ![]u8 {
    let out = allocator.alloc(u8, array.len)?;
    let i: usize = 0;
    while (i < array.len) {
        out[i] = array[i];
        i += 1;
    }
    return out;
}

/// Encodes a UTF-8 string slice into a newly allocated byte slice.
pub fn stringToUint8Array(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    let out = allocator.alloc(u8, str.len)?;
    let i: usize = 0;
    while (i < str.len) {
        out[i] = str[i];
        i += 1;
    }
    return out;
}

const BASE64_STD_ALPHA: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const BASE64_URL_ALPHA: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

fn buildBase64DecLut() -> [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [255; 256];
    let i: usize = 0;
    while (i < 64) {
        lut[BASE64_STD_ALPHA[i] as usize] = i as u8;
        i += 1;
    }
    // Also accept base64url characters '-' (62) and '_' (63)
    lut['-' as usize] = 62;
    lut['_' as usize] = 63;
    return lut;
}

const BASE64_DEC_LUT: [256]u8 = buildBase64DecLut();

/// Encodes a byte slice to a Base64 (or URL-safe Base64 when `options.urlSafe == true`) string.
pub fn uint8ArrayToBase64(allocator: std.mem.Allocator, array: []const u8, options: Base64Options) -> ![]u8 {
    if (array.len == 0) {
        return allocator.alloc(u8, 0)?;
    }

    const alpha = if (options.urlSafe) BASE64_URL_ALPHA else BASE64_STD_ALPHA;
    const fullGroups = array.len / 3;
    const rem = array.len % 3;
    let outLen = fullGroups * 4;
    if (rem > 0) {
        if (options.urlSafe) {
            outLen += rem + 1;
        } else {
            outLen += 4;
        }
    }

    let out = allocator.alloc(u8, outLen)?;
    let i: usize = 0;
    let w: usize = 0;

    while (i + 3 <= array.len) {
        const b0 = array[i] as u32;
        const b1 = array[i + 1] as u32;
        const b2 = array[i + 2] as u32;
        const triple = (b0 << 16) | (b1 << 8) | b2;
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
        if (!options.urlSafe) {
            out[w + 3] = '=';
        }
    }

    return out;
}

/// Decodes a Base64 or Base64URL string (with or without `=` padding) into a newly allocated `[]u8`.
pub fn base64ToUint8Array(allocator: std.mem.Allocator, base64String: []const u8) -> ![]u8 {
    // Strip trailing '=' padding characters (mirrors `base64UrlToBase64` + `atob`)
    let effectiveLen = base64String.len;
    while (effectiveLen > 0 && base64String[effectiveLen - 1] == '=') {
        effectiveLen -= 1;
    }

    if (effectiveLen == 0) {
        return allocator.alloc(u8, 0)?;
    }

    const rem = effectiveLen % 4;
    if (rem == 1) {
        return error.InvalidBase64Length;
    }

    const fullGroups = effectiveLen / 4;
    let outLen = fullGroups * 3;
    if (rem == 2) {
        outLen += 1;
    } else if (rem == 3) {
        outLen += 2;
    }

    let out = allocator.alloc(u8, outLen)?;
    let i: usize = 0;
    let w: usize = 0;

    while (i + 4 <= effectiveLen) {
        const v0 = BASE64_DEC_LUT[base64String[i] as usize];
        const v1 = BASE64_DEC_LUT[base64String[i + 1] as usize];
        const v2 = BASE64_DEC_LUT[base64String[i + 2] as usize];
        const v3 = BASE64_DEC_LUT[base64String[i + 3] as usize];
        if (v0 == 255 || v1 == 255 || v2 == 255 || v3 == 255) {
            allocator.free(out);
            return error.InvalidBase64Character;
        }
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
        if (v0 == 255 || v1 == 255) {
            allocator.free(out);
            return error.InvalidBase64Character;
        }
        out[w] = (((v0 as u32) << 2) | ((v1 as u32) >> 4)) as u8;
    } else if (rem == 3) {
        const v0 = BASE64_DEC_LUT[base64String[i] as usize];
        const v1 = BASE64_DEC_LUT[base64String[i + 1] as usize];
        const v2 = BASE64_DEC_LUT[base64String[i + 2] as usize];
        if (v0 == 255 || v1 == 255 || v2 == 255) {
            allocator.free(out);
            return error.InvalidBase64Character;
        }
        out[w] = (((v0 as u32) << 2) | ((v1 as u32) >> 4)) as u8;
        out[w + 1] = ((((v1 as u32) & 0x0F) << 4) | ((v2 as u32) >> 2)) as u8;
    }

    return out;
}

/// Encodes a UTF-8 string to a Base64 (or Base64URL) string.
pub fn stringToBase64(allocator: std.mem.Allocator, str: []const u8, options: Base64Options) -> ![]u8 {
    return uint8ArrayToBase64(allocator, str, options);
}

/// Decodes a Base64 (or Base64URL) string to a UTF-8 string.
pub fn base64ToString(allocator: std.mem.Allocator, base64String: []const u8) -> ![]u8 {
    return base64ToUint8Array(allocator, base64String);
}

const HEX_DIGITS: string = "0123456789abcdef";

fn buildByteToHexLut() -> [256][2]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256][2]u8 = [[0, 0]; 256];
    let i: usize = 0;
    while (i < 256) {
        lut[i][0] = HEX_DIGITS[i >> 4];
        lut[i][1] = HEX_DIGITS[i & 0x0F];
        i += 1;
    }
    return lut;
}

fn buildHexToDecLut() -> [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [255; 256];
    let d: usize = 0;
    while (d < 10) {
        lut[('0' as usize) + d] = d as u8;
        d += 1;
    }
    let a: usize = 0;
    while (a < 6) {
        lut[('a' as usize) + a] = (10 + a) as u8;
        lut[('A' as usize) + a] = (10 + a) as u8;
        a += 1;
    }
    return lut;
}

/// Precomputed 256-entry byte-to-hex lookup table (`"00"` .. `"ff"`).
pub const byteToHexLookupTable: [256][2]u8 = buildByteToHexLut();

/// Precomputed 256-entry ASCII hex character to decimal nibble table (`255` = invalid).
pub const hexToDecimalLookupTable: [256]u8 = buildHexToDecLut();

/// Encodes a byte slice to a lowercase hexadecimal string.
pub fn uint8ArrayToHex(allocator: std.mem.Allocator, array: []const u8) -> ![]u8 {
    let out = allocator.alloc(u8, array.len * 2)?;
    let i: usize = 0;
    while (i < array.len) {
        const pair = byteToHexLookupTable[array[i] as usize];
        out[i * 2] = pair[0];
        out[i * 2 + 1] = pair[1];
        i += 1;
    }
    return out;
}

/// Decodes a hexadecimal string (case-insensitive) into a newly allocated `[]u8`.
///
/// Returns `error.InvalidHexLength` if `hexString.len` is odd, or
/// `error.InvalidHexCharacter` if any character is not in `[0-9a-fA-F]`.
pub fn hexToUint8Array(allocator: std.mem.Allocator, hexString: []const u8) -> ![]u8 {
    if (hexString.len % 2 != 0) {
        return error.InvalidHexLength;
    }

    const resultLength = hexString.len / 2;
    let bytes = allocator.alloc(u8, resultLength)?;

    let i: usize = 0;
    while (i < resultLength) {
        const highNibble = hexToDecimalLookupTable[hexString[i * 2] as usize];
        const lowNibble = hexToDecimalLookupTable[hexString[i * 2 + 1] as usize];
        if (highNibble == 255 || lowNibble == 255) {
            allocator.free(bytes);
            return error.InvalidHexCharacter;
        }
        bytes[i] = (highNibble << 4) | lowNibble;
        i += 1;
    }

    return bytes;
}

/// Reads an unsigned big-endian integer from a 1..6 byte slice (matching JS `DataView` `getUintBE`).
///
/// Returns `null` if `view.len` is `0` or greater than `6`.
pub fn getUintBE(view: []const u8) -> u64? {
    const byteLength = view.len;

    if (byteLength == 6) {
        const hi: u64 = ((view[0] as u64) << 8) | (view[1] as u64);
        const lo: u64 = ((view[2] as u64) << 24) | ((view[3] as u64) << 16) | ((view[4] as u64) << 8) | (view[5] as u64);
        return (hi << 32) | lo;
    }
    if (byteLength == 5) {
        const hi: u64 = view[0] as u64;
        const lo: u64 = ((view[1] as u64) << 24) | ((view[2] as u64) << 16) | ((view[3] as u64) << 8) | (view[4] as u64);
        return (hi << 32) | lo;
    }
    if (byteLength == 4) {
        return ((view[0] as u64) << 24) | ((view[1] as u64) << 16) | ((view[2] as u64) << 8) | (view[3] as u64);
    }
    if (byteLength == 3) {
        return ((view[0] as u64) << 16) | ((view[1] as u64) << 8) | (view[2] as u64);
    }
    if (byteLength == 2) {
        return ((view[0] as u64) << 8) | (view[1] as u64);
    }
    if (byteLength == 1) {
        return view[0] as u64;
    }
    return null;
}

/// Finds the index of the first occurrence of `value` inside `array`, or `-1` if not found.
///
/// Matches upstream `uint8array-extras`: returns `-1` when `value.len == 0` or `value.len > array.len`.
pub fn indexOf(array: []const u8, value: []const u8) -> isize {
    const arrayLength = array.len;
    const valueLength = value.len;

    if (valueLength == 0) {
        return -1;
    }
    if (valueLength > arrayLength) {
        return -1;
    }

    const validOffsetLength = arrayLength - valueLength;
    let index: usize = 0;
    while (index <= validOffsetLength) {
        let isMatch = true;
        let index2: usize = 0;
        while (index2 < valueLength) {
            if (array[index + index2] != value[index2]) {
                isMatch = false;
                break;
            }
            index2 += 1;
        }
        if (isMatch) {
            return index as isize;
        }
        index += 1;
    }

    return -1;
}

/// Checks if `value` is a subsequence of `array`.
pub fn includes(array: []const u8, value: []const u8) -> bool {
    return indexOf(array, value) != -1;
}
