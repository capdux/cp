// RFC 3987 Internationalized Resource Identifier (IRI) <-> RFC 3986 URI converter
// and Punycode (RFC 3492) ASCII-compatible domain label encoder/decoder.
const std = @import("std");
import { HEX_UPPER, getPercentEncodedValue } from "./utility.cp";

pub error IriError {
    InvalidUtf8,
    InvalidPunycode,
    PunycodeOverflow,
    OutOfMemory,
}

/// RFC 3987 Section 2.2 `ucschar` Unicode code point range check.
pub fn isIriUcschar(cp: u21): bool {
    if (cp >= 0xA0 && cp <= 0xD7FF) return true;
    if (cp >= 0xF900 && cp <= 0xFDCF) return true;
    if (cp >= 0xFDF0 && cp <= 0xFFEF) return true;
    if (cp >= 0x10000 && cp <= 0x1FFFD) return true;
    if (cp >= 0x20000 && cp <= 0x2FFFD) return true;
    if (cp >= 0x30000 && cp <= 0x3FFFD) return true;
    if (cp >= 0x40000 && cp <= 0x4FFFD) return true;
    if (cp >= 0x50000 && cp <= 0x5FFFD) return true;
    if (cp >= 0x60000 && cp <= 0x6FFFD) return true;
    if (cp >= 0x70000 && cp <= 0x7FFFD) return true;
    if (cp >= 0x80000 && cp <= 0x8FFFD) return true;
    if (cp >= 0x90000 && cp <= 0x9FFFD) return true;
    if (cp >= 0xA0000 && cp <= 0xAFFFD) return true;
    if (cp >= 0xB0000 && cp <= 0xBFFFD) return true;
    if (cp >= 0xC0000 && cp <= 0xCFFFD) return true;
    if (cp >= 0xD0000 && cp <= 0xDFFFD) return true;
    if (cp >= 0xE1000 && cp <= 0xEFFFD) return true;
    return false;
}

/// RFC 3987 Section 2.2 `iprivate` Unicode code point range check (allowed in IRI query).
pub fn isIriPrivate(cp: u21): bool {
    if (cp >= 0xE000 && cp <= 0xF8FF) return true;
    if (cp >= 0xF0000 && cp <= 0xFFFFD) return true;
    if (cp >= 0x100000 && cp <= 0x10FFFD) return true;
    return false;
}

/// Converts an RFC 3987 UTF-8 IRI into an ASCII RFC 3986 URI by percent-encoding all non-ASCII UTF-8 bytes.
pub fn iriToUri(alloc: std.mem.Allocator, iri: []const u8): ![]u8 {
    if (!std.unicode.utf8ValidateSlice(iri)) return IriError.InvalidUtf8;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, iri.len);

    for (i of 0..iri.len) {
        const b = iri[i];
        if (b < 0x80) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, HEX_UPPER[@as(usize, b >> 4)]);
            try out.append(alloc, HEX_UPPER[@as(usize, b & 0x0F)]);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Converts an RFC 3986 ASCII URI into a human-readable RFC 3987 IRI by decoding percent-encoded
/// valid UTF-8 `ucschar` sequences while preserving ASCII percent-encodings.
pub fn uriToIri(alloc: std.mem.Allocator, uri_str: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < uri_str.len) {
        if (uri_str[i] == '%' && i + 2 < uri_str.len) {
            if (p0 := getPercentEncodedValue(uri_str[i + 1], uri_str[i + 2])) {
                if (p0.value >= 0xC2 && p0.value <= 0xF4) {
                    const seq_len: usize = if (p0.value < 0xE0) 2 else if (p0.value < 0xF0) 3 else 4;
                    if (i + seq_len * 3 <= uri_str.len) {
                        let utf8_buf: [4]u8 = [ 0, 0, 0, 0 ];
                        utf8_buf[0] = p0.value;
                        let ok = true;
                        for (k of 1..seq_len) {
                            const off = i + k * 3;
                            if (uri_str[off] != '%') {
                                ok = false;
                                break;
                            }
                            if (pk := getPercentEncodedValue(uri_str[off + 1], uri_str[off + 2])) {
                                utf8_buf[k] = pk.value;
                            } else {
                                ok = false;
                                break;
                            }
                        }
                        if (ok && std.unicode.utf8ValidateSlice(utf8_buf[0..seq_len])) {
                            const cp = std.unicode.utf8Decode(utf8_buf[0..seq_len]) catch 0;
                            if (isIriUcschar(cp)) {
                                try out.appendSlice(alloc, utf8_buf[0..seq_len]);
                                i += seq_len * 3;
                                continue;
                            }
                        }
                    }
                }
            }
        }
        try out.append(alloc, uri_str[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

// RFC 3492 Punycode constants
const PUNY_BASE: u32 = 36;
const PUNY_TMIN: u32 = 1;
const PUNY_TMAX: u32 = 26;
const PUNY_SKEW: u32 = 38;
const PUNY_DAMP: u32 = 700;
const PUNY_INITIAL_BIAS: u32 = 72;
const PUNY_INITIAL_N: u32 = 128;

fn punyAdapt(delta_in: u32, numpoints: u32, firsttime: bool): u32 {
    let delta = if (firsttime) delta_in / PUNY_DAMP else delta_in / 2;
    delta += delta / numpoints;
    let k: u32 = 0;
    while (delta > ((PUNY_BASE - PUNY_TMIN) * PUNY_TMAX) / 2) {
        delta /= (PUNY_BASE - PUNY_TMIN);
        k += PUNY_BASE;
    }
    return k + (((PUNY_BASE - PUNY_TMIN + 1) * delta) / (delta + PUNY_SKEW));
}

fn encodeBasicDigit(d: u32): u8 {
    if (d < 26) return @as(u8, @intCast('a' + d));
    return @as(u8, @intCast('0' + (d - 26)));
}

fn decodeBasicDigit(b: u8): u32? {
    if (b >= 'a' && b <= 'z') return @as(u32, b - 'a');
    if (b >= 'A' && b <= 'Z') return @as(u32, b - 'A');
    if (b >= '0' && b <= '9') return @as(u32, b - '0') + 26;
    return null;
}

/// Encodes a single UTF-8 IDNA domain label into RFC 3492 Punycode (without `xn--` prefix).
pub fn punycodeEncodeLabel(alloc: std.mem.Allocator, label: []const u8): ![]u8 {
    if (!std.unicode.utf8ValidateSlice(label)) return IriError.InvalidUtf8;

    let cps: std.ArrayListUnmanaged(u32) = .empty;
    defer cps.deinit(alloc);
    let view = std.unicode.Utf8View.initUnchecked(label);
    let it = view.iterator();
    while (cp := it.nextCodepoint()) {
        try cps.append(alloc, @as(u32, cp));
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let basic_count: u32 = 0;
    for (i of 0..cps.items.len) {
        if (cps.items[i] < 0x80) {
            try out.append(alloc, @intCast(cps.items[i]));
            basic_count += 1;
        }
    }
    let handled = basic_count;
    if (basic_count > 0) {
        try out.append(alloc, '-');
    }

    let n: u32 = PUNY_INITIAL_N;
    let delta: u32 = 0;
    let bias: u32 = PUNY_INITIAL_BIAS;

    while (handled < @as(u32, @intCast(cps.items.len))) {
        let min_cp: u32 = 0x110000;
        for (i of 0..cps.items.len) {
            if (cps.items[i] >= n && cps.items[i] < min_cp) {
                min_cp = cps.items[i];
            }
        }
        delta += (min_cp - n) * (handled + 1);
        n = min_cp;

        for (i of 0..cps.items.len) {
            const c = cps.items[i];
            if (c < n) {
                delta += 1;
            } else if (c == n) {
                let q = delta;
                let k = PUNY_BASE;
                while (true) {
                    const t: u32 = if (k <= bias) PUNY_TMIN else if (k >= bias + PUNY_TMAX) PUNY_TMAX else k - bias;
                    if (q < t) break;
                    try out.append(alloc, encodeBasicDigit(t + ((q - t) % (PUNY_BASE - t))));
                    q = (q - t) / (PUNY_BASE - t);
                    k += PUNY_BASE;
                }
                try out.append(alloc, encodeBasicDigit(q));
                bias = punyAdapt(delta, handled + 1, handled == basic_count);
                delta = 0;
                handled += 1;
            }
        }
        delta += 1;
        n += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Converts a UTF-8 internationalized hostname into ASCII `xn--` Punycode labels.
pub fn idnaHostToAscii(alloc: std.mem.Allocator, host: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let it = std.mem.splitScalar(u8, host, '.');
    let first = true;
    while (label := it.next()) {
        if (!first) try out.append(alloc, '.');
        first = false;
        let is_ascii = true;
        for (i of 0..label.len) {
            if (label[i] >= 0x80) {
                is_ascii = false;
                break;
            }
        }
        if (is_ascii) {
            for (i of 0..label.len) try out.append(alloc, std.ascii.toLower(label[i]));
        } else {
            try out.appendSlice(alloc, "xn--");
            const enc = try punycodeEncodeLabel(alloc, label);
            defer alloc.free(enc);
            try out.appendSlice(alloc, enc);
        }
    }
    return try out.toOwnedSlice(alloc);
}
