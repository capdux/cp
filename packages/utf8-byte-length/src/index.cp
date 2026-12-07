// Source: npm/utf8-byte-length@1.0.5 (https://github.com/parshap/utf8-byte-length, (WTFPL OR MIT)) | Upstream LOC: 55 -> CP LOC: 55 (100.0%)
import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";

pub err Utf8ByteLengthError {
    ExpectedString,
    InvalidUtf8,
}

pub fn isHighSurrogate(codeUnit: u16): bool {
    return codeUnit >= 0xD800 && codeUnit <= 0xDBFF;
}

pub fn isLowSurrogate(codeUnit: u16): bool {
    return codeUnit >= 0xDC00 && codeUnit <= 0xDFFF;
}

pub fn utf8ByteLength(input: []const u8): usize {
    return input.len;
}

pub fn utf8ByteLengthOpt(input: ([]const u8)?): !usize {
    const s = input ?? return Utf8ByteLengthError.ExpectedString;
    return s.len;
}

pub fn validatedByteLength(input: []const u8): !usize {
    if (!isValidUtf8(input)) return Utf8ByteLengthError.InvalidUtf8;
    let total: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        const d = decodeCodepoint(input, i);
        if (!d.valid) return Utf8ByteLengthError.InvalidUtf8;
        total += d.len;
        i += d.len;
    }
    return total;
}

pub fn codepointByteLength(cp: u32): usize {
    let buf: [4]u8 = undefined;
    return encodeCodepoint(cp, buf[0..4]);
}

pub fn codepointsByteLength(cps: []const u32): usize {
    let total: usize = 0;
    for (i of 0..cps.len) {
        total += codepointByteLength(cps[i]);
    }
    return total;
}

pub fn utf16ByteLength(units: []const u16): usize {
    let total: usize = 0; let prev: u16? = null;
    for (i of 0..units.len) { const u = units[i]; if (isLowSurrogate(u)) { total += if (prev != null && isHighSurrogate(prev.?)) 1 else 3; } else if (u <= 0x7F) { total += 1; } else if (u <= 0x7FF) { total += 2; } else { total += 3; } prev = u; }
    return total; }
