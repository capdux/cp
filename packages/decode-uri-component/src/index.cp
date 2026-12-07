// Source: npm/decode-uri-component@0.5.1 (https://github.com/SamVerschueren/decode-uri-component, MIT) | Upstream LOC: 151 -> CP LOC: 158 (104.6%)
const std = @import("std");

export const REPLACEMENT_CHAR: []const u8 = "\xEF\xBF\xBD";
export const DOUBLE_REPLACEMENT_CHAR: []const u8 = "\xEF\xBF\xBD\xEF\xBF\xBD";

export struct PercentByte {
    pub byte: u8,
    pub next: usize,
}

fn hexDigit(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

export fn parsePercentByte(input: []const u8, position: usize): PercentByte? {
    if (position + 3 > input.len || input[position] != '%') return null;
    const hi = hexDigit(input[position + 1]) ?? return null;
    const lo = hexDigit(input[position + 2]) ?? return null;
    return PercentByte{ .byte = (hi << 4) | lo, .next = position + 3 };
}

export fn utf8SequenceLength(byte: u8): usize {
    if (byte <= 0x7F) return 1;
    if (byte >= 0xC2 && byte <= 0xDF) return 2;
    if (byte >= 0xE0 && byte <= 0xEF) return 3;
    if (byte >= 0xF0 && byte <= 0xF4) return 4;
    return 0;
}

export fn isContinuationByte(byte: u8): bool {
    return byte >= 0x80 && byte <= 0xBF;
}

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
        if (first_opt == null) { out.deinit(alloc); return null; }
        const first = first_opt.?;
        const seq_len = utf8SequenceLength(first.byte);
        if (seq_len == 0) { out.deinit(alloc); return null; }
        let buf: [4]u8 = [0, 0, 0, 0];
        buf[0] = first.byte;
        let end = first.next;
        let idx: usize = 1;
        while (idx < seq_len) {
            const nb_opt = parsePercentByte(input, end);
            if (nb_opt == null || !isContinuationByte(nb_opt.?.byte)) { out.deinit(alloc); return null; }
            const nb = nb_opt.?;
            buf[idx] = nb.byte;
            end = nb.next;
            idx += 1;
        }
        if (!std.unicode.utf8ValidateSlice(buf[0..seq_len])) { out.deinit(alloc); return null; }
        try out.appendSlice(alloc, buf[0..seq_len]);
        pos = end;
    }
    return try out.toOwnedSlice(alloc);
}

export fn decode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    if (strict_res := try tryDecodeURIComponent(alloc, input)) return strict_res;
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
        if (first_opt == null) {
            try output.append(alloc, input[position]);
            position += 1;
            continue;
        }
        const first_byte = first_opt.?;
        const seq_len = utf8SequenceLength(first_byte.byte);
        if (seq_len == 0) {
            if (position + 6 <= input.len) {
                const pair = input[position..(position + 6)];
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
        if (valid_seq && std.unicode.utf8ValidateSlice(buf[0..seq_len])) {
            try output.appendSlice(alloc, buf[0..seq_len]);
            position = end;
            continue;
        }
        const literal = input[position..(position + 3)];
        if (std.mem.eql(u8, literal, "%C2")) {
            try output.appendSlice(alloc, REPLACEMENT_CHAR);
        } else {
            try output.appendSlice(alloc, literal);
        }
        position += 3;
    }
    return try output.toOwnedSlice(alloc);
}

export fn customDecodeURIComponent(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let pos: usize = 0;
    while (pos < input.len) {
        if (parsePercentByte(input, pos) != null) {
            let run_end = pos;
            while (pb := parsePercentByte(input, run_end)) run_end = pb.next;
            const decoded_run = try decode(alloc, input[pos..run_end]);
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

export fn decodeUriComponent(alloc: std.mem.Allocator, encoded_uri: []const u8): ![]u8 {
    if (strict_res := try tryDecodeURIComponent(alloc, encoded_uri)) return strict_res;
    return try customDecodeURIComponent(alloc, encoded_uri);
}
