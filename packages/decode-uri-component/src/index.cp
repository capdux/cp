// Source: npm/decode-uri-component@0.5.1 (https://github.com/SamVerschueren/decode-uri-component, MIT) | Upstream LOC: 151 -> CP LOC: 295 (195.4%)
//
// A better `decodeURIComponent` that converts UTF-16 BOM byte pairs to replacement characters,
// never throws on invalid percent-encoding, and decodes as much of the string as possible in O(n).
// Ported 1:1 from `decode-uri-component@0.5.1`.

const std = @import("std");

/// UTF-8 encoding of U+FFFD REPLACEMENT CHARACTER.
export const REPLACEMENT_CHAR: []const u8 = "\xEF\xBF\xBD";

/// UTF-8 encoding of two U+FFFD REPLACEMENT CHARACTERs (for `%FE%FF` / `%FF%FE`).
export const DOUBLE_REPLACEMENT_CHAR: []const u8 = "\xEF\xBF\xBD\xEF\xBF\xBD";

/// Result of parsing a single `%XX` percent-encoded byte.
export struct PercentByte {
    pub byte: u8,
    pub next: usize,
}

/// Convert an ASCII hex character to its 4-bit nibble value, or `null` if invalid.
fn hexDigit(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    return null;
}

/// Read a `%XX` sequence at `position`, returning the byte value and where to continue scanning.
export fn parsePercentByte(input: []const u8, position: usize): PercentByte? {
    if (position + 3 > input.len || input[position] != '%') {
        return null;
    }
    const hi = hexDigit(input[position + 1]) ?? return null;
    const lo = hexDigit(input[position + 2]) ?? return null;
    return PercentByte{
        .byte = (hi << 4) | lo,
        .next = position + 3,
    };
}

/// Return how many bytes a UTF-8 code point needs based on its lead byte.
/// Returns `0` for continuation bytes and other invalid lead bytes.
export fn utf8SequenceLength(byte: u8): usize {
    if (byte <= 0x7F) {
        return 1;
    }
    // Start at 0xC2 to exclude overlong 2-byte encodings (0xC0/0xC1).
    if (byte >= 0xC2 && byte <= 0xDF) {
        return 2;
    }
    if (byte >= 0xE0 && byte <= 0xEF) {
        return 3;
    }
    if (byte >= 0xF0 && byte <= 0xF4) {
        return 4;
    }
    return 0;
}

/// Return `true` if `byte` is a valid UTF-8 continuation byte (`0x80..=0xBF`).
export fn isContinuationByte(byte: u8): bool {
    return byte >= 0x80 && byte <= 0xBF;
}

/// Validate a 1..4 byte UTF-8 sequence according to RFC 3629 (rejecting overlongs,
/// UTF-16 surrogates U+D800..U+DFFF, and code points > U+10FFFF).
fn isValidUtf8Sequence(bytes: []const u8): bool {
    if (bytes.len == 1) {
        return bytes[0] <= 0x7F;
    }
    if (bytes.len == 2) {
        return bytes[0] >= 0xC2 && bytes[0] <= 0xDF && isContinuationByte(bytes[1]);
    }
    if (bytes.len == 3) {
        const b0 = bytes[0];
        const b1 = bytes[1];
        const b2 = bytes[2];
        if (!isContinuationByte(b2)) {
            return false;
        }
        if (b0 == 0xE0) {
            return b1 >= 0xA0 && b1 <= 0xBF;
        }
        if (b0 == 0xED) {
            return b1 >= 0x80 && b1 <= 0x9F;
        }
        return b0 >= 0xE1 && b0 <= 0xEF && isContinuationByte(b1);
    }
    if (bytes.len == 4) {
        const b0 = bytes[0];
        const b1 = bytes[1];
        const b2 = bytes[2];
        const b3 = bytes[3];
        if (!isContinuationByte(b2) || !isContinuationByte(b3)) {
            return false;
        }
        if (b0 == 0xF0) {
            return b1 >= 0x90 && b1 <= 0xBF;
        }
        if (b0 == 0xF4) {
            return b1 >= 0x80 && b1 <= 0x8F;
        }
        return b0 >= 0xF1 && b0 <= 0xF3 && isContinuationByte(b1);
    }
    return false;
}

/// Strict `decodeURIComponent` equivalent.
/// Returns `null` if any `%` escape is malformed or decodes to invalid UTF-8.
/// Caller owns the returned slice when non-null and must free it with `alloc.free`.
export fn tryDecodeURIComponent(alloc: std.mem.Allocator, input: []const u8): !([]u8)? {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < input.len) {
        if (input[pos] != '%') {
            try out.append(alloc, input[pos]);
            pos += 1;
            continue;
        }

        const first_opt = parsePercentByte(input, pos);
        if (first_opt == null) {
            out.deinit(alloc);
            return null;
        }
        const first = first_opt.?;
        const seq_len = utf8SequenceLength(first.byte);
        if (seq_len == 0) {
            out.deinit(alloc);
            return null;
        }

        let buf: [4]u8 = [0, 0, 0, 0];
        buf[0] = first.byte;
        let end = first.next;

        let idx: usize = 1;
        while (idx < seq_len) {
            const next_opt = parsePercentByte(input, end);
            if (next_opt == null) {
                out.deinit(alloc);
                return null;
            }
            const next_b = next_opt.?;
            if (!isContinuationByte(next_b.byte)) {
                out.deinit(alloc);
                return null;
            }
            buf[idx] = next_b.byte;
            end = next_b.next;
            idx += 1;
        }

        if (!isValidUtf8Sequence(buf[0..seq_len])) {
            out.deinit(alloc);
            return null;
        }

        try out.appendSlice(alloc, buf[0..seq_len]);
        pos = end;
    }

    return try out.toOwnedSlice(alloc);
}

/// Decode as much of `input` as possible without failing.
/// Scans left-to-right in O(n), decoding valid UTF-8 runs and leaving the rest literal.
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn decode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    if (strict_res := try tryDecodeURIComponent(alloc, input)) {
        return strict_res;
    }

    let output: std.ArrayList(u8) = .empty;
    errdefer output.deinit(alloc);

    let position: usize = 0;
    while (position < input.len) {
        if (input[position] != '%') {
            try output.append(alloc, input[position]);
            position += 1;
            continue;
        }

        const first_opt = parsePercentByte(input, position);
        // `%` not followed by two hex digits (e.g. `%` or `%G`).
        if (first_opt == null) {
            try output.append(alloc, input[position]);
            position += 1;
            continue;
        }

        const first_byte = first_opt.?;
        const seq_len = utf8SequenceLength(first_byte.byte);

        // Continuation byte or invalid lead byte — emit one `%XX` literally.
        if (seq_len == 0) {
            if (position + 6 <= input.len) {
                const pair = input[position..(position + 6)];
                // UTF-16 BOM byte pairs become two replacement characters.
                if (std.mem.eql(u8, pair, "%FE%FF") || std.mem.eql(u8, pair, "%FF%FE")) {
                    try output.appendSlice(alloc, DOUBLE_REPLACEMENT_CHAR);
                    position += 6;
                    continue;
                }
            }

            try output.appendSlice(alloc, input[position..(position + 3)]);
            position += 3;
            continue;
        }

        let buf: [4]u8 = [0, 0, 0, 0];
        buf[0] = first_byte.byte;
        let end = first_byte.next;
        let valid_seq = true;

        let idx: usize = 1;
        while (idx < seq_len) {
            const next_opt = parsePercentByte(input, end);
            if (next_opt == null || !isContinuationByte(next_opt.?.byte)) {
                valid_seq = false;
                break;
            }
            buf[idx] = next_opt.?.byte;
            end = next_opt.?.next;
            idx += 1;
        }

        if (valid_seq && isValidUtf8Sequence(buf[0..seq_len])) {
            try output.appendSlice(alloc, buf[0..seq_len]);
            position = end;
            continue;
        }

        // Missing continuation bytes or decode failure — emit the first byte literally.
        const literal = input[position..(position + 3)];
        // A truncated `%C2` becomes a replacement character.
        if (std.mem.eql(u8, literal, "%C2")) {
            try output.appendSlice(alloc, REPLACEMENT_CHAR);
        } else {
            try output.appendSlice(alloc, literal);
        }
        position += 3;
    }

    return try output.toOwnedSlice(alloc);
}

/// Decode each consecutive `(%[a-fA-F0-9]{2})+` run in place in a single pass.
/// Decoded output is never rescanned.
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn customDecodeURIComponent(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < input.len) {
        if (parsePercentByte(input, pos) != null) {
            const run_start = pos;
            let run_end = pos;
            while (pb := parsePercentByte(input, run_end)) {
                run_end = pb.next;
            }
            const decoded_run = try decode(alloc, input[run_start..run_end]);
            defer alloc.free(decoded_run);
            try out.appendSlice(alloc, decoded_run);
            pos = run_end;
        } else {
            try out.append(alloc, input[pos]);
            pos += 1;
        }
    }

    return try out.toOwnedSlice(alloc);
}

/// Decode a URI component, trying the strict built-in decoder first and falling back
/// to the resilient single-pass decoder on malformed input.
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn decodeUriComponent(alloc: std.mem.Allocator, encoded_uri: []const u8): ![]u8 {
    if (strict_res := try tryDecodeURIComponent(alloc, encoded_uri)) {
        return strict_res;
    }
    return try customDecodeURIComponent(alloc, encoded_uri);
}
